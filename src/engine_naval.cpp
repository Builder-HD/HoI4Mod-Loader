// Engine access for naval_reinforcements (NOTES.md Part AA). Every ship of a task force that reaches a
// running naval battle gets an entry of its own on its side, in state "arriving" with a countdown; once
// an hour the game updates each side, counts down and lets the ship fight at 0. Before that update the
// loader sets the countdown of the ships that may not enter back by one hour. They stay "arriving",
// which the game's own targeting, screening and positioning leave out.
#include <windows.h>
#include <string.h>

#include <vector>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "naval_reinforcements.h"
#include "signatures.h"

namespace Engine {

namespace {

using Update_t = void(__fastcall*)(void* side, void* other);
using Combat_t = void*(__fastcall*)(void* side);
using ShipOf_t = void*(__fastcall*)(void* entry);  // null for a convoy
using ShipValue_t = int64_t*(__fastcall*)(void* ship, int64_t* out);
using ShipAa_t = int64_t*(__fastcall*)(void* ship, int64_t* out, void* unit);
using ShipIs_t = bool(__fastcall*)(void* ship);
struct NameView {
    const char* data;
    size_t size;
};
using VariableSlot_t = int64_t*(__fastcall*)(void* variables, const NameView* name, int64_t target);

const int64_t kOne = 100000;  // the game's fixed point
const uint32_t kFighting = 0x0b, kArriving = 4;
const int kMaxGroups = 10000, kMaxEntries = 100000;

bool g_ok = false;
uint8_t *g_side = nullptr, *g_aa = nullptr;  // hooked
Update_t g_origSide = nullptr, g_origAa = nullptr;
Combat_t g_combatOf = nullptr;
ShipOf_t g_shipOf = nullptr;
ShipValue_t g_strength = nullptr, g_organisation = nullptr;
ShipAa_t g_shipAa = nullptr;
ShipIs_t g_isCarrier = nullptr;
VariableSlot_t g_variableSlot = nullptr;
const int64_t* g_aaFactor = nullptr;
void **g_vtShip = nullptr, **g_vtTaskForce = nullptr;
uint32_t g_flagA = 0, g_flagB = 0;  // of the battle: convoy raids, and the battles built for an air strike
uint32_t g_groups = 0, g_groupCount = 0, g_entries = 0, g_entryCount = 0;
uint32_t g_state = 0, g_countdown = 0, g_efficiency = 0, g_sideAa = 0, g_types = 0, g_variables = 0;
uint32_t g_unitList = 0, g_unitCount = 0;

NavalDecide_t g_decide = nullptr;
NavalFault_t g_onFault = nullptr;
volatile LONG g_faulted = 0;
thread_local std::vector<NavalArrival> t_arrivals;

template <typename T>
T Rd(const void* base, size_t offset) {
    T v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof v);
    return v;
}

void Fault(const char* where) {
    if (InterlockedExchange(&g_faulted, 1) != 0) return;
    Log("ERROR: naval_reinforcements: fault while %s; ships enter battles as in vanilla for the rest of this session", where);
    if (g_onFault) g_onFault();
}

void Implausible() { RaiseException(0xE0000001, 0, 0, nullptr); }

int TypeOf(void* ship) {
    uint64_t bits = Rd<uint64_t>(ship, g_types);
    // The game's own order where several fit: a submarine with planes counts as a submarine.
    if (bits >> kShipSubmarineBit & 1) return Navr::kSubmarine;
    if (g_isCarrier(ship)) return Navr::kCarrier;
    if (bits >> kShipSupportBit & 1) return Navr::kSupport;
    if (bits >> kShipCapitalBit & 1) return Navr::kCapital;
    if (bits >> kShipScreenBit & 1) return Navr::kScreen;
    return -1;
}

int64_t Share(ShipValue_t of, void* ship) {
    int64_t v = 0;
    of(ship, &v);
    return v < 0 ? 0 : v > kOne ? kOne : v;
}

// The country of a ship: of the side's task force that holds it. 0 if none does.
int OwnerOf(const void* side, const void* ship) {
    void* const* units = Rd<void* const*>(side, g_unitList);
    int n = Rd<int>(side, g_unitCount);
    if (n < 0 || n > kMaxEntries) Implausible();
    for (int u = 0; u < n; ++u) {
        if (!units[u] || *(void***)units[u] != g_vtTaskForce) continue;
        int count = 0;
        void* const* ships = NavalUnitShips(units[u], &count);
        for (int s = 0; ships && s < count && s < kMaxEntries; ++s)
            if (ships[s] == ship) return UnitOwnerTag(units[u]);
    }
    return 0;
}

// Calls fn(entry, state, ship) for every ship of a side (not its convoys), in the game's order.
template <typename Fn>
void EachShip(const void* side, Fn fn) {
    void* const* groups = Rd<void* const*>(side, g_groups);
    int n = Rd<int>(side, g_groupCount);
    if (n < 0 || n > kMaxGroups) Implausible();
    for (int g = 0; g < n; ++g) {
        void* const* entries = Rd<void* const*>(groups[g], g_entries);
        int count = Rd<int>(groups[g], g_entryCount);
        if (count < 0 || count > kMaxEntries) Implausible();
        for (int e = 0; e < count; ++e) {
            void* ship = g_shipOf(entries[e]);
            if (!ship) continue;
            if (*(void***)ship != g_vtShip) Implausible();
            fn(entries[e], Rd<uint32_t>(entries[e], g_state), ship);
        }
    }
}

bool SpecialBattle(void* side) {
    const void* combat = g_combatOf(side);
    return !combat || Rd<uint8_t>(combat, g_flagA) || Rd<uint8_t>(combat, g_flagB);
}

// The ships of the side whose countdown ends in this update, and how many fight. False: none, or a
// battle that is left alone.
bool ReadSide(void* side, void* other, int* fighting, int* enemies) {
    __try {
        t_arrivals.clear();
        if (!side || !other || SpecialBattle(side)) return false;
        int own = 0;
        EachShip(side, [&](void* entry, uint32_t state, void* ship) {
            if (state & kFighting) ++own;
            if (state != kArriving || Rd<int>(entry, g_countdown) > 1) return;
            NavalArrival a{};
            a.entry = entry;
            a.ship = ship;
            a.enters = true;
            t_arrivals.push_back(a);
        });
        if (t_arrivals.empty()) return false;
        int theirs = 0;
        EachShip(other, [&](void*, uint32_t state, void*) { theirs += (state & kFighting) != 0; });
        for (NavalArrival& a : t_arrivals) {
            a.tag = OwnerOf(side, a.ship);
            a.type = TypeOf(a.ship);
            a.strength = Share(g_strength, a.ship);
            a.organisation = Share(g_organisation, a.ship);
        }
        *fighting = own;
        *enemies = theirs;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading a naval battle");
        return false;
    }
}

// The update that follows takes one hour off, so 2 leaves the ship one hour away.
void KeepWaiting() {
    __try {
        for (const NavalArrival& a : t_arrivals) {
            if (a.enters) continue;
            const int hours = 2;
            memcpy((uint8_t*)a.entry + g_countdown, &hours, sizeof hours);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("holding back a ship");
    }
}

void __fastcall SideDetour(void* side, void* other) {
    int fighting = 0, enemies = 0;
    if (!g_faulted && g_decide && ReadSide(side, other, &fighting, &enemies)) {
        g_decide(t_arrivals.data(), t_arrivals.size(), fighting, enemies);
        KeepWaiting();
    }
    g_origSide(side, other);
}

// The side's shared AA as the game works it out (its rounding included), without the ships that have
// not entered yet.
void WithoutWaiting(void* side) {
    __try {
        if (!side || SpecialBattle(side)) return;
        int64_t sum = 0;
        bool waiting = false;
        EachShip(side, [&](void*, uint32_t state, void* ship) {
            if (state == kArriving) {
                waiting = true;
                return;
            }
            int64_t aa = 0;
            g_shipAa(ship, &aa, nullptr);
            sum += aa;
        });
        if (!waiting) return;
        int64_t shared = Rd<int64_t>(side, g_efficiency) * (sum * *g_aaFactor / kOne) / kOne;
        memcpy((uint8_t*)side + g_sideAa, &shared, sizeof shared);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("working out a fleet's anti-air");
    }
}

void __fastcall AaDetour(void* side, void* other) {
    g_origAa(side, other);
    if (!g_faulted) WithoutWaiting(side);
}

bool Fail(const char* why) {
    Log("ERROR: naval_reinforcements: %s; unavailable", why);
    return false;
}

bool InVtable(void** vt, size_t slots, const void* fn) {
    for (size_t i = 0; vt && i < slots; ++i)
        if (vt[i] == fn) return true;
    return false;
}

bool ResolveAll() {
    uint8_t* side = SigFindUnique("naval_side_update", kSigNavalSide);
    uint8_t* arrival = SigFindUnique("naval_arrival", kSigNavalArrival);
    uint8_t* aa = SigFindUnique("naval_fleet_aa", kSigNavalFleetAa);
    uint8_t* strength = SigFindUnique("ship_strength", kSigShipStrength);
    uint8_t* organisation = SigFindUnique("ship_organisation", kSigShipOrganisation);
    uint8_t* carrier = SigFindUnique("ship_carrier", kSigShipCarrier);
    uint8_t* types = SigFindUnique("ship_types", kSigShipTypes);
    if (!side || !arrival || !aa || !strength || !organisation || !carrier || !types) return false;

    size_t slots = 0;
    void** vt = FindVtableByRtti(".?AVCNavalCombatant@@", &slots);
    g_vtShip = FindVtableByRtti(".?AVCShip@@", nullptr);
    g_vtTaskForce = FindVtableByRtti(".?AVCTaskForce@@", nullptr);
    if (!g_vtShip || !g_vtTaskForce || !InVtable(vt, slots, side) || !InVtable(vt, slots, aa))
        return Fail("the battle functions are not where the game's classes have them");
    CombatSideUnits(&g_unitList, &g_unitCount);
    if (!g_unitList || !g_unitCount) return Fail("a battle side's task forces are unknown (engine_on_actions)");

    g_combatOf = (Combat_t)SigFollowRel32(side + kSigNavalSideCombatCall);
    if ((Combat_t)SigFollowRel32(side + kSigNavalSideCombatCall2) != g_combatOf) return Fail("the side's battle is read in two ways");
    g_flagA = Rd<uint32_t>(side, kSigNavalSideFlagDisp);
    g_flagB = Rd<uint32_t>(side, kSigNavalSideFlagDisp2);

    g_countdown = Rd<uint32_t>(arrival, kSigNavalArrivalCountdownDisp);
    g_state = Rd<uint32_t>(arrival, kSigNavalArrivalStateDisp);
    const uint8_t* test = SigFindIn(side, kNavalSideRange, kCodeNavalSideState);
    if (Rd<uint32_t>(arrival, kSigNavalArrivalCountdownDisp2) != g_countdown || g_countdown != g_state + 4 || !test ||
        Rd<uint32_t>(test, kCodeNavalSideStateDisp) != g_state)
        return Fail("a ship's state in the battle is not where expected");

    uint8_t *count = aa + kNavalAaCount, *sum = aa + kNavalAaSum, *factor = aa + kNavalAaFactor, *store = aa + kNavalAaStore;
    if (!SigMatchAt(count, kCodeNavalAaCount) || !SigMatchAt(sum, kCodeNavalAaSum) || !SigMatchAt(factor, kCodeNavalAaFactor) ||
        !SigMatchAt(store, kCodeNavalAaStore))
        return Fail("the shared anti-air code looks different");
    g_groupCount = Rd<uint32_t>(count, kCodeNavalAaCountDisp);
    g_efficiency = Rd<uint32_t>(count, kCodeNavalAaEfficiencyDisp);
    g_groups = Rd<uint32_t>(sum, kCodeNavalAaGroupsDisp);
    g_entryCount = sum[kCodeNavalAaEntryCountDisp];
    g_entries = sum[kCodeNavalAaEntriesDisp];
    g_shipOf = (ShipOf_t)SigFollowRel32(sum + kCodeNavalAaShipCall);
    g_shipAa = (ShipAa_t)SigFollowRel32(sum + kCodeNavalAaValueCall);
    g_aaFactor = (const int64_t*)SigRipTarget(factor, kCodeNavalAaFactorRel, kCodeNavalAaFactorLen);
    g_sideAa = Rd<uint32_t>(store, kCodeNavalAaStoreDisp);
    if (g_groupCount != g_groups + 0xc || g_entryCount != g_entries + 0xc) return Fail("a side's ships are not where expected");

    g_strength = (ShipValue_t)strength;
    g_organisation = (ShipValue_t)organisation;
    g_isCarrier = (ShipIs_t)(carrier + kSigShipCarrierFn);
    g_types = Rd<uint32_t>(types, kSigShipTypesDisp);
    for (uint32_t d : {Rd<uint32_t>(types, kSigShipTypesDisp2), Rd<uint32_t>(types, kSigShipTypesDisp3), Rd<uint32_t>(carrier, kSigShipCarrierDisp),
                       Rd<uint32_t>(carrier, kSigShipCarrierDisp2)})
        if (d != g_types) return Fail("a ship's types are read from different places");

    // Optional: the limit as a country variable.
    uint8_t* scope = SigFindUnique("scope_country_variables", kSigScopeCountryVariables);
    uint8_t* variable = SigFindUnique("variable_slot", kSigVariableSlot);
    if (scope && variable) {
        g_variables = Rd<uint32_t>(scope, kSigScopeCountryVariablesDisp);
        if (g_variables >= 0x40 && g_variables <= 0x4000) g_variableSlot = (VariableSlot_t)variable;
    }
    g_side = side;
    g_aa = aa;
    return true;
}

}  // namespace

void ResolveNaval() {
    g_ok = ResolveAll();
    if (g_ok)
        Log("Engine naval: side update %s, ships +0x%x/+0x%x in groups +0x%x/+0x%x, state +0x%x, countdown +0x%x, types +0x%x, shared AA +0x%x",
            DescribeAddress(g_side).c_str(), g_entries, g_entryCount, g_groups, g_groupCount, g_state, g_countdown, g_types, g_sideAa);
}

bool HaveNaval() { return g_ok && HaveCountries(); }

bool HookNaval(NavalDecide_t decide, bool waitingAa, NavalFault_t onFault) {
    g_decide = decide;
    g_onFault = onFault;
    if (decide && !HookQueue(g_side, (void*)&SideDetour, (void**)&g_origSide, "naval_side_update")) return false;
    if (!waitingAa && !HookQueue(g_aa, (void*)&AaDetour, (void**)&g_origAa, "naval_fleet_aa")) {
        if (decide) HookUnqueue(g_side);
        return false;
    }
    return true;
}

bool HaveNavalVariables() { return g_variableSlot != nullptr; }

int NavalVariable(int tag, const char* name) {
    __try {
        const void* country = g_variableSlot && name ? CountryByTag(tag) : nullptr;
        void* variables = country ? Rd<void*>(country, g_variables) : nullptr;
        if (!variables) return 0;
        NameView view{name, strlen(name)};
        const int64_t* value = g_variableSlot(variables, &view, 0);
        if (!value || *value < kOne) return 0;
        return *value / kOne > kMaxEntries ? kMaxEntries : (int)(*value / kOne);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading the limit's variable");
        return 0;
    }
}

const char* NavalTypesProblem() {
    if (!HavePtabTypes()) return nullptr;  // no names to compare with
    const struct {
        const char* name;
        int bit;
    } kTypes[] = {{"capital_ship", kShipCapitalBit}, {"submarine", kShipSubmarineBit}, {"screen_ship", kShipScreenBit},
                  {"carrier", kShipCarrierBit}, {"support_ship", kShipSupportBit}};
    for (const auto& t : kTypes) {
        uint64_t mask = PtabTypeMask(t.name);
        if (mask && mask != 1ull << t.bit) return t.name;
    }
    return nullptr;
}

}  // namespace Engine
