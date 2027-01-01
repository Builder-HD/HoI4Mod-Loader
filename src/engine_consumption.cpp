// Engine access for equipment_consumption (NOTES.md Part Y). After each hourly tick, every division
// fighting in a land battle loses some of the equipment a mod lists. It runs where
// engine_on_actions fires its events: on the main thread, after the whole tick, at the same game
// hour on every machine. What one division loses depends on that division only, so the order they
// are visited in does not matter.
//
// Ships in naval battles and planes on missions carry nothing of their own: what they use comes out
// of their country's stockpile, added up per country first, so the order does not matter there either.
// What planes use only in battle is taken when the fight or attack happens: the engine handles those one
// by one on the main thread, in the same order on every machine, and nothing has to be kept for a save.
//
// Running out can lower single stats of the designs that use the equipment: the engine adds a
// division's stats design by design, and the hook scales what one design adds. That runs on worker
// threads and for previews too, so it only reads: the pool and the template it was called with, and
// rules that never change during a game.
#include <windows.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <unordered_map>
#include <vector>

#include "engine.h"
#include "equipment_consumption.h"
#include "lifecycle.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {

namespace {

template <typename T>
T Rd(const void* base, size_t offset) {
    T v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof v);
    return v;
}

// Layouts inside the matched code (kSigPoolAdd, kCodePoolAddAmounts, kCodeNeedLookup).
const size_t kList = 8, kListCount = 0x14;  // the sorted archetype list of a pool, and of a template's need
const size_t kTotalStride = 0x18, kTotalFirst = 8, kTotalEntries = 0xc, kTotalAmount = 0x10;
const size_t kEntries = 0x20, kEntryCount = 0x2c, kEntryStride = 0x10, kEntryAmount = 8;
const size_t kNeedStride = 0x10, kNeedAmount = 8;
// CCombatManager, embedded in the gamestate: its list of battles.
const size_t kManagerList = 8, kManagerCount = 0x14, kManagerSearch = 0x1000;

using PoolAdd_t = void(__fastcall*)(void* pool, const void* design, int64_t amount);

PoolAdd_t g_poolAdd = nullptr;
uint32_t g_designType = 0, g_typeArchetype = 0;
uint32_t g_unitTemplate = 0, g_templateNeed = 0, g_unitPool = 0;
uint32_t g_sideAttacks = 0, g_attackerSide = 0, g_defenderSide = 0, g_front = 0, g_frontCount = 0;
uint32_t g_typeName = 0;
void **g_vtManager = nullptr, **g_vtLand = nullptr, **g_vtBorder = nullptr, **g_vtSide = nullptr,
     **g_vtBorderSide = nullptr;

// Designs: their modules, and the sums their stats are added to.
struct ModuleRef {
    uint64_t slot;
    const void* module;
};
uint32_t g_designModules = 0, g_designModuleCount = 0;
uint8_t g_moduleName = 0, g_moduleCategory = 0;
void** g_vtPool = nullptr;

using DivisionStats_t = void*(__fastcall*)(const void* tmpl, void* out, const void* pool, int64_t manpower, uint64_t archetypes, void* stats,
                                           void* a7, uint64_t a8, uint64_t a9, uint64_t a10);
using AddDesign_t = void*(__fastcall*)(void* sum, const void* battalion, const void* design, int64_t multiplier, uint64_t fuel, uint64_t max,
                                       uint64_t support, uint64_t slots);
DivisionStats_t g_divisionStats = nullptr, g_divisionStatsOrig = nullptr;
AddDesign_t g_addDesign = nullptr, g_addDesignOrig = nullptr;
uint32_t g_statsNeed = 0;  // the template pointer the calculation gets -> the template's need
size_t g_firstStat = 0;    // sum -> stat 0

const int kMaxWeak = 64, kMaxStats = 128;
const Econs::Rule* g_weak[kMaxWeak];  // the rules with `empty`; fixed before g_weakOn is set
int g_weakCount = 0, g_statCount = 0;
std::atomic<bool> g_weakOn{false}, g_weakFault{false};
std::atomic<int> g_weakLogged{0};
thread_local const int64_t* t_fill = nullptr;  // of the division being calculated: one per g_weak

// Ships and planes: a design pool inside each (found by its vtable in the first object seen), and the
// stockpile's inside the country's production.
void **g_vtNaval = nullptr, **g_vtNavalSide = nullptr, **g_vtTaskForce = nullptr, **g_vtShip = nullptr, **g_vtWing = nullptr;
uint32_t g_sideUnitList = 0, g_sideUnitCount = 0;
uint32_t g_wingActive = 0, g_wingFlying = 0;
uint8_t g_wingList = 0, g_wingCount = 0;
size_t g_shipPool = 0, g_wingPool = 0, g_stockPool = 0;
const size_t kShipSearch = 0x100, kWingSearch = 0x300, kStockSearch = 0x400;
bool g_shipRules = false, g_planeRules = false, g_battleRules = false;

// Air fights and attacks.
struct AirEntry {  // one mission in a fight
    const void* mission;
    int planes, left;
    uint64_t flags;
};
struct AirList {
    const AirEntry* entries;
    int size, count;
};
using AirAttack_t = void(__fastcall*)(const void* mission, uint32_t type, void* target, int* freePlanes, uint64_t flag);
using AirFight_t = void(__fastcall*)(void* region, uint32_t province, const int* country, const AirList* own, const AirList* enemies);
AirAttack_t g_airAttack = nullptr, g_airAttackOrig = nullptr;
AirFight_t g_airFight = nullptr, g_airFightOrig = nullptr;
const int64_t* g_fightCap = nullptr;
uint32_t g_missionType = 0, g_wingOwnerTag = 0;
uint8_t g_missionWing = 0, g_wingGroup = 0, g_groupAir = 0;

const std::vector<Econs::Rule>* g_rule = nullptr;
ConsumptionFault_t g_onFault = nullptr;
const uint8_t* g_manager = nullptr;  // of the running game
bool g_off = false;                  // main thread only, as everything below
int g_logged = 0, g_stockLogged = 0, g_battleLogged = 0;

struct Fighter {
    void* unit;
    bool attacks;
};
std::vector<Fighter> g_fighters;
std::unordered_map<const void*, const Econs::Rule*> g_rules;  // archetype -> its rule or null, by first sight

bool Named(const void* type, const std::string& name) {
    const EngineString* s = (const EngineString*)((const uint8_t*)type + g_typeName);
    return s->size == name.size() && s->cap >= s->size && memcmp(s->c_str(), name.data(), name.size()) == 0;
}

// The rule for an archetype of a pool. Names are looked up once per archetype.
const Econs::Rule* RuleOf(const void* archetype) {
    auto it = g_rules.find(archetype);
    if (it != g_rules.end()) return it->second;
    const Econs::Rule* r = nullptr;
    for (const Econs::Rule& x : *g_rule)
        if (Named(archetype, x.equipment)) r = &x;
    g_rules.emplace(archetype, r);
    return r;
}

void AddSide(const void* side, bool attacker) {
    if (!side || (*(void***)side != g_vtSide && *(void***)side != g_vtBorderSide)) return;
    // The side's own flag must agree with the place it is stored in.
    if ((Rd<uint8_t>(side, g_sideAttacks) != 0) != attacker) RaiseException(0xE0000001, 0, 0, nullptr);
    void* const* units = Rd<void* const*>(side, g_front);
    int n = Rd<int>(side, g_frontCount);
    if (n < 0 || n > 10000) RaiseException(0xE0000001, 0, 0, nullptr);
    for (int i = 0; i < n; ++i)
        if (units[i]) g_fighters.push_back({units[i], attacker});
}

void CollectFighters() {
    g_fighters.clear();
    if (!g_manager || *(void***)g_manager != g_vtManager) return;
    void* const* battles = Rd<void* const*>(g_manager, kManagerList);
    int n = Rd<int>(g_manager, kManagerCount);
    if (n < 0 || n > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
    for (int i = 0; i < n; ++i) {
        const void* b = battles[i];
        if (!b || (*(void***)b != g_vtLand && *(void***)b != g_vtBorder)) continue;
        AddSide(Rd<const void*>(b, g_attackerSide), true);
        AddSide(Rd<const void*>(b, g_defenderSide), false);
    }
    // A division can fight in several battles at once: it still has one hour.
    std::sort(g_fighters.begin(), g_fighters.end(), [](const Fighter& a, const Fighter& b) { return a.unit < b.unit; });
}

int64_t NeedOf(const uint8_t* need, const void* archetype) {
    const uint8_t* list = Rd<const uint8_t*>(need, kList);
    int n = Rd<int>(need, kListCount);
    for (int i = 0; i < n; ++i)
        if (Rd<const void*>(list, i * kNeedStride) == archetype) return Rd<int64_t>(list, i * kNeedStride + kNeedAmount);
    return 0;
}

bool IsWeapon(const Econs::Rule& r, const void* type) {
    for (const std::string& w : r.weapons)
        if (type && Named(type, w)) return true;
    return r.weapons.empty();
}

// How many times a design uses the rule's equipment: its matching modules, 1 if the rule names none,
// 0 if it doesn't use it. Reads only.
int UsesOf(const Econs::Rule& r, const void* design) {
    const void* type = design ? Rd<const void*>(design, g_designType) : nullptr;
    if (!type || (!IsWeapon(r, Rd<const void*>(type, g_typeArchetype)) && !IsWeapon(r, type))) return 0;
    if (r.modules.empty()) return 1;
    const ModuleRef* m = Rd<const ModuleRef*>(design, g_designModules);
    int n = Rd<int>(design, g_designModuleCount), uses = 0;
    if (n < 0 || n > 1000) RaiseException(0xE0000001, 0, 0, nullptr);
    for (int i = 0; i < n; ++i) {
        if (!m[i].module) continue;  // an empty slot
        int name = Rd<int>(m[i].module, g_moduleName), category = Rd<int>(m[i].module, g_moduleCategory);
        for (int token : r.moduleTokens)
            if (token > 0 && (token == name || token == category)) {
                ++uses;
                break;
            }
    }
    return uses;
}

// The part of a full load that counts: all of it, or the share of the guns wanted that are there and
// use this equipment.
int64_t LoadOf(const Econs::Rule& r, const uint8_t* pool, const uint8_t* need, int64_t full) {
    if (!r.byDesign() || full <= 0) return full;
    int64_t guns = 0, wanted = 0;
    int n = Rd<int>(pool, kListCount), all = Rd<int>(pool, kEntryCount);
    for (int i = 0; i < n; ++i) {
        const uint8_t* total = Rd<const uint8_t*>(pool, kList) + i * kTotalStride;
        int first = Rd<int>(total, kTotalFirst), entries = Rd<int>(total, kTotalEntries);
        if (first < 0 || entries < 0 || first + entries > all) RaiseException(0xE0000001, 0, 0, nullptr);
        bool any = false;
        for (int k = first; k < first + entries; ++k) {
            const uint8_t* e = Rd<const uint8_t*>(pool, kEntries) + k * kEntryStride;
            int64_t amount = Rd<int64_t>(e, kEntryAmount);
            if (amount <= 0 || !UsesOf(r, Rd<const void*>(e, 0))) continue;
            guns += amount;
            any = true;
        }
        if (any) wanted += NeedOf(need, Rd<const void*>(total, 0));
    }
    return Econs::LoadOfGuns(full, guns, wanted);
}

void Consume(void* unit, bool attacks, bool defends) {
    const uint8_t* tmpl = Rd<const uint8_t*>(unit, g_unitTemplate);
    if (!tmpl) return;
    uint8_t* pool = (uint8_t*)unit + g_unitPool;
    int n = Rd<int>(pool, kListCount);
    for (int i = 0; i < n; ++i) {
        const uint8_t* total = Rd<const uint8_t*>(pool, kList) + i * kTotalStride;
        const void* archetype = Rd<const void*>(total, 0);
        const Econs::Rule* rule = archetype ? RuleOf(archetype) : nullptr;
        if (!rule) continue;
        int64_t rate = attacks ? rule->attacking : 0;
        if (defends && rule->defending > rate) rate = rule->defending;
        int64_t carried = Rd<int64_t>(total, kTotalAmount), full = NeedOf(tmpl + g_templateNeed, archetype);
        if (!rate || carried <= 0) continue;
        int64_t use = Econs::HourlyUse(rate, LoadOf(*rule, pool, tmpl + g_templateNeed, full), carried);
        if (!use) continue;
        // The same part of every design it carries: the result does not depend on their order.
        int first = Rd<int>(total, kTotalFirst), entries = Rd<int>(total, kTotalEntries);
        if (first < 0 || entries < 0 || first + entries > Rd<int>(pool, kEntryCount)) RaiseException(0xE0000001, 0, 0, nullptr);
        for (int k = first; k < first + entries; ++k) {
            const uint8_t* e = Rd<const uint8_t*>(pool, kEntries) + k * kEntryStride;
            int64_t take = Econs::DesignUse(Rd<int64_t>(e, kEntryAmount), use, carried);
            if (take > 0) g_poolAdd(pool, Rd<const void*>(e, 0), -take);  // an entry it has: none is added
        }
        if (g_logged < 10) {
            ++g_logged;
            int64_t left = Rd<int64_t>(Rd<const uint8_t*>(pool, kList) + i * kTotalStride, kTotalAmount);
            Log("equipment_consumption: a division of country %d, %s: %s %.2f -> %.2f of %.2f", UnitOwnerTag(unit),
                attacks ? "attacking" : "defending", rule->equipment.c_str(), carried / 1e5, left / 1e5, full / 1e5);
        }
    }
}

void ConsumeAll() {
    CollectFighters();
    for (size_t i = 0; i < g_fighters.size();) {
        void* unit = g_fighters[i].unit;
        bool attacks = false, defends = false;
        for (; i < g_fighters.size() && g_fighters[i].unit == unit; ++i) (g_fighters[i].attacks ? attacks : defends) = true;
        Consume(unit, attacks, defends);
    }
}

// --- Ships and planes: the stockpile ---------------------------------------------------------------

std::vector<int64_t> g_demand;  // country slot x rule
std::unordered_map<const void*, int> g_slots;
std::vector<void*> g_fleets;

// Where an object holds its pool, looked up once, in the first one seen. The first pool counts: what
// lies behind the object's end differs from machine to machine.
size_t PoolInside(const void* object, size_t range, const char* what) {
    size_t at = 8;
    while (at < range && Rd<void**>(object, at) != g_vtPool) at += 8;
    if (at >= range) RaiseException(0xE0000001, 0, 0, nullptr);
    Log("equipment_consumption: %s: equipment at +0x%zx", what, at);
    return at;
}

// What `count` of an object with these designs ask for, added to `sums` (one per rule): by each design's
// share of the pool. `battle`: the rules for planes in a fight or attack, not those for every hour.
void Demand(int64_t* sums, const uint8_t* pool, int count, uint32_t mission, bool battle) {
    if (*(void***)pool != g_vtPool) RaiseException(0xE0000001, 0, 0, nullptr);
    const uint8_t* entries = Rd<const uint8_t*>(pool, kEntries);
    int n = Rd<int>(pool, kEntryCount);
    if (n < 0 || n > 10000) RaiseException(0xE0000001, 0, 0, nullptr);
    int64_t total = 0;
    for (int i = 0; i < n; ++i) total += (std::max)(Rd<int64_t>(entries, i * kEntryStride + kEntryAmount), (int64_t)0);
    for (size_t r = 0; r < g_rule->size(); ++r) {
        const Econs::Rule& rule = (*g_rule)[r];
        int64_t rate = mission ? rule.perPlane : rule.perShip;
        if (!rate || (mission && (rule.battle != battle || !(mission & rule.missionMask())))) continue;
        int64_t& sum = sums[r];
        for (int i = 0; i < n; ++i) {
            const uint8_t* e = entries + i * kEntryStride;
            int uses = UsesOf(rule, Rd<const void*>(e, 0));
            if (uses) sum = Econs::AddStock(sum, Econs::StockUse(rate, count, uses, Rd<int64_t>(e, kEntryAmount), total));
        }
    }
}

void DemandShips() {
    g_fleets.clear();
    void* const* battles = Rd<void* const*>(g_manager, kManagerList);
    int n = Rd<int>(g_manager, kManagerCount);
    if (n < 0 || n > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
    for (int i = 0; i < n; ++i) {
        if (!battles[i] || *(void***)battles[i] != g_vtNaval) continue;
        for (uint32_t s : {g_attackerSide, g_defenderSide}) {
            const void* side = Rd<const void*>(battles[i], s);
            if (!side || *(void***)side != g_vtNavalSide) continue;
            void* const* units = Rd<void* const*>(side, g_sideUnitList);
            int count = Rd<int>(side, g_sideUnitCount);
            if (count < 0 || count > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
            for (int u = 0; u < count; ++u)
                if (units[u] && *(void***)units[u] == g_vtTaskForce) g_fleets.push_back(units[u]);
        }
    }
    // A task force in two battles has one hour, too.
    std::sort(g_fleets.begin(), g_fleets.end());
    g_fleets.erase(std::unique(g_fleets.begin(), g_fleets.end()), g_fleets.end());
    for (void* fleet : g_fleets) {
        auto slot = g_slots.find(CountryByTag(UnitOwnerTag(fleet)));
        int count = 0;
        void* const* ships = NavalUnitShips(fleet, &count);
        if (slot == g_slots.end() || !ships) continue;
        if (count < 0 || count > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
        for (int s = 0; s < count; ++s) {
            if (!ships[s] || *(void***)ships[s] != g_vtShip) continue;
            if (!g_shipPool) g_shipPool = PoolInside(ships[s], kShipSearch, "ships");
            Demand(&g_demand[slot->second * g_rule->size()], (const uint8_t*)ships[s] + g_shipPool, 1, 0, false);
        }
    }
}

void DemandWing(int64_t* sums, const void* wing, int planes, uint32_t mission, bool battle) {
    if (!g_wingPool) g_wingPool = PoolInside(wing, kWingSearch, "air wings");
    Demand(sums, (const uint8_t*)wing + g_wingPool, planes, mission, battle);
}

void DemandPlanes(int slot, void* country) {
    int groups = 0;
    void* const* group = CountryWingGroups(country, &groups);
    for (int g = 0; g < groups; ++g) {
        if (!group[g]) continue;
        void* const* wings = Rd<void* const*>(group[g], g_wingList);
        int n = Rd<int>(group[g], g_wingCount);
        if (n < 0 || n > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
        for (int w = 0; w < n; ++w) {
            if (!wings[w] || *(void***)wings[w] != g_vtWing) continue;
            uint32_t mission = Rd<uint32_t>(wings[w], g_wingActive);
            int flying = Rd<int>(wings[w], g_wingFlying);
            if (!mission || flying <= 0) continue;
            DemandWing(&g_demand[slot * g_rule->size()], wings[w], flying, mission, false);
        }
    }
}

void TakeStock(int tag, void* country, const int64_t* demand, const char* who, int* logged) {
    if (std::all_of(demand, demand + g_rule->size(), [](int64_t d) { return d == 0; })) return;
    uint8_t* production = Rd<uint8_t*>(country, CountryProductionOffset());
    if (!production) return;
    if (!g_stockPool) g_stockPool = PoolInside(production, kStockSearch, "stockpiles");
    uint8_t* pool = production + g_stockPool;
    if (*(void***)pool != g_vtPool) RaiseException(0xE0000001, 0, 0, nullptr);
    int n = Rd<int>(pool, kListCount);
    for (int i = 0; i < n; ++i) {
        const uint8_t* total = Rd<const uint8_t*>(pool, kList) + i * kTotalStride;
        const void* archetype = Rd<const void*>(total, 0);
        const Econs::Rule* rule = archetype ? RuleOf(archetype) : nullptr;
        int64_t carried = Rd<int64_t>(total, kTotalAmount);
        if (!rule || carried <= 0) continue;
        int64_t use = (std::min)(demand[rule - g_rule->data()], carried);
        if (use <= 0) continue;
        int first = Rd<int>(total, kTotalFirst), entries = Rd<int>(total, kTotalEntries);
        if (first < 0 || entries < 0 || first + entries > Rd<int>(pool, kEntryCount)) RaiseException(0xE0000001, 0, 0, nullptr);
        for (int k = first; k < first + entries; ++k) {
            const uint8_t* e = Rd<const uint8_t*>(pool, kEntries) + k * kEntryStride;
            int64_t take = Econs::DesignUse(Rd<int64_t>(e, kEntryAmount), use, carried);
            if (take > 0) g_poolAdd(pool, Rd<const void*>(e, 0), -take);
        }
        if (*logged < 10) {
            ++*logged;
            int64_t left = Rd<int64_t>(Rd<const uint8_t*>(pool, kList) + i * kTotalStride, kTotalAmount);
            Log("equipment_consumption: %s of country %d: %s %.3f -> %.3f in the stockpile", who, tag, rule->equipment.c_str(),
                carried / 1e5, left / 1e5);
        }
    }
}

void UseStock() {
    int slots = CountrySlots();
    if (!slots) return;
    g_demand.assign(slots * g_rule->size(), 0);
    g_slots.clear();
    for (int c = 1; c < slots; ++c)
        if (void* country = CountryInSlot(c)) g_slots.emplace(country, c);
    if (g_shipRules) DemandShips();
    for (int c = 1; c < slots; ++c) {
        void* country = CountryInSlot(c);
        if (!country) continue;
        if (g_planeRules) DemandPlanes(c, country);
        TakeStock(c, country, &g_demand[c * g_rule->size()], "ships and planes", &g_stockLogged);
    }
}

// --- Air fights and attacks: taken as they happen ---------------------------------------------------

std::vector<int64_t> g_used;  // one per rule

const void* WingOf(const void* mission) {
    const void* wing = mission ? Rd<const void*>(mission, g_missionWing) : nullptr;
    return wing && *(void***)wing == g_vtWing ? wing : nullptr;
}

void Attacked(const void* mission, uint32_t type, int planes) {
    const void* wing = WingOf(mission);
    if (!wing || !(type & Econs::kAttackMissions)) return;
    int tag = Rd<int>(Rd<const void*>(Rd<const void*>(wing, g_wingGroup), g_groupAir), g_wingOwnerTag);
    void* country = CountryByTag(tag);
    if (!country) return;
    g_used.assign(g_rule->size(), 0);
    DemandWing(g_used.data(), wing, planes, type, true);
    TakeStock(tag, country, g_used.data(), "attacking planes", &g_battleLogged);
}

// Every country in a fight gets its own call with itself as `own`, so only those planes count here.
void Fought(int tag, const AirList* own, const AirList* enemies) {
    void* country = CountryByTag(tag);
    if (!country) return;
    if (own->count < 0 || own->count > 100000 || enemies->count < 0 || enemies->count > 100000) RaiseException(0xE0000001, 0, 0, nullptr);
    int64_t spotted = 0;
    for (int i = 0; i < enemies->count; ++i) spotted += (std::max)(enemies->entries[i].planes, 0);
    g_used.assign(g_rule->size(), 0);
    for (int i = 0; i < own->count; ++i) {
        const void* wing = WingOf(own->entries[i].mission);
        uint32_t type = wing ? Rd<uint32_t>(own->entries[i].mission, g_missionType) : 0;
        int planes = Econs::Shooting(own->entries[i].planes, spotted, *g_fightCap);
        if ((type & Econs::kFightMissions) && planes > 0) DemandWing(g_used.data(), wing, planes, type, true);
    }
    TakeStock(tag, country, g_used.data(), "fighting planes", &g_battleLogged);
}

bool BattleCounts() { return !g_off && g_manager && IsMainThread(); }

void BattleFault() {
    g_off = true;
    g_weakOn = false;
    Log("ERROR: equipment_consumption: fault in an air battle; nothing more is used this session");
    g_onFault();
}

void __fastcall AirAttackDetour(const void* mission, uint32_t type, void* target, int* freePlanes, uint64_t flag) {
    int before = *freePlanes;
    g_airAttackOrig(mission, type, target, freePlanes, flag);
    // 0: the attack did not take place. Attacks on supply count below 0 when there are many targets.
    int used = before - (std::max)(*freePlanes, 0);
    if (used <= 0 || !BattleCounts()) return;
    __try {
        Attacked(mission, type, used);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        BattleFault();
    }
}

void __fastcall AirFightDetour(void* region, uint32_t province, const int* country, const AirList* own, const AirList* enemies) {
    g_airFightOrig(region, province, country, own, enemies);
    if (!BattleCounts()) return;
    __try {
        Fought(*country, own, enemies);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        BattleFault();
    }
}

void HourPassed() {
    if (g_weakFault.exchange(false) && !g_off) {
        g_off = true;
        g_onFault();
    }
    if (g_off || !g_rule || !g_manager) return;
    __try {
        ConsumeAll();
        if (g_shipRules || g_planeRules) UseStock();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        g_weakOn = false;
        Log("ERROR: equipment_consumption: fault in the hourly use; nothing more is used this session");
        g_onFault();
    }
}

// --- Stats of designs whose equipment runs out (any thread; reads only) --------------------------

void WeakFault(const char* where) {
    g_weakOn = false;
    if (!g_weakFault.exchange(true))
        Log("ERROR: equipment_consumption: fault in %s; stats no longer fall this session", where);
}

// How full the division is of each rule's equipment. False: full of everything, nothing falls.
bool ReadFills(const uint8_t* tmpl, const uint8_t* pool, int64_t* fill) {
    __try {
        if (!tmpl || !pool || *(void***)pool != g_vtPool) return false;
        const uint8_t* need = tmpl + g_statsNeed;
        const uint8_t* wants = Rd<const uint8_t*>(need, kList);
        const uint8_t* totals = Rd<const uint8_t*>(pool, kList);
        int wanted = Rd<int>(need, kListCount), n = Rd<int>(pool, kListCount);
        bool weak = false;
        for (int r = 0; r < g_weakCount; ++r) {
            fill[r] = Econs::kOne;
            for (int i = 0; i < wanted; ++i) {
                const void* archetype = Rd<const void*>(wants, i * kNeedStride);
                if (!archetype || !Named(archetype, g_weak[r]->equipment)) continue;
                int64_t carried = 0;
                for (int k = 0; k < n; ++k)
                    if (Rd<const void*>(totals, k * kTotalStride) == archetype) carried = Rd<int64_t>(totals, k * kTotalStride + kTotalAmount);
                // Against what the guns it has would carry: a half-equipped division isn't short of shells too.
                fill[r] = Econs::FillOf(carried, LoadOf(*g_weak[r], pool, need, Rd<int64_t>(wants, i * kNeedStride + kNeedAmount)));
                break;
            }
            if (fill[r] < Econs::kOne) weak = true;
        }
        return weak;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WeakFault("reading what a division carries");
        return false;
    }
}

void* __fastcall DivisionStatsDetour(const void* tmpl, void* out, const void* pool, int64_t manpower, uint64_t archetypes, void* stats, void* a7,
                                     uint64_t a8, uint64_t a9, uint64_t a10) {
    int64_t fill[kMaxWeak];
    const int64_t* before = t_fill;
    t_fill = g_weakOn.load(std::memory_order_acquire) && ReadFills((const uint8_t*)tmpl, (const uint8_t*)pool, fill) ? fill : nullptr;
    void* r = g_divisionStatsOrig(tmpl, out, pool, manpower, archetypes, stats, a7, a8, a9, a10);
    t_fill = before;
    return r;
}

// Which rules this design falls under, as bits of g_weak; the sums before it is added.
uint64_t BeforeDesign(const uint8_t* sums, const void* design, const int64_t* fill, int64_t* before) {
    __try {
        uint64_t hit = 0;
        for (int r = 0; r < g_weakCount; ++r)
            if (fill[r] < Econs::kOne && UsesOf(*g_weak[r], design)) hit |= 1ull << r;
        if (hit) memcpy(before, sums, g_statCount * sizeof *before);
        return hit;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WeakFault("reading a design");
        return 0;
    }
}

void AfterDesign(uint8_t* sums, const int64_t* fill, const int64_t* before, uint64_t hit) {
    __try {
        for (int r = 0; r < g_weakCount; ++r) {
            if (!(hit >> r & 1)) continue;
            const std::vector<Econs::EmptyStat>& stats = g_weak[r]->empty;
            for (size_t k = 0; k < stats.size(); ++k) {
                int64_t* sum = (int64_t*)sums + stats[k].id;
                int64_t share = *sum - before[stats[k].id];
                if (!share) continue;
                int64_t now = Econs::Weakened(share, stats[k].atEmpty, fill[r]);
                *sum = before[stats[k].id] + now;
                if (g_weakLogged.load(std::memory_order_relaxed) < 10 && g_weakLogged.fetch_add(1) < 10)
                    Log("equipment_consumption: %s at %.0f%%: %s of one design %.3f -> %.3f", g_weak[r]->equipment.c_str(), fill[r] / 1e3,
                        stats[k].stat.c_str(), share / 1e5, now / 1e5);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        WeakFault("changing a design's stats");
    }
}

void* __fastcall AddDesignDetour(void* sum, const void* battalion, const void* design, int64_t multiplier, uint64_t fuel, uint64_t max,
                                 uint64_t support, uint64_t slots) {
    const int64_t* fill = t_fill;
    int64_t before[kMaxStats];
    uint8_t* sums = (uint8_t*)sum + g_firstStat;
    uint64_t hit = fill ? BeforeDesign(sums, design, fill, before) : 0;
    void* r = g_addDesignOrig(sum, battalion, design, multiplier, fuel, max, support, slots);
    if (hit) AfterDesign(sums, fill, before, hit);
    return r;
}

// The battle manager inside the gamestate, by its vtable. Exactly one, else null.
const uint8_t* FindManager() {
    const uint8_t* gs = (const uint8_t*)GameState();
    const uint8_t* found = nullptr;
    __try {
        for (size_t o = 0; gs && o < kManagerSearch; o += 8)
            if (Rd<void**>(gs, o) == g_vtManager) {
                if (found) return nullptr;
                found = gs + o;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return found;
}

void ResolveStats() {
    uint8_t* stats = SigFindUnique("division_stats", kSigDivisionStats);
    g_vtPool = FindVtableByRtti(".?AVCEquipmentVariantPool@@", nullptr);
    if (!stats) return;
    const uint8_t* need = SigFindIn(stats, kStatsNeedRange, kCodeStatsNeed);
    const uint8_t* call = SigFindIn(stats, kStatsAddRange, kCodeStatsAddDesign);
    uint8_t* add = call ? (uint8_t*)SigFollowRel32((uint8_t*)call + kCodeStatsAddDesignCall) : nullptr;
    uint8_t* inner = add && SigMatchAt(add, kCodeAddDesign) ? (uint8_t*)SigFollowRel32(add + kCodeAddDesignCall) : nullptr;
    bool ok = need && inner && SigMatchAt(inner, kCodeAddDesignStats) && inner[kCodeAddDesignAdder] == 0xE8 &&
              Rd<uint32_t>(inner, kCodeAddDesignTypeDisp) == g_designType && Rd<uint32_t>(inner, kCodeAddDesignArchetypeDisp) == g_typeArchetype;
    const uint8_t* first = ok ? SigFindIn((const uint8_t*)SigFollowRel32(inner + kCodeAddDesignAdder), 0x40, kCodeAdderFirstStat) : nullptr;
    if (!first) {
        Log("ERROR: equipment_consumption: the stat calculation looks different; stats can't fall");
        return;
    }
    g_statsNeed = Rd<uint32_t>(need, kCodeStatsNeedDisp);
    g_firstStat = (size_t)add[kCodeAddDesignSumDisp] + first[3];
    g_divisionStats = (DivisionStats_t)stats;
    g_addDesign = (AddDesign_t)add;
}

// `object`: where a wing holds its mission.
void ResolveAirBattles(uint32_t object) {
    uint8_t* attack = SigFindUnique("air_attack", kSigAirAttack);
    uint8_t* fight = SigFindUnique("air_fight", kSigAirFight);
    uint8_t* owner = SigFindUnique("wing_owner", kSigWingOwner);
    const uint8_t* cap = fight ? SigFindIn(fight, kAirFightRange, kCodeAirFightCap) : nullptr;
    if (!attack || !owner || !cap) return;
    // The fight and the fuel cost must read a mission's planes from the same place.
    if (!SigMatchAt(fight + kSigAirFightPlanes, kCodeAirFightPlanes) || object + Rd<uint32_t>(fight, kSigAirFightPlanesDisp) != g_wingFlying ||
        g_wingActive <= object) {
        Log("ERROR: equipment_consumption: the air fight code looks different; when = battle is off");
        return;
    }
    g_missionType = g_wingActive - object;
    g_missionWing = attack[kSigAirAttackWingDisp];
    g_wingGroup = owner[kSigWingOwnerGroupDisp];
    g_groupAir = owner[kSigWingOwnerAirDisp];
    g_wingOwnerTag = Rd<uint32_t>(owner, kSigWingOwnerTagDisp);
    g_fightCap = (const int64_t*)(cap + kCodeAirFightCapDisp + 4 + Rd<int32_t>(cap, kCodeAirFightCapDisp));
    g_airAttack = (AirAttack_t)attack;
    g_airFight = (AirFight_t)fight;
}

void ResolveStock() {
    g_vtNaval = FindVtableByRtti(".?AVCNavalCombat@@", nullptr);
    g_vtNavalSide = FindVtableByRtti(".?AVCNavalCombatant@@", nullptr);
    g_vtTaskForce = FindVtableByRtti(".?AVCTaskForce@@", nullptr);
    g_vtShip = FindVtableByRtti(".?AVCShip@@", nullptr);
    g_vtWing = FindVtableByRtti(".?AVCAirWing@@", nullptr);
    CombatSideUnits(&g_sideUnitList, &g_sideUnitCount);
    uint8_t* mission = SigFindUnique("wing_mission", kSigWingMission);
    uint8_t* flying = SigFindUnique("mission_flying", kSigMissionFlying);
    const uint8_t* active = mission ? SigFindIn(mission, kWingActiveRange, kCodeWingActive) : nullptr;
    const uint8_t* planes = WingPlanesCode();
    if (!active || !flying || !planes || !SigMatchAt((uint8_t*)planes, kCodeWingPlanes)) return;
    g_wingFlying = Rd<uint32_t>(mission, kSigWingMissionObjectDisp) + Rd<uint32_t>(flying, kSigMissionFlyingDisp);
    g_wingList = planes[kCodeWingPlanesListDisp];
    g_wingCount = planes[kCodeWingPlanesCountDisp];
    g_wingActive = Rd<uint32_t>(active, kCodeWingActiveDisp);
    ResolveAirBattles(Rd<uint32_t>(mission, kSigWingMissionObjectDisp));
}

bool HaveStock() { return g_poolAdd && g_vtPool && CountryProductionOffset(); }

void ResolveModules() {
    uint8_t* p = SigFindUnique("design_modules", kSigDesignModules);
    const uint8_t* test = p ? (const uint8_t*)SigFollowRel32(p + kSigDesignModulesTest) : nullptr;
    if (!test || !SigMatchAt((uint8_t*)test, kCodeModuleIs)) return;
    g_moduleName = test[kCodeModuleIsNameDisp];
    g_moduleCategory = test[kCodeModuleIsCategoryDisp];
    g_designModuleCount = Rd<uint32_t>(p, kSigDesignModulesCountDisp);
    g_designModules = Rd<uint32_t>(p, kSigDesignModulesDisp);
    if (g_designModuleCount != g_designModules + 0xc) g_designModules = 0;
}

}  // namespace

void ResolveConsumption() {
    uint8_t* add = SigFindUnique("pool_add", kSigPoolAdd);
    uint8_t* tmpl = SigFindUnique("unit_set_template", kSigUnitSetTemplate);
    uint8_t* front = SigFindUnique("combat_front", kSigCombatFront);
    g_vtManager = FindVtableByRtti(".?AVCCombatManager@@", nullptr);
    g_vtLand = FindVtableByRtti(".?AVCLandCombat@@", nullptr);
    g_vtBorder = FindVtableByRtti(".?AVCLandBorderWarCombat@@", nullptr);
    g_vtSide = FindVtableByRtti(".?AVCLandCombatant@@", nullptr);
    g_vtBorderSide = FindVtableByRtti(".?AVCLandBorderWarCombatant@@", nullptr);
    g_typeName = EquipmentTypeNameOffset();
    if (!add || !tmpl || !front) return;
    g_designType = Rd<uint32_t>(add, kSigPoolAddTypeDisp);
    g_typeArchetype = Rd<uint32_t>(add, kSigPoolAddArchetypeDisp);
    g_unitTemplate = Rd<uint32_t>(tmpl, kSigUnitSetTemplateDisp);
    g_templateNeed = Rd<uint32_t>(tmpl, kSigUnitSetTemplateNeedDisp);
    g_unitPool = Rd<uint32_t>(tmpl, kSigUnitSetTemplatePoolLea + 3);
    g_sideAttacks = Rd<uint32_t>(front, kSigCombatFrontFlagDisp);
    g_defenderSide = Rd<uint8_t>(front, kSigCombatFrontDefenderDisp);
    g_attackerSide = Rd<uint8_t>(front, kSigCombatFrontAttackerDisp);
    g_frontCount = Rd<uint32_t>(front, kSigCombatFrontCountDisp);
    g_front = Rd<uint32_t>(front, kSigCombatFrontListLoad + 3);
    bool ok = SigMatchAt(add + kSigPoolAddAmounts, kCodePoolAddAmounts) &&
              SigMatchAt(tmpl + kSigUnitSetTemplatePoolLea, kCodeUnitTemplatePool) &&
              SigMatchAt(SigFollowRel32(tmpl + kSigUnitSetTemplateLookupCall), kCodeNeedLookup) &&
              SigMatchAt(front + kSigCombatFrontListLoad, kCodeCombatFrontList) && g_frontCount == g_front + 0xc &&
              g_defenderSide == g_attackerSide + 8;
    // The production triggers read the same two fields elsewhere.
    if (EquipmentTypeOffset() && (EquipmentTypeOffset() != g_designType || TypeArchetypeOffset() != g_typeArchetype)) ok = false;
    if (ok)
        g_poolAdd = (PoolAdd_t)add;
    else
        Log("ERROR: equipment_consumption: the code around a signature looks different; feature off");
    Log("Equipment consumption: pool add %s (type +0x%x, archetype +0x%x), division: template +0x%x (need +0x%x), pool +0x%x; "
        "battle: attacker +0x%x, defender +0x%x, front +0x%x/+0x%x, attacks +0x%x; type name +0x%x, vtables %d%d%d%d%d",
        SigDescribe(add).c_str(), g_designType, g_typeArchetype, g_unitTemplate, g_templateNeed, g_unitPool, g_attackerSide,
        g_defenderSide, g_front, g_frontCount, g_sideAttacks, g_typeName, g_vtManager != nullptr, g_vtLand != nullptr,
        g_vtBorder != nullptr, g_vtSide != nullptr, g_vtBorderSide != nullptr);
    if (!ok) return;
    ResolveModules();
    ResolveStats();
    ResolveStock();
    Log("Equipment consumption: design modules +0x%x/+0x%x (name +0x%x, category +0x%x); division stats %s (need +0x%x), add design %s (stats +0x%zx)",
        g_designModules, g_designModuleCount, g_moduleName, g_moduleCategory, SigDescribe((void*)g_divisionStats).c_str(), g_statsNeed,
        SigDescribe((void*)g_addDesign).c_str(), g_firstStat);
    Log("Equipment consumption: naval side units +0x%x/+0x%x, wings +0x%x/+0x%x (flown +0x%x, flying +0x%x), production +0x%x", g_sideUnitList,
        g_sideUnitCount, g_wingList, g_wingCount, g_wingActive, g_wingFlying, CountryProductionOffset());
    Log("Equipment consumption: air attack %s, air fight %s (mission type +0x%x, wing +0x%x; owner +0x%x/+0x%x/+0x%x)",
        SigDescribe((void*)g_airAttack).c_str(), SigDescribe((void*)g_airFight).c_str(), g_missionType, g_missionWing, g_wingGroup, g_groupAir,
        g_wingOwnerTag);
}

bool HaveConsumption() {
    return g_poolAdd && g_typeName && g_vtManager && g_vtLand && g_vtSide && HaveHourlyTick() && HaveMilitaryCounts();
}

bool HaveConsumptionModules() { return g_designModules && HaveTokens(); }
bool HaveConsumptionShips() {
    return HaveStock() && g_vtNaval && g_vtNavalSide && g_vtTaskForce && g_vtShip && g_sideUnitList && g_sideUnitCount;
}
bool HaveConsumptionPlanes() { return HaveStock() && HavePlanes() && g_vtWing && g_wingActive; }
bool HaveConsumptionAirBattles() { return HaveConsumptionPlanes() && g_airAttack && g_airFight; }
bool HaveConsumptionStats() { return g_divisionStats && g_addDesign && g_vtPool && StatIdByKey("STAT_ARMY_SOFT_ATTACK") >= 0; }

bool HookConsumption(const std::vector<Econs::Rule>* rules, ConsumptionFault_t onFault) {
    g_rule = rules;
    g_onFault = onFault;
    bool weak = false;
    for (const Econs::Rule& r : *rules) {
        weak = weak || !r.empty.empty();
        g_shipRules = g_shipRules || r.perShip;
        g_planeRules = g_planeRules || (r.perPlane && !r.battle);
        g_battleRules = g_battleRules || (r.perPlane && r.battle);
    }
    if (!AfterHourlyTick(&HourPassed)) return false;
    if (g_battleRules && !(HookQueue((void*)g_airAttack, (void*)&AirAttackDetour, (void**)&g_airAttackOrig, "ec_air_attack") &&
                           HookQueue((void*)g_airFight, (void*)&AirFightDetour, (void**)&g_airFightOrig, "ec_air_fight")))
        return false;
    return !weak || (HookQueue((void*)g_divisionStats, (void*)&DivisionStatsDetour, (void**)&g_divisionStatsOrig, "ec_division_stats") &&
                     HookQueue((void*)g_addDesign, (void*)&AddDesignDetour, (void**)&g_addDesignOrig, "ec_add_design"));
}

void ConsumptionRulesReady() {
    if (!g_rule || g_off || !g_addDesignOrig) return;
    for (const Econs::Rule& r : *g_rule) {
        if (r.empty.empty()) continue;
        if (g_weakCount == kMaxWeak) {
            Log("ERROR: equipment_consumption: more than %d entries with empty; %s left out", kMaxWeak, r.equipment.c_str());
            continue;
        }
        for (const Econs::EmptyStat& s : r.empty)
            if (s.id < 0 || s.id >= kMaxStats) return Log("ERROR: equipment_consumption: %s has no id; stats can't fall", s.stat.c_str());
        for (const Econs::EmptyStat& s : r.empty) g_statCount = (std::max)(g_statCount, s.id + 1);
        g_weak[g_weakCount++] = &r;
    }
    g_weakOn.store(g_weakCount > 0, std::memory_order_release);
}

void StopConsumption() {
    g_manager = nullptr;
    g_rules.clear();
    g_fighters.clear();
}

bool StartConsumption() {
    StopConsumption();
    g_manager = FindManager();
    return g_manager != nullptr;
}

}  // namespace Engine
