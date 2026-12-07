// ai_state_resources (engine tier): FUN_140a26000(state, sums, tooltip, resource) adds up a state's
// resources for the AI (ai_theatres.daily calls it for every state of an area, FUN_1410e2bd0, and nine
// other places call it too). For each resource type it calls FUN_140a20750, which looks up the state's
// record in its controller's list (FUN_140d0f510: a linear scan of country+0x11f8 -> +0x710, count +0x71c,
// for the entry whose +0x80 is the state) and two factors of that record (FUN_140d0e440 and FUN_140d15ef0,
// the second through FUN_1412b9910). The record and both factors depend on the state only, so the game
// computes the same three values once per resource. With one country per planet the list is long and
// the scan is the largest part of the AI's longest job (NOTES.md V21).
//
// This feature keeps, per thread and for the duration of one outermost call of FUN_140a26000, the last
// answer of each of the three (keyed by their arguments: list and state, record, record) and returns it
// when asked again with the same arguments. Nothing is kept across calls, nothing is shared between
// threads, and inside the call nothing these read is written, so the answers are the game's.
//
// [diagnostics] ai_resources_check = 1: every remembered answer is also computed the game's way and
// compared; differences are counted in the game speed line and the game's answer is used.
#include <windows.h>

#include <stdint.h>
#include <stdio.h>

#include "loader.h"
#include "signatures.h"

namespace {

typedef void (*SumsFn)(void* state, void* sums, void* tooltip, void* resource);
typedef void* (*FindFn)(void* list, void* state);
typedef int64_t* (*FactorFn)(void* record, int64_t* out);
SumsFn g_sums = nullptr;
FindFn g_find = nullptr;
FactorFn g_factorA = nullptr;
FactorFn g_factorB = nullptr;

bool g_check = false;

// The calling thread's scope: valid only while t_depth > 0 (inside FUN_140a26000).
struct Memo {
    void* findList;
    void* findState;
    void* findResult;
    bool findValid;
    void* aRecord;
    int64_t aValue;
    bool aValid;
    void* bRecord;
    int64_t bValue;
    bool bValid;
    // counted per thread, added to the totals when the outermost call returns
    long long asked, remembered, checked, differ;
};
thread_local int t_depth = 0;
thread_local Memo t_memo;

volatile LONG64 g_calls = 0, g_asked = 0, g_remembered = 0, g_checked = 0, g_differ = 0;
volatile LONG g_loggedDiffers = 0;

void LogDiffer(const char* what) {
    if (InterlockedIncrement(&g_loggedDiffers) <= 20)
        Log("ai_state_resources: CHECK: a remembered %s differs from the game's (the game's is used)", what);
}

void SumsDetour(void* state, void* sums, void* tooltip, void* resource) {
    if (t_depth++ == 0) {
        Memo& m = t_memo;
        m.findValid = m.aValid = m.bValid = false;
        m.asked = m.remembered = m.checked = m.differ = 0;
    }
    g_sums(state, sums, tooltip, resource);
    if (--t_depth == 0) {
        Memo& m = t_memo;
        m.findValid = m.aValid = m.bValid = false;
        InterlockedIncrement64(&g_calls);
        if (m.asked) InterlockedAdd64(&g_asked, m.asked);
        if (m.remembered) InterlockedAdd64(&g_remembered, m.remembered);
        if (m.checked) InterlockedAdd64(&g_checked, m.checked);
        if (m.differ) InterlockedAdd64(&g_differ, m.differ);
    }
}

void* FindDetour(void* list, void* state) {
    if (t_depth == 0) return g_find(list, state);
    Memo& m = t_memo;
    ++m.asked;
    if (m.findValid && m.findList == list && m.findState == state) {
        ++m.remembered;
        if (g_check) {
            void* game = g_find(list, state);
            ++m.checked;
            if (game != m.findResult) {
                ++m.differ;
                LogDiffer("state record");
                m.findResult = game;
            }
        }
        return m.findResult;
    }
    void* r = g_find(list, state);
    m.findList = list;
    m.findState = state;
    m.findResult = r;
    m.findValid = true;
    return r;
}

int64_t* Factor(FactorFn original, void* record, int64_t* out, void*& key, int64_t& value, bool& valid,
                const char* what) {
    if (t_depth == 0) return original(record, out);
    Memo& m = t_memo;
    ++m.asked;
    if (valid && key == record) {
        ++m.remembered;
        if (g_check) {
            int64_t game = *original(record, out);
            ++m.checked;
            if (game != value) {
                ++m.differ;
                LogDiffer(what);
                value = game;
            }
        }
        *out = value;
        return out;
    }
    int64_t* r = original(record, out);
    key = record;
    value = *r;
    valid = true;
    return r;
}

int64_t* FactorADetour(void* record, int64_t* out) {
    Memo& m = t_memo;
    return Factor(g_factorA, record, out, m.aRecord, m.aValue, m.aValid, "first factor");
}
int64_t* FactorBDetour(void* record, int64_t* out) {
    Memo& m = t_memo;
    return Factor(g_factorB, record, out, m.bRecord, m.bValue, m.bValid, "second factor");
}

struct HookDef {
    const char* name;
    const char* pattern;
    void* detour;
    void** original;
    uint8_t* target;
};

}  // namespace

void AiStateResourcesSetCheck(bool on) {
    g_check = on;
    if (on) Log("Diagnostics: ai_state_resources check ON (every remembered answer also computed and compared)");
}

void AiStateResourcesStats(char* buf, size_t size) {
    long long calls = InterlockedExchange64(&g_calls, 0), asked = InterlockedExchange64(&g_asked, 0);
    long long remembered = InterlockedExchange64(&g_remembered, 0);
    long long checked = InterlockedExchange64(&g_checked, 0), differ = InterlockedExchange64(&g_differ, 0);
    int used = sprintf_s(buf, size, "; state resources: %lld sums, %lld lookups, %lld remembered", calls, asked,
                         remembered);
    if (used > 0 && g_check) sprintf_s(buf + used, size - used, ", checked %lld, %lld differed", checked, differ);
}

bool AiStateResourcesInit() {
    HookDef hooks[] = {
        {"ai_state_resources_sums", kSigAiStateResourceSums, (void*)&SumsDetour, (void**)&g_sums, nullptr},
        {"ai_state_record_find", kSigAiStateRecordFind, (void*)&FindDetour, (void**)&g_find, nullptr},
        {"ai_state_record_factor_a", kSigAiStateRecordFactorA, (void*)&FactorADetour, (void**)&g_factorA, nullptr},
        {"ai_state_record_factor_b", kSigAiStateRecordFactorB, (void*)&FactorBDetour, (void**)&g_factorB, nullptr},
    };
    const size_t n = sizeof hooks / sizeof hooks[0];
    for (auto& h : hooks) {
        h.target = SigFindUnique(h.name, h.pattern);
        if (!h.target) {
            Log("ai_state_resources: %s was not found as analysed; off", h.name);
            return false;
        }
    }
    size_t queued = 0;
    for (; queued < n; ++queued) {
        HookDef& h = hooks[queued];
        if (!HookQueue(h.target, h.detour, h.original, "ai_state_resources")) break;
    }
    if (queued < n) {
        for (size_t i = 0; i < queued; ++i) HookUnqueue(hooks[i].target);
        Log("ai_state_resources: hook %s failed; off", hooks[queued].name);
        return false;
    }
    Log("ai_state_resources: a state's record and factors computed once per resource sum (%s)",
        DescribeAddress(hooks[0].target).c_str());
    return true;
}
