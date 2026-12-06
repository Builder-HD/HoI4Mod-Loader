// Checks the loader's copy of the game's fixed-point square root against the game's own code (NOTES.md V17):
// maps the bytes of 0x1425767d0..0x142579146 (the root 0x142579040 and its two wrappers, which call only
// each other) from a copy of hoi4.exe 1.20.1 into executable memory, then compares the original
// 0x1425768b0 (root of an int, the map distance's) with src/fixed_sqrt.h for every input 1..2^31-1, both
// computed and in map_distance's table form (k below 2^21, the root above 0 and below 2^32, the shift).
// Build: cl /O2 /EHsc /std:c++17 /I src tools/sqrt_check.cpp    Run: sqrt_check.exe <copy of hoi4.exe> [threads]
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include "fixed_sqrt.h"

static const uint64_t kBase = 0x140000000, kFrom = 0x1425767d0, kTo = 0x142579146, kDist = 0x1425768b0;

typedef int64_t* (*DistFn)(int64_t* out, uint32_t p);

int main(int argc, char** argv) {
    if (argc < 2) { printf("sqrt_check <copy of hoi4.exe> [threads]\n"); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { printf("cannot open %s\n", argv[1]); return 1; }
    std::vector<uint8_t> exe;
    {
        uint8_t buf[1 << 16]; size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) exe.insert(exe.end(), buf, buf + n);
        fclose(f);
    }
    auto* dos = (IMAGE_DOS_HEADER*)exe.data();
    auto* nt = (IMAGE_NT_HEADERS64*)(exe.data() + dos->e_lfanew);
    auto* sec = IMAGE_FIRST_SECTION(nt);
    uint32_t rvaFrom = (uint32_t)(kFrom - kBase), rvaTo = (uint32_t)(kTo - kBase);
    const uint8_t* src = nullptr;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i)
        if (rvaFrom >= sec[i].VirtualAddress && rvaTo <= sec[i].VirtualAddress + sec[i].SizeOfRawData)
            src = exe.data() + sec[i].PointerToRawData + (rvaFrom - sec[i].VirtualAddress);
    if (!src) { printf("range not in a section\n"); return 1; }
    // The block is position independent apart from its calls into itself.
    auto* mem = (uint8_t*)VirtualAlloc(nullptr, rvaTo - rvaFrom, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(mem, src, rvaTo - rvaFrom);
    DistFn orig = (DistFn)(mem + (kDist - kFrom));
    static const uint8_t kHead[] = {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0x85, 0xd2};
    if (memcmp(mem + (kDist - kFrom), kHead, sizeof kHead) != 0) { printf("not 1.20.1's code at 0x1425768b0\n"); return 1; }

    unsigned threads = argc > 2 ? atoi(argv[2]) : std::thread::hardware_concurrency();
    const uint64_t kEnd = 0x80000000ull, kChunk = 1 << 20;
    std::atomic<uint64_t> next{1}, bad{0}, done{0};
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            for (;;) {
                uint64_t a = next.fetch_add(kChunk);
                if (a >= kEnd) return;
                uint64_t b = a + kChunk < kEnd ? a + kChunk : kEnd;
                for (uint64_t p = a; p < b; ++p) {
                    int64_t o = 0;
                    orig(&o, (uint32_t)p);
                    int64_t m = fixed_sqrt::MapDistance((int32_t)p);
                    int shift;
                    uint32_t k = fixed_sqrt::TableKey((uint32_t)p, &shift);
                    int64_t full = fixed_sqrt::Sqrt((int64_t)k * 100000);
                    int64_t t = (int64_t)fixed_sqrt::TableRoot(k) << shift;
                    bool tableOk = k < (1u << 21) && full > 0 && full < (1ll << 32) && t == o;
                    if ((o != m || !tableOk) && bad.fetch_add(1) < 20)
                        printf("p %llu: game %lld, loader %lld, table %lld (k %u)\n", p, o, m, t, k);
                }
                uint64_t d = done.fetch_add(b - a) + (b - a);
                if ((d >> 20) % 256 == 0) printf("  %llu / %llu\n", d, kEnd - 1), fflush(stdout);
            }
        });
    for (auto& t : pool) t.join();
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    printf("checked 1..%llu (%u threads, %.0f s): %llu differ\n", kEnd - 1, threads, s, bad.load());

    // Timing, one thread: typical map distances (squared lengths up to 2000 px).
    volatile int64_t sink = 0;
    auto time = [&](auto fn) {
        auto a = std::chrono::steady_clock::now();
        uint32_t x = 12345;
        for (int i = 0; i < 4000000; ++i) {
            x = x * 1664525u + 1013904223u;
            uint32_t dx = (x >> 8) % 2000, dz = (x >> 20) % 2000;
            sink = sink + fn(dx * dx + dz * dz + 1);
        }
        return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - a).count() / 4000000;
    };
    static uint32_t table[1 << 21];
    auto lookup = [&](uint32_t p) {
        int shift;
        uint32_t k = fixed_sqrt::TableKey(p, &shift);
        if (!table[k]) table[k] = fixed_sqrt::TableRoot(k);
        return (int64_t)table[k] << shift;
    };
    double game = time([&](uint32_t p) { int64_t o; orig(&o, p); return o; });
    double computed = time([&](uint32_t p) { return fixed_sqrt::MapDistance((int32_t)p); });
    double filling = time(lookup), filled = time(lookup);
    printf("ns a call: game %.1f, loader computed %.1f, table %.1f (first pass, filling) %.1f (filled)\n", game, computed,
           filling, filled);
    return bad.load() ? 1 : 0;
}
