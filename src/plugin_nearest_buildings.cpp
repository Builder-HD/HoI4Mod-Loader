// nearest_buildings (engine tier, needs lifecycle): the game keeps, per country, a list of the provinces
// it controls that have one of a list of buildings (FUN_140f25760, level > 0; items of 0x18+ bytes, the
// province at +0x10) and a table with each province's nearest item (FUN_140f24b70: for every province
// 1..N every item, FUN_140f27070(out, province, item province), the first strictly nearest below
// 0x1869e7960, else none). Each change of a province's controller (FUN_140f21fe0) moves an item between
// two countries' lists and flags both, and the next update rebuilds each flagged table in full:
// provinces x items distances (13 to 45 million a day on a 6-copy map at war, NOTES.md V17.4).
//
// This hook updates the table from what changed since the last build instead, with the same result
// bit for bit (multiplayer stays in sync):
// - The list as of the last build is kept per country (item pointer and province), and a bit per
//   province: no item within the bound then.
// - Items in both lists keep their distances (FUN_140f27070 reads only static map data). The longest
//   run of them in unchanged relative order is "unmoved"; the others "moved" (the game removes by
//   swapping in the last item). New items are "appended".
// - A province whose table entry is an unmoved kept item B: the nearest is B or a new or moved item
//   (a kept item cannot be nearer than B; one as near as B came after B and still does), ties to the
//   first in the list as the game's loop does.
// - A province with no item before (its bit): the nearest is among the new items.
// - Any other province (its item removed, moved, or the entry cleared): all items, as the game does.
// Anything not as expected (another table, its size or array changed, a duplicate item, a first build
// after a game was entered) is a full build by the game's own code.
//
// [diagnostics] nearest_check = 1: every update also runs the game's full build and compares the
// tables province by province (the item, so the tie too); differences are logged, the game's table
// is kept. NOTES.md V18.
#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "lifecycle.h"
#include "loader.h"
#include "signatures.h"

namespace {

const int64_t kBound = 0x1869e7960;  // the game's start value: farther is "none"

typedef void (*RebuildFn)(uint8_t* table);
typedef int64_t* (*DistanceFn)(int64_t* out, int a, int b);
RebuildFn g_original = nullptr;
DistanceFn g_distance = nullptr;
bool g_check = false;

struct Item {
    uint8_t* ptr;
    int province;
};
struct State {
    uint8_t** list = nullptr;   // +0x18 at the last build
    uint8_t** table = nullptr;  // +0x30
    int count = 0;              // +0x3c
    std::vector<Item> items;
    std::vector<uint64_t> none;  // bit p: no item within the bound at the last build
};

SRWLOCK g_lock = SRWLOCK_INIT;
std::unordered_map<uint8_t*, State*> g_states;
volatile LONG64 g_full = 0, g_incremental = 0, g_rescanned = 0, g_distances = 0, g_checked = 0, g_differ = 0;
volatile LONG g_loggedDiffs = 0;

int64_t Distance(int a, int b) {
    int64_t d = 0;
    g_distance(&d, a, b);
    return d;
}

uint8_t** List(uint8_t* t) { return *(uint8_t***)(t + 0x18); }
int ListCount(uint8_t* t) { return *(int*)(t + 0x24); }
uint8_t** Table(uint8_t* t) { return *(uint8_t***)(t + 0x30); }
int TableCount(uint8_t* t) { return *(int*)(t + 0x3c); }
int ItemProvince(uint8_t* item) { return *(int*)(item + 0x10); }

State* StateOf(uint8_t* t, bool create) {
    AcquireSRWLockShared(&g_lock);
    auto it = g_states.find(t);
    State* s = it == g_states.end() ? nullptr : it->second;
    ReleaseSRWLockShared(&g_lock);
    if (s || !create) return s;
    AcquireSRWLockExclusive(&g_lock);
    State*& slot = g_states[t];
    if (!slot) slot = new State();
    s = slot;
    ReleaseSRWLockExclusive(&g_lock);
    return s;
}

// After a build (the game's or ours): what the next update starts from.
void Remember(State& s, uint8_t* t) {
    s.list = List(t);
    s.table = Table(t);
    s.count = TableCount(t);
    int n = ListCount(t);
    s.items.resize(n);
    for (int i = 0; i < n; ++i) s.items[i] = {s.list[i], ItemProvince(s.list[i])};
    s.none.assign((s.count + 63) / 64, 0);
    for (int p = 1; p < s.count; ++p)
        if (!s.table[p]) s.none[p >> 6] |= 1ull << (p & 63);
}

// The new table into out[0..count) (out[0] untouched). False: not possible, build in full.
bool Update(State& s, uint8_t* t, std::vector<uint8_t*>& out) {
    if (s.items.empty() || s.list == nullptr) return false;
    uint8_t** list = List(t);
    uint8_t** table = Table(t);
    int n = ListCount(t), count = TableCount(t);
    if (table != s.table || count != s.count || count < 2 || n <= 0) return false;

    // The new list: each item's index; kept items' old index.
    std::unordered_map<uint8_t*, int> oldIndex, newIndex;
    oldIndex.reserve(s.items.size() * 2);
    newIndex.reserve((size_t)n * 2);
    for (int i = 0; i < (int)s.items.size(); ++i)
        if (!oldIndex.emplace(s.items[i].ptr, i).second) return false;
    std::vector<int> old(n, -1);  // old index of a kept item, -1 for a new one
    for (int i = 0; i < n; ++i) {
        if (!newIndex.emplace(list[i], i).second) return false;  // the same item twice
        auto it = oldIndex.find(list[i]);
        if (it != oldIndex.end() && s.items[it->second].province == ItemProvince(list[i])) old[i] = it->second;
    }
    // Unmoved: the longest run of kept items whose old indices rise in the new order.
    std::vector<int> tailIndex, tailValue, parent(n, -1);
    for (int i = 0; i < n; ++i) {
        if (old[i] < 0) continue;
        int k = (int)(std::lower_bound(tailValue.begin(), tailValue.end(), old[i]) - tailValue.begin());
        if (k > 0) parent[i] = tailIndex[k - 1];
        if (k == (int)tailValue.size()) {
            tailValue.push_back(old[i]);
            tailIndex.push_back(i);
        } else {
            tailValue[k] = old[i];
            tailIndex[k] = i;
        }
    }
    std::vector<char> unmoved(n, 0);
    for (int i = tailIndex.empty() ? -1 : tailIndex.back(); i >= 0; i = parent[i]) unmoved[i] = 1;
    std::vector<int> fresh, candidates;  // new items; new and moved items (in list order)
    for (int i = 0; i < n; ++i) {
        if (old[i] < 0) fresh.push_back(i);
        if (!unmoved[i]) candidates.push_back(i);
    }
    // Cost check: rebuilding the provinces that need all items may not pay.
    long long rescan = 0;
    for (int p = 1; p < count; ++p) {
        uint8_t* b = table[p];
        if (b) {
            auto it = newIndex.find(b);
            if (it == newIndex.end() || !unmoved[it->second]) ++rescan;
        } else if (!(s.none[p >> 6] >> (p & 63) & 1)) {
            ++rescan;
        }
    }
    long long work = rescan * n + (long long)(count - rescan) * (1 + (long long)candidates.size());
    if (work * 2 > (long long)(count - 1) * n) return false;

    out.assign(count, nullptr);
    long long distances = 0;
    for (int p = 1; p < count; ++p) {
        uint8_t* b = table[p];
        int winner = -1;
        int64_t best = kBound;
        int bIndex = -1;
        if (b) {
            auto it = newIndex.find(b);
            if (it != newIndex.end() && unmoved[it->second]) bIndex = it->second;
        }
        if (bIndex >= 0) {
            winner = bIndex;
            best = Distance(p, ItemProvince(list[bIndex]));
            ++distances;
            for (int c : candidates) {
                int64_t d = Distance(p, ItemProvince(list[c]));
                ++distances;
                if (d < best || (d == best && c < winner)) {
                    best = d;
                    winner = c;
                }
            }
        } else if (!b && (s.none[p >> 6] >> (p & 63) & 1)) {
            for (int c : fresh) {
                int64_t d = Distance(p, ItemProvince(list[c]));
                ++distances;
                if (d < best) {
                    best = d;
                    winner = c;
                }
            }
        } else {
            InterlockedIncrement64(&g_rescanned);
            for (int c = 0; c < n; ++c) {
                int64_t d = Distance(p, ItemProvince(list[c]));
                ++distances;
                if (d < best) {
                    best = d;
                    winner = c;
                }
            }
        }
        out[p] = winner >= 0 ? list[winner] : nullptr;
    }
    InterlockedAdd64(&g_distances, distances);
    return true;
}

void RebuildDetour(uint8_t* t) {
    if (!t || ListCount(t) == 0) {  // the game's reset path (no items): its own code
        g_original(t);
        if (t) {
            if (State* s = StateOf(t, false)) s->items.clear();
        }
        return;
    }
    State* s = StateOf(t, true);
    std::vector<uint8_t*> out;
    bool done = Update(*s, t, out);
    if (done && !g_check) {
        uint8_t** table = Table(t);
        for (int p = 1; p < (int)out.size(); ++p) table[p] = out[p];
        InterlockedIncrement64(&g_incremental);
    } else {
        g_original(t);
        InterlockedIncrement64(&g_full);
        if (done) {  // check mode: compare with the game's table
            InterlockedIncrement64(&g_incremental);
            InterlockedIncrement64(&g_checked);
            uint8_t** table = Table(t);
            int differ = 0;
            for (int p = 1; p < (int)out.size(); ++p) {
                if (table[p] == out[p]) continue;
                ++differ;
                if (InterlockedIncrement(&g_loggedDiffs) <= 20) {
                    int gp = table[p] ? ItemProvince(table[p]) : 0, op = out[p] ? ItemProvince(out[p]) : 0;
                    Log("nearest_buildings: CHECK province %d: the game's item %p (province %d, distance %lld), the update's %p "
                        "(province %d, distance %lld)",
                        p, (void*)table[p], gp, gp ? (long long)Distance(p, gp) : -1, (void*)out[p], op,
                        op ? (long long)Distance(p, op) : -1);
                }
            }
            if (differ) InterlockedIncrement64(&g_differ);
        }
    }
    Remember(*s, t);
}

void ClearStates() {
    AcquireSRWLockExclusive(&g_lock);
    for (auto& kv : g_states) delete kv.second;
    g_states.clear();
    ReleaseSRWLockExclusive(&g_lock);
}

}  // namespace

void NearestBuildingsSetCheck(bool on) {
    g_check = on;
    if (on) Log("Diagnostics: nearest_buildings check ON (every update also builds in full and compares)");
}

void NearestBuildingsStats(char* buf, size_t size) {
    long long full = InterlockedExchange64(&g_full, 0), inc = InterlockedExchange64(&g_incremental, 0);
    long long rescanned = InterlockedExchange64(&g_rescanned, 0), dist = InterlockedExchange64(&g_distances, 0);
    long long checked = InterlockedExchange64(&g_checked, 0), differ = InterlockedExchange64(&g_differ, 0);
    if (g_check)
        sprintf_s(buf, size, "; nearest tables: %lld updated (%lld distances, %lld provinces in full), %lld built in full, "
                  "checked %lld, %lld differed", inc, dist, rescanned, full, checked, differ);
    else
        sprintf_s(buf, size, "; nearest tables: %lld updated (%lld distances, %lld provinces in full), %lld built in full",
                  inc, dist, rescanned, full);
}

bool NearestBuildingsInit() {
    uint8_t* rebuild = SigFindUnique("nearest_buildings_rebuild", kSigNearestRebuild);
    uint8_t* distance = SigFindUnique("nearest_buildings_distance", kSigNearestDistance);
    if (!rebuild || !distance) {
        Log("nearest_buildings: the table's code was not found as analysed; off (the game builds in full)");
        return false;
    }
    if (SigRipTarget(rebuild + kNearestRebuildDistanceCall, 1, 5) != distance) {
        Log("nearest_buildings: the table's distance call leads elsewhere than analysed; off");
        return false;
    }
    g_distance = (DistanceFn)distance;
    OnGameEntering(&ClearStates);
    void* trampoline = nullptr;
    if (!HookQueue(rebuild, (void*)&RebuildDetour, &trampoline, "nearest_buildings")) {
        Log("nearest_buildings: hook failed; off");
        return false;
    }
    g_original = (RebuildFn)trampoline;
    Log("nearest_buildings: nearest-building tables updated from what changed (%s)", DescribeAddress(rebuild).c_str());
    return true;
}
