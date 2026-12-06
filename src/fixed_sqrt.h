#pragma once
// The game's fixed-point square root (1.20.1), step for step: values are fixed point with 5 decimals
// (100000 = 1.0). tools/sqrt_check.cpp compares MapDistance with the game's code for every input.
#include <cstdint>

namespace fixed_sqrt {

inline int64_t Mul(int64_t a, int64_t b) { return (int64_t)((uint64_t)a * (uint64_t)b); }  // wraps like imul

// 0x142579040: Newton's method from x/2 until the square is within 1% of x.
inline int64_t Root(int64_t x) {
    if (x < 2) return 0;
    int64_t r = x < INT64_MAX ? Mul(x, 100000) / 200000 : 0xffffffff;
    int64_t tol = Mul(x, 1000) / 100000;
    int64_t d, step;
    do {
        d = Mul(r, r) / 100000 - x;
        if (Mul(r, 2) == 0 || (uint64_t)d + 0x7ffffffffffffffeull > 0xfffffffffffffffcull)
            step = 0xffffffff;
        else
            step = Mul(d, 100000) / Mul(r, 2);
        r -= step;
    } while ((d > tol || d < -tol) && step != 0);
    return r;
}

// 0x1425767d0: small values scaled up by 100, large ones down by 100 per step (the root then times 10).
inline int64_t Sqrt(int64_t x) {
    if (x <= 10000) return Mul(Root(Mul(x, 100)), 10000) / 100000;
    int n = 0;
    while (x >= 3000000000ll) { x = Mul(x, 1000) / 100000; ++n; }
    int64_t r = Root(x);
    for (; n > 0; --n) r = Mul(r, 10);
    return r;
}

// 0x1425768b0: the root of an int (a squared map distance), as fixed point.
inline int64_t MapDistance(int32_t p) {
    if (p <= 0) return 0;
    if ((uint32_t)p & 0xffe00000u) return (int64_t)((uint64_t)Sqrt((int64_t)((uint32_t)p >> 10) * 100000) << 5);
    return Sqrt((int64_t)p * 100000);
}

// The table form (map_distance): every positive input's result is TableRoot(k) << shift, k below 2^21,
// each TableRoot above 0 and below 2^32 (tools/sqrt_check.cpp checks both for every input).
inline uint32_t TableKey(uint32_t p, int* shift) {
    *shift = (p & 0xffe00000u) ? 5 : 0;
    return *shift ? p >> 10 : p;
}
inline uint32_t TableRoot(uint32_t k) { return (uint32_t)Sqrt((int64_t)k * 100000); }

}  // namespace fixed_sqrt
