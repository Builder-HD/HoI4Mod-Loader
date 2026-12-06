// Performance diagnostics, reported with [diagnostics] game_speed every 10 in-game days (NOTES.md V17):
// - call_counts = <hex address>, ...: calls per in-game day of the hoi4.exe functions at these addresses
//   (as in a listing with image base 0x140000000; each must be a function start in the exe's unwind
//   table). Each gets a stub `lock inc [counter]; jmp [the original]`: it changes nothing else, but
//   costs a little time per call, so time the game without it.
// - distance_pairs = 1: per in-game day, the calls of the map's province distance (FUN_140ab3de0(map,
//   out, a, b)), the distinct province pairs among them, and how many of those were measured the day
//   before too (a bitmap per day, 2^28 bits by a hash of the pair: rare collisions count as repeats);
//   the main thread's calls and the workers' apart.
// - supply_sizes = 1: per in-game day, supply's searches for a province's cheapest node (FUN_1412af0c0),
//   the entries of the province's record they walk (average, largest), and the largest node array seen.
// Diagnostics only: nothing here is on unless the ini asks for it.
#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "loader.h"
#include "signatures.h"

namespace {

// --- call counts -----------------------------------------------------------------------------------
struct CallStub {  // 32 bytes, executable: the stub, then its counter and the original's trampoline
    uint8_t code[16];
    volatile LONG64 count;
    void* original;
};
static_assert(sizeof(CallStub) == 32, "stub layout");
const int kMaxCounted = 32;
CallStub* g_stubs = nullptr;
uint64_t g_counted[kMaxCounted];
int g_countedN = 0;

bool IsFunctionStart(uint8_t* p) {
    DWORD64 base = 0;
    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry((DWORD64)p, &base, nullptr);
    return f && base == (DWORD64)GetModuleHandleW(nullptr) && base + f->BeginAddress == (DWORD64)p;
}

// --- distance pairs ----------------------------------------------------------------------------------
const uint64_t kPairBits = 1ull << 28;
// [0] the main thread's calls, [1] the workers'; [kind][g_cur] today, the other yesterday.
volatile LONG64* g_pairDay[2][2] = {};
volatile LONG g_cur = 0;
volatile DWORD g_mainThread = 0;  // set by PerfDiagnosticsDay (main thread)
volatile LONG64 g_pairCalls[2] = {}, g_pairNew[2] = {}, g_pairRepeat[2] = {};
bool g_havePrevDay = false;
long long g_sumCalls[2] = {}, g_sumDistinct[2] = {}, g_sumRepeat[2] = {};
int g_pairDays = 0;

typedef int64_t* (*DistanceFn)(void* map, int64_t* out, int a, int b);
DistanceFn g_distanceOriginal = nullptr;

uint64_t PairHash(int a, int b) {
    uint64_t lo = (uint32_t)(a < b ? a : b), hi = (uint32_t)(a < b ? b : a);
    uint64_t x = (hi << 32 | lo) * 0x9e3779b97f4a7c15ull;
    x ^= x >> 29;
    x *= 0xbf58476d1ce4e5b9ull;
    return (x ^ (x >> 32)) & (kPairBits - 1);
}

int64_t* DistanceDetour(void* map, int64_t* out, int a, int b) {
    int kind = GetCurrentThreadId() == g_mainThread ? 0 : 1;
    InterlockedIncrement64(&g_pairCalls[kind]);
    uint64_t h = PairHash(a, b);
    LONG cur = g_cur;
    volatile LONG64* today = g_pairDay[kind][cur];
    volatile LONG64* before = g_pairDay[kind][cur ^ 1];
    LONG64 bit = 1ll << (h & 63);
    if (!(InterlockedOr64(&today[h >> 6], bit) & bit)) {
        InterlockedIncrement64(&g_pairNew[kind]);
        if (before[h >> 6] & bit) InterlockedIncrement64(&g_pairRepeat[kind]);
    }
    return g_distanceOriginal(map, out, a, b);
}

// --- supply sizes -----------------------------------------------------------------------------------
typedef void* (*CheapestFn)(uint8_t* supply, void* out, uint32_t province, int* country, void* memo);
CheapestFn g_cheapestOriginal = nullptr;
volatile LONG64 g_cheapCalls = 0, g_cheapEntries = 0;
volatile LONG64 g_cheapStale = 0, g_cheapForeign = 0, g_cheapHigh = 0, g_cheapHighEntries = 0;
volatile LONG g_cheapMaxEntries = 0, g_cheapMaxNodes = 0;

void RaiseMax(volatile LONG* m, LONG v) {
    for (LONG cur = *m; v > cur; cur = *m)
        if (InterlockedCompareExchange(m, v, cur) == cur) break;
}

// The largest record of a report window: its province, record index, entries, distinct (node, country)
// pairs among them, and the most repeated pair (node, its province, country, how often).
SRWLOCK g_bigLock = SRWLOCK_INIT;
struct BigRecord {
    uint32_t province;
    int index, entries, distinct, topNode, topNodeProvince, topCountry, topCount;
} g_big = {};

void NoteBigRecord(uint8_t* supply, uint32_t province, int index, uint8_t* record, int n) {
    if (n <= g_big.entries || n > 100000) return;
    AcquireSRWLockExclusive(&g_bigLock);
    if (n > g_big.entries) {
        static uint32_t keys[100000];
        const uint8_t* e = *(uint8_t**)(record + 0x30);
        for (int i = 0; i < n; ++i) keys[i] = (uint32_t)*(const uint16_t*)(e + 16 * i) << 16 | *(const uint16_t*)(e + 16 * i + 2);
        std::sort(keys, keys + n);
        BigRecord b = {province, index, n, 0, 0, 0, 0, 0};
        for (int i = 0; i < n;) {
            int j = i;
            while (j < n && keys[j] == keys[i]) ++j;
            ++b.distinct;
            if (j - i > b.topCount) {
                b.topCount = j - i;
                b.topNode = keys[i] >> 16;
                b.topCountry = keys[i] & 0xffff;
            }
            i = j;
        }
        int nodes = *(int*)(supply + 0xc4);
        b.topNodeProvince = b.topNode < nodes ? *(int*)(*(uint8_t**)(supply + 0xb8) + (int64_t)b.topNode * 0xe8 + 4) : -1;
        g_big = b;
    }
    ReleaseSRWLockExclusive(&g_bigLock);
}

void* CheapestDetour(uint8_t* supply, void* out, uint32_t province, int* country, void* memo) {
    int index = (*(int**)(supply + 0x40))[province];
    if (index >= 0) {
        uint8_t* record = *(uint8_t**)(supply + 0x58) + (int64_t)index * 0xd8;
        LONG n = *(int*)(record + 0x3c);
        if (index >= *(int*)(supply + 0x64)) InterlockedIncrement64(&g_cheapStale);
        if (*(uint16_t*)record != (uint16_t)province) InterlockedIncrement64(&g_cheapForeign);
        if (province > 0xffff) { InterlockedIncrement64(&g_cheapHigh); InterlockedAdd64(&g_cheapHighEntries, n); }
        InterlockedIncrement64(&g_cheapCalls);
        InterlockedAdd64(&g_cheapEntries, n);
        RaiseMax(&g_cheapMaxEntries, n);
        NoteBigRecord(supply, province, index, record, n);
    }
    RaiseMax(&g_cheapMaxNodes, *(int*)(supply + 0xc4));
    return g_cheapestOriginal(supply, out, province, country, memo);
}

}  // namespace

bool PerfDiagnosticsInit(const wchar_t* iniPath) {
    bool any = false;
    wchar_t list[1024] = L"";
    GetPrivateProfileStringW(L"diagnostics", L"call_counts", L"", list, 1024, iniPath);
    if (list[0]) {
        g_stubs = (CallStub*)VirtualAlloc(nullptr, sizeof(CallStub) * kMaxCounted, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        uint8_t* image = (uint8_t*)GetModuleHandleW(nullptr);
        wchar_t* ctx = nullptr;
        for (wchar_t* tok = wcstok_s(list, L", ", &ctx); tok && g_stubs; tok = wcstok_s(nullptr, L", ", &ctx)) {
            uint64_t addr = wcstoull(tok, nullptr, 16);
            if (g_countedN >= kMaxCounted || addr < 0x140001000ull) {
                Log("Diagnostics: call_counts: %ls left out (more than %d, or not an address)", tok, kMaxCounted);
                continue;
            }
            uint8_t* target = image + (addr - 0x140000000ull);
            if (!IsFunctionStart(target)) {
                Log("Diagnostics: call_counts: 0x%llx is no function start in this hoi4.exe; left out", addr);
                continue;
            }
            CallStub& s = g_stubs[g_countedN];
            // lock inc qword [rip+8] (the counter at +16); jmp qword [rip+10] (the original at +24)
            static const uint8_t kCode[16] = {0xF0, 0x48, 0xFF, 0x05, 8, 0, 0, 0, 0xFF, 0x25, 10, 0, 0, 0, 0xCC, 0xCC};
            memcpy(s.code, kCode, sizeof kCode);
            s.count = 0;
            if (!HookQueue(target, s.code, &s.original, "call_counts")) continue;
            g_counted[g_countedN++] = addr;
        }
        Log("Diagnostics: call counts ON for %d function(s) (calls per in-game day with game_speed)", g_countedN);
        any = g_countedN > 0;
    }
    if (GetPrivateProfileIntW(L"diagnostics", L"distance_pairs", 0, iniPath) == 1) {
        uint8_t* dist = SigFindUnique("province_distance", kSigProvinceDistance);
        bool memory = dist != nullptr;
        for (int i = 0; i < 4 && memory; ++i)
            memory = (g_pairDay[i / 2][i % 2] = (volatile LONG64*)VirtualAlloc(nullptr, kPairBits / 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) != nullptr;
        if (memory && HookQueue(dist, (void*)&DistanceDetour, (void**)&g_distanceOriginal, "distance_pairs")) {
            Log("Diagnostics: distance pairs ON (%s)", DescribeAddress(dist).c_str());
            any = true;
        } else {
            Log("Diagnostics: distance pairs: the province distance was not found or no memory; off");
        }
    }
    if (GetPrivateProfileIntW(L"diagnostics", L"supply_sizes", 0, iniPath) == 1) {
        uint8_t* fn = SigFindUnique("supply_cheapest_node", kSigSupplyCheapestNode);
        if (fn && HookQueue(fn, (void*)&CheapestDetour, (void**)&g_cheapestOriginal, "supply_sizes")) {
            Log("Diagnostics: supply sizes ON (%s)", DescribeAddress(fn).c_str());
            any = true;
        } else {
            Log("Diagnostics: supply sizes: supply's search was not found; off");
        }
    }
    return any;
}

// Main thread, once per new in-game day: today's pairs become yesterday's.
void PerfDiagnosticsDay() {
    g_mainThread = GetCurrentThreadId();
    if (!g_pairDay[1][1]) return;
    LONG64 all = 0;
    for (int k = 0; k < 2; ++k) {
        LONG64 calls = InterlockedExchange64(&g_pairCalls[k], 0), distinct = InterlockedExchange64(&g_pairNew[k], 0),
               repeat = InterlockedExchange64(&g_pairRepeat[k], 0);
        all += calls;
        if (g_havePrevDay) {
            g_sumCalls[k] += calls;
            g_sumDistinct[k] += distinct;
            g_sumRepeat[k] += repeat;
        }
    }
    if (g_havePrevDay) ++g_pairDays;
    LONG next = g_cur ^ 1;
    for (int k = 0; k < 2; ++k) memset((void*)g_pairDay[k][next], 0, kPairBits / 8);  // yesterday's, about to be today's
    InterlockedExchange(&g_cur, next);
    g_havePrevDay = all > 0;
}

void PerfDiagnosticsRestart() {
    for (int i = 0; i < g_countedN; ++i) InterlockedExchange64(&g_stubs[i].count, 0);
    for (int k = 0; k < 2; ++k) g_sumCalls[k] = g_sumDistinct[k] = g_sumRepeat[k] = 0;
    g_pairDays = 0;
}

void PerfDiagnosticsReport(int days) {
    if (g_cheapestOriginal) {
        long long calls = InterlockedExchange64(&g_cheapCalls, 0), entries = InterlockedExchange64(&g_cheapEntries, 0);
        LONG maxEntries = InterlockedExchange(&g_cheapMaxEntries, 0), maxNodes = InterlockedExchange(&g_cheapMaxNodes, 0);
        Log("Supply sizes (%d days): %.0f searches per day, %.1f record entries each (largest %ld), largest node array %ld",
            days, (double)calls / days, calls ? (double)entries / calls : 0.0, maxEntries, maxNodes);
        long long stale = InterlockedExchange64(&g_cheapStale, 0), foreign = InterlockedExchange64(&g_cheapForeign, 0);
        long long high = InterlockedExchange64(&g_cheapHigh, 0), highEntries = InterlockedExchange64(&g_cheapHighEntries, 0);
        Log("Supply sizes: %lld lookups past the record count, %lld on a record of another province; %lld above 65,535 "
            "(%.1f entries each)", stale, foreign, high, high ? (double)highEntries / high : 0.0);
        AcquireSRWLockExclusive(&g_bigLock);
        BigRecord b = g_big;
        g_big = BigRecord{};
        ReleaseSRWLockExclusive(&g_bigLock);
        if (b.entries)
            Log("Supply sizes: largest record %d (province %u): %d entries, %d distinct (node, country); most repeated: node %d "
                "(province %d), country %d, %d times",
                b.index, b.province, b.entries, b.distinct, b.topNode, b.topNodeProvince, b.topCountry, b.topCount);
    }
    for (int i = 0; i < g_countedN; ++i) {
        long long n = InterlockedExchange64(&g_stubs[i].count, 0);
        Log("Call counts (%d days): 0x%llx: %.0f calls per in-game day", days, g_counted[i], (double)n / days);
    }
    if (g_pairDays > 0) {
        static const char* const kKind[2] = {"main thread", "workers"};
        for (int k = 0; k < 2; ++k) {
            Log("Distance pairs (%d days, %s): %.0f calls per day, %.0f distinct province pairs per day (%.1f calls each), "
                "%.1f%% of them measured the day before too",
                g_pairDays, kKind[k], (double)g_sumCalls[k] / g_pairDays, (double)g_sumDistinct[k] / g_pairDays,
                g_sumDistinct[k] ? (double)g_sumCalls[k] / g_sumDistinct[k] : 0.0,
                g_sumDistinct[k] ? 100.0 * g_sumRepeat[k] / g_sumDistinct[k] : 0.0);
            g_sumCalls[k] = g_sumDistinct[k] = g_sumRepeat[k] = 0;
        }
        g_pairDays = 0;
    }
}
