// theatre_queries (engine tier): the AI's theatre update (ai_theatres.daily) asks, for each naval base
// item of a country and its allies in list order, "the province of this region nearest to the item's
// province among the provinces the country has an item in" (FUN_140d59c70: province getters, the
// country's item hash FUN_140f16250, naval distances FUN_140ef1040; it reads only). The loop in
// FUN_1410ea960 checks each answer (FUN_140f20210) and stops at the first that passes; without one it
// runs to the end. One country's theatre update is often the only job left while the main thread waits
// for the AI (NOTES.md V18.5), and the queries are 59% of it.
//
// This feature answers the loop's queries from batches computed ahead in parallel: the call at the
// loop's site goes to a thunk that hands over the loop's position (R15) and end ([RBP-0x61]); a batch
// holds the next qualifying items (+0x18 > 0, the loop's own test) from there, 16 the first time in a
// call, twice as many each next time. The calling thread works through its batch too and only waits
// for queries a helper has already started (never for one nobody took), so it cannot hang whatever the
// helpers or the game's workers are doing. The loop takes the answers in its own order and does its
// own checks, so the result is the game's. A batch belongs to one call of FUN_1410ea960 (a hook on its
// entry starts a new one per thread): nothing is reused across calls.
//
// [diagnostics] theatre_check = 1: every answer from a batch is also asked the game's way and compared;
// differences are logged, the game's answer is used. NOTES.md V19.
#include <windows.h>
#include <intrin.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include "loader.h"
#include "signatures.h"

namespace {

typedef uint64_t (*QueryFn)(void* region, int* tag, int province, char flag);
typedef uint64_t (*TheatreFn)(int64_t self, int a, int64_t b, uint64_t c, char d, char e);
QueryFn g_query = nullptr;
TheatreFn g_theatreOriginal = nullptr;
bool g_check = false;
int g_helpers = 0;

const int kFirstBatch = 16, kMaxBatch = 512;

struct Batch {
    void* region = nullptr;
    int tag = 0;
    std::vector<uint8_t**> pos;  // the loop's position of each item
    std::vector<int> province;
    std::vector<uint32_t> answer;
    std::atomic<int> next{0}, done{0};
    int n = 0;
    bool toEnd = false;  // the batch reaches the list's end
};

void Compute(Batch& b, int i) {
    int tag = b.tag;
    b.answer[i] = (uint32_t)g_query(b.region, &tag, b.province[i], 1);
}

// --- helpers: take indices of queued batches; the queue holds shared pointers, so a helper that comes
// late to a batch its caller already finished only finds no index left and lets go of it.
SRWLOCK g_qlock = SRWLOCK_INIT;
CONDITION_VARIABLE g_qcv = CONDITION_VARIABLE_INIT;
std::vector<std::shared_ptr<Batch>> g_queue;
std::atomic<int> g_pending{0};  // batches in the queue

DWORD WINAPI HelperThread(void*) {
    for (;;) {
        std::shared_ptr<Batch> b;
        AcquireSRWLockShared(&g_qlock);
        for (auto& q : g_queue)
            if (q->next.load(std::memory_order_relaxed) < q->n) {
                b = q;
                break;
            }
        ReleaseSRWLockShared(&g_qlock);
        if (b) {
            for (int i; (i = b->next.fetch_add(1)) < b->n;) {
                Compute(*b, i);
                b->done.fetch_add(1, std::memory_order_release);
            }
            continue;
        }
        // Nothing to do: stay awake a little (the next batch of the same loop follows within
        // microseconds), then sleep until a batch is queued.
        LARGE_INTEGER f, t0, t;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t0);
        bool work = false;
        do {
            for (int k = 0; k < 64; ++k) _mm_pause();
            if (g_pending.load(std::memory_order_acquire) > 0) {
                work = true;
                break;
            }
            QueryPerformanceCounter(&t);
        } while ((t.QuadPart - t0.QuadPart) * 1000000 < f.QuadPart * 300);
        if (work) continue;
        AcquireSRWLockExclusive(&g_qlock);
        while (g_pending.load() == 0) SleepConditionVariableSRW(&g_qcv, &g_qlock, INFINITE, 0);
        ReleaseSRWLockExclusive(&g_qlock);
    }
}

volatile LONG g_started = 0;

void StartHelpers() {
    if (InterlockedCompareExchange(&g_started, 1, 0) != 0) return;
    for (int i = 0; i < g_helpers; ++i) {
        HANDLE h = CreateThread(nullptr, 0, &HelperThread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    }
}

void RunBatch(const std::shared_ptr<Batch>& b) {
    if (g_helpers > 0 && b->n > 1) {
        StartHelpers();
        AcquireSRWLockExclusive(&g_qlock);
        g_queue.push_back(b);
        g_pending.fetch_add(1);
        ReleaseSRWLockExclusive(&g_qlock);
        WakeAllConditionVariable(&g_qcv);
    }
    for (int i; (i = b->next.fetch_add(1)) < b->n;) {
        Compute(*b, i);
        b->done.fetch_add(1, std::memory_order_release);
    }
    // Every index is taken; those still running are on live threads.
    while (b->done.load(std::memory_order_acquire) < b->n) _mm_pause();
    if (g_helpers > 0 && b->n > 1) {
        AcquireSRWLockExclusive(&g_qlock);
        for (size_t i = 0; i < g_queue.size(); ++i)
            if (g_queue[i] == b) {
                g_queue.erase(g_queue.begin() + i);
                g_pending.fetch_sub(1);
                break;
            }
        ReleaseSRWLockExclusive(&g_qlock);
    }
}

// --- per thread: the batch of the current call of FUN_1410ea960
struct Ctx {
    uint64_t call = 0;      // which call of FUN_1410ea960 on this thread the batch belongs to
    std::shared_ptr<Batch> b;
    int cursor = 0;
    int size = 0;           // the last batch's size in this call
    bool asked = false;     // a query was asked in this call
    bool atEnd = false;     // the last answer taken was the list's last qualifying item
};
thread_local Ctx t_ctx;
thread_local uint64_t t_call = 0;  // changes at every entry and exit of FUN_1410ea960
thread_local int t_depth = 0;      // inside FUN_1410ea960 through the hook

volatile LONG64 g_loops = 0, g_loopsToEnd = 0, g_asked = 0, g_computed = 0, g_batches = 0, g_checked = 0, g_differ = 0,
                g_fallback = 0;
volatile LONG g_logged = 0;

uint64_t TheatreDetour(int64_t self, int a, int64_t b, uint64_t c, char d, char e) {
    ++t_call;
    ++t_depth;
    uint64_t r = g_theatreOriginal(self, a, b, c, d, e);
    --t_depth;
    Ctx& x = t_ctx;
    if (x.asked) {
        InterlockedIncrement64(&g_loops);
        if (x.atEnd) InterlockedIncrement64(&g_loopsToEnd);
    }
    x = Ctx();
    ++t_call;
    return r;
}

uint64_t Answer(void* region, int* tag, int province, char flag, uint8_t** iter, uint8_t** end) {
    Ctx& x = t_ctx;
    if (x.call != t_call) {
        x = Ctx();
        x.call = t_call;
    }
    if (flag != 1 || !tag || t_depth <= 0) {  // not through the hooked entry: the game's way
        InterlockedIncrement64(&g_fallback);
        return g_query(region, tag, province, flag);
    }
    x.asked = true;
    InterlockedIncrement64(&g_asked);
    Batch* b = x.b.get();
    int k = -1;
    if (b && b->region == region && b->tag == *tag) {
        for (int i = x.cursor; i < b->n; ++i)
            if (b->pos[i] == iter) {
                if (b->province[i] == province) k = i;
                break;
            }
    }
    if (k < 0) {  // a new batch from this position
        auto nb = std::make_shared<Batch>();
        nb->region = region;
        nb->tag = *tag;
        int want = x.size ? (x.size * 2 < kMaxBatch ? x.size * 2 : kMaxBatch) : kFirstBatch;
        uint8_t** p = iter;
        for (; p < end && (int)nb->pos.size() < want; ++p) {
            uint8_t* item = *p;
            if (p != iter && *(int*)(item + 0x18) <= 0) continue;
            nb->pos.push_back(p);
            nb->province.push_back(p == iter ? province : *(int*)(item + 0x10));
        }
        while (p < end && *(int*)(*p + 0x18) <= 0) ++p;
        nb->toEnd = p >= end;
        nb->n = (int)nb->pos.size();
        nb->answer.assign(nb->n, 0);
        if (nb->n == 0) {
            InterlockedIncrement64(&g_fallback);
            return g_query(region, tag, province, flag);
        }
        RunBatch(nb);
        InterlockedIncrement64(&g_batches);
        InterlockedAdd64(&g_computed, nb->n);
        x.b = nb;
        x.size = nb->n;
        x.cursor = 0;
        b = nb.get();
        k = 0;
    }
    x.cursor = k + 1;
    x.atEnd = b->toEnd && x.cursor == b->n;
    uint32_t mine = b->answer[k];
    if (!g_check) return mine;
    uint64_t game = g_query(region, tag, province, flag);
    InterlockedIncrement64(&g_checked);
    if ((uint32_t)game != mine) {
        InterlockedIncrement64(&g_differ);
        if (InterlockedIncrement(&g_logged) <= 20)
            Log("theatre_queries: CHECK region %p, country tag %d, province %d: the game's answer %u, the batch's %u", region,
                *tag, province, (uint32_t)game, mine);
    }
    return game;
}

// Within a rel32 of `target`.
uint8_t* AllocNear(uint8_t* target, size_t size) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity, reach = 0x7FF00000;
    const uintptr_t at = (uintptr_t)target & ~(gran - 1);
    const uintptr_t lo = at > reach ? at - reach : gran, hi = at + reach;
    for (int dir = -1; dir <= 1; dir += 2) {
        for (uintptr_t a = dir < 0 ? at - gran : at + gran; a > lo && a < hi; a += dir * (intptr_t)gran) {
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery((void*)a, &mbi, sizeof mbi)) break;
            if (mbi.State != MEM_FREE) continue;
            if (void* p = VirtualAlloc((void*)a, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return (uint8_t*)p;
        }
    }
    return nullptr;
}

}  // namespace

void TheatreQueriesSetCheck(bool on) {
    g_check = on;
    if (on) Log("Diagnostics: theatre_queries check ON (every answer also asked the game's way and compared)");
}

void TheatreQueriesStats(char* buf, size_t size) {
    long long loops = InterlockedExchange64(&g_loops, 0), toEnd = InterlockedExchange64(&g_loopsToEnd, 0);
    long long asked = InterlockedExchange64(&g_asked, 0), computed = InterlockedExchange64(&g_computed, 0);
    long long batches = InterlockedExchange64(&g_batches, 0), fallback = InterlockedExchange64(&g_fallback, 0);
    long long checked = InterlockedExchange64(&g_checked, 0), differ = InterlockedExchange64(&g_differ, 0);
    int used = sprintf_s(buf, size, "; theatre queries: %lld asked in %lld loops (%lld to the end), %lld computed in %lld batches",
                         asked, loops, toEnd, computed, batches);
    if (used > 0 && fallback) used += sprintf_s(buf + used, size - used, ", %lld asked the game's way", fallback);
    if (used > 0 && g_check) sprintf_s(buf + used, size - used, ", checked %lld, %lld differed", checked, differ);
}

bool TheatreQueriesInit() {
    uint8_t* site = SigFindUnique("theatre_base_loop", kSigTheatreBaseLoop);
    uint8_t* query = SigFindUnique("theatre_base_query", kSigTheatreBaseQuery);
    if (!site || !query) {
        Log("theatre_queries: the theatre loop was not found as analysed; off");
        return false;
    }
    uint8_t* call = site + kTheatreBaseCallOffset;
    uint8_t* fn = site - kTheatreBaseLoopFromStart;
    static const uint8_t kPrologue[] = {0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x89, 0x54, 0x24, 0x10,
                                        0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57};
    if (call[0] != 0xE8 || SigFollowRel32(call) != query || memcmp(fn, kPrologue, sizeof kPrologue) != 0) {
        Log("theatre_queries: the loop's call or its function start is not as analysed; off");
        return false;
    }
    g_query = (QueryFn)query;
    // The thunk: the loop's position (R15) and end ([RBP-0x61]) as the 5th and 6th arguments.
    uint8_t* thunk = AllocNear(call, 4096);
    if (!thunk) {
        Log("theatre_queries: no memory near the game's code; off");
        return false;
    }
    uint8_t code[] = {
        0x48, 0x83, 0xEC, 0x38,                          // sub rsp, 0x38
        0x4C, 0x89, 0x7C, 0x24, 0x20,                    // mov [rsp+0x20], r15
        0x48, 0x8B, 0x45, 0x9F,                          // mov rax, [rbp-0x61]
        0x48, 0x89, 0x44, 0x24, 0x28,                    // mov [rsp+0x28], rax
        0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,              // mov rax, Answer
        0xFF, 0xD0,                                      // call rax
        0x48, 0x83, 0xC4, 0x38,                          // add rsp, 0x38
        0xC3};                                           // ret
    void* target = (void*)&Answer;
    memcpy(code + 20, &target, 8);
    memcpy(thunk, code, sizeof code);
    DWORD old;
    VirtualProtect(thunk, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), thunk, 4096);
    void* trampoline = nullptr;
    if (!HookQueue(fn, (void*)&TheatreDetour, &trampoline, "theatre_queries")) {
        Log("theatre_queries: hook failed; off");
        return false;
    }
    g_theatreOriginal = (TheatreFn)trampoline;
    int32_t rel = 0;
    long long d = (long long)(thunk - (call + 5));
    if (d < INT32_MIN || d > INT32_MAX) {
        Log("theatre_queries: the thunk is out of reach; off");
        HookUnqueue(fn);
        return false;
    }
    rel = (int32_t)d;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) {
        Log("theatre_queries: the call site cannot be written; off");
        HookUnqueue(fn);
        return false;
    }
    memcpy(call + 1, &rel, 4);
    VirtualProtect(call, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    unsigned hw = std::thread::hardware_concurrency();
    g_helpers = hw > 1 ? (int)(hw - 1 < 8 ? hw - 1 : 8) : 0;  // started with the first batch
    Log("theatre_queries: the AI theatres' base queries answered from batches on %d helper threads (%s)", g_helpers,
        DescribeAddress(call).c_str());
    return true;
}
