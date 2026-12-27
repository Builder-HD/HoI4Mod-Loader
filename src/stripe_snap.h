// Keeping the shader ids whole when the game halves the stripe texture (NOTES.md M16). Pure code,
// tested by tests/shader_patterns_test.cpp.
//
// The CPU image of CMapSecondaryMask is map-sized (5632 x 2048), the texture the shaders read is
// half of that: every texel is the average of a 2 x 2 block. An area's fill id sits in the alpha
// byte, so a block across an area's edge averages to a value that is no id (the vanilla function then
// draws it as stripes in the area's colour) or to another area's id. So after the game has painted
// the image, every block holding both an id and something else gets one value: the id most of its
// pixels have. An area grows by at most one map pixel.
#pragma once

#include <stdint.h>

#include <vector>

namespace StripeSnap {

struct Block {
    uint32_t at;    // index of the block's first pixel
    uint32_t rgba;  // the value all four pixels get
};

// The value a block of four pixels gets; false if it is uniform or holds no id (alpha lo .. 254).
inline bool Resolve(const uint32_t p[4], int lo, uint32_t* rgba) {
    if (p[0] == p[1] && p[0] == p[2] && p[0] == p[3]) return false;
    int best = 0;
    for (int i = 0; i < 4; ++i) {
        int alpha = (int)(p[i] >> 24);
        if (alpha < lo || alpha > 254) continue;
        int n = 0;
        for (int k = 0; k < 4; ++k) n += p[k] == p[i];
        if (n > best) best = n, *rgba = p[i];
    }
    return best > 0;
}

// Collects the image's mixed blocks (after a repaint of the whole image).
inline void Find(const uint32_t* image, int width, int height, int lo, std::vector<Block>* out) {
    out->clear();
    for (int y = 0; y + 1 < height; y += 2) {
        const uint32_t* a = image + (size_t)y * width;
        const uint32_t* b = a + width;
        for (int x = 0; x + 1 < width; x += 2) {
            const uint32_t p[4] = {a[x], a[x + 1], b[x], b[x + 1]};
            uint32_t rgba;
            if (Resolve(p, lo, &rgba)) out->push_back({(uint32_t)((size_t)y * width + x), rgba});
        }
    }
}

// Writes them. Also after a paint of single provinces, which can paint over a block's pixels: the
// blocks stay the same until the areas change, and that repaints the whole image.
inline void Write(uint32_t* image, int width, const std::vector<Block>& blocks) {
    for (const Block& b : blocks) {
        uint32_t* p = image + b.at;
        p[0] = p[1] = p[width] = p[width + 1] = b.rgba;
    }
}

}  // namespace StripeSnap
