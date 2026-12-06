// map_distance (engine tier): the game's map distances (0x1425768b0, the length of a squared pixel
// distance as 5-decimal fixed point) come from a table instead of the game's Newton loop (0x142579040,
// with a 64-bit divide in each step; about 36 ns a call). On big maps at war most calls come from the
// main thread: after a province changes hands a country's table of its nearest buildings is rebuilt,
// every province against every building (0x140f24b70; tens of millions a day on 6 copies); supply asks
// too (0x1412af0c0). The results are the game's own, bit for bit: every input in 1..2^31-1 needs the root of
// k * 100000 for one k below 2^21 (k = the input, or the input >> 10 for inputs from 2^21 up, whose
// result the game shifts left by 5), so an 8 MiB table of uint32 (each result below 1.45e8) holds all
// of them. A slot is filled on first use by src/fixed_sqrt.h, the game's loop step for step
// (tools/sqrt_check.cpp compares it with the game's code for every input). Threads may fill one slot
// at once: both write the same value. NOTES.md V17.
#include <windows.h>

#include <stdint.h>
#include <string.h>

#include "fixed_sqrt.h"
#include "loader.h"
#include "signatures.h"

namespace {

const uint32_t kTableSize = 1u << 21;
volatile uint32_t* g_table = nullptr;
volatile LONG64 g_calls = 0, g_fills = 0;
bool g_count = false;

typedef int64_t* (*MapDistanceFn)(int64_t* out, uint32_t squared);
MapDistanceFn g_original = nullptr;

uint32_t Root(uint32_t k) {
    uint32_t v = g_table[k];
    if (v) return v;
    v = (uint32_t)fixed_sqrt::Sqrt((int64_t)k * 100000);
    g_table[k] = v;
    if (g_count) InterlockedIncrement64(&g_fills);
    return v;
}

int64_t* MapDistanceDetour(int64_t* out, uint32_t squared) {
    if (g_count) InterlockedIncrement64(&g_calls);
    if ((int32_t)squared <= 0) {
        *out = 0;
    } else if (squared & 0xffe00000u) {
        *out = (int64_t)Root(squared >> 10) << 5;
    } else {
        *out = Root(squared);
    }
    return out;
}

bool CallTargets(uint8_t* fn, const size_t* calls, size_t n, uint8_t* want) {
    for (size_t i = 0; i < n; ++i)
        if (SigRipTarget(fn + calls[i], 1, 5) != want) return false;
    return true;
}

}  // namespace

void MapDistanceStats(long long* calls, long long* fills) {
    *calls = InterlockedExchange64(&g_calls, 0);
    *fills = InterlockedExchange64(&g_fills, 0);
}

void MapDistanceCount(bool on) { g_count = on; }

bool MapDistanceInit() {
    uint8_t* dist = SigFindUnique("map_distance", kSigMapDistance);
    uint8_t* scale = SigFindUnique("fixed_sqrt_scale", kSigFixedSqrtScale);
    uint8_t* root = SigFindUnique("fixed_sqrt_root", kSigFixedSqrtRoot);
    if (!dist || !scale || !root) {
        Log("map_distance: the game's square root was not found as analysed; off (the game computes its distances)");
        return false;
    }
    if (!CallTargets(dist, kSigMapDistanceCalls, 2, scale) || !CallTargets(scale, kSigFixedSqrtScaleCalls, 2, root)) {
        Log("map_distance: the square root's calls lead elsewhere than analysed; off");
        return false;
    }
    g_table = (volatile uint32_t*)VirtualAlloc(nullptr, kTableSize * sizeof(uint32_t), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!g_table) {
        Log("map_distance: no memory for the table; off");
        return false;
    }
    // The game's code and the table agree before anything is hooked (samples across the range).
    g_original = (MapDistanceFn)dist;
    int differ = 0;
    uint32_t x = 0x9e3779b9u;
    for (int i = 0; i < 20000 && differ == 0; ++i) {
        x = x * 1664525u + 1013904223u;
        uint32_t p = i < 4096 ? (uint32_t)i : i < 8192 ? (uint32_t)(i - 4096) * 524287u : (x >> (x & 15));
        int64_t game = 0, mine = 0;
        g_original(&game, p);
        MapDistanceDetour(&mine, p);
        if (game != mine) {
            Log("map_distance: self-check: %u gives %lld in the game and %lld here; off", p, (long long)game, (long long)mine);
            ++differ;
        }
    }
    if (differ) {
        VirtualFree((void*)g_table, 0, MEM_RELEASE);
        g_table = nullptr;
        return false;
    }
    void* trampoline = nullptr;
    if (!HookQueue(dist, (void*)&MapDistanceDetour, &trampoline, "map_distance")) {
        Log("map_distance: hook failed; off");
        return false;
    }
    Log("map_distance: map distances from a table (%s; 8 MiB, filled on use; self-check of 20,000 inputs passed)",
        DescribeAddress(dist).c_str());
    return true;
}
