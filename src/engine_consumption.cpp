// Engine access for equipment_consumption (NOTES.md Part Y). After each hourly tick, every division
// fighting in a land battle loses some of the equipment a mod lists. It runs where
// engine_on_actions fires its events: on the main thread, after the whole tick, at the same game
// hour on every machine. What one division loses depends on that division only, so the order they
// are visited in does not matter.
#include <windows.h>
#include <string.h>

#include <algorithm>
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

ConsumptionRule_t g_rule = nullptr;
ConsumptionFault_t g_onFault = nullptr;
const uint8_t* g_manager = nullptr;  // of the running game
bool g_off = false;                  // main thread only, as everything below
int g_logged = 0;

struct Fighter {
    void* unit;
    bool attacks;
};
std::vector<Fighter> g_fighters;
std::unordered_map<const void*, const Econs::Rule*> g_rules;  // archetype -> its rule or null, by first sight

// The rule for an archetype of a pool. Names are looked up once per archetype.
const Econs::Rule* RuleOf(const void* archetype) {
    auto it = g_rules.find(archetype);
    if (it != g_rules.end()) return it->second;
    const EngineString* s = (const EngineString*)((const uint8_t*)archetype + g_typeName);
    const Econs::Rule* r = s->size > 0 && s->size < 200 && s->cap >= s->size ? g_rule(s->c_str()) : nullptr;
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
        int64_t use = Econs::HourlyUse(rate, full, carried);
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

void HourPassed() {
    if (g_off || !g_rule || !g_manager) return;
    __try {
        ConsumeAll();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: equipment_consumption: fault in the hourly use; nothing more is used this session");
        g_onFault();
    }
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
}

bool HaveConsumption() {
    return g_poolAdd && g_typeName && g_vtManager && g_vtLand && g_vtSide && HaveHourlyTick() && HaveMilitaryCounts();
}

bool HookConsumption(ConsumptionRule_t rule, ConsumptionFault_t onFault) {
    g_rule = rule;
    g_onFault = onFault;
    return AfterHourlyTick(&HourPassed);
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
