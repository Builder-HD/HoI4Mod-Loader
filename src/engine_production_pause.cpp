// Engine access for production_line_pause (NOTES.md Part X): the minimum of the production line
// item's factory +/- click, and the military line's daily efficiency loss on unused factory slots.
// Every offset is read from the instructions that use it; the two max-factories vtable calls and
// the requested-factories field are cross-checked against each other and production_data.
#include <string.h>

#include "engine.h"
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

using LineLoss_t = void(__fastcall*)(void* line);
using LineMax_t = int(__fastcall*)(void* line);
using LineEff_t = int64_t*(__fastcall*)(void* line, int64_t* out);

uint8_t* g_clampImm = nullptr;      // imm32 of the click's `mov ebx,1` (the minimum)
uint32_t g_requested = 0;           // line -> requested factories (the player's number)
uint32_t g_assigned = 0;            // line -> assigned factories (first of the two fields)
uint32_t g_slots = 0;               // line -> int64 efficiency per factory slot
uint32_t g_maxSlot = 0;             // byte offset of GetMaxAllowedFactories in the line vtable
uint32_t g_shift = 0;               // efficiency fixed point: 1 percentage point = 1 << shift
const int32_t* g_lossDefine = nullptr;  // EFFICIENCY_LOSS_PER_UNUSED_DAY
void* g_lossFn = nullptr;
LineLoss_t g_lossOrig = nullptr;
void* g_effFn = nullptr;            // the line's current efficiency (mean of the used slots)
LineEff_t g_effOrig = nullptr;
PausedLineLoss_t g_rate = nullptr;
PauseFault_t g_onFault = nullptr;
volatile LONG g_faulted = 0;
volatile bool g_minZero = false;  // also read by the efficiency getter (UI, AI)

void Fault(const char* where) {
    if (InterlockedExchange(&g_faulted, 1)) return;
    Log("ERROR: production_line_pause: fault in the %s; the feature switches off", where);
    if (g_onFault) g_onFault(where);
}

// Writes the minimum's imm32 (1 = vanilla, 0 = a line may go to zero). Main thread only: the
// click runs there too, so it never sees a half-written value.
bool WriteMinimum(uint32_t value) {
    DWORD old = 0;
    if (!VirtualProtect(g_clampImm, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(g_clampImm, &value, 4);
    DWORD dummy = 0;
    VirtualProtect(g_clampImm, 4, old, &dummy);
    FlushInstructionCache(GetCurrentProcess(), g_clampImm, 4);
    return true;
}

// The paused line's loss in place of the define: same slots, same direction, the mod's rate.
// False (the original runs) unless the line has 0 requested factories.
bool ApplyPausedLoss(void* line, int hundredths) {
    __try {
        if (Rd<int>(line, g_requested) != 0) return false;
        void** vt = *(void***)line;
        int max = ((LineMax_t)vt[g_maxSlot / 8])(line);
        int from = Rd<int>(line, g_assigned);
        int64_t* slots = Rd<int64_t*>(line, g_slots);
        if (max <= 0) return true;
        if (!slots) return false;
        int64_t loss = ((int64_t)hundredths << g_shift) / 100;
        for (int i = from < 0 ? 0 : from; i < max; ++i) slots[i] -= loss;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("paused line efficiency loss");
        return false;
    }
}

// A paused line (0 requested, 0 used) has no used slot, so the game's mean is 0 and the production
// view shows 0% at once although every slot keeps its efficiency. Report slot 0's instead: what the
// line resumes at with one factory (never below 0; the gain clamps it to the floor once used).
void AdjustPausedEfficiency(void* line, int64_t* out) {
    __try {
        if (Rd<int>(line, g_requested) != 0 || Rd<int>(line, g_assigned) != 0) return;
        void** vt = *(void***)line;
        if (((LineMax_t)vt[g_maxSlot / 8])(line) <= 0) return;
        const int64_t* slots = Rd<const int64_t*>(line, g_slots);
        if (slots) *out = slots[0] > 0 ? slots[0] : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Fault("paused line efficiency display");
    }
}

int64_t* __fastcall EfficiencyDetour(void* line, int64_t* out) {
    int64_t* r = g_effOrig(line, out);
    if (!g_faulted && g_minZero && r) AdjustPausedEfficiency(line, r);
    return r;
}

void __fastcall LossDetour(void* line) {
    if (!g_faulted && g_rate) {
        int hundredths = g_rate();
        if (hundredths >= 0 && ApplyPausedLoss(line, hundredths)) return;
    }
    g_lossOrig(line);
}

}  // namespace

void ResolveProductionPause() {
    uint8_t* clamp = SigFindUnique("line_factories_clamp", kSigLineFactoriesClamp);
    uint8_t* loss = SigFindUnique("line_efficiency_loss", kSigLineEfficiencyLoss);
    if (!clamp || !loss) {
        Log("production_line_pause: a signature is missing");
        return;
    }
    uint32_t requested = Rd<uint32_t>(clamp, kSigClampRequestedDisp);
    uint32_t maxSlot = Rd<uint8_t>(clamp, kSigClampMaxSlotDisp);
    uint32_t assigned = Rd<uint8_t>(loss, kSigLossAssignedDisp);
    uint32_t shift = Rd<uint8_t>(loss, kSigLossShift);
    if (Rd<uint32_t>(clamp, kSigClampMinImm) != 1 || maxSlot != Rd<uint8_t>(loss, kSigLossMaxSlotDisp) || maxSlot % 8 ||
        requested == 0 || requested > 0x400 || shift == 0 || shift > 24) {
        Log("ERROR: production_line_pause: the click and the daily loss disagree (max slot +0x%x/+0x%x, requested +0x%x, shift %u)",
            maxSlot, Rd<uint8_t>(loss, kSigLossMaxSlotDisp), requested, shift);
        return;
    }
    // The loss counts the used slots by the second of the two fields Production::SetLineFactories
    // writes (production_data's B; A is the other part of the assigned total).
    uint32_t pdB = LineFactoriesFieldB();
    if (pdB && pdB != assigned) {
        Log("ERROR: production_line_pause: used slots at +0x%x here, assigned field B at +0x%x in production_data", assigned, pdB);
        return;
    }
    g_clampImm = clamp + kSigClampMinImm;
    g_requested = requested;
    g_assigned = assigned;
    g_maxSlot = maxSlot;
    g_slots = Rd<uint32_t>(loss, kSigLossSlotsDisp);
    g_shift = shift;
    g_lossDefine = (const int32_t*)SigRipTarget(loss + kSigLossDefineInsn, 3, 7);
    g_lossFn = loss;
    Log("production_line_pause: requested +0x%x, assigned +0x%x, slots +0x%x, max slot +0x%x, shift %u", g_requested, g_assigned,
        g_slots, g_maxSlot, g_shift);
    // Optional: the efficiency the production view shows for a paused line. Its used-slot field and
    // the average's max-factories slot must be the ones read above.
    uint8_t* eff = SigFindUnique("line_efficiency", kSigLineEfficiency);
    uint8_t* avg = eff ? SigFollowRel32(eff + kSigEffAverageCall) : nullptr;
    if (!eff || !avg || !SigMatchAt(avg, kCodeLineEffAverage) || Rd<uint8_t>(eff, kSigEffUsedDisp) != g_assigned ||
        Rd<uint8_t>(avg, kCodeEffAverageMaxSlotDisp) != g_maxSlot) {
        Log("production_line_pause: the efficiency getter has another shape; paused lines show 0%% efficiency (as in vanilla)");
        return;
    }
    g_effFn = eff;
}

bool HaveProductionPause() { return g_clampImm && g_lossFn && g_slots && g_lossDefine; }

bool HookProductionPause(PausedLineLoss_t rate, PauseFault_t onFault) {
    if (!HaveProductionPause()) return false;
    g_rate = rate;
    g_onFault = onFault;
    if (!HookQueue(g_lossFn, (void*)&LossDetour, (void**)&g_lossOrig, "line_efficiency_loss")) return false;
    if (g_effFn && !HookQueue(g_effFn, (void*)&EfficiencyDetour, (void**)&g_effOrig, "line_efficiency")) {
        Log("production_line_pause: the efficiency getter hook could not be queued; paused lines show 0%% efficiency");
        g_effFn = nullptr;
    }
    return true;
}

bool SetLineMinimumZero(bool on) {
    if (!g_clampImm) return false;
    if (g_faulted) on = false;
    if (on == g_minZero) return true;
    if (!WriteMinimum(on ? 0 : 1)) {
        Log("ERROR: production_line_pause: could not change the factory minimum (VirtualProtect failed)");
        return false;
    }
    g_minZero = on;
    return true;
}

int GameEfficiencyLossPerDay() { return g_lossDefine ? *g_lossDefine : -1; }

}  // namespace Engine
