// Border statistics of a provinces.bmp (NOTES.md V7.2): areas (4-connected same-colour regions, as the
// border builder 0x141bb61b0 labels them), distinct adjacent colour pairs, border chains (connected runs of
// pixel edges between one pair, about the builder's border records: 1-2.5 % fewer than the game makes),
// and junctions (lattice points with 3 or 4 border edges, which the builder numbers too).
// Build: cl /O2 /EHsc /std:c++17 tools/border_counts.cpp    Run: border_counts.exe <mod>/map/provinces.bmp
#include <cstdio>
#include <cstdint>
#include <vector>
#include <unordered_set>

static std::vector<uint32_t> par;
static uint32_t Find(uint32_t a) { while (par[a] != a) { par[a] = par[par[a]]; a = par[a]; } return a; }
static void Unite(uint32_t a, uint32_t b) { a = Find(a); b = Find(b); if (a != b) par[a < b ? b : a] = a < b ? a : b; }
static uint32_t New() { par.push_back((uint32_t)par.size()); return (uint32_t)par.size() - 1; }
static uint64_t Count() { uint64_t n = 0; for (uint32_t i = 0; i < par.size(); ++i) n += Find(i) == i; return n; }

int main(int argc, char** argv) {
    if (argc < 2) { printf("bcount provinces.bmp\n"); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { printf("cannot open\n"); return 1; }
    uint8_t hdr[54];
    fread(hdr, 1, 54, f);
    uint32_t off = *(uint32_t*)(hdr + 10);
    int32_t w = *(int32_t*)(hdr + 18), h = *(int32_t*)(hdr + 22);
    uint16_t bpp = *(uint16_t*)(hdr + 28);
    bool bottomUp = h > 0; if (h < 0) h = -h;
    if (bpp != 24) { printf("bpp %d\n", bpp); return 1; }
    size_t stride = ((size_t)w * 3 + 3) & ~(size_t)3;
    std::vector<uint32_t> px((size_t)w * h);
    std::vector<uint8_t> row(stride);
    fseek(f, off, SEEK_SET);
    for (int r = 0; r < h; ++r) {
        fread(row.data(), 1, stride, f);
        int y = bottomUp ? h - 1 - r : r;
        for (int x = 0; x < w; ++x) px[(size_t)y * w + x] = row[x * 3] | row[x * 3 + 1] << 8 | row[x * 3 + 2] << 16;
    }
    fclose(f);
    auto C = [&](int x, int y) { return px[(size_t)y * w + x]; };
    auto Pair = [](uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 24 | b : (uint64_t)b << 24 | a; };

    // Areas.
    {
        par.clear();
        std::vector<uint32_t> prev(w), cur(w);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                uint32_t c = C(x, y), l = UINT32_MAX;
                if (x && C(x - 1, y) == c) l = cur[x - 1];
                if (y && C(x, y - 1) == c) { if (l == UINT32_MAX) l = prev[x]; else Unite(l, prev[x]); }
                cur[x] = l == UINT32_MAX ? New() : l;
            }
            std::swap(prev, cur);
        }
        printf("map %d x %d\nareas %llu\n", w, h, (unsigned long long)Count());
    }
    std::unordered_set<uint32_t> colours(px.begin(), px.end());
    printf("colours %zu\n", colours.size());

    // Pairs and chains. Edges: H(x, vy) between pixels (x, vy-1) and (x, vy), vertices (x, vy)-(x+1, vy);
    // V(vx, y) between pixels (vx-1, y) and (vx, y), vertices (vx, y)-(vx, y+1).
    for (int variant = 0; variant < 2; ++variant) {
        par.clear();
        std::unordered_set<uint64_t> pairs;
        const uint32_t NONE = UINT32_MAX;
        std::vector<uint32_t> vPrev(w + 1, NONE), vCur(w + 1, NONE), hCur(w, NONE);
        std::vector<uint64_t> vPrevK(w + 1), vCurK(w + 1), hCurK(w);
        // Vertex (vx, vy) is a junction if 3+ distinct colours touch it.
        auto Junction = [&](int vx, int vy) {
            uint32_t c[4]; int n = 0;
            for (int dy = -1; dy <= 0; ++dy) for (int dx = -1; dx <= 0; ++dx) {
                int x = vx + dx, y = vy + dy;
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                uint32_t v = C(x, y); bool seen = false;
                for (int i = 0; i < n; ++i) seen |= c[i] == v;
                if (!seen) c[n++] = v;
            }
            return n >= 3;
        };
        for (int vy = 0; vy <= h; ++vy) {
            // H edges on vertex row vy.
            for (int x = 0; x < w; ++x) {
                hCur[x] = NONE;
                if (vy == 0 || vy == h) continue;
                uint32_t a = C(x, vy - 1), b = C(x, vy);
                if (a == b) continue;
                uint64_t k = Pair(a, b);
                if (variant == 0) pairs.insert(k);
                uint32_t l = New();
                hCur[x] = l; hCurK[x] = k;
                // Vertex (x, vy): previous H edge and the V edge from above.
                bool j = variant == 1 && Junction(x, vy);
                if (!j) {
                    if (x && hCur[x - 1] != NONE && hCurK[x - 1] == k) Unite(l, hCur[x - 1]);
                    if (vPrev[x] != NONE && vPrevK[x] == k) Unite(l, vPrev[x]);
                }
                // Vertex (x+1, vy): V edge from above.
                bool j2 = variant == 1 && Junction(x + 1, vy);
                if (!j2 && vPrev[x + 1] != NONE && vPrevK[x + 1] == k) Unite(l, vPrev[x + 1]);
            }
            if (vy == h) break;
            // V edges on pixel row vy (vertices (vx, vy)-(vx, vy+1)).
            for (int vx = 0; vx <= w; ++vx) {
                vCur[vx] = NONE;
                if (vx == 0 || vx == w) continue;
                uint32_t a = C(vx - 1, vy), b = C(vx, vy);
                if (a == b) continue;
                uint64_t k = Pair(a, b);
                if (variant == 0) pairs.insert(k);
                uint32_t l = New();
                vCur[vx] = l; vCurK[vx] = k;
                bool j = variant == 1 && Junction(vx, vy);
                if (!j) {
                    if (vPrev[vx] != NONE && vPrevK[vx] == k) Unite(l, vPrev[vx]);
                    if (hCur[vx - 1] != NONE && hCurK[vx - 1] == k) Unite(l, hCur[vx - 1]);
                    if (vx < w && hCur[vx] != NONE && hCurK[vx] == k) Unite(l, hCur[vx]);
                }
            }
            std::swap(vPrev, vCur); std::swap(vPrevK, vCurK);
        }
        if (variant == 0) printf("pairs %zu\nedges %zu\n", pairs.size(), par.size());
        printf("chains%s %llu\n", variant ? "_junction_split" : "", (unsigned long long)Count());
    }
    // Junctions: interior lattice vertices with 3 or 4 border edges.
    {
        unsigned long long j = 0;
        for (int vy = 1; vy < h; ++vy)
            for (int vx = 1; vx < w; ++vx) {
                uint32_t a = C(vx - 1, vy - 1), b = C(vx, vy - 1), c = C(vx - 1, vy), d = C(vx, vy);
                int n = (a != b) + (c != d) + (a != c) + (b != d);
                j += n >= 3;
            }
        printf("junctions %llu\n", j);
    }
    return 0;
}
