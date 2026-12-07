// supply_inactive (engine tier, needs lifecycle): supply's hourly update (FUN_140f4d4c0, called by the tick
// with dl = 1) resets every country's supply record and, for every country that owns a state, fills it
// again, rebuilds the country's own lists, builds the record's graph, runs the flow search, lists the
// record's deliveries and merges them into the provinces (NOTES.md V20.1). A mod marks a country with the
// country flag hoi4_loader_supply_inactive; such a country's record is then recomputed once a week instead
// of every hour: in the other hours the reset, the fills, the rebuild, the build, the search, the
// deliveries stage and its units' step (convoy demand, entry in the supply area they stand in) are left
// out for it, and the merge (which the game runs every hour for everyone) uses the record and the delivery
// list of its last full update. The deliveries stage appends to the record's list and relies on the reset
// to empty it; the units' step against a kept record makes the convoy pool ration every hour (V20.3).
//
// A marked country is updated in full:
// - once a week, at the hour where (day + its index) % 7 == 0 and hour == its index % 24;
// - in the first hour after the game is entered, and whenever the supply arrays moved or changed size;
// - when its number of owned states changed since its last full update;
// - in the first hour after the flag is cleared (and every hour after, as the game does).
// Everything depends on game state only (the flag, the date, the index, the state count), so every machine
// with the loader and the mod decides the same. Without the flag nothing changes. NOTES.md V20.
#include <windows.h>

#include <stdint.h>
#include <stdio.h>

#include <algorithm>
#include <atomic>
#include <utility>
#include <vector>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "signatures.h"

namespace {

const char* kFlagName = "hoi4_loader_supply_inactive";

// supply's layout (NOTES.md V20.1; checked against the stages' code in signatures.h)
const size_t kEntries = 0x108, kEntryCount = 0x114, kRecords = 0x120, kRecordCount = 0x12c, kRecordSize = 800;
const size_t kEntryCountry = 0x78, kCountryTag = 0x08, kCountryStates = 0x484;

typedef void (*HourlyFn)(void* supply, char hourly);
typedef void (*Rec1Fn)(void* rec);
typedef void (*Rec3Fn)(void* rec, void* supply, void* entry);
typedef void (*Rec4Fn)(void* rec, void* supply, void* entry, void* recs);
typedef void (*Ent1Fn)(void* entry);
typedef void (*Rec2Fn)(void* rec, void* entry);

HourlyFn g_hourly = nullptr;
Rec1Fn g_reset = nullptr;
Rec3Fn g_fillA = nullptr, g_fillB = nullptr;
Rec4Fn g_fillC = nullptr, g_fillD = nullptr, g_flow = nullptr;
Ent1Fn g_entryRebuild = nullptr, g_recordBuild = nullptr;
Rec2Fn g_prepare = nullptr;
typedef void (*DeliverFn)(void* entry, void* provinces);
DeliverFn g_deliver = nullptr;
DeliverFn g_units = nullptr;

int g_token = 0;

struct CountryState {
    void* entry = nullptr;
    void* country = nullptr;
    int states = 0;
    bool known = false;   // updated in full since the game was entered (with these arrays)
    bool marked = false;
};
std::vector<CountryState> g_state;  // per index; main thread only
void* g_lastEntries = nullptr;
void* g_lastRecords = nullptr;
int g_lastCount = -1;

// This hour's decision: written on the main thread before the update starts, read by its jobs.
std::vector<uint8_t> g_skip;                          // per record index
std::vector<std::pair<uintptr_t, int>> g_skipEntries;  // sorted entry pointers
uint8_t* g_recBase = nullptr;
std::atomic<bool> g_inHour{false};

volatile LONG64 g_fullHours = 0, g_keptHours = 0;
volatile LONG64 g_hourTicks = 0;  // QueryPerformanceCounter ticks inside the hourly update
int g_logged = 0;

bool SkipRecord(void* rec) {
    if (!g_inHour.load(std::memory_order_acquire)) return false;
    uint8_t* r = (uint8_t*)rec;
    if (r < g_recBase) return false;
    size_t d = (size_t)(r - g_recBase);
    if (d % kRecordSize) return false;
    size_t i = d / kRecordSize;
    return i < g_skip.size() && g_skip[i];
}

bool SkipEntry(void* entry) {
    if (!g_inHour.load(std::memory_order_acquire)) return false;
    auto it = std::lower_bound(g_skipEntries.begin(), g_skipEntries.end(), std::make_pair((uintptr_t)entry, INT_MIN));
    return it != g_skipEntries.end() && it->first == (uintptr_t)entry;
}

void ClearStates() {
    g_state.clear();
    g_lastEntries = g_lastRecords = nullptr;
    g_lastCount = -1;
}

void InternToken() { g_token = Engine::Intern(kFlagName); }

void LogMark(void* country, bool marked) {
    if (g_logged >= 200) return;
    if (++g_logged == 200) Log("supply_inactive: (no more changes logged this session)");
    int tag = *(int*)((uint8_t*)country + kCountryTag);
    Log("supply_inactive: %s %s", Engine::CountryTagName(tag).c_str(),
        marked ? "marked inactive (its supply updated weekly)" : "active again (its supply updated every hour)");
}

// Main thread, at the start of the hourly update: which countries keep last week's record this hour.
bool Decide(void* supply) {
    uint8_t* s = (uint8_t*)supply;
    void** entries = *(void***)(s + kEntries);
    uint8_t* recs = *(uint8_t**)(s + kRecords);
    int count = std::min(*(int*)(s + kEntryCount), *(int*)(s + kRecordCount));
    if (!entries || !recs || count <= 0) return false;
    if ((void*)entries != g_lastEntries || (void*)recs != g_lastRecords || count != g_lastCount) {
        g_state.assign((size_t)count, CountryState());  // moved or resized: everyone in full once
        g_lastEntries = entries;
        g_lastRecords = recs;
        g_lastCount = count;
    }
    int hours = Engine::GameDateHours();
    int day = hours / 24, hour = hours % 24;
    g_skip.assign((size_t)count, 0);
    g_skipEntries.clear();
    long long full = 0, kept = 0;
    for (int i = 0; i < count; ++i) {
        uint8_t* entry = (uint8_t*)entries[i];
        if (!entry) continue;
        uint8_t* country = *(uint8_t**)(entry + kEntryCountry);
        if (!country) continue;
        int states = *(int*)(country + kCountryStates);
        bool marked = Engine::CountryHasFlag(country, g_token);
        CountryState& st = g_state[(size_t)i];
        if (st.entry != entry || st.country != country) {
            st = CountryState();
            st.entry = entry;
            st.country = country;
        }
        if (marked != st.marked) LogMark(country, marked);
        st.marked = marked;
        bool due = (day + i) % 7 == 0 && hour == i % 24;
        if (marked && st.known && states > 0 && st.states == states && !due) {
            g_skip[(size_t)i] = 1;
            g_skipEntries.emplace_back((uintptr_t)entry, i);
            ++kept;
        } else {
            st.known = true;
            st.states = states;
            if (states > 0) ++full;
        }
    }
    std::sort(g_skipEntries.begin(), g_skipEntries.end());
    g_recBase = recs;
    InterlockedAdd64(&g_fullHours, full);
    InterlockedAdd64(&g_keptHours, kept);
    return kept > 0;
}

void HourlyDetour(void* supply, char hourly) {
    if (!hourly || !g_token || !supply) {
        g_hourly(supply, hourly);
        return;
    }
    bool any = Decide(supply);
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    g_inHour.store(any, std::memory_order_release);
    g_hourly(supply, hourly);
    g_inHour.store(false, std::memory_order_release);
    QueryPerformanceCounter(&t1);
    InterlockedAdd64(&g_hourTicks, t1.QuadPart - t0.QuadPart);
}

void ResetDetour(void* rec) {
    if (!SkipRecord(rec)) g_reset(rec);
}
void FillADetour(void* rec, void* supply, void* entry) {
    if (!SkipRecord(rec)) g_fillA(rec, supply, entry);
}
void FillBDetour(void* rec, void* supply, void* entry) {
    if (!SkipRecord(rec)) g_fillB(rec, supply, entry);
}
void FillCDetour(void* rec, void* supply, void* entry, void* recs) {
    if (!SkipRecord(rec)) g_fillC(rec, supply, entry, recs);
}
void FillDDetour(void* rec, void* supply, void* entry, void* recs) {
    if (!SkipRecord(rec)) g_fillD(rec, supply, entry, recs);
}
void EntryRebuildDetour(void* entry) {
    if (!SkipEntry(entry)) g_entryRebuild(entry);
}
void RecordBuildDetour(void* entry) {
    if (!SkipEntry(entry)) g_recordBuild(entry);
}
void PrepareDetour(void* rec, void* entry) {
    if (!SkipEntry(entry)) g_prepare(rec, entry);
}
void DeliverDetour(void* entry, void* provinces) {
    if (!SkipEntry(entry)) g_deliver(entry, provinces);
}
void UnitsDetour(void* entry, void* records) {
    if (!SkipEntry(entry)) g_units(entry, records);
}
void FlowDetour(void* rec, void* supply, void* entry, void* recs) {
    if (!SkipRecord(rec)) g_flow(rec, supply, entry, recs);
}

struct HookDef {
    const char* name;
    const char* pattern;
    void* detour;
    void** original;
    uint8_t* target;
};

}  // namespace

void SupplyInactiveStats(char* buf, size_t size) {
    long long full = InterlockedExchange64(&g_fullHours, 0), kept = InterlockedExchange64(&g_keptHours, 0);
    long long ticks = InterlockedExchange64(&g_hourTicks, 0);
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    sprintf_s(buf, size, "; supply: %lld country-hours in full, %lld kept (inactive), the hourly update %.2f s",
              full, kept, (double)ticks / (double)f.QuadPart);
}

bool SupplyInactiveInit() {
    HookDef hooks[] = {
        {"supply_hourly", kSigSupplyHourly, (void*)&HourlyDetour, (void**)&g_hourly, nullptr},
        {"supply_record_reset", kSigSupplyRecordReset, (void*)&ResetDetour, (void**)&g_reset, nullptr},
        {"supply_record_fill_a", kSigSupplyRecordFillA, (void*)&FillADetour, (void**)&g_fillA, nullptr},
        {"supply_record_fill_b", kSigSupplyRecordFillB, (void*)&FillBDetour, (void**)&g_fillB, nullptr},
        {"supply_record_fill_c", kSigSupplyRecordFillC, (void*)&FillCDetour, (void**)&g_fillC, nullptr},
        {"supply_record_fill_d", kSigSupplyRecordFillD, (void*)&FillDDetour, (void**)&g_fillD, nullptr},
        {"supply_entry_rebuild", kSigSupplyEntryRebuild, (void*)&EntryRebuildDetour, (void**)&g_entryRebuild, nullptr},
        {"supply_record_build", kSigSupplyRecordBuild, (void*)&RecordBuildDetour, (void**)&g_recordBuild, nullptr},
        {"supply_record_prepare", kSigSupplyRecordPrepare, (void*)&PrepareDetour, (void**)&g_prepare, nullptr},
        {"supply_flow_job", kSigSupplyFlowJob, (void*)&FlowDetour, (void**)&g_flow, nullptr},
        {"supply_deliveries", kSigSupplyDeliveries, (void*)&DeliverDetour, (void**)&g_deliver, nullptr},
        {"supply_units", kSigSupplyUnits, (void*)&UnitsDetour, (void**)&g_units, nullptr},
    };
    for (auto& h : hooks) {
        h.target = SigFindUnique(h.name, h.pattern);
        if (!h.target) {
            Log("supply_inactive: %s was not found as analysed; off (supply as the game does it)", h.name);
            return false;
        }
    }
    if (!Engine::ResolveCountryFlags()) {
        Log("supply_inactive: the country flags were not found as analysed; off");
        return false;
    }
    OnLexerReady(&InternToken);
    OnGameEntering(&ClearStates);
    size_t queued = 0;
    for (; queued < sizeof hooks / sizeof hooks[0]; ++queued) {
        HookDef& h = hooks[queued];
        if (!HookQueue(h.target, h.detour, h.original, "supply_inactive")) break;
    }
    if (queued < sizeof hooks / sizeof hooks[0]) {
        for (size_t i = 0; i < queued; ++i) HookUnqueue(hooks[i].target);
        Log("supply_inactive: hook %s failed; off", hooks[queued].name);
        return false;
    }
    Log("supply_inactive: countries with the flag %s get their supply updated weekly (%s)", kFlagName,
        DescribeAddress(hooks[0].target).c_str());
    return true;
}
