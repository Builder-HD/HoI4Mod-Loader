// Engine access for ship_domains (NOTES.md U14): where a built ship goes, and the player's commands
// that move ships and task forces between task forces and fleets. A mod's ship domains (a navy in
// space beside the one at sea, say) are kept apart: a ship is only delivered to a naval base, task
// force or fleet of its domain, and the commands that would put ships of two domains together, or a
// fleet at a base of another domain, are refused. The policy (which archetype and province belong to
// which domain) is the plugin's; this file only reads and calls the game.
#include <windows.h>
#include <intrin.h>

#include <atomic>
#include <mutex>
#include <string>
#include <string.h>
#include <utility>
#include <vector>

#include "engine.h"
#include "loader.h"
#include "script_tree.h"
#include "signatures.h"

namespace Engine {

namespace {

template <typename T>
T Rd(const void* base, size_t offset) {
    T v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof v);
    return v;
}
template <typename T>
void Wr(void* base, size_t offset, T v) {
    memcpy((uint8_t*)base + offset, &v, sizeof v);
}

using Deploy_t = void*(__fastcall*)(uint8_t* target, int count, void* line, void* a4);
using Handle_t = uint8_t*(__fastcall*)(const void* handle);
using TfBase_t = int(__fastcall*)(void* taskForce);
using CountryOf_t = void*(__fastcall*)(const int* tag);
using Bases_t = void*(__fastcall*)(void* country);
using BaseLookup_t = void*(__fastcall*)(void* manager, int province);
using Access_t = bool(__fastcall*)(void* province, const int* tag, const int* tag2, int mode);
using CanUse_t = bool(__fastcall*)(void* base, const int* tag);
using DefaultBase_t = void*(__fastcall*)(uint8_t* target);
using Stockpile_t = void(__fastcall*)(void* stockpile, const void* design, int count);
using ContinentDb_t = void*(__fastcall*)();
using ContinentLookup_t = void*(__fastcall*)(void* db, int token);
using CanExec_t = uint64_t(__fastcall*)(void* cmd, void* a2, void* a3, void* a4);
using Builder_t = void(__fastcall*)(void* view);
using EntryNew_t = void*(__fastcall*)(size_t size);
using EntryCtor_t = void*(__fastcall*)(void* entry, void* gui, void* view);
using EntrySet_t = void(__fastcall*)(void* entry, void* base);
using Sort_t = void(__fastcall*)(void* a, void* b, void* c, void* d, void* e, void* f);
using FleetList_t = void*(__fastcall*)(void* country, uint8_t* out);

// The naval deployment target (CNavalDeployment, built per line and per delivery).
const size_t kTargetTag = 0x8, kTargetTaskForce = 0xc, kTargetTheater = 0x14, kTargetBase = 0x1c, kTargetDesign = 0x20,
             kTargetInfo = 0x28, kInfoIsShip = 0x10;
// Read from the game's code where the layout was found (NOTES.md U14); checked at every use against
// the objects' classes and against each other (a ship's task force holds the ship).
const size_t kTfShips = 0x348, kTfShipCount = 0x354, kShipTaskForce = 0x728, kShipEquipment = 0x40, kEquipData = 0x8,
             kEquipCount = 0x14, kEquipEntry = 0x18, kFleetTaskForces = 0xb8, kFleetTaskForceCount = 0xc4, kFleetBase = 0xd8,
             kBaseProvince = 0x10, kBaseLevel = 0x18, kBasesData = 0x18, kBasesCount = 0x24, kStateDefinition = 0x30;

uint8_t* g_deploy = nullptr;
Deploy_t g_deployOrig = nullptr;
Handle_t g_handle = nullptr;
TfBase_t g_tfBase = nullptr;
CountryOf_t g_countryOf = nullptr;       // the stockpile's (FUN_140c093e0)
CountryOf_t g_countryOfBases = nullptr;  // the default base's (FUN_140c09940)
Bases_t g_bases = nullptr;
BaseLookup_t g_baseLookup = nullptr;
Access_t g_access = nullptr;
CanUse_t g_canUse = nullptr;
DefaultBase_t g_defaultBase = nullptr;
Stockpile_t g_stockpile = nullptr;
uint32_t g_stockpileDisp = 0;
ContinentDb_t g_continentDb = nullptr;
ContinentLookup_t g_continentLookup = nullptr;
uint32_t g_continentDisp = 0;
void** g_vtShip = nullptr;
void** g_vtTaskForce = nullptr;
void** g_vtFleet = nullptr;
ShipDomainHooks g_hooks = {};
// The "Deploy target" list: while it is built, the line's domain (-1 outside); task forces and bases of
// another domain are left out of it (UI only).
uint8_t* g_builder = nullptr;
Builder_t g_builderOrig = nullptr;
uint8_t* g_fleetList = nullptr;
FleetList_t g_fleetListOrig = nullptr;
CanUse_t g_canUseOrig = nullptr;
void** g_vtDeployment = nullptr;
thread_local int t_listDomain = -1;
thread_local void* t_listView = nullptr;
// The list's naval base entries: a domain's own bases added after the game's are sorted.
uint32_t g_viewGui = 0, g_guiObject = 0;     // view -> +a -> +b: the game GUI the entries are made with
uint32_t g_poolData = 0, g_poolCount = 0;    // the window's naval base entries (CPdxArray)
uint32_t g_entrySize = 0;
EntryNew_t g_entryNew = nullptr;
EntryCtor_t g_entryCtor = nullptr;
EntrySet_t g_entrySet = nullptr;
uint8_t* g_sort[2] = {nullptr, nullptr};
Sort_t g_sortOrig[2] = {nullptr, nullptr};
const size_t kLineDeployment = 0x110;  // a naval line's CNavalDeployment (the target command's execute)
std::atomic<bool> g_off{false};       // a fault or a layout surprise: everything passes to the game
std::atomic<int> g_layoutLogs{0};

enum Cmd { kMoveShips, kDetachMerge, kSetFleet, kSetFleetBase, kSetDeployTarget, kReorganize, kCreateFleet, kMergeNavies, kTheaterFleet, kDeployAirWing, kSetReserve, kSetFleetLeader, kCmdCount };
const char* const kCmdClass[kCmdCount] = {".?AVCMoveShipsCommand@@", ".?AVCNavyDetachShipsAndMergeCommand@@",
                                          ".?AVCSetFleetCommand@@", ".?AVCSetFleetHomeBaseCommand@@",
                                          ".?AVCSetNavalDeploymentTargetCommand@@", ".?AVCReorganizeShipsCommand@@",
                                          ".?AVCCreateFleetCommand@@", ".?AVCMergeNaviesCommand@@",
                                          ".?AVCSetNavyTheaterGroupForCommand@@", ".?AVCDeployAirWingCommand@@",
                                          ".?AVCSetAsReserveFleetCommand@@", ".?AVCSetFleetLeaderCommand@@"};
uint8_t* g_canExec[kCmdCount] = {};
CanExec_t g_canExecOrig[kCmdCount] = {};

void Layout(const char* what) {
    if (g_layoutLogs.fetch_add(1) < 5) Log("ship_domains: %s; that check lets everything through", what);
}

bool IsA(const void* obj, void** vt) {
    return obj && vt && *(void* const*)obj == (void*)vt;
}

int ArchetypeDomain(const void* archetype) { return archetype ? g_hooks.archetypeDomain(archetype) : 0; }

int ProvinceDomainOf(int province) { return province > 0 ? g_hooks.provinceDomain(province) : -1; }

// A ship's domain from the archetypes in its equipment (a hull's): the first with a domain, else 0.
// -1 if unreadable.
int ShipDomain(const uint8_t* ship) {
    if (!IsA(ship, g_vtShip)) return -1;
    const uint8_t* equip = ship + kShipEquipment;
    int n = Rd<int>(equip, kEquipCount);
    const uint8_t* data = Rd<const uint8_t*>(equip, kEquipData);
    if (n < 1 || n > 64 || !data) return -1;
    for (int i = 0; i < n; ++i) {
        int d = ArchetypeDomain(Rd<const void*>(data, (size_t)i * kEquipEntry));
        if (d > 0) return d;
    }
    return 0;
}

// A task force's domain: its ships' (-2 when they differ), -1 when it has none or is unreadable.
int TaskForceDomain(uint8_t* tf) {
    if (!IsA(tf, g_vtTaskForce)) return -1;
    int n = Rd<int>(tf, kTfShipCount);
    uint8_t* const* ships = Rd<uint8_t* const*>(tf, kTfShips);
    if (n < 0 || n > 10000 || (n > 0 && !ships)) {
        Layout("a task force's ship list is not as analysed");
        return -1;
    }
    int domain = -1;
    for (int i = 0; i < n; ++i) {
        uint8_t* ship = ships[i];
        if (!IsA(ship, g_vtShip) || Rd<uint8_t*>(ship, kShipTaskForce) != tf) {
            Layout("a task force's ships are not ships of that task force");
            return -1;
        }
        int d = ShipDomain(ship);
        if (d < 0) return -1;
        if (domain >= 0 && d != domain) return -2;
        domain = d;
    }
    return domain;
}

// A fleet's domain: its task forces' (-2 when they differ), else its home base's; -1 if unknown.
int FleetDomain(uint8_t* fleet) {
    if (!IsA(fleet, g_vtFleet)) return -1;
    int n = Rd<int>(fleet, kFleetTaskForceCount);
    uint8_t* const* tfs = Rd<uint8_t* const*>(fleet, kFleetTaskForces);
    if (n < 0 || n > 10000 || (n > 0 && !tfs)) {
        Layout("a fleet's task force list is not as analysed");
        return -1;
    }
    int domain = -1;
    for (int i = 0; i < n; ++i) {
        int d = TaskForceDomain(tfs[i]);
        if (d == -2) return -2;
        if (d < 0) continue;
        if (domain >= 0 && d != domain) return -2;
        domain = d;
    }
    if (domain >= 0) return domain;
    const void* base = Rd<const void*>(fleet, kFleetBase);
    int province = base ? ProvinceIdOf(base) : 0;
    return province > 0 && ProvinceById(province) == base ? ProvinceDomainOf(province) : -1;
}

bool EmptyHandle(const uint8_t* h) { return Rd<int>(h, 0) == 0 && Rd<int>(h, 4) == 0; }

uint8_t* Lookup(const uint8_t* h) { return EmptyHandle(h) ? nullptr : g_handle(h); }

uint8_t* TaskForceOf(const uint8_t* h) {
    uint8_t* p = Lookup(h);
    return p && p != (uint8_t*)0x10 ? p - 0x10 : nullptr;
}

// A base of a domain is usable by the country that controls its province (and has a naval base there:
// the game's base table). The game's own rule (the province's area the country's) never passes for a
// base on another world.
bool DomainBaseUsable(int id, const int* tag) {
    void* province = ProvinceById(id);
    return province && ProvinceIdOf(province) == id && g_access(province, tag, tag, 1) &&
           IsSameCountry(ProvinceController(id), *tag);
}

// The best naval base of a domain the country (tag) may use, as the game's default picks one: the
// highest level, the first on a tie. 0 if none.
int BestBaseForTag(const int* tag, int domain);
int BestBase(uint8_t* target, int domain) { return BestBaseForTag((const int*)(target + kTargetTag), domain); }

int BestBaseForTag(const int* tag, int domain) {
    void* country = g_countryOfBases(tag);
    void* list = country ? g_bases(country) : nullptr;
    if (!list) return 0;
    void* const* bases = Rd<void* const*>(list, kBasesData);
    int n = Rd<int>(list, kBasesCount);
    if (n < 0 || n > 100000 || (n > 0 && !bases)) return 0;
    int best = 0, bestLevel = 0;
    if (domain > 0) {
        // A domain's bases by its provinces (the list holds the bases the map started with only).
        const int* ids = nullptr;
        int m = g_hooks.domainProvinces ? g_hooks.domainProvinces(domain, &ids) : 0;
        for (int i = 0; i < m && ids; ++i) {
            void* base = g_baseLookup(list, ids[i]);
            if (!base || Rd<int>(base, kBaseProvince) != ids[i]) continue;
            if (!DomainBaseUsable(ids[i], tag)) continue;
            int level = Rd<int>(base, kBaseLevel);
            if (level > bestLevel) best = ids[i], bestLevel = level;
        }
        return best;
    }
    for (int i = 0; i < n; ++i) {
        void* base = bases[i];
        if (!base || !g_canUse(base, tag)) continue;
        int level = Rd<int>(base, kBaseLevel);
        if (level <= bestLevel) continue;
        int province = Rd<int>(base, kBaseProvince);
        if (ProvinceDomainOf(province) != domain) continue;
        best = province, bestLevel = level;
    }
    return best;
}

enum Action { kKeep, kRedirect, kStock };

// Where the game would deliver and whether that is the ships' domain.
Action Decide(uint8_t* target, int count, int* from, int* to, int* domain) {
    const uint8_t* info = Rd<const uint8_t*>(target, kTargetInfo);
    const void* design = Rd<const void*>(target, kTargetDesign);
    if (count < 1 || !info || !Rd<uint8_t>(info, kInfoIsShip) || !design) return kKeep;  // not ships: the stockpile
    int want = ShipDesignDomain(design);
    *domain = want;
    bool wrong = false;
    int province = 0;
    if (uint8_t* tf = TaskForceOf(target + kTargetTaskForce)) {
        int d = TaskForceDomain(tf);
        if (d == -2 || (d >= 0 && d != want)) wrong = true;
        province = g_tfBase(tf);
    }
    if (province <= 0) province = Rd<int>(target, kTargetBase);
    if (province <= 0) {
        void* base = g_defaultBase(target);
        province = base ? Rd<int>(base, kBaseProvince) : 0;
    }
    *from = province;
    if (!wrong && province > 0 && ProvinceDomainOf(province) == want) return kKeep;
    if (!wrong && province <= 0 && want == 0) return kKeep;  // no base at all: the game's own handling
    *to = BestBase(target, want);
    return *to > 0 ? kRedirect : kStock;
}

Action DecideSafe(uint8_t* target, int count, int* from, int* to, int* domain) {
    __try {
        return Decide(target, count, from, to, domain);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while choosing where ships go; ship domains are off for this session");
        return kKeep;
    }
}

void StockSafe(uint8_t* target, int count) {
    __try {
        void* country = g_countryOf((const int*)(target + kTargetTag));
        void* stockpile = country ? Rd<void*>(country, g_stockpileDisp) : nullptr;
        if (stockpile) g_stockpile(stockpile, Rd<const void*>(target, kTargetDesign), count);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while stockpiling ships; ship domains are off for this session");
    }
}

void NotifySafe(int tag, const void* design, int count, int domain, int from, int to) {
    __try {
        if (g_hooks.delivered) g_hooks.delivered(tag, design, count, domain, from, to);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// Every ship that comes into being: to a naval base of its domain (the target pointed there for the
// call and put back after), or, with none, into the stockpile.
void* __fastcall HookDeploy(uint8_t* target, int count, void* line, void* a4) {
    if (g_off || !target || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return g_deployOrig(target, count, line, a4);
    int from = 0, to = 0, domain = 0;
    Action a = DecideSafe(target, count, &from, &to, &domain);
    if (a == kKeep) return g_deployOrig(target, count, line, a4);
    int tag = Rd<int>(target, kTargetTag);
    const void* design = Rd<const void*>(target, kTargetDesign);
    if (a == kStock) {
        StockSafe(target, count);
        NotifySafe(tag, design, count, domain, from, 0);
        return nullptr;
    }
    uint8_t saved[kTargetDesign - kTargetTaskForce];
    memcpy(saved, target + kTargetTaskForce, sizeof saved);
    memset(target + kTargetTaskForce, 0, kTargetBase - kTargetTaskForce);  // no task force, no theater
    Wr<int>(target, kTargetBase, to);
    void* r = g_deployOrig(target, count, line, a4);
    memcpy(target + kTargetTaskForce, saved, sizeof saved);
    NotifySafe(tag, design, count, domain, from, to);
    return r;
}

// --- The deploy target list: only the line's domain ----------------------------------------------------

// The domain of the ships a list's line makes; -1 if unknown (then nothing is left out). The list
// window holds its naval line's handle at +0x600 (a ship refit line's at +0x608), as its entries'
// click handlers read it to make the deployment target command; checked by the line's class.
const size_t kListLineHandle = 0x600;
int ListDomain(void* view) {
    uint8_t* line = view ? Lookup((const uint8_t*)view + kListLineHandle) : nullptr;
    if (!IsA(line, NavalLineVtable())) return -1;
    const void* design = Rd<const void*>(line, LineEquipmentOffset());
    return design ? ShipDesignDomain(design) : -1;
}

int ListDomainSafe(void* view) {
    __try {
        return ListDomain(view);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while reading a deploy target list's line; ship domains are off for this session");
        return -1;
    }
}

void __fastcall HookBuilder(void* view) {
    int domain = g_off || !g_hooks.archetypeDomain ? -1 : ListDomainSafe(view);
    int saved = t_listDomain;
    void* savedView = t_listView;
    t_listDomain = domain, t_listView = view;
    g_builderOrig(view);
    t_listDomain = saved, t_listView = savedView;
}

// After the game's naval base entries are sorted: one more for each base of the line's domain the
// country can use (DomainBaseUsable; the game lists only bases connected to the capital), made as the game makes
// them, appended to the window's entries (the list is filled from them right after).
void AddDomainBases(void* view, int domain) {
    uint8_t* line = Lookup((const uint8_t*)view + kListLineHandle);
    uint8_t* deployment = IsA(line, NavalLineVtable()) ? Rd<uint8_t*>(line, kLineDeployment) : nullptr;
    if (!IsA(deployment, g_vtDeployment)) return;
    const int* tag = (const int*)(deployment + kTargetTag);
    void* country = g_countryOfBases(tag);
    void* manager = country ? g_bases(country) : nullptr;
    void* inner = Rd<void*>(view, g_viewGui);
    void* gui = inner ? Rd<void*>(inner, g_guiObject) : nullptr;
    const int* ids = nullptr;
    int m = g_hooks.domainProvinces ? g_hooks.domainProvinces(domain, &ids) : 0;
    if (!manager || !gui || !ids) return;
    uint8_t* pool = (uint8_t*)view + g_poolData;  // data, capacity +8, count +0xc, allocator +0x10
    for (int i = 0; i < m; ++i) {
        void* base = g_baseLookup(manager, ids[i]);
        if (!base || Rd<int>(base, kBaseProvince) != ids[i]) continue;
        if (!DomainBaseUsable(ids[i], tag)) continue;
        int count = Rd<int>(pool, 0xc), cap = Rd<int>(pool, 8);
        void** data = Rd<void**>(pool, 0);
        if (count < 0 || cap < count || count > 100000) return;
        if (count == cap) {
            void** alloc = Rd<void**>(pool, 0x10);
            if (!alloc) return;
            using Alloc_t = void*(__fastcall*)(void* self, size_t size, size_t align);
            using Free_t = void(__fastcall*)(void* self, void* p);
            int grown = cap < 8 ? 8 : cap * 2;
            void** fresh = (void**)((Alloc_t)(*(void***)alloc)[1])(alloc, (size_t)grown * 8, 8);
            if (!fresh) return;
            if (count) memcpy(fresh, data, (size_t)count * 8);
            if (data) ((Free_t)(*(void***)alloc)[2])(alloc, data);
            Wr<void**>(pool, 0, fresh);
            Wr<int>(pool, 8, grown);
            data = fresh;
        }
        void* entry = g_entryNew(g_entrySize);
        if (!entry) return;
        entry = g_entryCtor(entry, gui, view);
        g_entrySet(entry, base);
        data[count] = entry;
        Wr<int>(pool, 0xc, count + 1);
    }
}

void AddDomainBasesSafe(void* view, int domain) {
    __try {
        AddDomainBases(view, domain);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while adding a domain's bases to a deploy target list; ship domains are off for this session");
    }
}

template <int W>
void __fastcall HookSort(void* a, void* b, void* c, void* d, void* e, void* f) {
    g_sortOrig[W](a, b, c, d, e, f);
    void* view = t_listView;
    if (view && t_listDomain > 0 && !g_off && a == Rd<void*>(view, g_poolData)) AddDomainBasesSafe(view, t_listDomain);
}

// The country's task forces for the list: those of another domain out (unknown ones stay).
void FilterTaskForces(uint8_t* out, int want) {
    uint8_t** data = Rd<uint8_t**>(out, 0);
    int n = Rd<int>(out, 0xc), kept = 0;
    if (!data || n <= 0 || n > 100000) return;
    for (int i = 0; i < n; ++i) {
        uint8_t* tf = data[i];
        int d = TaskForceDomain(tf);
        if (d == -1 && IsA(tf, g_vtTaskForce)) {
            uint8_t* fleet = Rd<uint8_t*>(tf, 0x340);
            d = IsA(fleet, g_vtFleet) ? FleetDomain(fleet) : -1;
        }
        if (d == -1 || d == want) data[kept++] = tf;
    }
    Wr<int>(out, 0xc, kept);
}

void FilterSafe(uint8_t* out, int want) {
    __try {
        FilterTaskForces(out, want);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while filtering a deploy target list; ship domains are off for this session");
    }
}

uint8_t* g_overviewReturn = nullptr;  // the Navy Overview's call (its return address), null if unknown
void FilterOverviewSafe(uint8_t* out);

void* __fastcall HookFleetList(void* country, uint8_t* out) {
    void* r = g_fleetListOrig(country, out);
    if (t_listDomain >= 0 && out && !g_off) FilterSafe(out, t_listDomain);
    else if (out && g_overviewReturn && (uint8_t*)_ReturnAddress() == g_overviewReturn && !g_off) FilterOverviewSafe(out);
    return r;
}

// While a deploy target list is built or a deployment target command is checked for a line of a known
// domain: bases of other domains can't be used, the domain's own by DomainBaseUsable. Everywhere else
// the game's.
bool __fastcall HookCanUse(void* base, const int* tag) {
    bool r = g_canUseOrig(base, tag);
    if (t_listDomain < 0 || g_off || !base) return r;
    int id = Rd<int>(base, kBaseProvince);
    int d = ProvinceDomainOf(id);
    if (d != t_listDomain) return false;
    if (r || d == 0) return r;
    return DomainBaseUsable(id, tag);
}

// --- The nearest base of a task force: one of its domain -----------------------------------------------

using NearestBase_t = void*(__fastcall*)(uint8_t* taskForce);
uint8_t* g_nearestBase = nullptr;
NearestBase_t g_nearestBaseOrig = nullptr;
uint32_t g_nearestTag = 0;
std::atomic<int> g_nearestLogged{0};

// The province object the game's own function returns for an id (game state +8, slot 1).
void* ProvinceObjectForBase(int id) {
    uint8_t* gs = (uint8_t*)GameState();
    void** c = gs ? Rd<void**>(gs, 8) : nullptr;
    if (!c || id <= 0) return nullptr;
    using Get_t = void*(__fastcall*)(void* self, int id);
    return ((Get_t)(*(void***)(gs + 8))[1])(gs + 8, id);
}

// A task force of a domain gets that domain's best base (the game's list holds no dock, and its "may
// use" never passes one); the game's choice stays when it is one of the domain's, or for the navy.
void* NearestBaseFix(uint8_t* tf, void* chosen) {
    if (!IsA(tf, g_vtTaskForce)) return chosen;
    int d = TaskForceDomain(tf);
    if (d == -1) {
        uint8_t* fleet = Rd<uint8_t*>(tf, 0x340);
        d = IsA(fleet, g_vtFleet) ? FleetDomain(fleet) : -1;
    }
    if (d <= 0) return chosen;
    int was = chosen ? ProvinceIdOf(chosen) : 0;
    if (was > 0 && ProvinceDomainOf(was) == d) return chosen;
    int id = BestBaseForTag((const int*)(tf + g_nearestTag), d);
    void* r = id ? ProvinceObjectForBase(id) : nullptr;
    if (r && ProvinceIdOf(r) != id) return chosen;  // not a province object as analysed: the game's
    if (g_nearestLogged.fetch_add(1) < 10)
        Log("ship_domains: a task force's nearest base: %d (a base of its domain) instead of %d", id, was);
    return r;
}

void* NearestBaseFixSafe(uint8_t* tf, void* chosen) {
    __try {
        return NearestBaseFix(tf, chosen);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while choosing a task force's base; ship domains are off for this session");
        return chosen;
    }
}

// A fleet's home base: a fleet of a domain keeps to that domain's bases (the game's choices, the
// reserve fleet's moves, never look at domains). A base of another domain becomes the best base of
// the fleet's own; none: the game's (the commands are refused before, this is the game's own logic).
using SetHomeBase_t = void(__fastcall*)(uint8_t* fleet, void* province, uint64_t flag);
uint8_t* g_setHome = nullptr;
SetHomeBase_t g_setHomeOrig = nullptr;

void* HomeBaseFix(uint8_t* fleet, void* province) {
    if (!IsA(fleet, g_vtFleet)) return province;
    int d = -1;
    uint32_t n = Rd<uint32_t>(fleet, kFleetTaskForceCount);
    uint8_t* const* tfs = Rd<uint8_t* const*>(fleet, kFleetTaskForces);
    if (n > 10000 || (n && !tfs)) return province;
    for (uint32_t i = 0; i < n; ++i) {
        int x = TaskForceDomain(tfs[i]);
        if (x == -2) return province;
        if (x < 0) continue;
        if (d >= 0 && x != d) return province;  // already mixed: the game's
        d = x;
    }
    if (d <= 0) return province;
    int was = province ? ProvinceIdOf(province) : 0;
    if (was > 0 && ProvinceDomainOf(was) == d) return province;
    uint8_t* tf = n ? tfs[0] : nullptr;
    int id = tf && g_nearestTag ? BestBaseForTag((const int*)(tf + g_nearestTag), d) : 0;
    void* r = id ? ProvinceObjectForBase(id) : nullptr;
    if (!r || ProvinceIdOf(r) != id) return province;
    if (g_nearestLogged.fetch_add(1) < 10)
        Log("ship_domains: a fleet's home base: %d (a base of its domain) instead of %d", id, was);
    return r;
}

void* HomeBaseFixSafe(uint8_t* fleet, void* province) {
    __try {
        return HomeBaseFix(fleet, province);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while setting a fleet's home base; ship domains are off for this session");
        return province;
    }
}

void __fastcall HookSetHomeBase(uint8_t* fleet, void* province, uint64_t flag) {
    if (!g_off && fleet && g_hooks.archetypeDomain && g_hooks.provinceDomain) province = HomeBaseFixSafe(fleet, province);
    g_setHomeOrig(fleet, province, flag);
}

void* __fastcall HookNearestBase(uint8_t* tf) {
    void* r = g_nearestBaseOrig(tf);
    if (g_off || !tf || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return r;
    return NearestBaseFixSafe(tf, r);
}

// --- Air wings: only at air bases of their domain ---------------------------------------------------

using MayUseBase_t = bool(__fastcall*)(uint8_t* wing, uint8_t* base);
uint8_t* g_mayUseBase = nullptr;
MayUseBase_t g_mayUseBaseOrig = nullptr;
void** g_vtAirWing = nullptr;
void** g_vtAirBase = nullptr;
void** g_vtVariant = nullptr;
void** g_vtState = nullptr;
const size_t kWingEquipment = 0x1d8, kEquipDesigns = 0x20, kEquipDesignCount = 0x2c, kAirBaseShip = 0x60,
             kAirBaseState = 0x68;

uint8_t* ShipOf(const uint8_t* h);

// An air wing's domain by its planes' design (its first; a wing is of one design), -1 unknown.
int WingDomain(uint8_t* wing) {
    if (!IsA(wing, g_vtAirWing)) return -1;
    const uint8_t* equip = wing + kWingEquipment;
    int n = Rd<int>(equip, kEquipDesignCount);
    const uint8_t* list = Rd<const uint8_t*>(equip, kEquipDesigns);
    if (n < 1 || n > 16 || !list) return -1;
    const void* design = Rd<const void*>(list, 0);
    if (!IsA(design, g_vtVariant)) {
        Layout("an air wing's design is not a CEquipmentVariant");
        return -1;
    }
    return ShipDesignDomain(design);
}

// An air base's domain: a carrier's is its ship's, a land base's its state's (by its provinces, as
// naval bases). -1 unknown.
int AirBaseDomain(uint8_t* base) {
    if (!IsA(base, g_vtAirBase)) return -1;
    void* state = Rd<void*>(base, kAirBaseState);
    if (state) {
        void* const* provinces = nullptr;
        int n = 0;
        if (!IsA(state, g_vtState) || !StateObjectProvinces(state, &provinces, &n) || n < 1 || !provinces || !provinces[0]) return -1;
        return ProvinceDomainOf(ProvinceIdOf(provinces[0]));
    }
    uint8_t* ship = ShipOf(base + kAirBaseShip);
    return ship ? ShipDomain(ship) : -1;
}

// Planes of domain w at a base of domain b (-1 unknown: let the game decide): the same domain, or
// planes of no domain at a base of a domain whose air bases are open to them.
bool PlaneFits(int w, int b) {
    return w < 0 || b < 0 || w == b || (w == 0 && g_hooks.openAirBases && g_hooks.openAirBases(b));
}

bool WingFitsSafe(uint8_t* wing, uint8_t* base) {
    __try {
        return PlaneFits(WingDomain(wing), AirBaseDomain(base));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while checking an air wing's base; ship domains are off for this session");
        return true;
    }
}

// Planes by their equipment type (or archetype): the archetype's domain, -1 none.
int PlaneTypeDomain(const void* type) {
    if (!type) return -1;
    const void* arch = Rd<const void*>(type, TypeArchetypeOffset());
    return ArchetypeDomain(arch ? arch : type);
}

// A wing type's (CSubUnitDefinition) domain: of the first domain archetype its need holds (as the
// game's lookup: keyed by the archetype, its byte +0x10 set), 0 none, -1 unknown (unresolved).
uint32_t g_subUnitNeed = 0;
uint8_t* g_needsType = nullptr;   // kSigSubUnitNeedsType
uint8_t* g_needLookup = nullptr;  // its lookup (kCodeSubUnitNeedLookup)
std::atomic<int> g_needState{0};  // 0 not yet, 1 resolved, -1 off

// The need's offset, once production data's design -> type -> archetype offsets are known (resolved
// after the hooks): the plane check must look up by a design's type's archetype.
bool NeedResolved() {
    int st = g_needState.load(std::memory_order_acquire);
    if (st) return st > 0;
    uint32_t arch = TypeArchetypeOffset(), type = EquipmentTypeOffset();
    if (!arch || !type) return false;  // not yet
    uint32_t need = Rd<uint32_t>(g_needsType, kSigSubUnitNeedsTypeNeed);
    bool ok = Rd<uint32_t>(g_needsType, kSigSubUnitNeedsTypeKey) == type && Rd<uint32_t>(g_needLookup, 3) == arch && need && need < 0x1000;
    if (ok) {
        g_subUnitNeed = need;
    } else {
        Log("ship_domains: a wing type's need is not looked up by a design's archetype (type +0x%x, archetype +0x%x); deploying by wing type is not kept to its domain", type, arch);
    }
    g_needState.store(ok ? 1 : -1, std::memory_order_release);
    return ok;
}

int SubUnitDomain(const void* unit) {
    if (!unit || !g_needsType || !g_hooks.archetypeAt || !NeedResolved()) return -1;
    const uint8_t* need = (const uint8_t*)unit + g_subUnitNeed;
    int n = Rd<int>(need, 0x14);
    const uint8_t* data = Rd<const uint8_t*>(need, 8);
    if (n < 0 || n > 64 || (n > 0 && !data)) return -1;
    const void* arch = nullptr;
    for (int j = 0, d; (d = g_hooks.archetypeAt(j, &arch)) >= 0; ++j) {
        const uint8_t* key = (const uint8_t*)arch;
        if (!key || !Rd<uint8_t>(key, 0x10)) continue;
        for (int i = 0; i < n; ++i)
            if (Rd<const void*>(data, 16 * i) == key && Rd<int64_t>(data, 16 * i + 8) > 0) return d;
    }
    return 0;
}

// New wings from the stockpile (CDeployAirWingCommand: the base's handle +0x30; with the flag +0x78
// the planes are the equipment at +0x38 (a wing's layout: its designs at +0x20 / +0x2c of it), else
// those of the archetype at +0x80, as a carrier's fill picks them): the planes' domain and the base's.
bool DeployAirWingFits(const uint8_t* cmd) {
    uint8_t* base = Lookup(cmd + 0x30);
    if (!IsA(base, g_vtAirBase)) return true;
    int b = AirBaseDomain(base);
    if (b < 0) return true;
    int w = -1;
    if (Rd<uint8_t>(cmd, 0x78)) {
        int n = Rd<int>(cmd, 0x38 + kEquipDesignCount);
        const uint8_t* list = Rd<const uint8_t*>(cmd, 0x38 + kEquipDesigns);
        const void* design = n > 0 && n < 16 && list ? Rd<const void*>(list, 0) : nullptr;
        if (IsA(design, g_vtVariant)) w = ShipDesignDomain(design);
    } else {
        w = SubUnitDomain(Rd<const void*>(cmd, 0x80));  // the wing type (as the quick-deploy entry's)
    }
    return PlaneFits(w, b);
}

// A quick-deploy plane type at a base (FUN_141f0dd80(entry, base): stock and the base's kind): the
// entry's wing type (CSubUnitDefinition) at +8 (as the deploy command's +0x80; its planes' equipment
// type at +0x10) and the base of one domain.
// The base's quick-deploy buttons and the plane type list's deploy marks show only when it answers yes.
using QuickDeployFits_t = bool(__fastcall*)(uint8_t* entry, uint8_t* base);
QuickDeployFits_t g_quickDeployOrig = nullptr;

bool QuickDeployDomainFits(uint8_t* entry, uint8_t* base) {
    int b = AirBaseDomain(base);
    if (b < 0) return true;
    int w = SubUnitDomain(Rd<const void*>(entry, 8));
    if (w < 0) w = PlaneTypeDomain(Rd<const void*>(entry, 0x10));
    return PlaneFits(w, b);
}

bool QuickDeployFitsSafe(uint8_t* entry, uint8_t* base) {
    __try {
        return QuickDeployDomainFits(entry, base);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while checking a quick-deploy plane type; ship domains are off for this session");
        return true;
    }
}

// The base's quick-deploy buttons and the plane type list's entries of another domain hidden (the
// game only disables them): after each one's update, its root element shown or hidden by the domains.
// An entry (CPlaneTypeSelectionEntry): its plane type and base at +disp (kSigQuickDeployEntryUpdate),
// its window at +0x40 (its children are looked up there); a button (CWingQuickDeployWidget): its plane
// type and base at +disp (kSigQuickDeployButtonUpdate), its window at +0x10. A window's element part
// at GuiWindowElementOffset() (the plane type window's constructor hides its own at +0x30 so).
using EntryUpdate_t = void(__fastcall*)(uint8_t* entry, uint8_t* base);
using ButtonUpdate_t = void(__fastcall*)(uint8_t* button);
EntryUpdate_t g_entryUpdateOrig = nullptr;
ButtonUpdate_t g_buttonUpdateOrig = nullptr;
uint32_t g_entryType = 0, g_buttonType = 0, g_buttonBase = 0;
const uint32_t kEntryRoot = 0x40, kButtonRoot = 0x10;

void ShowByDomainSafe(uint8_t* window, uint8_t* entry, uint8_t* base) {
    uint32_t part = GuiWindowElementOffset();
    if (!window || !part) return;
    __try {
        bool show = !entry || !base || QuickDeployDomainFits(entry, base);
        uint8_t* element = window + part;
        if (ElementVisible(element) != show) SetElementVisible(element, show);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while hiding a quick-deploy plane type; ship domains are off for this session");
    }
}

void __fastcall HookEntryUpdate(uint8_t* entry, uint8_t* base) {
    g_entryUpdateOrig(entry, base);
    if (g_off || !entry || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return;
    ShowByDomainSafe(Rd<uint8_t*>(entry, kEntryRoot), Rd<uint8_t*>(entry, g_entryType), base);
}

void __fastcall HookButtonUpdate(uint8_t* button) {
    g_buttonUpdateOrig(button);
    if (g_off || !button || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return;
    ShowByDomainSafe(Rd<uint8_t*>(button, kButtonRoot), Rd<uint8_t*>(button, g_buttonType), Rd<uint8_t*>(button, g_buttonBase));
}

bool __fastcall HookQuickDeployFits(uint8_t* entry, uint8_t* base) {
    bool r = g_quickDeployOrig(entry, base);
    if (!r || g_off || !entry || !base || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return r;
    return QuickDeployFitsSafe(entry, base);
}

bool __fastcall HookMayUseBase(uint8_t* wing, uint8_t* base) {
    bool r = g_mayUseBaseOrig(wing, base);
    if (!r || g_off || !wing || !base || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return r;
    if (WingFitsSafe(wing, base)) return r;
    if (g_hooks.refused) g_hooks.refused(9);
    return false;
}

// --- Admirals of a domain (NOTES.md U27) -----------------------------------------------------------------
// An admiral is a domain's when it has the domain's character flag (ShipDomainHooks::leaderFlag); a
// fleet's admiral is set by FUN_140dc3c20(fleet, leader) (kSigFleetSetLeader), from every path (the
// player's commands, the AI, the game): an admiral of another domain is not set (the fleet keeps its
// own). The admiral (CNavyLeader) is a role of a character: its handle as every_navy_leader reads it
// (kCodeNavyLeaderCharacter), the character and its flags as has_character_flag reads them
// (kCodeCharacterFlagEval).
using SetLeader_t = void(__fastcall*)(uint8_t* fleet, uint8_t* leader);
using FlagLookup_t = void*(__fastcall*)(void* flags, int token);
using ScopeCharacter_t = uint8_t*(__fastcall*)(const uint8_t* scope);
uint8_t* g_setLeader = nullptr;
SetLeader_t g_setLeaderOrig = nullptr;
FlagLookup_t g_flagLookup = nullptr;
uint32_t g_characterFlags = 0;  // a character -> its CScriptFlags
uint32_t g_leaderCharacter = 0; // an admiral (CNavyLeader) -> its character's handle
ScopeCharacter_t g_scopeCharacter = nullptr;  // a scope's character (its handle at +0x50)
uint8_t* g_scopeSetLeader = nullptr;          // every_navy_leader's scope setter (scope, leader, true)
void** g_vtNavyLeader = nullptr;
void** g_vtCharacter = nullptr;
int g_leaderDomains = 0;        // domains with a leader flag (so a leader without one is the navy's)

// An admiral's character: its handle (as every_navy_leader puts it into a scope) through the scope's
// character lookup (as has_character_flag reads a scope).
uint8_t* LeaderCharacter(uint8_t* leader) {
    if (!IsA(leader, g_vtNavyLeader) || !g_scopeCharacter) return nullptr;
    alignas(16) uint8_t scope[0x60] = {};
    memcpy(scope + 0x50, leader + g_leaderCharacter, 8);
    uint8_t* c = g_scopeCharacter(scope);
    return IsA(c, g_vtCharacter) ? c : nullptr;
}

// An admiral's domain: the first domain whose flag its character has, else 0; -1 if unreadable.
int LeaderDomain(uint8_t* leader) {
    if (!leader || !g_flagLookup || !g_hooks.leaderFlag) return -1;
    uint8_t* character = LeaderCharacter(leader);
    if (!character) return -1;
    void* flags = character + g_characterFlags;
    for (int d = 1; d <= 15; ++d) {
        int token = g_hooks.leaderFlag(d);
        if (token > 0 && g_flagLookup(flags, token)) return d;
    }
    return 0;
}

// May the admiral command the fleet? Fleets of a domain with a leader flag take its admirals only,
// other fleets only admirals of no such domain. Unknown: yes.
bool LeaderFits(uint8_t* fleet, uint8_t* leader) {
    if (!fleet || !leader || !IsA(fleet, g_vtFleet)) return true;
    int f = FleetDomain(fleet), l = LeaderDomain(leader);
    if (f < 0 || l < 0) return true;
    bool flagged = f > 0 && g_hooks.leaderFlag(f) > 0;
    return flagged ? l == f : l == 0;
}

bool LeaderFitsSafe(uint8_t* fleet, uint8_t* leader) {
    __try {
        return LeaderFits(fleet, leader);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while checking a fleet's admiral; ship domains are off for this session");
        return true;
    }
}

void __fastcall HookSetLeader(uint8_t* fleet, uint8_t* leader) {
    if (!g_off && leader && g_leaderDomains && !LeaderFitsSafe(fleet, leader)) {
        if (g_hooks.refused) g_hooks.refused(11);
        return;  // the fleet keeps its admiral
    }
    g_setLeaderOrig(fleet, leader);
}

// --- The Officer Corps' admirals and captains by domain (NOTES.md U29) -------------------------------
// Navy Command's buttons commander_roster_navy (admirals) and commander_roster_ship (ships' captains)
// open the Officer Corps' roster windows (pointers in the view, kCodeOfficerCorpsSubWindows). A domain
// may have two buttons of its own in the .gui: a click on one is the click of Navy Command's (forced:
// the game's handlers as they are) with the domain remembered; a click on Navy Command's remembers the
// navy (0). The roster windows then list only that domain's admirals (the picker filter below) and
// ships (the captain list, CShipCaptainWindow slot 9). A domain without buttons stays in the navy's.
struct NameRef {
    const char* p;
    size_t n;
};
using OcSetup_t = void(__fastcall*)(uint8_t* view);
using OcRoot_t = uint8_t*(__fastcall*)(uint8_t* view);
using FindIn_t = uint8_t*(__fastcall*)(void* window, const NameRef* name, bool a, bool b);
using ButtonClick_t = void(__fastcall*)(uint8_t* button, char force, void* a3);
using CaptainList_t = void*(__fastcall*)(uint8_t* window, uint8_t* out, void* country, void* a4);
uint8_t* g_ocSetup = nullptr;
OcSetup_t g_ocSetupOrig = nullptr;
OcRoot_t g_ocRoot = nullptr;
FindIn_t g_ocFindWindow = nullptr, g_ocFindButton = nullptr;
uint8_t* g_buttonClick = nullptr;
ButtonClick_t g_buttonClickOrig = nullptr;
uint8_t* g_captainList = nullptr;
CaptainList_t g_captainListOrig = nullptr;
uint32_t g_ocWindows = 0, g_captainEntry = 0;
void** g_vtOfficerCorps = nullptr;
// Main thread (the UI's).
uint8_t* g_ocView = nullptr;
uint8_t* g_navyRoster[2] = {};       // Navy Command's admirals and captains buttons
uint8_t* g_domainRoster[16][2] = {};  // per domain, its own
int g_rosterDomain = -1;              // the last roster button's domain (-1: none clicked yet)

// Is the window one of the Officer Corps' roster windows?
bool OfficerCorpsWindow(const void* window) {
    if (!window || !g_ocView || !IsA(g_ocView, g_vtOfficerCorps)) return false;
    for (uint32_t i = 0; i < kOfficerCorpsSubWindows; ++i)
        if (Rd<const void*>(g_ocView, g_ocWindows + 8 * i) == window) return true;
    return false;
}

// The list a domain's admirals (which 0) or ships (which 1) are shown in: its own if it has the button.
int RosterOf(int domain, int which) { return domain > 0 && domain < 16 && g_domainRoster[domain][which] ? domain : 0; }

void OfficerCorpsReady(uint8_t* view) {
    if (!IsA(view, g_vtOfficerCorps)) return;
    uint8_t* root = g_ocRoot(view);
    NameRef core = {"officer_core_view", 17};
    uint8_t* cv = root ? g_ocFindWindow(root, &core, true, false) : nullptr;
    if (!cv) return;
    auto find = [&](const char* name) -> uint8_t* {
        NameRef n = {name, strlen(name)};
        return g_ocFindButton(cv, &n, false, false);
    };
    g_ocView = view;
    g_navyRoster[0] = find("commander_roster_navy");
    g_navyRoster[1] = find("commander_roster_ship");
    int bound = 0;
    for (int d = 1; d < 16; ++d)
        for (int w = 0; w < 2; ++w) {
            const char* name = g_hooks.rosterButton ? g_hooks.rosterButton(d, w) : nullptr;
            g_domainRoster[d][w] = name && *name ? find(name) : nullptr;
            if (name && *name && !g_domainRoster[d][w])
                Log("ship_domains: no button %s in the Officer Corps (countryofficercorpview.gui); domain %d's %s stay in Navy Command's",
                    name, d, w ? "captains" : "admirals");
            bound += g_domainRoster[d][w] != nullptr;
        }
    static bool logged = false;
    if (!logged) {
        logged = true;
        Log("ship_domains: Officer Corps rosters: navy buttons %s/%s, %d domain button(s)", g_navyRoster[0] ? "found" : "missing",
            g_navyRoster[1] ? "found" : "missing", bound);
    }
}

void OfficerCorpsReadySafe(uint8_t* view) {
    __try {
        OfficerCorpsReady(view);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_ocView = nullptr;
        Log("ERROR: ship_domains: fault while finding the Officer Corps' roster buttons; the rosters list every admiral and ship");
    }
}

void __fastcall HookOfficerCorpsSetup(uint8_t* view) {
    g_ocSetupOrig(view);
    if (!g_off && view) OfficerCorpsReadySafe(view);
}

// Which of the Officer Corps' admiral and captain windows are open (a bit each): their "is open"
// (vtable slot 5, kCodeRosterWindowIsOpen), as the buttons' handlers ask before toggling.
using IsOpen_t = char(__fastcall*)(void* window);
void** g_vtCaptainWindow = nullptr;
void** g_vtAdmiralWindow = nullptr;
uint32_t RosterWindowsShown() {
    uint32_t mask = 0;
    if (!g_ocView || !IsA(g_ocView, g_vtOfficerCorps)) return 0;
    for (uint32_t i = 0; i < kOfficerCorpsSubWindows; ++i) {
        void* w = Rd<void*>(g_ocView, g_ocWindows + 8 * i);
        if ((IsA(w, g_vtCaptainWindow) || IsA(w, g_vtAdmiralWindow)) && ((IsOpen_t)(*(void***)w)[kRosterWindowIsOpenSlot])(w))
            mask |= 1u << i;
    }
    return mask;
}

// A roster button's click for a list (0 the navy's, else a domain's): the game's click of `target`.
// The game's button toggles its window, so a click for another list than the one shown would close it:
// then it is clicked again, the window opening with the new list.
void RosterClick(uint8_t* target, char force, void* a3, int list) {
    int prev = g_rosterDomain;
    g_rosterDomain = list;
    uint32_t before = RosterWindowsShown();
    g_buttonClickOrig(target, force, a3);
    if (prev >= 0 && prev != list && (before & ~RosterWindowsShown())) g_buttonClickOrig(target, 1, a3);
}

void __fastcall HookButtonClick(uint8_t* button, char force, void* a3) {
    if (!g_off && button && g_ocView) {
        for (int w = 0; w < 2; ++w)
            if (button == g_navyRoster[w]) {
                RosterClick(button, force, a3, 0);
                return;
            }
        for (int d = 1; d < 16; ++d)
            for (int w = 0; w < 2; ++w)
                if (button == g_domainRoster[d][w] && g_navyRoster[w] && IsA(g_ocView, g_vtOfficerCorps)) {
                    RosterClick(g_navyRoster[w], 1, a3, d);
                    return;
                }
    }
    g_buttonClickOrig(button, force, a3);
}

// The captain list without the ships of other lists: the list's entries are ship + g_captainEntry.
void FilterCaptains(uint8_t* out, int domain) {
    uint8_t** data = Rd<uint8_t**>(out, 0);
    int n = Rd<int>(out, 0xc), k = 0;
    if (n < 0 || n > 100000 || (n && !data)) return;
    for (int i = 0; i < n; ++i) {
        uint8_t* e = data[i];
        uint8_t* ship = e ? e - g_captainEntry : nullptr;
        int d = ship && IsA(ship, g_vtShip) ? ShipDomain(ship) : -1;
        if (d < 0 || RosterOf(d, 1) == domain) data[k++] = e;
    }
    *(int*)(out + 0xc) = k;
}

void* __fastcall HookCaptainList(uint8_t* window, uint8_t* out, void* country, void* a4) {
    void* r = g_captainListOrig(window, out, country, a4);
    if (!g_off && out && g_rosterDomain >= 0) {
        __try {
            if (OfficerCorpsWindow(window)) FilterCaptains(out, g_rosterDomain);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_off = true;
            Log("ERROR: ship_domains: fault while filtering the captain list; ship domains are off for this session");
        }
    }
    return r;
}

// The leader pickers' filter (kSigLeaderPickerFilter): in the fleet commander picker (CNavyLeaderWindow,
// its fleet at +0x1e08), admirals of another domain are left out; in the Officer Corps' admiral roster
// (no fleet), admirals of another list than the clicked button's.
using PickerFilter_t = bool(__fastcall*)(uint8_t* picker, uint8_t* leader);
uint8_t* g_pickerFilter = nullptr;
PickerFilter_t g_pickerFilterOrig = nullptr;
const uint32_t kPickerFleet = 0x1e08;
void** g_vtNavyLeaderWindow = nullptr;  // the fleet commander picker

bool PickerFitsSafe(uint8_t* picker, uint8_t* leader) {
    __try {
        if (!IsA(leader, g_vtNavyLeader)) return true;
        if (g_rosterDomain >= 0 && OfficerCorpsWindow(picker)) {
            int d = LeaderDomain(leader);
            return d < 0 || RosterOf(d, 0) == g_rosterDomain;
        }
        if (!IsA(picker, g_vtNavyLeaderWindow)) return true;
        uint8_t* fleet = Lookup(picker + kPickerFleet);
        if (!IsA(fleet, g_vtFleet)) return true;
        return LeaderFits(fleet, leader);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}

bool __fastcall HookPickerFilter(uint8_t* picker, uint8_t* leader) {
    bool r = g_pickerFilterOrig(picker, leader);
    if (!r || g_off || !picker || !leader || !g_leaderDomains) return r;
    return PickerFitsSafe(picker, leader);
}

// Promoting a ship's captain to admiral (CUpgradeShipCaptainCommand, the ship's handle +0x28): the game
// makes a new admiral from the captain (FUN_14072f880(country), the navy leader maker, kCodeHireAdmiral)
// while the command runs; when the ship is of a domain (its hull's archetype), that admiral's character
// gets the domain's flag after the command (set as set_character_flag does; NOTES.md U27.7, U29). Every
// machine reads the same ship, so multiplayer gets the same admiral. (1.20 has no other way for the
// player to get an admiral.)
using Upgrade_t = void(__fastcall*)(uint8_t* cmd);
using MakeLeader_t = uint8_t*(__fastcall*)(void* a, void* b, void* c, void* d);
using SetFlag_t = void(__fastcall*)(void* flags, int token, short value, short days);
uint8_t* g_upgrade = nullptr;
Upgrade_t g_upgradeOrig = nullptr;
uint8_t* g_makeLeader = nullptr;
MakeLeader_t g_makeLeaderOrig = nullptr;
thread_local bool t_upgrading = false;
thread_local uint8_t* t_made = nullptr;

uint8_t* __fastcall HookMakeLeader(void* a, void* b, void* c, void* d) {
    uint8_t* r = g_makeLeaderOrig(a, b, c, d);
    if (t_upgrading && r) t_made = r;
    return r;
}

bool FlagAdmiralSafe(uint8_t* leader, int domain) {
    __try {
        uint8_t* character = LeaderCharacter(leader);
        int token = g_hooks.leaderFlag(domain);
        if (!character || token <= 0) {
            Layout("a promoted captain is not an admiral with a character");
            return false;
        }
        ((SetFlag_t)pFlagSet)(character + g_characterFlags, token, 1, 0);
        Log("ship_domains: a captain promoted from a ship of domain %d is its admiral", domain);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while marking a promoted admiral; ship domains are off for this session");
        return false;
    }
}

// The domain of the ship whose captain is promoted (the command's ship handle +0x28), 0 for none.
int UpgradeDomainSafe(uint8_t* cmd) {
    __try {
        uint8_t* ship = ShipOf(cmd + 0x28);
        int d = ship ? ShipDomain(ship) : 0;
        return d > 0 && g_hooks.leaderFlag(d) > 0 ? d : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while reading a promoted captain's ship; ship domains are off for this session");
        return 0;
    }
}

void __fastcall HookUpgrade(uint8_t* cmd) {
    int domain = 0;
    if (!g_off && cmd && g_leaderDomains) domain = UpgradeDomainSafe(cmd);
    t_upgrading = domain > 0;
    t_made = nullptr;
    g_upgradeOrig(cmd);
    uint8_t* made = t_made;
    t_upgrading = false;
    t_made = nullptr;
    if (made && domain && FlagAdmiralSafe(made, domain) && g_hooks.admiralJoined) g_hooks.admiralJoined(made, domain);
}

// The set-fleet-leader command (fleet +0x30, the admiral +0x28): refused as the setter would.
bool FleetLeaderCommandFits(const uint8_t* cmd) {
    if (!g_leaderDomains || !g_setLeaderOrig) return true;
    return LeaderFits(Lookup(cmd + 0x30), Lookup(cmd + 0x28));
}

// --- The domain whose map mode is on (plugin_ship_domains; NOTES.md U26.9) ---------------------------
std::atomic<int> g_mapModeDomain{0};

// --- Theaters of one domain ----------------------------------------------------------------------------
// A naval theater (CNavyTheaterGroup) holds fleets of one domain, and so its reserve (the fleets on no
// mission). A fleet without a theater goes to the country's first theater (FUN_1415b6f60(manager,
// fleet), from the country's fleet update and other places; kSigTheaterDefault): now to the first of
// its domain, else one made for it as the game makes the first. Each day, after the country's daily
// update (CCountry daily, kAnchorCountryDaily), fleets in a theater of another domain move to one of
// theirs (from before: a save; the map's start, whose fleets get their theater while still empty).
// The player's commands into a theater or its reserve check the domains.
using TheaterDefault_t = void(__fastcall*)(uint8_t* manager, uint8_t* fleet);
using TheaterNew_t = uint8_t*(__fastcall*)(uint8_t* manager);
using TheaterAdd_t = void(__fastcall*)(uint8_t* theater, uint8_t* fleet);
using CountryUpdate_t = void(__fastcall*)(uint8_t* country);
uint8_t* g_theaterDefault = nullptr;
TheaterDefault_t g_theaterDefaultOrig = nullptr;
TheaterNew_t g_theaterNew = nullptr;
TheaterAdd_t g_theaterAdd = nullptr;
uint8_t* g_countryDaily = nullptr;
void** g_vtTheater = nullptr;
uint32_t g_managerData = 0, g_managerCount = 0;  // the country's theaters (pointers)
uint32_t g_theaterFleets = 0, g_theaterFleetCount = 0;  // a theater's fleets (pointers)
uint32_t g_fleetTheater = 0;   // a fleet's theater
uint32_t g_countryTheaters = 0;  // the country's theater manager

// A theater's domain: its fleets' (-2 when they differ), -1 when none tells.
int TheaterDomain(uint8_t* theater, uint8_t* except = nullptr) {
    int n = Rd<int>(theater, g_theaterFleetCount);
    uint8_t** fleets = Rd<uint8_t**>(theater, g_theaterFleets);
    if (n < 0 || n > 100000 || (n && !fleets)) return -1;
    int domain = -1;
    for (int i = 0; i < n; ++i) {
        uint8_t* f = fleets[i];
        if (f == except || !IsA(f, g_vtFleet)) continue;
        int d = FleetDomain(f);
        if (d == -2) return -2;
        if (d < 0) continue;
        if (domain >= 0 && d != domain) return -2;
        domain = d;
    }
    return domain;
}

// The first theater of the domain (else an empty one); null if none (make: one is made).
uint8_t* TheaterFor(uint8_t* manager, int domain, bool make) {
    int n = Rd<int>(manager, g_managerCount);
    uint8_t** list = Rd<uint8_t**>(manager, g_managerData);
    if (n < 0 || n > 10000 || (n && !list)) return nullptr;
    uint8_t* empty = nullptr;
    for (int i = 0; i < n; ++i) {
        uint8_t* t = list[i];
        if (!IsA(t, g_vtTheater)) continue;
        int d = TheaterDomain(t);
        if (d == domain) return t;
        if (d == -1 && !empty) empty = t;
    }
    if (empty || !make) return empty;
    uint8_t* t = g_theaterNew(manager);
    if (t) Log("ship_domains: a theater made for the fleets of domain %d", domain);
    return IsA(t, g_vtTheater) ? t : nullptr;
}

bool TheaterDefaultSafe(uint8_t* manager, uint8_t* fleet) {
    __try {
        if (!IsA(fleet, g_vtFleet)) return false;
        int d = FleetDomain(fleet);
        if (d < 0) return false;
        uint8_t* t = TheaterFor(manager, d, true);
        if (!t) return false;
        g_theaterAdd(t, fleet);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while choosing a fleet's theater; ship domains are off for this session");
        return false;
    }
}

void __fastcall HookTheaterDefault(uint8_t* manager, uint8_t* fleet) {
    if (g_off || !manager || !fleet || !g_hooks.archetypeDomain || !TheaterDefaultSafe(manager, fleet))
        g_theaterDefaultOrig(manager, fleet);
}

// Fleets in a theater of another domain moved to one of theirs: the theater keeps its first fleet's
// domain (the first fleet with one).
void SortTheatersSafe(uint8_t* country) {
    __try {
        uint8_t* manager = Rd<uint8_t*>(country, g_countryTheaters);
        if (!manager) return;
        int n = Rd<int>(manager, g_managerCount);
        uint8_t** list = Rd<uint8_t**>(manager, g_managerData);
        if (n < 1 || n > 10000 || !list) return;
        uint8_t* moves[64];
        int domains[64], m = 0;
        for (int i = 0; i < n && m < 64; ++i) {
            uint8_t* t = list[i];
            if (!IsA(t, g_vtTheater)) continue;
            int k = Rd<int>(t, g_theaterFleetCount);
            uint8_t** fleets = Rd<uint8_t**>(t, g_theaterFleets);
            if (k < 2 || k > 100000 || !fleets) continue;
            int domain = -1;
            for (int j = 0; j < k && m < 64; ++j) {
                uint8_t* f = fleets[j];
                if (!IsA(f, g_vtFleet)) continue;
                int d = FleetDomain(f);
                if (d < 0) continue;
                if (domain < 0) domain = d;
                else if (d != domain) moves[m] = f, domains[m] = d, ++m;
            }
        }
        for (int i = 0; i < m; ++i) {
            uint8_t* t = TheaterFor(manager, domains[i], true);
            if (t && t != Rd<uint8_t*>(moves[i], g_fleetTheater)) g_theaterAdd(t, moves[i]);
        }
        if (m) Log("ship_domains: %d fleet(s) moved to a theater of their domain", m);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while sorting theaters; ship domains are off for this session");
    }
}

void CountryDailyListener(void* country) {
    if (!g_off && country && g_hooks.archetypeDomain && g_theaterFleets) SortTheatersSafe((uint8_t*)country);
}

// The naval outliner's theaters (FUN_14191e3a0, kSigOutlinerTheaters): one row per theater of the
// player with a fleet with ships, read from the theater manager's list. While it builds, the list
// holds only the theaters of the map mode's domain (the space mode: its domain; the naval mode: the
// navy's and theaters of none), so the other domain's rows are not made (no gaps); put back after.
using Outliner_t = void(__fastcall*)(void* view, void* a2, void* a3);
uint8_t* g_outliner = nullptr;
Outliner_t g_outlinerOrig = nullptr;

bool TheaterShown(uint8_t* t, int mode) {
    int d = TheaterDomain(t);
    return mode > 0 ? d == mode : d <= 0;
}

// The naval UI's selected theater (kSigTheaterSelect): the in-game UI's global, its selection
// (vtable +slot), FUN_140bc1ab0(selection, theater) (the theater's handle +8 at selection +0x44c).
using TheaterSelect_t = void(__fastcall*)(void* selection, void* theater);
using Selection_t = void*(__fastcall*)(void* ui);
void** g_uiGlobal = nullptr;
uint32_t g_selectionSlot = 0;
TheaterSelect_t g_theaterSelect = nullptr;
const uint32_t kSelectedTheater = 0x44c, kTheaterHandle = 8;

void SelectTheaterForMapModeSafe() {
    __try {
        void* ui = *g_uiGlobal;
        int tag = PlayerCountryTag();
        void* country = tag > 0 ? g_countryOfBases(&tag) : nullptr;
        uint8_t* manager = country ? Rd<uint8_t*>(country, g_countryTheaters) : nullptr;
        if (!ui || !manager) return;
        uint8_t* selection = (uint8_t*)((Selection_t)(*(void***)ui)[g_selectionSlot / 8])(ui);
        if (!selection) return;
        int n = Rd<int>(manager, g_managerCount);
        uint8_t** list = Rd<uint8_t**>(manager, g_managerData);
        if (n < 1 || n > 256 || !list) return;
        int mode = MapModeDomain();
        uint64_t shown = Rd<uint64_t>(selection, kSelectedTheater);
        uint8_t* first = nullptr;
        for (int i = 0; i < n; ++i) {
            uint8_t* t = list[i];
            if (!IsA(t, g_vtTheater) || !TheaterShown(t, mode)) continue;
            if (shown && Rd<uint64_t>(t, kTheaterHandle) == shown) return;  // the shown one is of the mode
            if (!first) first = t;
        }
        if (first) g_theaterSelect(selection, first);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while selecting a theater; ship domains are off for this session");
    }
}

void __fastcall HookOutliner(void* view, void* a2, void* a3) {
    uint8_t* manager = nullptr;
    uint8_t* saved = nullptr;
    int savedCount = 0;
    uint8_t* shown[256];
    if (!g_off && g_theaterFleets && g_hooks.archetypeDomain) {
        __try {
            int tag = PlayerCountryTag();
            void* country = tag > 0 ? g_countryOfBases(&tag) : nullptr;
            manager = country ? Rd<uint8_t*>(country, g_countryTheaters) : nullptr;
            if (manager) {
                saved = Rd<uint8_t*>(manager, g_managerData);
                savedCount = Rd<int>(manager, g_managerCount);
                int mode = MapModeDomain(), n = 0;
                if (savedCount < 1 || savedCount > 256 || !saved) {
                    manager = nullptr;
                } else {
                    for (int i = 0; i < savedCount; ++i) {
                        uint8_t* t = ((uint8_t**)saved)[i];
                        if (!IsA(t, g_vtTheater) || TheaterShown(t, mode)) shown[n++] = t;
                    }
                    if (n == savedCount) {
                        manager = nullptr;  // nothing to leave out
                    } else {
                        Wr<uint8_t*>(manager, g_managerData, (uint8_t*)shown);
                        Wr<int>(manager, g_managerCount, n);
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            if (manager && saved) {
                Wr<uint8_t*>(manager, g_managerData, saved);
                Wr<int>(manager, g_managerCount, savedCount);
            }
            manager = nullptr;
            g_off = true;
            Log("ERROR: ship_domains: fault while filtering the outliner's theaters; ship domains are off for this session");
        }
    }
    g_outlinerOrig(view, a2, a3);
    if (manager) {
        Wr<uint8_t*>(manager, g_managerData, saved);
        Wr<int>(manager, g_managerCount, savedCount);
    }
}

// The Navy Overview's rows (kSigNavyOverviewFleets): the country's task forces collected for it (the
// fleet list HookFleetList hooks, 13 callers: only the overview's call, known by its return address)
// keep those of the map mode's domain (the space mode: its task forces; otherwise the navy's and those
// of none).

void FilterOverviewSafe(uint8_t* out) {
    __try {
        int n = Rd<int>(out, 0xc);
        uint8_t** data = Rd<uint8_t**>(out, 0);
        if (n < 1 || n > 100000 || !data) return;
        int mode = MapModeDomain(), k = 0;
        for (int i = 0; i < n; ++i) {
            uint8_t* f = data[i];
            int d = IsA(f, g_vtTaskForce) ? TaskForceDomain(f) : IsA(f, g_vtFleet) ? FleetDomain(f) : -1;
            bool shown = d == -1 || d == -2 || (mode > 0 ? d == mode : d == 0);
            if (shown) data[k++] = f;
        }
        Wr<int>(out, 0xc, k);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while filtering the Navy Overview; ship domains are off for this session");
    }
}

// The domain of what a command moves: fleets (handles), task forces (handles, minus 0x10), ships
// (handles); -2 when they differ, -1 when nothing tells.
int MovedDomain(const uint8_t* cmd, size_t fleetsAt, size_t tfsAt, size_t shipsAt) {
    int domain = -1;
    auto add = [&](int d) {
        if (d == -2 || (d >= 0 && domain >= 0 && d != domain)) domain = -2;
        else if (d >= 0 && domain != -2) domain = d;
    };
    for (size_t at : {fleetsAt, tfsAt, shipsAt}) {
        if (!at) continue;
        int n = Rd<int>(cmd, at + 0xc);
        const uint8_t* arr = Rd<const uint8_t*>(cmd, at);
        if (n < 1 || n > 10000 || !arr) continue;
        for (int i = 0; i < n; ++i) {
            const uint8_t* h = arr + (size_t)i * 8;
            if (at == fleetsAt) {
                uint8_t* f = Lookup(h);
                if (IsA(f, g_vtFleet)) add(FleetDomain(f));
            } else if (at == tfsAt) {
                uint8_t* tf = TaskForceOf(h);
                if (IsA(tf, g_vtTaskForce)) add(TaskForceDomain(tf));
            } else if (uint8_t* ship = ShipOf(h)) {
                add(ShipDomain(ship));
            }
        }
    }
    return domain;
}

// Into an existing theater (handle +0x30; the new-theater flag +0x2c makes one): its fleets' domain.
bool TheaterTargetFits(const uint8_t* cmd) {
    if (!g_vtTheater || !g_theaterFleets || Rd<uint8_t>(cmd, 0x2c)) return true;
    uint8_t* t = Lookup(cmd + 0x30);
    if (!IsA(t, g_vtTheater)) return true;
    int moved = MovedDomain(cmd, 0x38, 0x50, 0);
    int there = TheaterDomain(t);
    return moved == -2 ? false : (moved < 0 || there < 0 || moved == there);
}

// Into a theater's reserve (CSetAsReserveFleetCommand: fleet +0x28, task forces +0x30, ships +0x48,
// theater +0x60): the theater's domain.
bool ReserveFits(const uint8_t* cmd) {
    if (!g_vtTheater || !g_theaterFleets) return true;
    uint8_t* t = Lookup(cmd + 0x60);
    if (!IsA(t, g_vtTheater)) return true;
    int moved = -1;
    if (uint8_t* f = Lookup(cmd + 0x28)) moved = IsA(f, g_vtFleet) ? FleetDomain(f) : -1;
    int rest = MovedDomain(cmd, 0, 0x30, 0x48);
    if (rest == -2 || (rest >= 0 && moved >= 0 && rest != moved)) return false;
    if (moved < 0) moved = rest;
    int there = TheaterDomain(t, Lookup(cmd + 0x28));
    return moved == -2 ? false : (moved < 0 || there < 0 || moved == there);
}


using RegionTooltip_t = uint64_t(__fastcall*)(void* kind, void* out, void* region, uint64_t flag);
using RegionText_t = uint64_t(__fastcall*)(void* dominance, void* out, void* a3, void* a4);
uint8_t* g_provinceTooltip = nullptr;
uint32_t g_regionDominance = 0;  // CStrategicRegion -> its CNavalRegionDominance
uint8_t* g_regionText[2] = {nullptr, nullptr};  // a zone's dominance text, its minimum line
RegionText_t g_regionTextOrig[2] = {nullptr, nullptr};
RegionTooltip_t g_provinceTooltipOrig = nullptr;
using ViewTooltip_t = uint64_t(__fastcall*)(void* view, void* element, void* out);
uint8_t* g_viewTooltip = nullptr;
ViewTooltip_t g_viewTooltipOrig = nullptr;
uint32_t g_viewRegion = 0;  // the sea zone window -> its CStrategicRegion
using Assign_t = void*(__fastcall*)(void* str, const char* text, size_t length);
Assign_t g_assign = nullptr;  // the engine's std::string assign
// The window's static tooltips (its .gui, as the game reads it): element name -> key.
const wchar_t kZoneWindowGui[] = L"interface/naval_strategic_region_view.gui";
std::mutex g_staticLock;
std::vector<std::pair<std::string, std::string>> g_staticTips;
// Per domain and key: the localised text of KEY_<domain> (null: none), read once.
std::vector<std::pair<std::pair<int, std::string>, const EngineString*>> g_staticTexts;
thread_local int t_waterDomain = 0;  // while a tooltip of a zone of a domain's waters is written

int RegionDomainSafe(const void* regionOrDominance) {
    __try {
        return g_hooks.regionDomain(regionOrDominance);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// The zone's tooltip (a CStrategicRegion; pointers not in the plugin's table have no domain).
uint64_t __fastcall HookProvinceTooltip(void* kind, void* out, void* region, uint64_t flag) {
    int saved = t_waterDomain;
    t_waterDomain = g_off || !region ? 0 : RegionDomainSafe(region);
    uint64_t r = g_provinceTooltipOrig(kind, out, region, flag);
    t_waterDomain = saved;
    return r;
}

// The sea zone window's tooltips: its region's domain while they are written.
int ViewDomainSafe(void* view) {
    __try {
        void* region = Rd<void*>(view, g_viewRegion);
        return region ? g_hooks.regionDomain(region) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void CollectStaticTips(const std::vector<ScriptTree::Node>& nodes, std::vector<std::pair<std::string, std::string>>* out) {
    for (const ScriptTree::Node& n : nodes) {
        if (!n.block) continue;
        const ScriptTree::Node *name = nullptr, *tip = nullptr;
        for (const ScriptTree::Node& c : n.children) {
            if (c.block) continue;
            if (ScriptTree::EqualsNoCase(c.key, "name")) name = &c;
            else if (ScriptTree::EqualsNoCase(c.key, "pdx_tooltip")) tip = &c;
        }
        if (name && tip && !name->value.empty() && !tip->value.empty()) out->push_back({name->value, tip->value});
        CollectStaticTips(n.children, out);
    }
}

// Observes the window's .gui (each copy the game reads; the last one is the one in use).
std::string ReadZoneWindowGui(const std::string& original) {
    std::vector<ScriptTree::Node> nodes;
    std::string error;
    int line = 0;
    std::vector<std::pair<std::string, std::string>> tips;
    if (ScriptTree::Parse(original, &nodes, &error, &line)) CollectStaticTips(nodes, &tips);
    std::lock_guard<std::mutex> lock(g_staticLock);
    g_staticTips.swap(tips);
    return "";
}

// An element's name (element +0x60 -> +0x28), copied; false if unreadable.
bool ElementName(void* element, char* out, size_t cap) {
    __try {
        void* type = Rd<void*>(element, 0x60);
        const char* name = type ? Rd<const char*>(type, 0x28) : nullptr;
        if (!name) return false;
        size_t i = 0;
        for (; i + 1 < cap && name[i]; ++i) out[i] = name[i];
        out[i] = 0;
        return i > 0 && i + 1 < cap;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The static tooltip key of an element of the window (by its name in the .gui), empty if none.
std::string StaticKey(void* element) {
    char name[128];
    if (!ElementName(element, name, sizeof(name))) return std::string();
    std::lock_guard<std::mutex> lock(g_staticLock);
    for (const auto& t : g_staticTips)
        if (t.first == name) return t.second;
    return std::string();
}

// A domain's text for a static tooltip key (KEY_<domain>), null if the mod defines none.
const EngineString* StaticText(int domain, const char* key) {
    {
        std::lock_guard<std::mutex> lock(g_staticLock);
        for (const auto& x : g_staticTexts)
            if (x.first.first == domain && x.first.second == key) return x.second;
    }
    const char* alt = g_hooks.waterKey(domain, key);
    const EngineString* text = alt ? LocalizeKey(alt) : nullptr;  // read once, kept (LocalizeKey's own rule)
    std::lock_guard<std::mutex> lock(g_staticLock);
    g_staticTexts.push_back({{domain, key}, text});
    return text;
}

uint64_t __fastcall HookViewTooltip(void* view, void* element, void* out) {
    int saved = t_waterDomain, d = 0;
    if (!g_off && view) {
        d = ViewDomainSafe(view);
        if (d > 0) t_waterDomain = d;
    }
    uint64_t r = g_viewTooltipOrig(view, element, out);
    t_waterDomain = saved;
    // A static tooltip (the window leaves it to the widget): the domain's own text if the mod has one.
    if (d > 0 && !(r & 0xff) && g_assign && element && out) {
        std::string key = StaticKey(element);
        const EngineString* text = key.empty() ? nullptr : StaticText(d, key.c_str());
        if (text) {
            g_assign(out, text->c_str(), (size_t)text->size);
            return (r & ~(uint64_t)0xff) | 1;
        }
    }
    return r;
}

// A zone's dominance lines, wherever written (a CNavalRegionDominance).
template <int W>
uint64_t __fastcall HookRegionText(void* dominance, void* out, void* a3, void* a4) {
    int saved = t_waterDomain;
    if (!g_off && dominance) {
        int d = RegionDomainSafe(dominance);
        if (d > 0) t_waterDomain = d;
    }
    uint64_t r = g_regionTextOrig[W](dominance, out, a3, a4);
    t_waterDomain = saved;
    return r;
}

const char* WaterKeyFilter(const char* key) {
    int d = t_waterDomain;
    return d > 0 && !g_off ? g_hooks.waterKey(d, key) : nullptr;
}

// --- The commands: refused when they would put two domains together --------------------------------

uint8_t* ShipOf(const uint8_t* h) {
    uint8_t* p = Lookup(h);
    return IsA(p, g_vtShip) ? p : nullptr;
}

// Ships (an array of handles) into a task force: the ships' domain against the task force's (or, if
// it has no ships, its fleet's).
bool ShipsFit(const uint8_t* cmd, size_t arrayAt, size_t countAt, size_t tfAt) {
    uint8_t* tf = TaskForceOf(cmd + tfAt);
    if (!tf) return true;  // a new task force (a split)
    if (!IsA(tf, g_vtTaskForce)) {
        Layout("a move-ships command's task force is not a task force");
        return true;
    }
    int n = Rd<int>(cmd, countAt);
    const uint8_t* arr = Rd<const uint8_t*>(cmd, arrayAt);
    if (n < 1 || n > 10000 || !arr) return true;
    int ships = -1;
    for (int i = 0; i < n; ++i) {
        uint8_t* ship = ShipOf(arr + (size_t)i * 8);
        if (!ship) {
            Layout("a move-ships command's ship is not a ship");
            return true;
        }
        int d = ShipDomain(ship);
        if (d < 0) return true;
        if (ships >= 0 && d != ships) return false;
        ships = d;
    }
    int there = TaskForceDomain(tf);
    if (there == -1) {
        uint8_t* fleet = Rd<uint8_t*>(tf, 0x340);  // the task force's fleet (as its base lookup reads it)
        there = IsA(fleet, g_vtFleet) ? FleetDomain(fleet) : -1;
    }
    return there < 0 ? there != -2 : there == ships;
}

// Task forces (handles at arrayAt, count at countAt) of one domain, and of the fleet's if one is given
// (none: a new fleet).
bool TaskForceListFits(const uint8_t* cmd, uint8_t* fleet, size_t arrayAt, size_t countAt, const char* what) {
    int domain = fleet ? FleetDomain(fleet) : -1;
    if (domain == -2) domain = -1;  // already mixed (from before): no worse
    int n = Rd<int>(cmd, countAt);
    const uint8_t* arr = Rd<const uint8_t*>(cmd, arrayAt);
    if (n < 1 || n > 10000 || !arr) return true;
    for (int i = 0; i < n; ++i) {
        uint8_t* tf = TaskForceOf(arr + (size_t)i * 8);
        if (!tf) continue;
        if (!IsA(tf, g_vtTaskForce)) {
            Layout(what);
            return true;
        }
        int d = TaskForceDomain(tf);
        if (d == -2) return false;
        if (d < 0) continue;
        if (domain >= 0 && d != domain) return false;
        domain = d;
    }
    return true;
}

// Task forces into a fleet (fleet handle +0x28; empty: a new fleet), task force handles +0x30 / +0x3c.
bool TaskForcesFit(const uint8_t* cmd) {
    uint8_t* fleet = Lookup(cmd + 0x28);
    if (fleet && !IsA(fleet, g_vtFleet)) {
        Layout("a set-fleet command's fleet is not a fleet");
        return true;
    }
    return TaskForceListFits(cmd, fleet, 0x30, 0x3c, "a set-fleet command's task force is not a task force");
}

bool BaseFits(const uint8_t* cmd) {
    uint8_t* fleet = Lookup(cmd + 0x28);
    if (!IsA(fleet, g_vtFleet)) {
        if (fleet) Layout("a home-base command's fleet is not a fleet");
        return true;
    }
    int domain = FleetDomain(fleet);
    int province = Rd<int>(cmd, 0x30);
    if (domain < 0 || province <= 0 || province >= ProvinceCount()) return true;
    return ProvinceDomainOf(province) == domain;
}

bool DeployTargetFits(const uint8_t* cmd) {
    uint8_t* line = Lookup(cmd + 0x28);
    if (!IsA(line, NavalLineVtable())) return true;  // not a naval line (a refit line has its own command)
    const void* design = Rd<const void*>(line, LineEquipmentOffset());
    if (!design) return true;
    int want = ShipDesignDomain(design);
    if (uint8_t* tf = TaskForceOf(cmd + 0x30)) {
        if (!IsA(tf, g_vtTaskForce)) {
            Layout("a deployment target command's task force is not a task force");
            return true;
        }
        int d = TaskForceDomain(tf);
        if (d == -1) {
            uint8_t* fleet = Rd<uint8_t*>(tf, 0x340);
            d = IsA(fleet, g_vtFleet) ? FleetDomain(fleet) : -1;
        }
        return d < 0 ? d != -2 : d == want;
    }
    int province = Rd<int>(cmd, 0x40);
    if (province > 0 && province < ProvinceCount()) return ProvinceDomainOf(province) == want;
    return true;  // a theater, or the default: the delivery picks a base of the domain
}

// The fleet window's reorganisation (drag and drop): the fleet (+0x48) and its new task forces, each
// an entry of 0x80 (+0x30, count +0x3c) with its ship handles (+0x58, count +0x64): one domain only.
bool ReorganizeFits(const uint8_t* cmd) {
    int n = Rd<int>(cmd, 0x3c);
    const uint8_t* entries = Rd<const uint8_t*>(cmd, 0x30);
    if (n < 1 || n > 1000 || !entries) return true;
    int domain = -1;
    uint8_t* fleet = Lookup(cmd + 0x48);
    if (IsA(fleet, g_vtFleet)) {
        int d = FleetDomain(fleet);
        if (d >= 0) domain = d;
    }
    for (int i = 0; i < n; ++i) {
        const uint8_t* e = entries + (size_t)i * 0x80;
        int m = Rd<int>(e, 0x64);
        const uint8_t* ships = Rd<const uint8_t*>(e, 0x58);
        if (m < 0 || m > 10000 || (m > 0 && !ships)) {
            Layout("a reorganize command's entries are not as analysed");
            return true;
        }
        for (int j = 0; j < m; ++j) {
            if (EmptyHandle(ships + (size_t)j * 8)) continue;
            uint8_t* ship = ShipOf(ships + (size_t)j * 8);
            if (!ship) {
                Layout("a reorganize command's ship is not a ship");
                return true;
            }
            int d = ShipDomain(ship);
            if (d < 0) return true;
            if (domain >= 0 && d != domain) return false;
            domain = d;
        }
    }
    return true;
}

// A new fleet from selected task forces (handles +0x38, count +0x44) and ships (+0x50, count +0x5c):
// all of one domain.
bool CreateFleetFits(const uint8_t* cmd) {
    int domain = -1;
    int n = Rd<int>(cmd, 0x44);
    const uint8_t* arr = Rd<const uint8_t*>(cmd, 0x38);
    if (n < 0 || n > 10000 || (n > 0 && !arr)) return true;
    for (int i = 0; i < n; ++i) {
        uint8_t* tf = TaskForceOf(arr + (size_t)i * 8);
        if (!tf) continue;
        if (!IsA(tf, g_vtTaskForce)) {
            Layout("a create-fleet command's task force is not a task force");
            return true;
        }
        int d = TaskForceDomain(tf);
        if (d == -2) return false;
        if (d < 0) continue;
        if (domain >= 0 && d != domain) return false;
        domain = d;
    }
    n = Rd<int>(cmd, 0x5c);
    arr = Rd<const uint8_t*>(cmd, 0x50);
    if (n < 0 || n > 10000 || (n > 0 && !arr)) return true;
    for (int i = 0; i < n; ++i) {
        if (EmptyHandle(arr + (size_t)i * 8)) continue;
        uint8_t* ship = ShipOf(arr + (size_t)i * 8);
        if (!ship) {
            Layout("a create-fleet command's ship is not a ship");
            return true;
        }
        int d = ShipDomain(ship);
        if (d < 0) return true;
        if (domain >= 0 && d != domain) return false;
        domain = d;
    }
    return true;
}

// The domain of a deployment target command's line (for the game's own check of a base), -1 unknown.
int DeployCommandDomain(const uint8_t* cmd) {
    uint8_t* line = Lookup(cmd + 0x28);
    if (!IsA(line, NavalLineVtable())) return -1;
    const void* design = Rd<const void*>(line, LineEquipmentOffset());
    return design ? ShipDesignDomain(design) : -1;
}

int DeployCommandDomainSafe(const uint8_t* cmd) {
    __try {
        return DeployCommandDomain(cmd);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

bool DeployAirWingFits(const uint8_t* cmd);
bool TheaterTargetFits(const uint8_t* cmd);
bool ReserveFits(const uint8_t* cmd);
bool FleetLeaderCommandFits(const uint8_t* cmd);

bool FitsSafe(int which, const uint8_t* cmd) {
    __try {
        switch (which) {
            case kMoveShips:
            case kDetachMerge: return ShipsFit(cmd, 0x28, 0x34, 0x40);
            case kSetFleet: return TaskForcesFit(cmd);
            case kSetFleetBase: return BaseFits(cmd);
            case kSetDeployTarget: return DeployTargetFits(cmd);
            case kReorganize: return ReorganizeFits(cmd);
            case kCreateFleet: return CreateFleetFits(cmd);
            case kMergeNavies: return TaskForceListFits(cmd, nullptr, 0x28, 0x34, "a merge command's task force is not a task force");
            // Into a theater: whole fleets (+0x38) as they are; task forces (+0x50 / +0x5c) into a new fleet.
            case kTheaterFleet: return TaskForceListFits(cmd, nullptr, 0x50, 0x5c, "a theater command's task force is not a task force") &&
                                       TheaterTargetFits(cmd);
            case kSetReserve: return ReserveFits(cmd);
            case kSetFleetLeader: return FleetLeaderCommandFits(cmd);
            case kDeployAirWing: return DeployAirWingFits(cmd);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: ship_domains: fault while checking a naval command; ship domains are off for this session");
        return true;
    }
}

template <int W>
uint64_t __fastcall HookCanExec(void* cmd, void* a2, void* a3, void* a4) {
    int context = -1;
    if constexpr (W == kSetDeployTarget) {
        // The game's own check of a naval base target: a base of the line's domain counts as usable.
        if (g_canUseOrig && !g_off && g_hooks.archetypeDomain) context = DeployCommandDomainSafe((const uint8_t*)cmd);
    }
    int saved = t_listDomain;
    if (context >= 0) t_listDomain = context;
    uint64_t r = g_canExecOrig[W](cmd, a2, a3, a4);
    t_listDomain = saved;
    if (!(r & 0xff) || g_off || !g_hooks.archetypeDomain || !g_hooks.provinceDomain) return r;
    if (FitsSafe(W, (const uint8_t*)cmd)) return r;
    if (g_hooks.refused) g_hooks.refused(W);
    return r & ~(uint64_t)0xff;
}

void* const kCanExecDetours[kCmdCount] = {(void*)&HookCanExec<0>, (void*)&HookCanExec<1>, (void*)&HookCanExec<2>,
                                          (void*)&HookCanExec<3>, (void*)&HookCanExec<4>, (void*)&HookCanExec<5>,
                                          (void*)&HookCanExec<6>, (void*)&HookCanExec<7>,
                                          (void*)&HookCanExec<8>, (void*)&HookCanExec<9>,
                                          (void*)&HookCanExec<10>, (void*)&HookCanExec<11>};

bool Fail(const char* why) {
    Log("ship_domains: %s; ship domains unavailable", why);
    return false;
}

bool ResolveAll() {
    if (!HaveProduction() || !HaveProvinceData() || !LineEquipmentOffset() || !NavalLineVtable())
        return Fail("needs production_data's designs and naval lines and the province data");
    uint8_t* br = SigFindUnique("ship_deploy_branch", kSigShipDeployBranch);
    if (!br) return Fail("where built ships go was not found");
    DWORD64 base = 0;
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry((DWORD64)br, &base, nullptr);
    if (!f || (f->UnwindData & 1) || ((Rd<uint8_t>((void*)base, f->UnwindData) >> 3) & 4)) return Fail("the deploy function's start is unknown");
    g_deploy = (uint8_t*)(base + f->BeginAddress);
    if (br - g_deploy > 0x400) return Fail("the deploy function's start is too far from its ship branch");
    g_countryOf = (CountryOf_t)SigFollowRel32(br + kSigShipDeployCountry);
    g_stockpileDisp = Rd<uint32_t>(br, kSigShipDeployStockpileDisp);
    g_stockpile = (Stockpile_t)SigFollowRel32(br + kSigShipDeployStockpileAdd);
    g_handle = (Handle_t)SigFollowRel32(br + kSigShipDeployHandle);
    g_tfBase = (TfBase_t)SigFollowRel32(br + kSigShipDeployTfBase);
    uint8_t* def = SigFollowRel32(br + kSigShipDeployDefault);
    if (!SigMatchAt(def, kCodeShipDefaultBase)) return Fail("the default naval base has an unexpected shape");
    g_defaultBase = (DefaultBase_t)def;
    g_countryOfBases = (CountryOf_t)SigFollowRel32(def + kCodeShipBaseCountry);
    g_bases = (Bases_t)SigFollowRel32(def + kCodeShipBaseList);
    g_canUse = (CanUse_t)SigFollowRel32(def + kCodeShipBaseCanUse);
    uint8_t* look = SigFindUnique("ship_base_by_province", kSigShipBaseByProvince);
    if (!look || (Bases_t)SigFollowRel32(look + kSigShipBaseManager) != g_bases)
        return Fail("the naval base lookup by province was not found, or reads another base manager");
    g_baseLookup = (BaseLookup_t)SigFollowRel32(look + kSigShipBaseLookup);
    uint8_t* access = SigFindUnique("ship_base_access", kSigShipBaseAccess);
    if (!access || (CountryOf_t)SigFollowRel32(access + kSigShipBaseAccessCountry) != g_countryOfBases)
        return Fail("the naval base access test was not found, or reads countries another way");
    g_access = (Access_t)SigFollowRel32(access + kSigShipBaseAccessCall);
    uint8_t* areaOf = SigFollowRel32(access + kSigShipBaseAccessArea);
    if (g_stockpileDisp < 0x100 || g_stockpileDisp > 0x10000) return Fail("the country's stockpile field is out of range");
    size_t n = 0;
    void** cont = FindVtableByRtti(".?AVCIsOnContinentTrigger@@", &n);
    uint8_t* read = cont && n > 22 ? SigFindIn((uint8_t*)cont[22], 0x200, kCodeContinentRead) : nullptr;
    if (!read) return Fail("the continent trigger's province read was not found");
    g_continentDisp = Rd<uint32_t>(read, kCodeContinentDisp);
    g_continentDb = (ContinentDb_t)SigFollowRel32(read + kCodeContinentDb);
    g_continentLookup = (ContinentLookup_t)SigFollowRel32(read + kCodeContinentLookup);
    // The deploy target list (optional: without it the list shows everything, the commands still refuse).
    if (uint8_t* list = SigFindUnique("ship_deploy_list", kSigShipDeployList)) {
        DWORD64 lb = 0;
        PRUNTIME_FUNCTION lf = RtlLookupFunctionEntry((DWORD64)list, &lb, nullptr);
        uint8_t* builder = lf && !(lf->UnwindData & 1) && !((Rd<uint8_t>((void*)lb, lf->UnwindData) >> 3) & 4)
                               ? (uint8_t*)(lb + lf->BeginAddress) : nullptr;
        uint8_t* adder = SigFollowRel32(list + kSigShipDeployListFleets);
        uint8_t* call = SigFindIn(adder, 0x100, kCodeShipFleetListCall);
        uint8_t* fleets = call ? SigFollowRel32(call + 8) : nullptr;
        uint8_t* tfCall = fleets && SigMatchAt(fleets, kCodeShipFleetList) ? SigFindIn(fleets, 0x80, kCodeShipFleetTaskForces) : nullptr;
        uint8_t* tfList = tfCall ? SigFollowRel32(tfCall + 3) : nullptr;
        if (builder && list - builder < 0x400 && tfList && SigMatchAt(tfList, kCodeFleetTaskForceList) &&
            Rd<uint32_t>(tfList, 3) == kFleetTaskForces && SigFollowRel32(list + kSigShipDeployListArea) == areaOf) {
            g_builder = builder, g_fleetList = fleets;
            g_viewGui = Rd<uint32_t>(list, kSigShipDeployListView);
            g_guiObject = Rd<uint32_t>(list, kSigShipDeployListLine);
            // The base entries (optional: without them a domain's bases are not offered).
            uint8_t* mk = SigFindIn(builder, 0x1000, kCodeShipListEntryNew);
            uint8_t* set = mk ? SigFindIn(mk, 0x200, kCodeShipListEntrySet) : nullptr;
            uint8_t* small = set ? SigFindIn(set, 0x200, kCodeShipListSortSmall) : nullptr;
            uint8_t* large = small ? SigFindIn(small, 0x200, kCodeShipListSortLarge) : nullptr;
            if (mk && set && small && large && Rd<uint32_t>(set, kCodeShipListEntryData) + 0xc == Rd<uint32_t>(mk, kCodeShipListEntryCount)) {
                g_poolData = Rd<uint32_t>(set, kCodeShipListEntryData);
                g_poolCount = Rd<uint32_t>(mk, kCodeShipListEntryCount);
                g_entrySize = Rd<uint32_t>(mk, kCodeShipListEntrySize);
                g_entryNew = (EntryNew_t)SigFollowRel32(mk + kCodeShipListEntryAlloc);
                g_entryCtor = (EntryCtor_t)SigFollowRel32(mk + kCodeShipListEntryCtor);
                g_entrySet = (EntrySet_t)SigFollowRel32(set + kCodeShipListEntrySetCall);
                g_sort[0] = SigFollowRel32(small + kCodeShipListSortSmallCall);
                g_sort[1] = SigFollowRel32(large + kCodeShipListSortLargeCall);
            } else {
                Log("ship_domains: the deploy target list's base entries are not as analysed; a domain's bases are not offered");
            }
            g_vtDeployment = FindVtableByRtti(".?AVCNavalDeployment@@", &n);
        } else {
            Log("ship_domains: the deploy target list is not as analysed; it shows every target (the commands still refuse)");
        }
    }
    g_vtShip = FindVtableByRtti(".?AVCShip@@", &n);
    g_vtTaskForce = FindVtableByRtti(".?AVCTaskForce@@", &n);
    g_vtFleet = FindVtableByRtti(".?AVCFleet@@", &n);
    if (!g_vtShip || !g_vtTaskForce || !g_vtFleet) return Fail("CShip, CTaskForce or CFleet not found");
    for (int i = 0; i < kCmdCount; ++i) {
        void** vt = FindVtableByRtti(kCmdClass[i], &n);
        g_canExec[i] = vt && n > 9 ? (uint8_t*)vt[9] : nullptr;
        if (!g_canExec[i]) return Fail("a naval command's can-execute was not found");
        if (i == kTheaterFleet && !SigMatchAt(g_canExec[i], kCodeTheaterFleetCanExec))
            return Fail("the theater command's can-execute does not read its task forces as analysed");
        for (int j = 0; j < i; ++j)
            if (g_canExec[j] == g_canExec[i]) return Fail("two naval commands share their can-execute");
    }
    return true;
}

}  // namespace

void ResolveShipDomains() {
    if (!ResolveAll()) {
        g_deploy = nullptr;
        return;
    }
    Log("ship_domains: deploy %s, default base %s, stockpile +0x%x, state continent +0x%x -> +0x%x; can-execute %s / %s / %s / %s / %s",
        DescribeAddress(g_deploy).c_str(), DescribeAddress((void*)g_defaultBase).c_str(), g_stockpileDisp, (unsigned)kStateDefinition,
        g_continentDisp, DescribeAddress(g_canExec[0]).c_str(), DescribeAddress(g_canExec[1]).c_str(),
        DescribeAddress(g_canExec[2]).c_str(), DescribeAddress(g_canExec[3]).c_str(), DescribeAddress(g_canExec[4]).c_str());
}

bool HaveShipDomains() { return g_deploy != nullptr; }

void* NavyLeaderScopeSetter() { return g_scopeSetLeader; }

void SetMapModeDomain(int domain) { g_mapModeDomain.store(domain); }
void SelectTheaterForMapMode() {
    if (!g_off && g_uiGlobal && g_theaterSelect && g_theaterFleets && g_hooks.archetypeDomain) SelectTheaterForMapModeSafe();
}
int MapModeDomain() { return g_mapModeDomain.load(); }

bool HookShipDomains(const ShipDomainHooks& hooks) {
    if (!g_deploy) return false;
    g_hooks = hooks;
    bool ok = HookQueue(g_deploy, (void*)&HookDeploy, (void**)&g_deployOrig, "ship_domains_deploy");
    for (int i = 0; ok && i < kCmdCount; ++i)
        ok = HookQueue(g_canExec[i], kCanExecDetours[i], (void**)&g_canExecOrig[i], kCmdClass[i]);
    if (ok && g_builder && g_fleetList && g_vtDeployment) {
        bool list = HookQueue(g_builder, (void*)&HookBuilder, (void**)&g_builderOrig, "ship_domains_deploy_list") &&
                    HookQueue(g_fleetList, (void*)&HookFleetList, (void**)&g_fleetListOrig, "ship_domains_fleet_list") &&
                    HookQueue((void*)g_canUse, (void*)&HookCanUse, (void**)&g_canUseOrig, "ship_domains_base_use");
        if (!list) {
            HookUnqueue(g_builder), HookUnqueue(g_fleetList), HookUnqueue((void*)g_canUse);
            Log("ship_domains: the deploy target list could not be hooked; it shows every target");
        } else if (g_sort[0] && g_sort[1] && g_sort[0] != g_sort[1] && g_entrySize >= 0x100 && g_entrySize < 0x10000) {
            if (!HookQueue(g_sort[0], (void*)&HookSort<0>, (void**)&g_sortOrig[0], "ship_domains_list_sort_small") ||
                !HookQueue(g_sort[1], (void*)&HookSort<1>, (void**)&g_sortOrig[1], "ship_domains_list_sort_large")) {
                HookUnqueue(g_sort[0]), HookUnqueue(g_sort[1]);
                g_sort[0] = g_sort[1] = nullptr;
                Log("ship_domains: the deploy target list's sort could not be hooked; a domain's bases are not offered");
            }
        }
    }
    // Air wings at air bases of their domain (optional: without it planes go anywhere).
    if (ok) {
        size_t vn = 0;
        g_vtAirWing = FindVtableByRtti(".?AVCAirWing@@", &vn);
        g_vtAirBase = FindVtableByRtti(".?AVCAirBase@@", &vn);
        g_vtVariant = FindVtableByRtti(".?AVCEquipmentVariant@@", &vn);
        g_vtState = FindVtableByRtti(".?AVCState@@", &vn);
        uint8_t* mu = SigFindUnique("air_wing_may_use_base", kSigAirWingMayUseBase);
        if (!mu || !g_vtAirWing || !g_vtAirBase || !g_vtVariant || !g_vtState) {
            Log("ship_domains: the air wings' base check is not as analysed; planes are not kept to their domain");
        } else if (HookQueue(mu, (void*)&HookMayUseBase, (void**)&g_mayUseBaseOrig, "ship_domains_air_base")) {
            g_mayUseBase = mu;
            // Wing types' domains by their need (optional: without it deploying by wing type is not
            // checked, and the quick-deploy check goes by the entry's equipment type).
            uint8_t* nt = SigFindUnique("sub_unit_needs_type", kSigSubUnitNeedsType);
            uint8_t* lk = nt ? SigFollowRel32(nt + kSigSubUnitNeedsTypeLookup) : nullptr;
            if (nt && lk && SigMatchAt(lk, kCodeSubUnitNeedLookup)) {
                g_needsType = nt;
                g_needLookup = lk;
            } else {
                Log("ship_domains: a wing type's need is not as analysed; deploying by wing type is not kept to its domain");
            }
            // The quick-deploy buttons (optional: without it a base offers planes it then refuses).
            uint8_t* qd = SigFindUnique("air_quick_deploy_fits", kSigAirQuickDeployFits);
            if (!qd || !HookQueue(qd, (void*)&HookQuickDeployFits, (void**)&g_quickDeployOrig, "ship_domains_quick_deploy")) {
                Log("ship_domains: the quick-deploy check could not be hooked; bases offer planes of another domain (deploying them is refused)");
            } else if (HaveElementVisibility()) {
                // Their entries and buttons hidden (optional: without it they show disabled).
                uint8_t* eu = SigFindUnique("quick_deploy_entry_update", kSigQuickDeployEntryUpdate);
                uint8_t* bu = SigFindUnique("quick_deploy_button_update", kSigQuickDeployButtonUpdate);
                if (eu && Rd<uint8_t>(eu, kSigQuickDeployEntryBase) == 0x58 && Rd<uint8_t>(eu, kSigQuickDeployEntryType) == 0x50 &&
                    HookQueue(eu, (void*)&HookEntryUpdate, (void**)&g_entryUpdateOrig, "ship_domains_quick_deploy_entry"))
                    g_entryType = Rd<uint8_t>(eu, kSigQuickDeployEntryType);
                else
                    Log("ship_domains: the plane type list's entry update is not as analysed; its entries of another domain show disabled");
                if (bu && SigFollowRel32(bu + kSigQuickDeployButtonFits) == qd &&
                    HookQueue(bu, (void*)&HookButtonUpdate, (void**)&g_buttonUpdateOrig, "ship_domains_quick_deploy_button")) {
                    g_buttonType = Rd<uint8_t>(bu, kSigQuickDeployButtonType);
                    g_buttonBase = Rd<uint8_t>(bu, kSigQuickDeployButtonBase);
                } else {
                    Log("ship_domains: the quick-deploy button update is not as analysed; buttons of another domain show disabled");
                }
            }
        }
    }
    // A task force's nearest base (optional: without it an automated space fleet may get a base at sea).
    if (ok) {
        uint8_t* nb = SigFindUnique("ship_nearest_base", kSigShipNearestBase);
        bool calls = false;
        for (uint8_t* q = nb; q && q < nb + 0x300 && !calls; ++q)
            calls = *q == 0xE8 && SigFollowRel32(q) == (uint8_t*)g_canUse;
        if (!nb || !calls) {
            Log("ship_domains: the task force's nearest base is not as analysed; automated space fleets may get a base at sea");
        } else if (HookQueue(nb, (void*)&HookNearestBase, (void**)&g_nearestBaseOrig, "ship_domains_nearest_base")) {
            g_nearestBase = nb, g_nearestTag = Rd<uint32_t>(nb, kSigShipNearestBaseTag);
            // And the fleet's home base itself (needs the country's tag at the task force).
            uint8_t* sh = SigFindUnique("fleet_set_home_base", kSigFleetSetHomeBase);
            if (!sh || !SigFindIn(sh, 0x300, kCodeFleetSetHomeBaseStore) || kFleetBase != 0xd8) {
                Log("ship_domains: the fleet's home base setter is not as analysed; a space fleet may get a base at sea");
            } else if (HookQueue(sh, (void*)&HookSetHomeBase, (void**)&g_setHomeOrig, "ship_domains_fleet_home_base")) {
                g_setHome = sh;
            }
        }
    }
    // The tooltip's text for a domain's waters (optional: without it the game's text stays).
    if (ok && hooks.regionDomain && hooks.waterKey) {
        uint8_t* lea = AnchorFindLea("province_tooltip_convoy", kAnchorProvinceTooltipConvoy);
        DWORD64 base = 0;
        PRUNTIME_FUNCTION f = lea ? RtlLookupFunctionEntry((DWORD64)lea, &base, nullptr) : nullptr;
        uint8_t* start = f && !(f->UnwindData & 1) && !((Rd<uint8_t>((void*)base, f->UnwindData) >> 3) & 4)
                             ? (uint8_t*)(base + f->BeginAddress) : nullptr;
        if (!start || !SigMatchAt(start, kCodeProvinceTooltipStart)) {
            Log("ship_domains: the map's sea zone tooltip is not as analysed; a domain's waters keep the game's text");
        } else if (!HookQueue(start, (void*)&HookProvinceTooltip, (void**)&g_provinceTooltipOrig, "ship_domains_province_tooltip")) {
            Log("ship_domains: the map's sea zone tooltip could not be hooked; a domain's waters keep the game's text");
        } else if (!AddLocalizeKeyFilter(&WaterKeyFilter)) {
            HookUnqueue(start);
            Log("ship_domains: the localisation filter could not be added; a domain's waters keep the game's text");
        } else {
            g_provinceTooltip = start;
            // The zone's dominance lines, also where other tooltips write them (optional).
            uint8_t* at = SigFindIn(start, 0x4000, kCodeTooltipRegionDominance);
            uint32_t disp = at ? Rd<uint32_t>(at, kCodeTooltipRegionDisp) : 0;
            uint8_t* text = at ? SigFollowRel32(at + kCodeTooltipRegionDominanceCall) : nullptr;
            uint8_t* minimum = at ? SigFollowRel32(at + kCodeTooltipRegionMinimumCall) : nullptr;
            if (!at || disp < 0x10 || disp > 0x1000 || !text || !minimum || text == minimum) {
                Log("ship_domains: a sea zone's dominance lines are not as analysed; they keep the game's text over other tooltips");
            } else if (!HookQueue(text, (void*)&HookRegionText<0>, (void**)&g_regionTextOrig[0], "ship_domains_zone_dominance") ||
                       !HookQueue(minimum, (void*)&HookRegionText<1>, (void**)&g_regionTextOrig[1], "ship_domains_zone_minimum")) {
                HookUnqueue(text), HookUnqueue(minimum);
                Log("ship_domains: a sea zone's dominance lines could not be hooked; they keep the game's text over other tooltips");
            } else {
                g_regionDominance = disp, g_regionText[0] = text, g_regionText[1] = minimum;
            }
            // The sea zone window's own tooltips (optional).
            uint8_t* view = SigFindUnique("naval_region_view_tooltip", kSigNavalRegionViewTooltip);
            uint32_t vdisp = view ? Rd<uint32_t>(view, kSigNavalRegionViewRegion) : 0;
            if (!view || vdisp < 0x100 || vdisp > 0x10000) {
                Log("ship_domains: the sea zone window's tooltips are not as analysed; they keep the game's text");
            } else if (!HookQueue(view, (void*)&HookViewTooltip, (void**)&g_viewTooltipOrig, "ship_domains_zone_window_tooltip")) {
                Log("ship_domains: the sea zone window's tooltips could not be hooked; they keep the game's text");
            } else {
                g_viewTooltip = view, g_viewRegion = vdisp;
                // Its static tooltips too (optional: without them the widget's text stays).
                uint8_t* as = SigFindIn(view, 0x200, kCodeNavalRegionViewAssign);
                if (as && register_file_patch(kZoneWindowGui, &ReadZoneWindowGui))
                    g_assign = (Assign_t)SigFollowRel32(as + kCodeNavalRegionViewAssignCall);
                else
                    Log("ship_domains: the sea zone window's static tooltips keep the game's text");
            }
        }
    }
    // Admirals of a domain (optional: only for domains with a leader flag).
    if (ok && hooks.leaderFlag) {
        for (int d = 1; d <= 15; ++d) g_leaderDomains += hooks.leaderFlag(d) != 0 ? 1 : 0;
        size_t vn = 0;
        void** vt = FindVtableByRtti(".?AVCCharacterFlagTrigger@@", &vn);
        uint8_t* ev = vt && vn > kCharacterFlagEvalSlot ? (uint8_t*)vt[kCharacterFlagEvalSlot] : nullptr;
        uint8_t* get = ev && SigMatchAt(ev, kCodeCharacterFlagEval) ? SigFollowRel32(ev + kCodeCharacterFlagEvalFlags) : nullptr;
        uint8_t* look = get ? SigFollowRel32(ev + kCodeCharacterFlagEvalLookup) : nullptr;
        uint8_t* sc = get ? SigFollowRel32(ev + kCodeCharacterFlagEvalScope) : nullptr;
        // every_navy_leader's scope setter: a thunk to the function storing the leader's character handle.
        void** ve = FindVtableByRtti(".?AVCEveryNavyLeaderEffect@@", &vn);
        uint8_t* thunk = ve && vn > kEveryNavyLeaderScopeSlot ? (uint8_t*)ve[kEveryNavyLeaderScopeSlot] : nullptr;
        uint8_t* setter = thunk && SigMatchAt(thunk, kCodeNavyLeaderScopeThunk) ? SigFollowRel32(thunk + kCodeNavyLeaderScopeThunkJump) : nullptr;
        uint8_t* store = setter ? SigFindIn(setter, 0x120, kCodeNavyLeaderCharacter) : nullptr;
        g_vtNavyLeader = FindVtableByRtti(".?AVCNavyLeader@@", &vn);
        g_vtCharacter = FindVtableByRtti(".?AVCCharacter@@", &vn);
        uint8_t* set = SigFindUnique("fleet_set_leader", kSigFleetSetLeader);
        if (!g_leaderDomains) {
            // no domain marks its admirals: nothing to keep apart
        } else if (!get || !look || !sc || !store || !g_vtNavyLeader || !g_vtCharacter || !SigMatchAt(get, kCodeCharacterFlags) ||
                   !SigMatchAt(look, kCodeFlagLookup) || !SigMatchAt(sc, kCodeScopeCharacter) || !set || Rd<uint32_t>(get, 3) > 0x1000 ||
                   Rd<uint32_t>(store, 3) > 0x4000) {
            g_leaderDomains = 0;
            Log("ship_domains: the admirals' character flags or the fleet's admiral are not as analysed; any admiral commands any fleet");
        } else if (HookQueue(set, (void*)&HookSetLeader, (void**)&g_setLeaderOrig, "ship_domains_fleet_leader")) {
            g_setLeader = set;
            g_characterFlags = Rd<uint32_t>(get, 3);
            g_flagLookup = (FlagLookup_t)look;
            g_scopeCharacter = (ScopeCharacter_t)sc;
            g_scopeSetLeader = setter;
            // Promoting a captain in a domain's map mode (optional).
            void** vu = FindVtableByRtti(".?AVCUpgradeShipCaptainCommand@@", &vn);
            uint8_t* ue = vu && vn > kUpgradeExecuteSlot ? (uint8_t*)vu[kUpgradeExecuteSlot] : nullptr;
            void** vh = FindVtableByRtti(".?AVCCreateUnitLeaderCommand@@", &vn);
            uint8_t* he = vh && vn > kUpgradeExecuteSlot ? (uint8_t*)vh[kUpgradeExecuteSlot] : nullptr;
            uint8_t* hc = he ? SigFindIn(he, 0x100, kCodeHireAdmiral) : nullptr;
            uint8_t* mk = hc ? SigFollowRel32(hc + kCodeHireAdmiralMake) : nullptr;
            if (ue && mk && pFlagSet && SigMatchAt(ue, kCodeUpgradeCaptain) &&
                HookQueue(mk, (void*)&HookMakeLeader, (void**)&g_makeLeaderOrig, "ship_domains_make_admiral") &&
                HookQueue(ue, (void*)&HookUpgrade, (void**)&g_upgradeOrig, "ship_domains_promote_captain")) {
                g_upgrade = ue, g_makeLeader = mk;
            } else {
                if (g_makeLeaderOrig) HookUnqueue(mk);
                Log("ship_domains: promoting a captain is not as analysed; captains promoted in a domain's map mode are the navy's");
            }
            uint8_t* pf = SigFindUnique("leader_picker_filter", kSigLeaderPickerFilter);
            g_vtNavyLeaderWindow = FindVtableByRtti(".?AVCNavyLeaderWindow@@", &vn);
            if (pf && g_vtNavyLeaderWindow && HookQueue(pf, (void*)&HookPickerFilter, (void**)&g_pickerFilterOrig, "ship_domains_leader_picker"))
                g_pickerFilter = pf;
            else
                Log("ship_domains: the fleet commander picker's filter is not as analysed; it lists every admiral");
            g_leaderCharacter = Rd<uint32_t>(store, 3);
            Log("ship_domains: admirals: character handle +0x%x, its flags +0x%x, fleet admiral +0x%x", g_leaderCharacter,
                g_characterFlags, Rd<uint32_t>(set, kSigFleetSetLeaderField));
        } else {
            g_leaderDomains = 0;
        }
    }
    bool rosters = false;
    for (int d = 1; d < 16 && hooks.rosterButton; ++d) rosters = rosters || hooks.rosterButton(d, 0) || hooks.rosterButton(d, 1);
    if (ok && rosters) {
        // The Officer Corps' admirals and captains by domain (optional; NOTES.md U29).
        size_t vn = 0;
        uint8_t* setup = SigFindUnique("officer_corps_setup", kSigOfficerCorpsSetup);
        uint8_t* click = SigFindUnique("button_click", kSigButtonClick);
        uint8_t* fb = setup ? SigFindIn(setup, 0x1000, kCodeOfficerCorpsFindButton) : nullptr;
        uint8_t* sw = setup ? SigFindIn(setup, 0x1000, kCodeOfficerCorpsSubWindows) : nullptr;
        void** vc = FindVtableByRtti(".?AVCShipCaptainWindow@@", &vn);
        size_t cn = vn;
        uint8_t* list = vc && vn > kCaptainListSlot ? (uint8_t*)vc[kCaptainListSlot] : nullptr;
        uint8_t* entry = list && SigMatchAt(list, kCodeCaptainListStart) ? SigFindIn(list, 0x200, kCodeCaptainListEntry) : nullptr;
        g_vtOfficerCorps = FindVtableByRtti(".?AVCCountryArmyOfficerCorpView@@", &vn);
        size_t an = 0;
        g_vtCaptainWindow = vc;
        g_vtAdmiralWindow = FindVtableByRtti(".?AVCNavyLeaderWindow@@", &an);
        bool open = cn > kRosterWindowIsOpenSlot && an > kRosterWindowIsOpenSlot && g_vtAdmiralWindow &&
                    SigMatchAt((uint8_t*)vc[kRosterWindowIsOpenSlot], kCodeRosterWindowIsOpen) &&
                    SigMatchAt((uint8_t*)g_vtAdmiralWindow[kRosterWindowIsOpenSlot], kCodeRosterWindowIsOpen);
        if (!setup || !click || !fb || !sw || !entry || !g_vtOfficerCorps || !open || Rd<uint32_t>(sw, kCodeOfficerCorpsSubWindowsDisp) > 0x8000 ||
            entry[kCodeCaptainListEntryOffset] > 0x80) {
            Log("ship_domains: the Officer Corps' rosters are not as analysed; they list every admiral and ship");
        } else {
            g_ocRoot = (OcRoot_t)SigFollowRel32(setup + kSigOfficerCorpsRootCall);
            g_ocFindWindow = (FindIn_t)SigFollowRel32(setup + kSigOfficerCorpsFindWindowCall);
            g_ocFindButton = (FindIn_t)SigFollowRel32(fb + kCodeOfficerCorpsFindButtonCall);
            g_ocWindows = Rd<uint32_t>(sw, kCodeOfficerCorpsSubWindowsDisp);
            g_captainEntry = entry[kCodeCaptainListEntryOffset];
            bool hooked = HookQueue(setup, (void*)&HookOfficerCorpsSetup, (void**)&g_ocSetupOrig, "ship_domains_officer_corps");
            hooked = hooked && HookQueue(click, (void*)&HookButtonClick, (void**)&g_buttonClickOrig, "ship_domains_roster_click");
            hooked = hooked && HookQueue(list, (void*)&HookCaptainList, (void**)&g_captainListOrig, "ship_domains_captain_list");
            if (!hooked) {
                HookUnqueue(setup), HookUnqueue(click), HookUnqueue(list);
                Log("ship_domains: the Officer Corps' roster hooks could not be queued; they list every admiral and ship");
            } else {
                g_ocSetup = setup, g_buttonClick = click, g_captainList = list;
                Log("ship_domains: Officer Corps rosters: setup %s, button click %s, captain list %s, windows +0x%x, captain entry +0x%x",
                    SigDescribe(setup).c_str(), SigDescribe(click).c_str(), SigDescribe(list).c_str(), g_ocWindows, g_captainEntry);
            }
        }
    }
    if (ok) {
        size_t vn = 0;
        g_vtTheater = FindVtableByRtti(".?AVCNavyTheaterGroup@@", &vn);
        uint8_t* def = SigFindUnique("theater_default", kSigTheaterDefault);
        uint8_t* add = def ? SigFollowRel32(def + kSigTheaterDefaultAdd) : nullptr;
        uint8_t* site = SigFindUnique("country_fleet_update", kSigCountryFleetUpdate);
        uint8_t* get = add ? SigFollowRel32(add + kSigTheaterAddGetter) : nullptr;
        uint8_t* lea = AnchorFindLea("country.daily", kAnchorCountryDaily);
        DWORD64 ub = 0;
        PRUNTIME_FUNCTION uf = lea ? RtlLookupFunctionEntry((DWORD64)lea, &ub, nullptr) : nullptr;
        bool shapes = def && add && get && g_vtTheater && SigMatchAt(add, kCodeTheaterAdd) && SigMatchAt(get, kCodeFleetTheater) &&
                      SigFollowRel32(def + kSigTheaterDefaultAdd2) == add && site && SigFollowRel32(site + kSigCountryFleetUpdateCall) == def &&
                      uf && !(uf->UnwindData & 1) && !((Rd<uint8_t>((void*)ub, uf->UnwindData) >> 3) & 4) &&
                      lea - (uint8_t*)(ub + uf->BeginAddress) < 0x100;
        if (!shapes) {
            Log("ship_domains: theaters are not as analysed; a theater may hold fleets of both domains");
        } else {
            g_theaterNew = (TheaterNew_t)SigFollowRel32(def + kSigTheaterDefaultNew);
            g_theaterAdd = (TheaterAdd_t)add;
            g_managerCount = Rd<uint8_t>(def, kSigTheaterDefaultCount);
            g_managerData = Rd<uint8_t>(def, kSigTheaterDefaultData);
            g_theaterFleetCount = Rd<uint8_t>(add, kCodeTheaterAddCount);
            g_theaterFleets = Rd<uint8_t>(add, kCodeTheaterAddData);
            g_fleetTheater = Rd<uint32_t>(get, 3);
            g_countryTheaters = Rd<uint32_t>(site, kSigCountryFleetUpdateManager);
            g_countryDaily = (uint8_t*)(ub + uf->BeginAddress);
            Log("ship_domains: theaters: manager +0x%x (list +0x%x / +0x%x), theater fleets +0x%x / +0x%x, fleet theater +0x%x",
                g_countryTheaters, g_managerData, g_managerCount, g_theaterFleets, g_theaterFleetCount, g_fleetTheater);
            // The theater the naval UI shows, by the map mode (optional).
            uint8_t* ts = SigFindUnique("theater_select", kSigTheaterSelect);
            uint8_t* tf = ts ? SigFollowRel32(ts + kSigTheaterSelectCall) : nullptr;
            if (ts && tf && SigMatchAt(tf, kCodeTheaterSelect) && Rd<uint32_t>(ts, kSigTheaterSelectSlot) < 0x800) {
                g_uiGlobal = (void**)(ts + kSigTheaterSelectGlobal + 4 + Rd<int32_t>(ts, kSigTheaterSelectGlobal));
                g_selectionSlot = Rd<uint32_t>(ts, kSigTheaterSelectSlot);
                g_theaterSelect = (TheaterSelect_t)tf;
            } else {
                Log("ship_domains: the naval UI's theater selection is not as analysed; a map mode keeps the shown theater");
            }
            // The Navy Overview's fleets by the map mode (optional: without it it lists every fleet).
            uint8_t* nov = SigFindUnique("navy_overview_fleets", kSigNavyOverviewFleets);
            uint8_t* cf = nov ? SigFollowRel32(nov + kSigNavyOverviewFleetsCall) : nullptr;
            if (nov && cf && g_fleetList && cf == g_fleetList) {
                g_overviewReturn = nov + kSigNavyOverviewFleetsCall + 5;
            } else {
                Log("ship_domains: the Navy Overview's fleet list is not as analysed; it lists every fleet");
            }
            // The outliner's theaters by the map mode (optional: without it every theater is listed).
            uint8_t* os = SigFindUnique("outliner_theaters", kSigOutlinerTheaters);
            DWORD64 ob = 0;
            PRUNTIME_FUNCTION of = os ? RtlLookupFunctionEntry((DWORD64)os, &ob, nullptr) : nullptr;
            uint8_t* getter = os ? SigFollowRel32(os + kSigOutlinerTheatersList) : nullptr;
            if (os && of && !(of->UnwindData & 1) && !((Rd<uint8_t>((void*)ob, of->UnwindData) >> 3) & 4) && getter &&
                SigMatchAt(getter, kCodeTheaterListGetter) && Rd<uint8_t>(getter, 3) == g_managerData &&
                Rd<uint32_t>(os, kSigOutlinerTheatersManager) == g_countryTheaters &&
                HookQueue((uint8_t*)(ob + of->BeginAddress), (void*)&HookOutliner, (void**)&g_outlinerOrig, "ship_domains_outliner"))
                g_outliner = (uint8_t*)(ob + of->BeginAddress);
            else
                Log("ship_domains: the outliner's theaters are not as analysed; it lists every theater");
            if (!HookQueue(def, (void*)&HookTheaterDefault, (void**)&g_theaterDefaultOrig, "ship_domains_theater_default")) {
                g_theaterFleets = 0;
            } else {
                g_theaterDefault = def;
                if (!AddCountryDailyListener(g_countryDaily, &CountryDailyListener))
                    Log("ship_domains: the country's daily update could not be hooked; theaters mixed before stay mixed");
            }
        }
    }
    if (!ok) {
        HookUnqueue(g_deploy);
        for (int i = 0; i < kCmdCount; ++i)
            if (g_canExec[i]) HookUnqueue(g_canExec[i]);
        if (g_builder) HookUnqueue(g_builder);
        if (g_fleetList) HookUnqueue(g_fleetList);
        HookUnqueue((void*)g_canUse);
    }
    return ok;
}

const void* RegionDominanceObject(int regionId) {
    void* r = g_regionDominance ? RegionById(regionId) : nullptr;
    return r ? Rd<const void*>(r, g_regionDominance) : nullptr;
}

void* ContinentByToken(int token) {
    if (!g_continentLookup || token <= 0) return nullptr;
    void* db = g_continentDb();
    return db ? g_continentLookup(db, token) : nullptr;
}

void* StateContinent(int stateId) {
    void* state = g_continentDisp ? StateById(stateId) : nullptr;
    void* def = state ? Rd<void*>(state, kStateDefinition) : nullptr;  // as the continent trigger reads it
    return def ? Rd<void*>(def, g_continentDisp) : nullptr;
}

int ShipDesignDomain(const void* design) {
    if (!design || !g_hooks.archetypeDomain) return 0;
    const void* type = Rd<const void*>(design, EquipmentTypeOffset());
    if (!type) return 0;
    const void* arch = Rd<const void*>(type, TypeArchetypeOffset());
    return ArchetypeDomain(arch ? arch : type);
}

}  // namespace Engine
