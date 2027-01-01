// Battle plans: a country's orders, and the enemy's with what the local player knows of them, see
// engine.h (NOTES.md M19).
//
// The game answers this for naval invasions only, in its alert update (main thread): a walk over the
// player's enemies, their theatres, armies and orders. The hook sits there, so the walk below reads the
// same objects at a moment the game reads them itself. A fault in the loader's part is contained (SEH) and
// logged once; then the hook only passes through and no plans are known.
#include <stdint.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <set>
#include <vector>

#include "engine.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {
namespace {

struct SeenInvasionArray {
    struct Entry {
        void* province;
        int kind;
    }* data;
    int capacity, size;
};
using SeenInvasions_t = void(__fastcall*)(void* country, SeenInvasionArray* out);
using IsVisible_t = bool(__fastcall*)(void* unit);
uint8_t* g_seenFn = nullptr;
SeenInvasions_t g_seenOrig = nullptr;
IsVisible_t g_isVisible = nullptr;
bool g_hooked = false;

// Offsets, read from the game's code.
struct {
    uint32_t diplomacy, enemies, theatres, armies, groups, owner, orders, fallbacks, type, children, provinces, divisions, unitTransport;
    int32_t unitBase;
    uint32_t virtualLine, fallback, blitz, withdraw;
    uint32_t source;  // 0: not found
} g_o;

// EOrderInstanceType. Not read: 1, the advance arrow between two lines; 5, an area defense, whose
// province list is empty (garrisons in the enemy's own land).
enum { kOrderLine = 2, kOrderInvasion = 3, kOrderParadrop = 4 };

std::atomic<bool> g_wanted{false};
SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<EnemyPlan> g_plans;  // guarded by g_lock
unsigned g_version = 1;          // guarded by g_lock, never 0
std::atomic<bool> g_forget{false};
std::set<const void*> g_known;  // orders seen before, only in the hook (main thread)
bool g_faulted = false;         // only in the hook (main thread)

template <class T>
struct View {  // CPdxArray<T>: data, int capacity, int size
    T* data;
    int n;
};
template <class T>
View<T> ArrayAt(const void* object, uint32_t offset) {
    const uint8_t* p = (const uint8_t*)object + offset;
    View<T> v{*(T* const*)p, *(const int*)(p + 0xc)};
    if (!v.data || v.n < 0) v.n = 0;
    return v;
}
bool Flag(const void* object, uint32_t offset) { return *((const uint8_t*)object + offset) != 0; }

// A virtual line is the whole of a drawn line; its pieces are orders of their own and are read instead.
bool KindOf(const void* order, bool root, PlanKind* kind) {
    switch (*(const int*)((const uint8_t*)order + g_o.type)) {
        case kOrderInvasion: *kind = PlanKind::NavalInvasion; return true;
        case kOrderParadrop: *kind = PlanKind::Paradrop; return true;
        case kOrderLine:
            if (Flag(order, g_o.virtualLine) || Flag(order, g_o.withdraw)) return false;
            *kind = Flag(order, g_o.fallback) ? PlanKind::FallbackLine
                    : Flag(order, g_o.blitz)  ? PlanKind::Spearhead
                    : root                    ? PlanKind::FrontLine
                                              : PlanKind::OffensiveLine;
            return true;
        default: return false;
    }
}

// As the game's invasion alert, an invasion is known only by divisions that are aboard (their transport
// pointer is set); one that waits in port gives nothing away. Any other plan: by any division in view.
bool DivisionInView(const void* order, bool aboard) {
    View<uint8_t*> units = ArrayAt<uint8_t*>(order, g_o.divisions);
    for (int i = 0; i < units.n; ++i) {
        if (!units.data[i]) continue;
        uint8_t* unit = units.data[i] + g_o.unitBase;
        if ((!aboard || *(void**)(unit + g_o.unitTransport)) && g_isVisible(unit)) return true;
    }
    return false;
}

// Every army and army group in the country's theatres: f(army, owner tag). An owner can be another
// country, as a theatre can hold a neutral's or an ally's army.
template <class F>
void ForEachArmy(const void* country, F f) {
    View<uint8_t*> theatres = ArrayAt<uint8_t*>(country, g_o.theatres);
    for (int t = 0; t < theatres.n; ++t) {
        if (!theatres.data[t]) continue;
        for (uint32_t list : {g_o.armies, g_o.groups}) {
            View<uint8_t*> armies = ArrayAt<uint8_t*>(theatres.data[t], list);
            for (int k = 0; k < armies.n; ++k)
                if (armies.data[k]) f(armies.data[k], *(int*)(armies.data[k] + g_o.owner));
        }
    }
}
template <class F>
void VisitOrder(const void* order, bool root, int depth, F& f) {
    if (!order || depth > 64) return;
    PlanKind kind;
    if (KindOf(order, root, &kind)) f(order, kind);
    View<void*> next = ArrayAt<void*>(order, g_o.children);
    for (int i = 0; i < next.n; ++i) VisitOrder(next.data[i], false, depth + 1, f);
}
// Every order of an army that has a kind, with those that follow it: f(order, kind).
template <class F>
void ForEachOrder(const void* army, F f) {
    for (uint32_t roots : {g_o.orders, g_o.fallbacks}) {
        View<void*> orders = ArrayAt<void*>(army, roots);
        for (int i = 0; i < orders.n; ++i) VisitOrder(orders.data[i], true, 0, f);
    }
}

// Fills `known` (the orders seen, now or before) and `plans`. Changes nothing else, so a fault in here loses nothing.
void WalkPlans(void* player, const SeenInvasionArray* out, std::set<const void*>& known, std::vector<EnemyPlan>& plans) {
    std::vector<int> invaded;  // the provinces the game's own list has
    if (out && out->data)
        for (int i = 0; i < out->size; ++i) invaded.push_back(ProvinceIdOf(out->data[i].province));
    std::sort(invaded.begin(), invaded.end());
    const void* diplomacy = *(void**)((uint8_t*)player + g_o.diplomacy);
    View<int> enemies = diplomacy ? ArrayAt<int>(diplomacy, g_o.enemies) : View<int>{nullptr, 0};
    for (int e = 0; e < enemies.n; ++e) {
        void* country = CountryByTag(enemies.data[e]);
        if (!country) continue;
        ForEachArmy(country, [&](const void* army, int owner) {
            bool enemy = false;
            for (int i = 0; i < enemies.n && !enemy; ++i) enemy = IsSameCountry(owner, enemies.data[i]);
            if (!enemy) return;
            ForEachOrder(army, [&](const void* order, PlanKind kind) {
                EnemyPlan plan;
                plan.kind = kind;
                plan.country = owner;
                View<int> ids = ArrayAt<int>(order, g_o.provinces);
                plan.provinces.assign(ids.data, ids.data + ids.n);
                std::sort(plan.provinces.begin(), plan.provinces.end());
                plan.provinces.erase(std::unique(plan.provinces.begin(), plan.provinces.end()), plan.provinces.end());
                plan.seen = g_known.count(order) != 0 || DivisionInView(order, kind == PlanKind::NavalInvasion);
                if (!plan.seen && kind == PlanKind::NavalInvasion)
                    for (int id : plan.provinces)
                        if (std::binary_search(invaded.begin(), invaded.end(), id)) plan.seen = true;
                if (plan.seen) known.insert(order);
                if (!plan.provinces.empty()) plans.push_back(std::move(plan));
            });
        });
    }
}

// No C++ objects of its own: the walk needs unwinding, __try does not allow it.
bool WalkPlansContained(void* player, const SeenInvasionArray* out, std::set<const void*>& known, std::vector<EnemyPlan>& plans) {
    __try {
        WalkPlans(player, out, known, plans);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ReadPlans(void* player, const SeenInvasionArray* out) {
    if (g_forget.exchange(false)) g_known.clear();
    std::set<const void*> known;
    std::vector<EnemyPlan> plans;
    if (!WalkPlansContained(player, out, known, plans)) {
        g_faulted = true;
        Log("ERROR: enemy plans: fault while reading them (contained); enemy_plan finds none for the rest of this session");
        known.clear();
        plans.clear();
    }
    g_known.swap(known);  // an order that is gone is forgotten, so its address can be used again
    AcquireSRWLockExclusive(&g_lock);
    if (!(plans == g_plans)) {
        g_plans.swap(plans);
        if (++g_version == 0) g_version = 1;
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void __fastcall SeenInvasionsDetour(void* country, SeenInvasionArray* out) {
    g_seenOrig(country, out);
    if (country && !g_faulted && g_wanted.load(std::memory_order_relaxed)) ReadPlans(country, out);
}

uint32_t Disp(const uint8_t* at, size_t offset) {
    uint32_t v;
    memcpy(&v, at + offset, 4);
    return v;
}

}  // namespace

void ResolvePlans() {
    uint8_t* fn = SigFindUnique("seen_invasions", kSigSeenInvasions);
    uint8_t* enemies = SigFindUnique("plan_enemies", kSigPlanEnemies);
    uint8_t* theatres = SigFindUnique("plan_theatres", kSigPlanTheatres);
    uint8_t* armies = SigFindUnique("plan_armies", kSigPlanArmies);
    uint8_t* provinces = SigFindUnique("plan_provinces", kSigPlanProvinces);
    uint8_t* groups = SigFindUnique("plan_groups", kSigPlanGroups);
    uint8_t* orders = SigFindUnique("plan_orders", kSigPlanOrders);
    uint8_t* fallbacks = SigFindUnique("plan_fallbacks", kSigPlanFallbacks);
    uint8_t* children = SigFindUnique("plan_children", kSigPlanChildren);
    uint8_t* visible = SigFindUnique("plan_visible", kSigPlanVisible);
    uint8_t* flags = SigFindUnique("plan_line_flags", kSigPlanLineFlags);
    if (!fn || !enemies || !theatres || !armies || !provinces || !groups || !orders || !fallbacks || !children || !visible || !flags) return;
    // Arrays are read as data, capacity, size (+0xc): each data and count offset must say the same.
    g_o.diplomacy = Disp(enemies, kPlanDiplomacyDisp);
    g_o.enemies = Disp(enemies, kPlanEnemiesCountDisp) - 0xc;
    g_o.theatres = Disp(theatres, kPlanTheatresDataDisp);
    g_o.armies = Disp(armies, kPlanArmiesDataDisp);
    g_o.owner = armies[kPlanArmyOwnerImm];
    g_o.groups = Disp(groups, kPlanGroupsDataDisp);
    g_o.orders = Disp(orders, kPlanOrdersDataDisp);
    g_o.fallbacks = Disp(fallbacks, kPlanFallbacksCountDisp) - 0xc;
    g_o.type = orders[kPlanOrderTypeDisp];
    g_o.children = Disp(children, kPlanChildrenDataDisp);
    g_o.provinces = provinces[kPlanProvincesImm];
    g_o.divisions = Disp(visible, kPlanDivisionsDisp);
    g_o.unitBase = (int32_t)Disp(visible, kPlanUnitBaseDisp);
    g_o.unitTransport = Disp(visible, kPlanUnitTransportDisp);
    g_o.virtualLine = Disp(flags, kPlanVirtualDisp);
    g_o.fallback = Disp(flags, kPlanFallbackDisp);
    g_o.blitz = Disp(flags, kPlanBlitzDisp);
    g_o.withdraw = Disp(flags, kPlanWithdrawDisp);
    bool inside = true;
    for (uint8_t* p : {enemies, theatres, armies, provinces}) inside = inside && p > fn && p < fn + kSeenInvasionsSpan;
    bool arrays = Disp(theatres, kPlanTheatresCountDisp) == g_o.theatres + 0xc && Disp(armies, kPlanArmiesCountDisp) == g_o.armies + 0xc &&
                  Disp(groups, kPlanGroupsCountDisp) == g_o.groups + 0xc && Disp(orders, kPlanOrdersCountDisp) == g_o.orders + 0xc &&
                  Disp(fallbacks, kPlanByIdOrdersDataDisp) == g_o.orders && Disp(fallbacks, kPlanByIdOrdersCountDisp) == g_o.orders + 0xc &&
                  Disp(children, kPlanChildrenCountDisp) == g_o.children + 0xc;
    if (!inside || !arrays || !HaveProvinceIds()) {
        Log("ERROR: enemy plans: the game's order walk looks different (%d %d); enemy_plan finds none", inside, arrays);
        return;
    }
    g_isVisible = (IsVisible_t)SigRipTarget(visible + kPlanVisibleCall, 1, 5);
    g_seenFn = fn;
    // Only script's reading of the orders needs the start province; without it that is off.
    if (uint8_t* source = SigFindUnique("plan_source", kSigPlanSource)) {
        if (source[kPlanSourceTypeDisp] == g_o.type && Disp(source, kPlanSourceDivisionsDisp) == g_o.divisions + 0xc &&
            source[kPlanSourceProvincesDisp] == g_o.provinces + 0xc)
            g_o.source = Disp(source, kPlanSourceDisp);
        else
            Log("ERROR: battle orders: the game's paradrop code reads other fields; every_order_province is off");
    }
}

bool HaveBattleOrders() { return g_o.source != 0; }

std::vector<BattleOrder> BattleOrders(int tag) {
    std::vector<BattleOrder> out;
    const void* country = HaveBattleOrders() ? CountryByTag(tag) : nullptr;
    if (!country) return out;
    ForEachArmy(country, [&](const void* army, int owner) {
        if (!IsSameCountry(owner, tag)) return;
        ForEachOrder(army, [&](const void* order, PlanKind kind) {
            View<int> ids = ArrayAt<int>(order, g_o.provinces);
            BattleOrder o;
            o.kind = kind;
            for (int i = 0; i < ids.n; ++i)
                if (ids.data[i] > 0) o.provinces.push_back(ids.data[i]);
            if (o.provinces.empty()) return;
            if (kind == PlanKind::NavalInvasion || kind == PlanKind::Paradrop) o.source = *(const int*)((const uint8_t*)order + g_o.source);
            o.divisions = ArrayAt<void*>(order, g_o.divisions).n;
            out.push_back(std::move(o));
        });
    });
    return out;
}

bool HookEnemyPlans() {
    g_hooked = g_seenFn && HookQueue(g_seenFn, (void*)&SeenInvasionsDetour, (void**)&g_seenOrig, "seen_invasions");
    return g_hooked;
}

bool HaveEnemyPlans() { return g_hooked; }

void WantEnemyPlans(bool want) { g_wanted = want; }

bool EnemyPlans(unsigned* version, std::vector<EnemyPlan>* plans) {
    AcquireSRWLockShared(&g_lock);
    bool changed = *version != g_version;
    if (changed) {
        *version = g_version;
        *plans = g_plans;
    }
    ReleaseSRWLockShared(&g_lock);
    return changed;
}

void ForgetEnemyPlans() {
    g_wanted = false;
    g_forget = true;
    AcquireSRWLockExclusive(&g_lock);
    g_plans.clear();
    if (++g_version == 0) g_version = 1;
    ReleaseSRWLockExclusive(&g_lock);
}

}  // namespace Engine
