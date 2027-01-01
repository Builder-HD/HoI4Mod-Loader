// Engine access for continuous_research (NOTES.md Part Z). The game completes a research slot in
// one function: it raises the technology's level, runs on_research_complete and the rest of the
// completion, then empties the slot. For a technology a mod lists, the loader lets all of that run
// and then lowers the level again and puts the technology back into the same slot.
#include <windows.h>
#include <intrin.h>
#include <string.h>

#include <map>
#include <mutex>
#include <utility>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {

namespace {

// (country's technology status, slot, levels)
using Complete_t = void*(__fastcall*)(void*, void*, void*, void*);
using SetLevel_t = void(__fastcall*)(void* tech, int level);
// (slot, technology or null, notify, extra): what picking a technology in the research view does.
using Assign_t = void(__fastcall*)(void* slot, void* tech, char notify, char extra);

using Refresh_t = void(__fastcall*)(void* tech, char notify);

uint8_t* g_complete = nullptr;
Refresh_t g_refresh = nullptr;
int g_logged = 0;  // the first completions are logged
ResearchResets_t g_resets = nullptr;
// A technology's progress, as completion clears it: two values and a record of where it came from.
using ClearRecord_t = void(__fastcall*)(void* record);
ClearRecord_t g_clearRecord = nullptr;
uint32_t g_progress = 0, g_progress2 = 0, g_record = 0;
SetLevel_t g_setLevel = nullptr;
Assign_t g_assign = nullptr;
uint32_t g_slotTech = 0, g_level = 0, g_template = 0, g_slots = 0, g_slotCount = 0;
Complete_t g_origComplete = nullptr;
ResearchRepeats_t g_repeats = nullptr;
thread_local int g_depth = 0;
volatile LONG g_faulted = 0, g_threadLogged = 0;
ResearchFault_t g_onFault = nullptr;

template <typename T>
T Rd(const void* base, size_t offset) {
    T v;
    memcpy(&v, (const uint8_t*)base + offset, sizeof v);
    return v;
}

uint32_t g_name = 0;

// A technology template's name, or null. Not a token: the int at +8 is half of a vtable pointer.
// Call it inside __try.
const char* NameOf(const void* tmpl) {
    if (!tmpl) return nullptr;
    const EngineString* s = (const EngineString*)((const uint8_t*)tmpl + g_name);
    return s->size > 0 && s->size < 200 && s->cap >= s->size && s->cap < 4096 ? s->c_str() : nullptr;
}

// --- Rising cost (NOTES.md Part Z) ----------------------------------------------------------------
// A slower daily research speed is a higher cost. The multiplier is a country variable the mod
// names. It is read only where the game itself changes research (the daily progress, putting a
// technology into a slot): the read creates a missing variable, which every machine must then do
// alike. The research view takes what was read there.
struct NameView {
    const char* data;
    size_t size;
};
using VariableSlot_t = int64_t*(__fastcall*)(void* variables, const NameView* name, int64_t target);
using Daily_t = void*(__fastcall*)(void* slot, void* b, void* c, void* d);
using Speed_t = int64_t*(__fastcall*)(void* tech, int64_t* out, void* c, void* d);
using Days_t = uint64_t(__fastcall*)(void* tech, float ahead, float bonus, float bankedDays);

const int64_t kOne = 100000;  // the game's fixed point
uint8_t *g_daily = nullptr, *g_speed = nullptr, *g_days = nullptr;
VariableSlot_t g_variableSlot = nullptr;
uint32_t g_variables = 0, g_techStatus = 0, g_statusCountry = 0;
Daily_t g_origDaily = nullptr;
Speed_t g_origSpeed = nullptr;
Days_t g_origDays = nullptr;
ResearchCostVariable_t g_costVariable = nullptr;
thread_local int g_changing = 0;  // inside the daily progress or a slot assignment
std::mutex g_costLock;
std::map<const void*, int64_t> g_costs;  // a country's technology -> multiplier

void Fault(const char* where);

// The technology's status, and the variable that multiplies its cost.
bool CostTarget(const void* tech, void** status, const char** variable) {
    __try {
        const char* name = tech && g_costVariable ? NameOf(Rd<const void*>(tech, g_template)) : nullptr;
        if (!name) return false;
        *variable = g_costVariable(name);
        if (!*variable) return false;
        *status = Rd<void*>(tech, g_techStatus);
        return *status != nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading a research cost");
        return false;
    }
}

// The variable's value; unset or not positive counts as 1.
int64_t ReadCost(const void* status, const char* variable) {
    __try {
        void* country = Rd<void*>(status, g_statusCountry);
        void* variables = country ? Rd<void*>(country, g_variables) : nullptr;
        if (!variables) return kOne;
        NameView name{variable, strlen(variable)};
        const int64_t* value = g_variableSlot(variables, &name, 0);
        if (!value || *value <= 0) return kOne;
        return *value < kOne / 100 ? kOne / 100 : *value > kOne * 1000 ? kOne * 1000 : *value;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading a research cost");
        return kOne;
    }
}

int64_t* __fastcall SpeedDetour(void* tech, int64_t* out, void* c, void* d) {
    int64_t* r = g_origSpeed(tech, out, c, d);
    void* status = nullptr;
    const char* variable = nullptr;
    if (!g_changing || g_faulted || !r || !CostTarget(tech, &status, &variable)) return r;
    int64_t cost = ReadCost(status, variable);
    {
        std::lock_guard<std::mutex> guard(g_costLock);
        g_costs[tech] = cost;
    }
    if (*r > 0 && cost != kOne) {
        *r = *r * kOne / cost;
        if (*r < 1) *r = 1;
    }
    return r;
}

uint64_t __fastcall DaysDetour(void* tech, float ahead, float bonus, float bankedDays) {
    uint64_t days = g_origDays(tech, ahead, bonus, bankedDays);
    void* status = nullptr;
    const char* variable = nullptr;
    if (g_faulted || !CostTarget(tech, &status, &variable)) return days;
    std::lock_guard<std::mutex> guard(g_costLock);
    auto it = g_costs.find(tech);
    if (it == g_costs.end()) return days;
    uint64_t scaled = (days * (uint64_t)it->second + kOne - 1) / kOne;
    return scaled < 1 ? 1 : scaled;
}

void* __fastcall DailyDetour(void* slot, void* b, void* c, void* d) {
    ++g_changing;
    void* r = g_origDaily(slot, b, c, d);
    --g_changing;
    return r;
}

// Picking a technology turns banked days into progress, at the same speed.
using AssignFull_t = void(__fastcall*)(void* slot, void* tech, char notify, char extra);
AssignFull_t g_origAssign = nullptr;
bool LeavingToReset(const void* slot, const void* next, void** old) {
    __try {
        *old = Rd<void*>(slot, g_slotTech);
        if (!*old || *old == next || !g_resets || !g_clearRecord) return false;
        const char* name = NameOf(Rd<const void*>(*old, g_template));
        return name && g_resets(name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading a research slot");
        return false;
    }
}

void ResetProgress(void* tech) {
    __try {
        memset((uint8_t*)tech + g_progress, 0, 8);
        memset((uint8_t*)tech + g_progress2, 0, 8);
        g_clearRecord((uint8_t*)tech + g_record);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("resetting a research");
    }
}

void __fastcall AssignDetour(void* slot, void* tech, char notify, char extra) {
    void* old = nullptr;
    bool reset = !g_faulted && LeavingToReset(slot, tech, &old);
    ++g_changing;
    g_origAssign(slot, tech, notify, extra);
    --g_changing;
    // After the original, which first gives the slot back the banked days it had put in.
    if (reset) ResetProgress(old);
}

// --- The wide box in the research tree -----------------------------------------------------------
// The game gives a technology without equipment the small square. Only the tree builder may be told
// otherwise: the other callers read the first equipment type of a technology that is not "small".
using SmallBox_t = bool(__fastcall*)(const void* tech);
uint8_t *g_smallBox = nullptr, *g_treeReturn = nullptr;
SmallBox_t g_origSmallBox = nullptr;
ResearchWide_t g_wide = nullptr;

bool IsWide(const void* tech) {
    __try {
        const char* name = tech ? NameOf(Rd<const void*>(tech, g_template)) : nullptr;
        return name && g_wide(name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("choosing a research box");
        return false;
    }
}

bool __fastcall SmallBoxDetour(const void* tech) {
    const bool tree = _ReturnAddress() == g_treeReturn;
    bool isSmall = g_origSmallBox(tech);
    return isSmall && !(tree && !g_faulted && IsWide(tech));
}

void Fault(const char* where) {
    if (InterlockedExchange(&g_faulted, 1) != 0) return;
    Log("ERROR: continuous_research: fault while %s; research completes as in vanilla for the rest of this session", where);
    if (g_onFault) g_onFault(where);
}

// Queues all of these hooks or none.
struct HookItem {
    void* target;
    void* detour;
    void** original;
    const char* name;
};
template <size_t N>
bool QueueAll(const HookItem (&hooks)[N]) {
    for (size_t i = 0; i < N; ++i) {
        if (HookQueue(hooks[i].target, hooks[i].detour, hooks[i].original, hooks[i].name)) continue;
        for (size_t j = 0; j < i; ++j) HookUnqueue(hooks[j].target);
        return false;
    }
    return true;
}

// The technology in the slot if it starts over, and its level. False: nothing to do.
bool ReadSlot(const void* slot, void** tech, const char** name, int* level) {
    __try {
        *tech = Rd<void*>(slot, g_slotTech);
        if (!*tech) return false;
        *name = NameOf(Rd<const void*>(*tech, g_template));
        *level = Rd<int>(*tech, g_level);
        return *name && g_repeats(*name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("reading a research slot");
        return false;
    }
}

// Puts the completed technology back. The slot must still be the country's (the technology's own
// on_research_complete may have removed it) and still empty. log: this completion is one of the logged ones.
void Restart(void* status, void* slot, void* tech, int level, bool log) {
    __try {
        void* const* slots = Rd<void* const*>(status, g_slots);
        int count = Rd<int>(status, g_slotCount);
        bool listed = false;
        for (int i = 0; slots && i < count && i < 1000; ++i) listed = listed || slots[i] == slot;
        if (Rd<int>(tech, g_level) <= level) {
            if (log) Log("continuous_research: not restarted: the level did not rise (%d)", level);
            return;  // not completed (a mutually exclusive technology)
        }
        g_setLevel(tech, level);
        // The emptied slot cached "researched"; setting the level does not recompute it.
        g_refresh(tech, 1);
        // A technology that completes the moment it is assigned (no cost left) comes back here from
        // inside the assignment: stop after a few, leaving the slot empty.
        if (listed && !Rd<void*>(slot, g_slotTech) && g_depth < 4) {
            ++g_depth;
            g_assign(slot, tech, 1, 0);
            --g_depth;
        } else if (log) {
            Log("continuous_research: left out of its slot (slot listed %d, occupied %d, depth %d)", (int)listed,
                Rd<void*>(slot, g_slotTech) != nullptr, g_depth);
        }
        if (log)
            Log("continuous_research: after restart: level %d, in slot %d", Rd<int>(tech, g_level),
                Rd<void*>(slot, g_slotTech) == tech);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_depth = 0;
        Fault("restarting a research");
    }
}

void* __fastcall CompleteDetour(void* status, void* slot, void* levels, void* d) {
    if (!InterlockedExchange(&g_threadLogged, 1))
        Log("continuous_research: research completes on thread %lu (%s)", GetCurrentThreadId(),
            !MainThreadQueueAvailable() ? "main thread unknown: no frame hook"
            : IsMainThread()            ? "the main thread"
                                        : "NOT the main thread");
    void* tech = nullptr;
    const char* name = nullptr;
    int level = 0;
    bool repeat = !g_faulted && g_repeats && ReadSlot(slot, &tech, &name, &level);
    bool log = repeat && g_logged < 40;
    if (log) {
        ++g_logged;
        Log("continuous_research: completing %s (level %d, depth %d)", name, level, g_depth);
    }
    void* r = g_origComplete(status, slot, levels, d);
    if (repeat) Restart(status, slot, tech, level, log);
    return r;
}

}  // namespace

void ResolveContinuousResearch() {
    uint8_t* complete = SigFindUnique("research_complete", kSigResearchComplete);
    uint8_t* assign = SigFindUnique("research_assign", kSigResearchAssign);
    uint8_t* slots = SigFindUnique("research_slots", kSigResearchSlots);
    uint8_t* level = SigFindUnique("ev_tech_level", kSigEvTechLevel);
    uint8_t* refresh = SigFindUnique("research_refresh", kSigResearchRefresh);
    uint8_t* name = SigFindUnique("research_name", kSigResearchName);
    if (!complete || !assign || !slots || !level || !refresh || !name) return;
    if (SigFollowRel32(complete + kSigResearchCompleteLevelCall) != level ||
        SigFollowRel32(complete + kSigResearchCompleteAssignCall) != assign ||
        Rd<uint32_t>(complete, kSigResearchCompleteLevelDisp) != Rd<uint32_t>(level, kSigEvTechLevelDisp)) {
        Log("ERROR: continuous_research: the research completion code looks different; unavailable");
        return;
    }
    g_name = Rd<uint8_t>(name, kSigResearchNameDisp);
    g_complete = complete;
    g_setLevel = (SetLevel_t)level;
    g_assign = (Assign_t)assign;
    g_refresh = (Refresh_t)refresh;
    g_slotTech = Rd<uint8_t>(complete, kSigResearchCompleteSlotTechDisp);
    g_level = Rd<uint32_t>(complete, kSigResearchCompleteLevelDisp);
    g_template = Rd<uint32_t>(level, kSigEvTechTemplateDisp);
    g_slots = Rd<uint32_t>(slots, kSigResearchSlotsArrayDisp);
    g_slotCount = Rd<uint32_t>(slots, kSigResearchSlotsCountDisp);
    auto is = [&](size_t at, uint8_t a, uint8_t b, uint8_t c) {
        return complete[at] == a && complete[at + 1] == b && complete[at + 2] == c;
    };
    if (is(kSigResearchCompleteClear, 0x48, 0xC7, 0x86) && is(kSigResearchCompleteClear2, 0x48, 0xC7, 0x86) &&
        is(kSigResearchCompleteRecordLea, 0x48, 0x8D, 0x8E) && complete[kSigResearchCompleteRecordCall] == 0xE8) {
        g_progress = Rd<uint32_t>(complete, kSigResearchCompleteClear + 3);
        g_progress2 = Rd<uint32_t>(complete, kSigResearchCompleteClear2 + 3);
        g_record = Rd<uint32_t>(complete, kSigResearchCompleteRecordLea + 3);
        g_clearRecord = (ClearRecord_t)SigFollowRel32(complete + kSigResearchCompleteRecordCall);
    }
    uint8_t* owner = SigFindUnique("ev_tech_owner", kSigEvTechOwner);
    uint8_t* scope = SigFindUnique("scope_country_variables", kSigScopeCountryVariables);
    uint8_t* variable = SigFindUnique("variable_slot", kSigVariableSlot);
    g_daily = SigFindUnique("research_daily", kSigResearchDaily);
    g_speed = SigFindUnique("research_speed", kSigResearchSpeed);
    g_days = SigFindUnique("research_days", kSigResearchDays);
    uint8_t* smallBox = SigFindUnique("research_small_box", kSigResearchSmallBox);
    uint8_t* treeBox = SigFindUnique("research_tree_box", kSigResearchTreeBox);
    if (smallBox && treeBox && SigFollowRel32(treeBox + kSigResearchTreeBoxCall) == smallBox) {
        g_smallBox = smallBox;
        g_treeReturn = treeBox + kSigResearchTreeBoxCall + 5;
    }
    if (owner && scope && variable) {
        g_techStatus = Rd<uint32_t>(owner, kSigEvTechOwnerDisp);
        g_statusCountry = Rd<uint32_t>(owner, kSigEvTechCountryDisp);
        g_variables = Rd<uint32_t>(scope, kSigScopeCountryVariablesDisp);
        if (g_variables >= 0x40 && g_variables <= 0x4000) g_variableSlot = (VariableSlot_t)variable;
    }
    Log("Engine research: completion %s (slot tech +0x%x, level +0x%x, template +0x%x, slots +0x%x/+0x%x)",
        DescribeAddress(g_complete).c_str(), g_slotTech, g_level, g_template, g_slots, g_slotCount);
}

bool HaveContinuousResearch() { return g_complete != nullptr; }

bool HookContinuousResearch(ResearchRepeats_t repeats, ResearchFault_t onFault) {
    g_repeats = repeats;
    g_onFault = onFault;
    const HookItem hooks[] = {{g_complete, (void*)&CompleteDetour, (void**)&g_origComplete, "research_complete"},
                              {(void*)g_assign, (void*)&AssignDetour, (void**)&g_origAssign, "research_assign"}};
    return QueueAll(hooks);
}

void SetResearchReset(ResearchResets_t resets) {
    if (!g_clearRecord) Log("continuous_research: reset_on_stop is unavailable on this build; progress is kept");
    g_resets = resets;
}

bool HaveResearchCost() { return g_complete && g_daily && g_speed && g_days && g_variableSlot; }

bool HookResearchCost(ResearchCostVariable_t variable) {
    g_costVariable = variable;
    const HookItem hooks[] = {{g_daily, (void*)&DailyDetour, (void**)&g_origDaily, "research_daily"},
                              {g_speed, (void*)&SpeedDetour, (void**)&g_origSpeed, "research_speed"},
                              {g_days, (void*)&DaysDetour, (void**)&g_origDays, "research_days"}};
    return QueueAll(hooks);
}

bool HaveResearchWideBox() { return g_complete && g_smallBox; }

bool HookResearchWideBox(ResearchWide_t wide) {
    g_wide = wide;
    return HookQueue(g_smallBox, (void*)&SmallBoxDetour, (void**)&g_origSmallBox, "research_small_box");
}

void ResetResearchCost() {
    std::lock_guard<std::mutex> guard(g_costLock);
    g_costs.clear();
}

}  // namespace Engine
