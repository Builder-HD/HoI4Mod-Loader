// province_limit: more than 65,535 provinces (NOTES.md V5 / V6). The engine keeps one province id per
// map pixel in a 16-bit index map (the provinces bitmap object at map + 0x830: +0x18 data, +0x20
// capacity, +0x24 size, +0x28 allocator, +0x30 / +0x34 width / height), built by FUN_1415e4180 on
// 1.20.1 from definition.csv's colours through a 2^24-entry 16-bit colour table. Province 65,536
// and above wrap around (row 65,536's id becomes 0, its colour "unknown"). Everything past the
// index map already uses int province ids. The loader makes the index map 32-bit:
//  - its own builder replaces the game's (4-byte pixels and colour table; a row's id is its
//    position in definition.csv where the 16-bit id the game stored agrees with it);
//  - every read of the index map (92 instructions in 47 functions, one signature each) loads a
//    dword at index * 4 instead of a word at index * 2.
//  - the border builder and renderer (NOTES.md V7.2 / V8) keep area labels, the lattice's chain slots
//    and border record numbers in 32 bits instead of 16, and the records' two province ids as ints (94
//    changes, tools/province_limit_borders.txt): above 65,535 areas the 16-bit labels wrapped and the
//    flood fill overran (a crash), above 65,535 records the later records drew as the earlier ones, and a
//    province id above 65,535 named another province (a crash in the border types of non-neighbours).
//  - the per-thread scratch buffer (4 MiB) is sized for the buildings loader, which takes (provinces +
//    states) x building slots bytes from it at once (59 slots on vanilla: more than 4 MiB from about
//    70,000 provinces on), and the allocator it uses is watched: the log warns past 90% of the buffer.
//  - supply (NOTES.md V10): the rail and river connection search from a supply node keeps provinces in
//    16-bit heap entries and a path table of two uint16 a province, and the connection records (the
//    connection map's and the flow paths') keep their from / to provinces as uint16, and so does the flow
//    search's table and heap, and a country's supply areas (their province, V17): all made ints (292
//    changes, 4 of them jumps to placed code, tools/province_limit_supply.txt). Above 65,535 a node's
//    search marked and read another province (a crash at the game's start) and hubs there got no supply;
//    the supply areas of such provinces were never reset and gathered entries every day (slower each day).
//  - the game's stale fix-up of definition.csv (NOTES.md V10.4): a run without the loader on such a map
//    writes map/definition.csv.fixed.csv with the ids wrapped at 65,536, and later runs load it. While
//    the index map is 32-bit, that copy is hidden from the game (the file stays on disk).
//  - land paths (NOTES.md V11): the land A* keeps a node a province with its own id and its parent as
//    uint16, its open set's push takes the id as a ushort, and its two caches key a province and a country,
//    or a province and its neighbour, as (a << 16) + b: the ids made ints and the keys one per pair (13
//    changes, 2 of them jumps to placed code, tools/province_limit_paths.txt). Above 65,535 a path there
//    popped province 0 (a crash) and the caches answered for another province.
//  - the AI searches (NOTES.md V12, V13): a breadth-first search of the AI around a province and the railway
//    gun AI's search keep their queue entries as a uint16 province and a depth: now the province's low 24
//    bits and a depth byte (11 changes, 3 of them jumps to placed code, tools/province_limit_ai.txt). Above
//    65,535 they searched from another province.
//  - naval distances (NOTES.md V14): the per-province sea node table is int16 (-1 = none) and the
//    triangular distance matrix's index signed 32-bit: above 32,767 sea nodes every distance read
//    "unreachable", above 46,340 the index overflowed. Node numbers read as uint16 (0xffff = none) and
//    the index unsigned: up to 65,534 sea nodes (18 changes, 8 of them jumps to placed code,
//    tools/province_limit_naval.txt). Applied on every map, its own part.
// The borders apply on every map (NOTES.md V9: vanilla's counts fit 16 bits, but a map can pass 65,535
// border records or areas long before 65,535 provinces), the scratch buffer when the buildings need more
// than 4 MiB, the index map, supply, land paths and the AI search only above 65,535 provinces (rows or ids), together. Each
// part is all of it or nothing: if any of its code is not found exactly as analysed, it is not patched
// and the log says why. Runtime only: hoi4.exe on disk is never touched.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "loader.h"
#include "mod_list.h"
#include "signatures.h"

namespace {

// --- The map's size: definition.csv ------------------------------------------------------------

struct CsvCount {
    long long rows = 0;    // lines with a numeric id
    long long maxId = -1;
    long long lastId = -1;     // the last such line's id
    std::string lastTerrain;   // and its terrain (the 7th field)
};

void CountDefinitionText(const std::string& text, CsvCount* out) {
    size_t i = 0;
    while (i < text.size()) {
        size_t end = text.find('\n', i);
        if (end == std::string::npos) end = text.size();
        size_t p = i;
        while (p < end && (text[p] == ' ' || text[p] == '\t')) ++p;
        if (p < end && text[p] >= '0' && text[p] <= '9') {
            long long id = 0;
            while (p < end && text[p] >= '0' && text[p] <= '9' && id < (1ll << 40)) id = id * 10 + (text[p++] - '0');
            if (p < end && text[p] == ';') {
                ++out->rows;
                if (id > out->maxId) out->maxId = id;
                out->lastId = id;
                // id;r;g;b;type;coastal;terrain;continent
                size_t f = p;
                for (int k = 0; k < 5 && f < end; ++k) f = text.find(';', f + 1);
                out->lastTerrain.clear();
                if (f < end) {
                    size_t to = text.find(';', f + 1);
                    if (to > end) to = end;
                    out->lastTerrain = text.substr(f + 1, to - f - 1);
                    while (!out->lastTerrain.empty() && (out->lastTerrain.back() == '\r' || out->lastTerrain.back() == ' '))
                        out->lastTerrain.pop_back();
                }
            }
        }
        i = end + 1;
    }
}

bool CountDefinitions(const std::wstring& path, CsvCount* out) {
    std::string text;
    if (path.empty() || !ModList::ReadWholeFile(path, &text)) return false;
    CountDefinitionText(text, out);
    return true;
}

// --- The game's fix-up of definition.csv ------------------------------------------------------
// When definition.csv has errors the game writes <user folder>/map/definition.csv.fixed.csv (its
// corrected copy: every row, ids as it stored them, unknown colours appended as "unknown" provinces)
// and .cache (definition.csv's hash); while the hash matches, later runs load the fixed copy instead
// (FUN_1415e36e0; on a mismatch the game deletes both). A run without province_limit on a map above
// 65,535 provinces writes one with the ids wrapped at 65,536 and one "unknown" row appended. With the
// 32-bit index map that copy breaks the map ("prov N has no continent"), so it is hidden from the game.
long long g_definitionRows = 0;  // definition.csv's rows, set before the check is registered

bool IsStaleFixedDefinitions(const std::wstring& path, const std::string& content) {
    CsvCount fixed;
    CountDefinitionText(content, &fixed);
    bool wrap = fixed.rows == g_definitionRows + 1 && fixed.lastTerrain == "unknown";
    if (wrap)
        Log("province_limit: %s is the game's 16-bit fix-up of definition.csv from a run without province_limit (%lld rows "
            "= definition.csv's %lld + 1, the last one %lld \"unknown\"); hidden from the game, which loads definition.csv "
            "instead; the file stays on disk",
            ModList::Narrow(path).c_str(), fixed.rows, g_definitionRows, fixed.lastId);
    else
        Log("province_limit: %s is not the 16-bit fix-up (%lld rows, definition.csv has %lld; the last one %lld \"%s\"); "
            "the game sees it",
            ModList::Narrow(path).c_str(), fixed.rows, g_definitionRows, fixed.lastId, fixed.lastTerrain.c_str());
    return wrap;
}

// Logs that a map above 65,535 provinces got none of the patches, and what the game does next.
void LogNotPatched(const std::wstring& rel, long long provinces, const char* why) {
    std::string fixed = ModList::Narrow(UserFolder() + L"\\" + rel + L".fixed.csv");
    Log("province_limit: NOT ACTIVE: this map has %lld provinces, but %s; nothing was patched", provinces, why);
    Log("province_limit: WARNING: provinces above 65,535 will be wrong (the game's 16-bit ids wrap at 65,536). "
        "definition.csv now reports errors, so the game writes %s and its .cache with the wrapped ids, and later runs "
        "load that copy as long as definition.csv is unchanged. With province_limit active again the loader hides it; "
        "without the loader, delete both files",
        fixed.c_str());
}

// --- The game's code ---------------------------------------------------------------------------

enum class Kind : uint8_t {
    Load,       // movzx r32, word [base + index*2 (+ disp8)]  ->  mov r32, dword [base + index*4 (+ 2*disp8)]; nop
    LoadTest,   // the same, then `test r16, r16` on the result  ->  `test r32, r32; nop`
    RowLoad,    // movzx r32, word [offset + base] with offset = 2 * index  ->  mov r32, dword [base + offset*2]; nop
};

struct Site {
    const char* name;
    const char* pattern;
    uint8_t offset;  // of the load in the pattern
    Kind kind;
};

// One entry per read of the index map (tools/province_limit_sites.py writes this table and the
// SIG lines in signatures.h from the analysed 1.20.1 listing).
#include "province_limit_sites.inc"

const int kExpectedSites = 92;

struct Patch {
    uint8_t* at;
    uint8_t len;
    uint8_t bytes[32];  // the longest change (a span the loader rewrites or jumps from)
    DWORD oldProtect;
};

// movzx r32, word [b + i*2 + d]: [REX] 0F B7 modrm(mod 00/01, rm 100) sib(scale 01) [disp8].
bool PatchLoad(uint8_t* at, Patch* out, std::string* why) {
    size_t k = 0;
    uint8_t rex = 0;
    if ((at[0] & 0xF0) == 0x40) rex = at[k++];
    if (at[k] != 0x0F || at[k + 1] != 0xB7) return *why = "not a movzx r32, word", false;
    uint8_t modrm = at[k + 2], sib = at[k + 3];
    uint8_t mod = modrm >> 6, rm = modrm & 7, scale = sib >> 6;
    if ((mod != 0 && mod != 1) || rm != 4 || scale != 1) return *why = "not [base + index*2]", false;
    if (mod == 0 && (sib & 7) == 5) return *why = "absolute base", false;
    if (((sib >> 3) & 7) == 4 && !(rex & 2)) return *why = "no index register", false;
    int disp = mod == 1 ? (int8_t)at[k + 4] : 0;
    if (disp * 2 < -128 || disp * 2 > 127) return *why = "displacement out of range", false;
    size_t len = k + 4 + (mod == 1 ? 1 : 0);
    uint8_t* o = out->bytes;
    size_t n = 0;
    if (rex) o[n++] = rex & ~0x08;  // a 32-bit load zero-extends to 64 bits like the movzx did
    o[n++] = 0x8B;
    o[n++] = modrm;
    o[n++] = (uint8_t)((2 << 6) | (sib & 0x3F));
    if (mod == 1) o[n++] = (uint8_t)(int8_t)(disp * 2);
    while (n < len) o[n++] = 0x90;
    out->at = at;
    out->len = (uint8_t)len;
    return true;
}

// movzx r32, word [x + y] (scale 1, no displacement), x or y = 2 * index stepped by 2 per pixel, the
// other the index map's data: swapped into [data + offset*2]. Which register holds what comes from
// the analysis: the base register of the original is the doubled offset.
bool PatchRowLoad(uint8_t* at, Patch* out, std::string* why) {
    size_t k = 0;
    uint8_t rex = 0;
    if ((at[0] & 0xF0) == 0x40) rex = at[k++];
    if (at[k] != 0x0F || at[k + 1] != 0xB7) return *why = "not a movzx r32, word", false;
    uint8_t modrm = at[k + 2], sib = at[k + 3];
    if ((modrm >> 6) != 0 || (modrm & 7) != 4 || (sib >> 6) != 0) return *why = "not [x + y]", false;
    int base = (sib & 7) | ((rex & 1) << 3), index = ((sib >> 3) & 7) | ((rex & 2) << 2);
    if (index == 4) return *why = "no index register", false;
    // New: base = the old index (the data), index = the old base (the offset), scale 2.
    if ((index & 7) == 5) return *why = "data register would need a displacement", false;
    if (base == 4) return *why = "offset register is rsp", false;
    uint8_t nrex = (uint8_t)(0x40 | (rex & 0x04) | ((base >> 3) << 1) | (index >> 3));
    size_t len = k + 4, n = 0;
    uint8_t* o = out->bytes;
    if (nrex != 0x40 || rex) o[n++] = nrex;
    o[n++] = 0x8B;
    o[n++] = modrm;
    o[n++] = (uint8_t)((1 << 6) | ((base & 7) << 3) | (index & 7));
    while (n < len) o[n++] = 0x90;
    out->at = at;
    out->len = (uint8_t)len;
    return true;
}

bool PatchSite(const Site& s, uint8_t* match, std::vector<Patch>* out, std::string* why) {
    Patch p{};
    uint8_t* at = match + s.offset;
    bool ok = s.kind == Kind::RowLoad ? PatchRowLoad(at, &p, why) : PatchLoad(at, &p, why);
    if (!ok) return false;
    out->push_back(p);
    if (s.kind == Kind::LoadTest) {
        uint8_t* t = at + p.len;  // the next instruction: 66 85 modrm (register to register)
        uint8_t dst = (at[(at[0] & 0xF0) == 0x40 ? 3 : 2] >> 3) & 7;
        if ((at[0] & 0xF4) == 0x44 || t[0] != 0x66 || t[1] != 0x85 || t[2] != (0xC0 | dst << 3 | dst))
            return *why = "no test r16, r16 of the result after the load", false;
        Patch q{};
        q.at = t;
        q.len = 3;
        q.bytes[0] = 0x85, q.bytes[1] = t[2], q.bytes[2] = 0x90;
        out->push_back(q);
    }
    return true;
}

// --- The borders ------------------------------------------------------------------------------

// A change of known bytes: the pattern's match + offset, `len` bytes replaced by `bytes` (hex), or by a
// jump to the loader's code when `bytes` is empty. With an `anchor` (another row of the same table, in the
// same function: the game has a second copy of the code around this one) the pattern is not unique and is
// checked at the anchor's change + `delta` instead of searched.
struct Rewrite {
    const char* name;
    const char* pattern;
    uint16_t offset;
    uint8_t len;
    const char* bytes;
    const char* anchor;
    int delta;
};

#include "province_limit_borders.inc"

const int kExpectedBorderSites = 94;

bool ParseHex(const char* s, uint8_t* out, size_t cap, size_t* n) {
    *n = 0;
    while (*s) {
        if (*s == ' ') { ++s; continue; }
        unsigned v;
        if (*n >= cap || sscanf_s(s, "%2x", &v) != 1) return false;
        out[(*n)++] = (uint8_t)v;
        s += 2;
    }
    return true;
}

// Memory for the loader's code within a rel32 jump of `target` (the game's .text), or null.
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

bool Rel32(const uint8_t* from, const uint8_t* to, int32_t* out) {
    long long d = (long long)(to - from);
    if (d < INT32_MIN || d > INT32_MAX) return false;
    *out = (int32_t)d;
    return true;
}

// Code of the loader's that a span of the game's code (at least 5 bytes) jumps to; a jump back to the
// span's end follows it. `fix` >= 0: the code has a rel32 at that offset to the game's code at the span's
// start + `target`.
struct CaveCode {
    const char* site;
    const uint8_t* code;
    size_t len;
    int fix;
    int target;
};
struct Jump {
    uint8_t* at;
    uint8_t len;
    const CaveCode* cave;
};

// Finds a table's changes: rewrites into `out`, jumps (rows with no bytes) into `jumps`; nothing written yet.
void FindRewrites(const Rewrite* rows, size_t n, const CaveCode* caves, size_t ncaves, std::vector<Patch>* out,
                  std::vector<Jump>* jumps, int* missing) {
    std::vector<uint8_t*> at(n, nullptr);
    for (size_t i = 0; i < n; ++i)
        if (!rows[i].anchor)
            if (uint8_t* m = SigFindUnique(rows[i].name, rows[i].pattern)) at[i] = m + rows[i].offset;
    for (size_t i = 0; i < n; ++i) {
        if (!rows[i].anchor) continue;
        uint8_t* base = nullptr;
        for (size_t k = 0; k < n; ++k)
            if (!rows[k].anchor && strcmp(rows[k].name, rows[i].anchor) == 0) base = at[k];
        uint8_t* m = base ? base + rows[i].delta - rows[i].offset : nullptr;
        if (m && SigMatchAt(m, rows[i].pattern))
            at[i] = m + rows[i].offset;
        else
            Log("province_limit: %s: not found at %s %+d", rows[i].name, rows[i].anchor, rows[i].delta);
    }
    for (size_t i = 0; i < n; ++i) {
        const Rewrite& r = rows[i];
        if (!at[i]) {
            ++*missing;
            continue;
        }
        Patch p{};
        p.at = at[i];
        p.len = r.len;
        size_t len = 0;
        if (!*r.bytes) {
            const CaveCode* cave = nullptr;
            for (size_t c = 0; c < ncaves; ++c)
                if (strcmp(caves[c].site, r.name) == 0) cave = &caves[c];
            if (!cave || r.len < 5 || r.len > sizeof p.bytes) {
                Log("province_limit: %s: no code for this jump", r.name);
                ++*missing;
                continue;
            }
            jumps->push_back({p.at, r.len, cave});
            continue;
        }
        if (!ParseHex(r.bytes, p.bytes, sizeof p.bytes, &len) || len != r.len) {
            Log("province_limit: %s: bad bytes in the table", r.name);
            ++*missing;
            continue;
        }
        out->push_back(p);
    }
}

// Writes the jumps' code into memory within reach of the game's code (`*mem`, freed by the caller if the
// patch is abandoned) and adds the jumps to `out`.
bool PlaceJumps(const std::vector<Jump>& jumps, const char* what, std::vector<Patch>* out, uint8_t** mem) {
    *mem = nullptr;
    if (jumps.empty()) return true;
    size_t size = 0;
    for (const Jump& j : jumps) size += (j.cave->len + 5 + 15) & ~(size_t)15;
    if (size > 4096) {
        Log("province_limit: the %s code does not fit a page", what);
        return false;
    }
    uint8_t* base = AllocNear(jumps[0].at, 4096);
    if (!base) {
        Log("province_limit: no memory for the %s code within reach of the game's code (error %lu)", what,
            GetLastError());
        return false;
    }
    uint8_t* w = base;
    for (const Jump& j : jumps) {
        int32_t there = 0, back = 0, inner = 0;
        uint8_t* code = w;
        memcpy(w, j.cave->code, j.cave->len);
        w += j.cave->len;
        bool ok = Rel32(j.at + 5, code, &there) && Rel32(w + 5, j.at + j.len, &back);
        if (ok && j.cave->fix >= 0) {
            ok = j.cave->fix + 4 <= (int)j.cave->len && Rel32(code + j.cave->fix + 4, j.at + j.cave->target, &inner);
            if (ok) memcpy(code + j.cave->fix, &inner, 4);
        }
        if (!ok) {
            VirtualFree(base, 0, MEM_RELEASE);
            Log("province_limit: the %s code is out of a jump's reach", what);
            return false;
        }
        *w++ = 0xE9;
        memcpy(w, &back, 4);
        w += 4;
        w = (uint8_t*)(((uintptr_t)w + 15) & ~(uintptr_t)15);
        Patch p{};
        p.at = j.at;
        p.len = j.len;
        p.bytes[0] = 0xE9;
        memcpy(p.bytes + 1, &there, 4);
        for (size_t i = 5; i < j.len; ++i) p.bytes[i] = 0x90;
        out->push_back(p);
    }
    DWORD old;
    VirtualProtect(base, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), base, 4096);
    *mem = base;
    return true;
}

// The draw lists' entries (8 bytes: uint16 record, type byte, pass mask byte, float width) keep the
// record's bits 16-20 in bits 3-7 of the mask byte (the passes use bits 0-2: 1, 2 or 4).
// Writer, at `mov [rsp+0x53],cl; movss [rsp+0x54],xmm0` (10 bytes), the full record at [rsp+0x64]:
const uint8_t kCaveDrawWrite[] = {
    0x8B, 0x44, 0x24, 0x64,              // mov eax, [rsp+0x64]
    0xC1, 0xE8, 0x10,                    // shr eax, 16
    0xC1, 0xE0, 0x03,                    // shl eax, 3
    0x0A, 0xC8,                          // or cl, al
    0x88, 0x4C, 0x24, 0x53,              // mov [rsp+0x53], cl
    0xF3, 0x0F, 0x11, 0x44, 0x24, 0x54,  // movss [rsp+0x54], xmm0
};
// Reader, at `movzx r15d, word [rax+rbx*8]` (5 bytes):
const uint8_t kCaveDrawRead[] = {
    0x44, 0x0F, 0xB6, 0x7C, 0xD8, 0x03,  // movzx r15d, byte [rax+rbx*8+3]
    0x41, 0xC1, 0xEF, 0x03,              // shr r15d, 3
    0x41, 0xC1, 0xE7, 0x10,              // shl r15d, 16
    0x66, 0x44, 0x8B, 0x3C, 0xD8,        // mov r15w, word [rax+rbx*8]
};
const CaveCode kBorderCaves[] = {
    {"border_record_141313a74", kCaveDrawWrite, sizeof kCaveDrawWrite, -1, 0},
    {"border_record_14130cb63", kCaveDrawRead, sizeof kCaveDrawRead, -1, 0},
};

// Finds every border change into `out` (nothing written yet); the jumps' code is written to `cave`
// (allocated here, freed by the caller if the patch is abandoned).
bool BorderPatches(std::vector<Patch>* out, uint8_t** cave, int* missing) {
    *cave = nullptr;
    size_t sites = sizeof kBorderSites / sizeof kBorderSites[0];
    if (sites != (size_t)kExpectedBorderSites) {
        Log("province_limit: the border table has %zu entries, expected %d", sites, kExpectedBorderSites);
        ++*missing;
        return false;
    }
    std::vector<Jump> jumps;
    FindRewrites(kBorderSites, sites, kBorderCaves, sizeof kBorderCaves / sizeof kBorderCaves[0], out, &jumps,
                 missing);
    if (*missing) return false;
    if (jumps.size() != 2) {
        Log("province_limit: %zu of the 2 draw list jumps in the border table", jumps.size());
        ++*missing;
        return false;
    }
    return PlaceJumps(jumps, "border", out, cave);
}

// --- Supply -----------------------------------------------------------------------------------

#include "province_limit_supply.inc"

const int kExpectedSupplySites = 292;

// The flow search's pop (22 bytes at `movzx eax,word [rsp+0x72]; mov [rbp+0x170],eax; movzx ecx,word
// [rsp+0x70]; mov [rbp+0x168],ecx`): the popped province is the int at rsp+0x70, its came-from the int at
// +0x18 of its table entry (table at [rbp-0x80], 0x20 bytes a province); the start's entry has its own
// province there, which reads as 0 (no came-from, as the game had it).
const uint8_t kCaveFlowPop[] = {
    0x8B, 0x4C, 0x24, 0x70,              // mov ecx, [rsp+0x70]
    0x89, 0x8D, 0x68, 0x01, 0x00, 0x00,  // mov [rbp+0x168], ecx
    0x48, 0x8B, 0x45, 0x80,              // mov rax, [rbp-0x80]
    0x8B, 0xD1,                          // mov edx, ecx
    0x48, 0xC1, 0xE2, 0x05,              // shl rdx, 5
    0x8B, 0x44, 0x10, 0x18,              // mov eax, [rax+rdx+0x18]
    0x3B, 0xC1,                          // cmp eax, ecx
    0x75, 0x02,                          // jne +2
    0x33, 0xC0,                          // xor eax, eax
    0x89, 0x85, 0x70, 0x01, 0x00, 0x00,  // mov [rbp+0x170], eax
};
// The push into the heap (8 bytes at `mov [rbp-0x6c],r13d; test edi,edi; jle <sift-up done>`): the entry
// just copied from the table to heap[edi] (heap at rbx) gets its province, the int at [r14].
const uint8_t kCaveFlowPush[] = {
    0x44, 0x89, 0x6D, 0x94,              // mov [rbp-0x6c], r13d
    0x41, 0x8B, 0x06,                    // mov eax, [r14]
    0x48, 0x63, 0xCF,                    // movsxd rcx, edi
    0x48, 0xC1, 0xE1, 0x05,              // shl rcx, 5
    0x89, 0x44, 0x0B, 0x18,              // mov [rbx+rcx+0x18], eax
    0x85, 0xFF,                          // test edi, edi
    0x0F, 0x8E, 0x00, 0x00, 0x00, 0x00,  // jle <the game's jle target>
};
const CaveCode kSupplyCaves[] = {
    {"supply_flow_1412a03f0", kCaveFlowPop, sizeof kCaveFlowPop, -1, 0},
    {"supply_flow_1412a10a3", kCaveFlowPush, sizeof kCaveFlowPush, 22, 0x65},
    {"supply_flow_1412a1770", kCaveFlowPop, sizeof kCaveFlowPop, -1, 0},
    {"supply_flow_1412a2437", kCaveFlowPush, sizeof kCaveFlowPush, 22, 0x64},
};

// A table of in-place changes and the code its jumps lead to.
struct RewriteTable {
    const char* what;    // in messages: "the <what> table", "<n> of <m> <what> changes"
    const char* title;   // the log line when applied: "<title>: <n> code changes: <applied>"
    const char* applied;
    const Rewrite* rows;
    size_t n;
    int expected;
    const CaveCode* caves;
    size_t ncaves;
};

// Finds every change of a table into `out` (nothing written yet); the jumps' code is written to `cave`
// (allocated here, freed by the caller if the patch is abandoned).
bool TablePatches(const RewriteTable& t, std::vector<Patch>* out, uint8_t** cave, int* missing) {
    *cave = nullptr;
    if (t.n != (size_t)t.expected) {
        Log("province_limit: the %s table has %zu entries, expected %d", t.what, t.n, t.expected);
        ++*missing;
        return false;
    }
    std::vector<Jump> jumps;
    FindRewrites(t.rows, t.n, t.caves, t.ncaves, out, &jumps, missing);
    if (*missing) return false;
    if (jumps.size() != t.ncaves) {
        Log("province_limit: %zu of the %zu jumps in the %s table", jumps.size(), t.ncaves, t.what);
        ++*missing;
        return false;
    }
    return PlaceJumps(jumps, t.what, out, cave);
}

// --- Land paths -------------------------------------------------------------------------------

#include "province_limit_paths.inc"

const int kExpectedPathSites = 13;

// The cost cache's key (16 bytes at `mov edx,[rbp+0xa4]; lea r9,[rsp+0x30]; shl edx,16; add edx,eax`; rbp =
// the province, eax = the country): province | country << 18 while the province is below 2^18 and the
// country below 2^14; otherwise the cost is computed without the cache (the game's own path when it is off:
// FUN_140e9b750(rsi, rbx, rdi, rbp), at +0xb3).
const uint8_t kCavePathCost[] = {
    0x8B, 0x95, 0xA4, 0x00, 0x00, 0x00,  // mov edx, [rbp+0xa4]
    0x8B, 0xCA,                          // mov ecx, edx
    0xC1, 0xE9, 0x12,                    // shr ecx, 18
    0x44, 0x8B, 0xC0,                    // mov r8d, eax
    0x41, 0xC1, 0xE8, 0x0E,              // shr r8d, 14
    0x41, 0x0B, 0xC8,                    // or ecx, r8d
    0x74, 0x11,                          // jz +17
    0x48, 0x8B, 0xCE,                    // mov rcx, rsi
    0x48, 0x8B, 0xD3,                    // mov rdx, rbx
    0x4C, 0x8B, 0xC7,                    // mov r8, rdi
    0x4C, 0x8B, 0xCD,                    // mov r9, rbp
    0xE9, 0x00, 0x00, 0x00, 0x00,        // jmp <no cache>
    0xC1, 0xE0, 0x12,                    // shl eax, 18
    0x03, 0xD0,                          // add edx, eax
    0x4C, 0x8D, 0x4C, 0x24, 0x30,        // lea r9, [rsp+0x30]
};
// The move cache's key (17 bytes at `mov edx,[rsi+8]; lea r9,[rbp+0x48]; shl edx,16; add edx,[r15+0xa4]`;
// r15 = the province, rsi = one of its neighbour records, 0x30 bytes each in the list at [[r15+0xb8]+0x70]):
// province * 0x300 + the record's offset / 16 while the record is one of the first 256 and the province
// below 2^22; otherwise the move is computed without the cache (at +0x91).
const uint8_t kCavePathMove[] = {
    0x49, 0x8B, 0x87, 0xB8, 0x00, 0x00, 0x00,  // mov rax, [r15+0xb8]
    0x48, 0x8B, 0xD6,                          // mov rdx, rsi
    0x48, 0x2B, 0x50, 0x70,                    // sub rdx, [rax+0x70]
    0x41, 0x8B, 0x8F, 0xA4, 0x00, 0x00, 0x00,  // mov ecx, [r15+0xa4]
    0x48, 0x81, 0xFA, 0x00, 0x30, 0x00, 0x00,  // cmp rdx, 0x3000
    0x73, 0x08,                                // jae +8
    0x81, 0xF9, 0x00, 0x00, 0x40, 0x00,        // cmp ecx, 0x400000
    0x72, 0x05,                                // jb +5
    0xE9, 0x00, 0x00, 0x00, 0x00,              // jmp <no cache>
    0xC1, 0xEA, 0x04,                          // shr edx, 4
    0x69, 0xC9, 0x00, 0x03, 0x00, 0x00,        // imul ecx, ecx, 0x300
    0x03, 0xD1,                                // add edx, ecx
    0x4C, 0x8D, 0x4D, 0x48,                    // lea r9, [rbp+0x48]
};
const CaveCode kPathCaves[] = {
    {"land_path_140e9ca35", kCavePathCost, sizeof kCavePathCost, 36, 0xb3},
    {"land_path_140e9d590", kCavePathMove, sizeof kCavePathMove, 39, 0x91},
};

// --- The AI searches ---------------------------------------------------------------------------

#include "province_limit_ai.inc"

const int kExpectedAiSites = 11;

// The popped entry (6 bytes at `movzx r14d,word [rbp+rcx*4-0x50]`): the province is the entry's low 24 bits
// (the depth is the byte at +3).
const uint8_t kCaveAiPop[] = {
    0x44, 0x8B, 0x74, 0x8D, 0xB0,              // mov r14d, [rbp+rcx*4-0x50]
    0x41, 0x81, 0xE6, 0xFF, 0xFF, 0xFF, 0x00,  // and r14d, 0xffffff
};
// The railway gun search's popped entry (r8d = r10d = the entry): its visited bit (9 bytes at `movzx
// ecx,ax; mov edx,ecx; shr rdx,5`, eax = the entry) ...
const uint8_t kCaveRailGunVisited[] = {
    0x8B, 0xC8,                          // mov ecx, eax
    0x81, 0xE1, 0xFF, 0xFF, 0xFF, 0x00,  // and ecx, 0xffffff
    0x8B, 0xD1,                          // mov edx, ecx
    0x48, 0xC1, 0xEA, 0x05,              // shr rdx, 5
};
// ... and its depth and province (16 bytes at `shr r8d,16; movzx r9d,r8b; mov [rbp-0x58],r9d; movzx
// r12d,r10w`): the depth is the byte at +3, the province the low 24 bits.
const uint8_t kCaveRailGunPop[] = {
    0x41, 0xC1, 0xE8, 0x18,              // shr r8d, 24
    0x45, 0x0F, 0xB6, 0xC8,              // movzx r9d, r8b
    0x44, 0x89, 0x4D, 0xA8,              // mov [rbp-0x58], r9d
    0x45, 0x8B, 0xE2,                    // mov r12d, r10d
    0x41, 0x81, 0xE4, 0xFF, 0xFF, 0xFF, 0x00,  // and r12d, 0xffffff
};
const CaveCode kAiCaves[] = {
    {"ai_search_141398ba2", kCaveAiPop, sizeof kCaveAiPop, -1, 0},
    {"ai_railgun_14156092b", kCaveRailGunVisited, sizeof kCaveRailGunVisited, -1, 0},
    {"ai_railgun_141560953", kCaveRailGunPop, sizeof kCaveRailGunPop, -1, 0},
};

#define PL_COUNT(a) (sizeof a / sizeof a[0])
// The tables applied above 65,535 provinces, all or nothing with the index map.
const RewriteTable kTables[] = {
    {"supply", "supply",
     "the connection search, the connection records, the flow search and the supply areas keep 32-bit province ids", kSupplySites,
     PL_COUNT(kSupplySites), kExpectedSupplySites, kSupplyCaves, PL_COUNT(kSupplyCaves)},
    {"land path", "land paths", "the land A* keeps 32-bit province ids and its caches one key per province",
     kPathSites, PL_COUNT(kPathSites), kExpectedPathSites, kPathCaves, PL_COUNT(kPathCaves)},
    {"AI search", "AI searches",
     "the AI's search around a province and its railway gun search keep 24-bit province ids in their queues",
     kAiSites, PL_COUNT(kAiSites), kExpectedAiSites, kAiCaves, PL_COUNT(kAiCaves)},
};
constexpr size_t kTableCount = PL_COUNT(kTables);
#undef PL_COUNT

// --- Naval distances ---------------------------------------------------------------------------

#include "province_limit_naval.inc"

const int kExpectedNavalSites = 18;

// Each lookup's node reads and checks (20 or 23 bytes at `movsx a,[table+i*2]; (movsxd;) movsx b,[table+j*2];
// test a,a; js none; test b,b; js none`): the nodes zero-extended, "none" if either is 0xffff.
#define PL_NAVAL_CHECK(a, b) \
    0x66, 0x41, 0x83, a, 0xFF, /* cmp a16, -1 */ 0x74, 0x07, /* je none */ 0x66, 0x41, 0x83, b, 0xFF, /* cmp b16, -1 */ \
        0x75, 0x05, /* jne back */ 0xE9, 0x00, 0x00, 0x00, 0x00 /* none: jmp <the game's "unreachable"> */
#define PL_R8 0xF8
#define PL_R9 0xF9
#define PL_R10 0xFA
#define PL_R11 0xFB
const uint8_t kCaveNavalDd3374[] = {0x46, 0x0F, 0xB7, 0x14, 0x41,  // movzx r10d, [rcx+r8*2]
                                    0x44, 0x0F, 0xB7, 0x0C, 0x59,  // movzx r9d, [rcx+rbx*2]
                                    PL_NAVAL_CHECK(PL_R10, PL_R9)};
const uint8_t kCaveNavalEf106d[] = {0x44, 0x0F, 0xB7, 0x14, 0x41,  // movzx r10d, [rcx+rax*2]
                                    0x49, 0x63, 0xC0,              // movsxd rax, r8d
                                    0x44, 0x0F, 0xB7, 0x04, 0x41,  // movzx r8d, [rcx+rax*2]
                                    PL_NAVAL_CHECK(PL_R10, PL_R8)};
const uint8_t kCaveNavalF1fece[] = {0x44, 0x0F, 0xB7, 0x14, 0x41,  // movzx r10d, [rcx+rax*2]
                                    0x46, 0x0F, 0xB7, 0x04, 0x71,  // movzx r8d, [rcx+r14*2]
                                    PL_NAVAL_CHECK(PL_R10, PL_R8)};
const uint8_t kCaveNavalF1ff91[] = {0x44, 0x0F, 0xB7, 0x1C, 0x41,  // movzx r11d, [rcx+rax*2]
                                    0x46, 0x0F, 0xB7, 0x04, 0x71,  // movzx r8d, [rcx+r14*2]
                                    PL_NAVAL_CHECK(PL_R11, PL_R8)};
const uint8_t kCaveNavalFlowA[] = {0x44, 0x0F, 0xB7, 0x14, 0x41,  // movzx r10d, [rcx+rax*2]
                                   0x49, 0x63, 0xC6,              // movsxd rax, r14d
                                   0x44, 0x0F, 0xB7, 0x0C, 0x41,  // movzx r9d, [rcx+rax*2]
                                   PL_NAVAL_CHECK(PL_R10, PL_R9)};
const uint8_t kCaveNavalFlowB[] = {0x44, 0x0F, 0xB7, 0x14, 0x41,  // movzx r10d, [rcx+rax*2]
                                   0x46, 0x0F, 0xB7, 0x0C, 0x71,  // movzx r9d, [rcx+r14*2]
                                   PL_NAVAL_CHECK(PL_R10, PL_R9)};
#undef PL_NAVAL_CHECK
#undef PL_R8
#undef PL_R9
#undef PL_R10
#undef PL_R11
// fix: the rel32 after the reads and the two checks (reads + 15); target: the game's "unreachable" path.
const CaveCode kNavalCaves[] = {
    {"naval_node_140dd3374", kCaveNavalDd3374, sizeof kCaveNavalDd3374, 10 + 15, 0x4c},
    {"naval_node_140ef106d", kCaveNavalEf106d, sizeof kCaveNavalEf106d, 13 + 15, 0x5b},
    {"naval_node_140f1fece", kCaveNavalF1fece, sizeof kCaveNavalF1fece, 10 + 15, 0x4b},
    {"naval_node_140f1ff91", kCaveNavalF1ff91, sizeof kCaveNavalF1ff91, 10 + 15, 0x4b},
    {"naval_node_1412a0bf8", kCaveNavalFlowA, sizeof kCaveNavalFlowA, 13 + 15, 0x5a},
    {"naval_node_1412a0ec3", kCaveNavalFlowB, sizeof kCaveNavalFlowB, 10 + 15, 0x57},
    {"naval_node_1412a1f88", kCaveNavalFlowA, sizeof kCaveNavalFlowA, 13 + 15, 0x5a},
    {"naval_node_1412a2253", kCaveNavalFlowB, sizeof kCaveNavalFlowB, 10 + 15, 0x57},
};
const RewriteTable kNavalTable = {
    "naval distance", "naval distances",
    "sea node numbers are uint16 and the distance index unsigned (up to 65,534 sea nodes; was 32,767)", kNavalSites,
    sizeof kNavalSites / sizeof kNavalSites[0], kExpectedNavalSites, kNavalCaves,
    sizeof kNavalCaves / sizeof kNavalCaves[0]};

// --- The builder -------------------------------------------------------------------------------

using AllocFn = void* (*)(void* self, size_t bytes, size_t align);
using FreeFn = void (*)(void* self, void* p);
using AddDefinitionFn = void (*)(void* obj, void* def);
using BuildFn = uint64_t (*)(uint8_t* obj, uint8_t* bitmap, char addUnknown);

AddDefinitionFn g_addDefinition = nullptr;
BuildFn g_origBuild = nullptr;

int& I32(uint8_t* p, size_t off) { return *(int*)(p + off); }

// Mirrors FUN_1415e4180 with 32-bit province ids (NOTES.md V6.2).
uint64_t BuildDetour(uint8_t* obj, uint8_t* bitmap, char addUnknown) {
    const int w = I32(obj, 0x30), h = I32(obj, 0x34);
    const int need = w * h;
    uint32_t*& data = *(uint32_t**)(obj + 0x18);
    int& cap = I32(obj, 0x20);
    int& size = I32(obj, 0x24);
    if (size < need) {
        if (cap < need) {
            int grown = (int)((float)cap * 1.5f);
            if (grown < need) grown = need;
            void* alloc = *(void**)(obj + 0x28);
            void** vt = *(void***)alloc;
            uint32_t* fresh = (uint32_t*)((AllocFn)vt[1])(alloc, (size_t)grown * 4, 4);
            memcpy(fresh, data, (size_t)size * 4);
            ((FreeFn)vt[2])(alloc, data);
            data = fresh;
            cap = grown;
        }
        memset(data + size, 0, (size_t)(need - size) * 4);
    }
    size = need;

    const size_t tableBytes = (size_t)1 << 26;  // 2^24 colours x 4 bytes
    uint32_t* table = (uint32_t*)VirtualAlloc(nullptr, tableBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!table) {
        Log("province_limit: ERROR: cannot allocate the 64 MB colour table (error %lu); the provinces stay unset",
            GetLastError());
        return 0;
    }
    int count = I32(obj, 0x0c);
    const uint8_t* defs = *(uint8_t**)obj;
    int above = 0;
    for (int i = 0; i < count; ++i) {
        const uint8_t* d = defs + (size_t)i * 0x28;
        uint16_t id16 = *(const uint16_t*)d;
        uint32_t id = ((uint32_t)i & 0xFFFF) == id16 ? (uint32_t)i : id16;
        if (id == 0) continue;
        if (id > 0xFFFF) ++above;
        table[(uint32_t)d[2] << 16 | (uint32_t)d[3] << 8 | d[4]] = id;
    }

    const int pitch = I32(bitmap, 0x1c), step = I32(bitmap, 0x10);
    const uint8_t* pixels = *(uint8_t**)(bitmap + 0x28);
    uint32_t next = (uint32_t)count;
    bool added = false;
    int unknown = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t* p = pixels + (y * pitch + x * step);
            uint32_t key = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
            uint32_t id = table[key];
            if (id) {
                data[y * w + x] = id;
            } else if (addUnknown) {
                // As the game does: a definition "unknown" (land) of this colour, appended.
                alignas(8) uint8_t def[0x28] = {};
                *(uint16_t*)def = (uint16_t)next;
                def[2] = p[2], def[3] = p[1], def[4] = p[0], def[5] = 2;
                memcpy(def + 8, "unknown", 8);
                *(uint64_t*)(def + 0x18) = 7;
                *(uint64_t*)(def + 0x20) = 0xF;
                g_addDefinition(obj, def);
                (*(uint32_t**)(obj + 0x18))[y * w + x] = next;
                table[key] = next;
                ++next, ++unknown;
                added = true;
            }
        }
    }
    VirtualFree(table, 0, MEM_RELEASE);
    Log("province_limit: index map %d x %d built with 32-bit ids: %d definitions (%d above 65,535), %d unknown colour(s)",
        w, h, count, above, unknown);
    return added ? 1 : 0;
}

// --- The scratch buffer ------------------------------------------------------------------------

// Entries of the top-level `buildings` and `spawn_points` blocks of common/buildings, as the game reads
// the folder (mods included). The buildings loader's bytes per province are the game's building slot
// count ([building database + 0x4c] + 1: 59 on vanilla 1.20.1, which has 56 buildings and 7 spawn
// points), so this count (63 on vanilla) is an upper estimate of it.
int CountBuildingTypes(int* files) {
    ModList::FolderScan scan = ModList::ScanFolder(GameFolder(), UserFolder(), "common/buildings");
    *files = (int)scan.files.size();
    int count = 0;
    for (const ModList::FolderFile& f : scan.files) {
        std::string t;
        if (!ModList::ReadWholeFile(f.path, &t)) continue;
        std::vector<std::string> tok;
        for (size_t i = 0; i < t.size();) {
            char c = t[i];
            if (c == '#') {
                while (i < t.size() && t[i] != '\n') ++i;
            } else if (c == '"') {
                size_t e = t.find('"', i + 1);
                tok.push_back("\"");
                i = e == std::string::npos ? t.size() : e + 1;
            } else if (c == '{' || c == '}' || c == '=') {
                tok.push_back(std::string(1, c));
                ++i;
            } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++i;
            } else {
                size_t b = i;
                while (i < t.size() && t[i] && !strchr(" \t\r\n{}=#\"", t[i])) ++i;
                if (i == b) ++i;  // a NUL byte
                else tok.push_back(t.substr(b, i - b));
            }
        }
        int depth = 0;
        std::string top;
        for (size_t k = 0; k < tok.size(); ++k) {
            if (tok[k] == "{") {
                bool keyed = k >= 2 && tok[k - 1] == "=";
                if (depth == 0) top = keyed ? tok[k - 2] : "";
                if (depth == 1 && keyed && (top == "buildings" || top == "spawn_points")) ++count;
                ++depth;
            } else if (tok[k] == "}" && depth > 0) {
                --depth;
            }
        }
    }
    return count;
}

const uint32_t kScratchGame = 0x400000;  // the game's 4 MiB per thread

struct ScratchPlan {
    long long provinces = 0, states = 0, types = 0, need = 0;
    uint32_t size = kScratchGame;  // what the loader sets (the game's when that is enough)
    bool needed = false;           // more than the game's 4 MiB
    bool found = false;            // the size's immediate, as analysed
    Patch patch{};
};

// The buildings loader takes (states + provinces) x building slots bytes from the scratch buffer at
// once; the buffer is sized for that plus a quarter and 1 MiB for the other users of the same buffer
// (rounded up to whole MiB), never below the game's 4 MiB.
ScratchPlan PlanScratch(long long provinces) {
    ScratchPlan s;
    s.provinces = provinces;
    int buildingFiles = 0;
    s.types = CountBuildingTypes(&buildingFiles);
    s.states = (long long)ModList::ScanFolder(GameFolder(), UserFolder(), "history/states").files.size();
    s.need = (s.provinces + s.states) * s.types;
    long long want = s.need + s.need / 4 + (1 << 20);
    want = (want + 0xFFFFF) & ~0xFFFFFll;
    if (want > 0x40000000) want = 0x40000000;  // the game keeps the size in an int; 1 GiB per thread at most
    if (want > kScratchGame) {
        s.needed = true;
        s.size = (uint32_t)want;
    }
    uint8_t* at = SigFindUnique("scratch_buffer_size", kSigScratchBufferSize);
    uint32_t old = 0;
    if (at) memcpy(&old, at + 1, 4);
    s.found = at && old == kScratchGame;
    if (s.found) {
        s.patch.at = at + 1;
        s.patch.len = 4;
        memcpy(s.patch.bytes, &s.size, 4);
    }
    return s;
}

// The watch on the scratch allocator the buildings loader uses (FUN_140690e70 on 1.20.1; release builds
// do not check the buffer's end): a warning when an allocation takes the thread's buffer past 90% of its
// size, an error when past the end. Each is logged once.
using ScratchAllocFn = void* (*)(void** scope, void* out, int bytes);
ScratchAllocFn g_origScratchAlloc = nullptr;
const int* g_scratchCap = nullptr;
volatile LONG g_scratchLogged = 0;  // 1: the warning, 2: the error

void* ScratchAllocDetour(void** scope, void* out, int bytes) {
    const uint8_t* arena = (const uint8_t*)*scope;
    long long used = arena ? *(const int*)(arena + 8) : 0;
    long long after = used + ((bytes + 7) & ~7);
    long long cap = *g_scratchCap;
    if (arena && cap > 0 && after * 10 > cap * 9) {
        LONG level = after > cap ? 2 : 1;
        LONG was = g_scratchLogged;
        while (was < level) {
            LONG seen = InterlockedCompareExchange(&g_scratchLogged, level, was);
            if (seen == was) {
                if (level == 2)
                    Log("province_limit: ERROR: a scratch allocation of %d bytes takes the thread's scratch buffer to %lld "
                        "of %lld bytes, past its end: the game writes past the buffer and will likely crash. More "
                        "building slots than common/buildings shows? Please report this with loader.log",
                        bytes, after, cap);
                else
                    Log("province_limit: WARNING: a scratch allocation of %d bytes takes the thread's scratch buffer to "
                        "%lld of %lld bytes (over 90%%)",
                        bytes, after, cap);
                break;
            }
            was = seen;
        }
    }
    return g_origScratchAlloc(scope, out, bytes);
}

// The scratch allocator, through the buildings loader's call, and its size variable; null if not as analysed.
uint8_t* FindScratchAlloc() {
    uint8_t* call = SigFindUnique("buildings_scratch_alloc", kSigBuildingsScratchAlloc);
    uint8_t* alloc = call ? SigFollowRel32(call + kSigBuildingsScratchAllocCall) : nullptr;
    if (alloc && !SigMatchAt(alloc, kCodeScratchAlloc)) alloc = nullptr;
    if (alloc) g_scratchCap = (const int*)SigRipTarget(alloc + kCodeScratchAllocCap, 2, 6);
    return g_scratchCap ? alloc : nullptr;
}

// --- Writing -----------------------------------------------------------------------------------

struct Hook {
    uint8_t* target;
    void* detour;
    void** original;
    const char* name;
};

// Makes every patch writable, queues the hooks, then writes all patches; on any failure nothing is
// written (and no hook stays queued).
bool ApplyAll(std::vector<Patch>* patches, const std::vector<Hook>& hooks) {
    size_t made = 0;
    for (; made < patches->size(); ++made)
        if (!VirtualProtect((*patches)[made].at, (*patches)[made].len, PAGE_EXECUTE_READWRITE, &(*patches)[made].oldProtect))
            break;
    auto restore = [&](size_t n) {
        DWORD dummy;
        for (size_t i = n; i-- > 0;) VirtualProtect((*patches)[i].at, (*patches)[i].len, (*patches)[i].oldProtect, &dummy);
    };
    if (made < patches->size()) {
        DWORD err = GetLastError();
        restore(made);
        Log("province_limit: cannot make %s writable (error %lu); nothing patched", SigDescribe((*patches)[made].at).c_str(),
            err);
        return false;
    }
    size_t queued = 0;
    for (; queued < hooks.size(); ++queued)
        if (!HookQueue(hooks[queued].target, hooks[queued].detour, hooks[queued].original, hooks[queued].name)) break;
    if (queued < hooks.size()) {
        for (size_t i = queued; i-- > 0;) HookUnqueue(hooks[i].target);
        restore(patches->size());
        Log("province_limit: cannot hook %s; nothing patched", hooks[queued].name);
        return false;
    }
    for (Patch& p : *patches) memcpy(p.at, p.bytes, p.len);
    for (size_t i = patches->size(); i-- > 0;) {
        DWORD dummy;
        VirtualProtect((*patches)[i].at, (*patches)[i].len, (*patches)[i].oldProtect, &dummy);
        FlushInstructionCache(GetCurrentProcess(), (*patches)[i].at, (*patches)[i].len);
    }
    return true;
}

void LogBorders(size_t changes) {
    Log("province_limit: borders: %zu code changes: area labels, chain slots, border record numbers and the records' "
        "province ids are 32-bit (up to 2,097,151 border records)",
        changes);
}

void LogScratch(const ScratchPlan& s) {
    if (s.needed)
        Log("province_limit: the scratch buffer is %u MiB per thread instead of %u: the buildings loader needs about "
            "(%lld provinces + %lld states) x %lld building types = %lld bytes",
            s.size >> 20, kScratchGame >> 20, s.provinces, s.states, s.types, s.need);
    else
        Log("province_limit: the scratch buffer stays %u MiB per thread: the buildings loader needs about (%lld provinces "
            "+ %lld states) x %lld building types = %lld bytes",
            kScratchGame >> 20, s.provinces, s.states, s.types, s.need);
}

}  // namespace

// Any map: the borders (32-bit labels, records and their province ids; vanilla's counts fit 16 bits,
// but a map with more than 65,535 border records or areas needs them) and, if the buildings need more
// than 4 MiB, the scratch buffer. Above 65,535 provinces also the 32-bit index map, which needs both.
bool ProvinceLimitInit() {
    std::wstring rel = L"map\\" + ModList::DefaultMapFile(GameFolder(), UserFolder(), "definitions", L"definition.csv");
    std::wstring path = ModList::WinningFile(GameFolder(), UserFolder(), rel);
    CsvCount csv;
    bool haveCsv = CountDefinitions(path, &csv);
    if (!haveCsv) Log("province_limit: cannot read %s: the map's size is unknown", ModList::Narrow(rel).c_str());
    bool big = haveCsv && (csv.rows > 0x10000 || csv.maxId > 0xFFFF);
    long long provinces = !haveCsv ? 0 : csv.rows > csv.maxId + 1 ? csv.rows : csv.maxId + 1;

    // Find everything first; patch only if all of it is there. The borders first: their patterns overlap
    // some index map reads' (all are matched before any write).
    std::vector<Patch> patches;
    int borderMissing = 0;
    uint8_t* cave = nullptr;
    bool borders = BorderPatches(&patches, &cave, &borderMissing);
    if (!borders) {
        patches.clear();
        if (cave) VirtualFree(cave, 0, MEM_RELEASE);
        cave = nullptr;
    }
    size_t borderChanges = patches.size();
    // The naval distances, on every map too (NOTES.md V14): a map below 65,535 provinces can have more than
    // 32,767 sea nodes. Its own part: if any of it is missing, only it is left out.
    int navalMissing = 0;
    uint8_t* navalCave = nullptr;
    bool naval = TablePatches(kNavalTable, &patches, &navalCave, &navalMissing);
    if (!naval) {
        patches.resize(borderChanges);
        if (navalCave) VirtualFree(navalCave, 0, MEM_RELEASE);
        navalCave = nullptr;
    }
    size_t navalChanges = patches.size() - borderChanges;
    auto logNaval = [&] {
        if (naval)
            Log("province_limit: %s: %zu code changes: %s", kNavalTable.title, navalChanges, kNavalTable.applied);
        else
            Log("province_limit: %d of %d naval distance changes not found as analysed; above 32,767 sea nodes naval "
                "distances read unreachable (and the game crashes above 46,340)",
                navalMissing, kExpectedNavalSites);
    };
    ScratchPlan scratch = PlanScratch(provinces);
    bool scratchOk = !scratch.needed || scratch.found;
    if (scratch.needed && scratch.found) patches.push_back(scratch.patch);
    std::vector<Hook> hooks;
    if (uint8_t* alloc = FindScratchAlloc())
        hooks.push_back({alloc, (void*)&ScratchAllocDetour, (void**)&g_origScratchAlloc, "scratch_alloc"});
    else
        Log("province_limit: the scratch allocator is not as analysed; the scratch buffer is not watched");

    if (!big) {
        if (haveCsv)
            Log("province_limit: %lld provinces (ids up to %lld) fit the engine's 16-bit index map; it stays as it is",
                csv.rows, csv.maxId);
        if (!borders)
            Log("province_limit: %d of %d border changes not found as analysed%s; the borders stay 16-bit (a map with more "
                "than 65,535 border records or areas draws or loads wrong)",
                borderMissing, kExpectedBorderSites, borderMissing ? "" : " (or their code not placed)");
        if (!scratchOk)
            Log("province_limit: ERROR: the scratch buffer size is not as analysed; it stays 4 MiB and the buildings "
                "(%lld bytes) will overrun it",
                scratch.need);
        if (patches.empty() && hooks.empty()) {
            logNaval();
            return false;
        }
        if (!ApplyAll(&patches, hooks)) {
            if (cave) VirtualFree(cave, 0, MEM_RELEASE);
            if (navalCave) VirtualFree(navalCave, 0, MEM_RELEASE);
            return false;
        }
        if (borders) LogBorders(borderChanges);
        logNaval();
        if (scratchOk) LogScratch(scratch);
        return borders && scratchOk && naval;
    }
    Log("province_limit: %s has %lld provinces (ids up to %lld): the index map needs 32-bit ids",
        ModList::Narrow(path).c_str(), csv.rows, csv.maxId);

    int sites = (int)(sizeof kSites / sizeof kSites[0]);
    if (sites != kExpectedSites) {
        char why[96];
        snprintf(why, sizeof why, "the site table has %d entries, expected %d", sites, kExpectedSites);
        LogNotPatched(rel, provinces, why);
        if (cave) VirtualFree(cave, 0, MEM_RELEASE);
        if (navalCave) VirtualFree(navalCave, 0, MEM_RELEASE);
        return false;
    }
    uint8_t* build = SigFindUnique("province_index_build", kSigProvinceIndexBuild);
    // The definition append (a vector push_back the game has many copies of): the builder's call.
    uint8_t* call = build ? SigFindIn(build, 0x400, kCodeProvinceDefinitionAddCall) : nullptr;
    uint8_t* add = call ? SigFollowRel32(call + kCodeProvinceDefinitionAddCallOffset) : nullptr;
    if (add && !SigMatchAt(add, kCodeProvinceDefinitionAdd)) add = nullptr;
    int missing = 0;
    size_t before = patches.size();
    for (const Site& s : kSites) {
        uint8_t* m = SigFindUnique(s.name, s.pattern);
        std::string why;
        if (!m) {
            ++missing;
        } else if (!PatchSite(s, m, &patches, &why)) {
            Log("province_limit: %s at %s: %s", s.name, SigDescribe(m + s.offset).c_str(), why.c_str());
            ++missing;
        }
    }
    size_t tableChanges[kTableCount] = {};
    int tableMissing[kTableCount] = {};
    uint8_t* tableCave[kTableCount] = {};
    bool tables = true;
    for (size_t t = 0; t < kTableCount; ++t) {
        size_t start = patches.size();
        if (!TablePatches(kTables[t], &patches, &tableCave[t], &tableMissing[t])) tables = false;
        tableChanges[t] = patches.size() - start;
    }
    size_t allTableChanges = 0;
    for (size_t c : tableChanges) allTableChanges += c;
    auto freeTableCaves = [&] {
        for (uint8_t* c : tableCave)
            if (c) VirtualFree(c, 0, MEM_RELEASE);
    };
    if (!build || !add || missing || !borders || !scratchOk || !tables) {
        if (cave) VirtualFree(cave, 0, MEM_RELEASE);
        if (navalCave) VirtualFree(navalCave, 0, MEM_RELEASE);
        freeTableCaves();
        std::string tableWhy;
        for (size_t t = 0; t < kTableCount; ++t) {
            char part[96];
            snprintf(part, sizeof part, ", %d of %d %s changes", tableMissing[t], kTables[t].expected, kTables[t].what);
            tableWhy += part;
        }
        char why[512];
        snprintf(why, sizeof why,
                 "the game's code is not as analysed (another game version?): %d of %d index map reads%s%s%s, %d of %d "
                 "border changes%s%s not found",
                 missing, sites, build ? "" : ", the builder", add ? "" : ", the definition append",
                 scratchOk ? "" : ", the scratch buffer size", borderMissing, kExpectedBorderSites,
                 borders || borderMissing ? "" : " (or their code not placed)", tableWhy.c_str());
        LogNotPatched(rel, provinces, why);
        return false;
    }
    g_addDefinition = (AddDefinitionFn)add;
    hooks.push_back({build, (void*)&BuildDetour, (void**)&g_origBuild, "province_index_build"});
    if (!ApplyAll(&patches, hooks)) {
        VirtualFree(cave, 0, MEM_RELEASE);
        if (navalCave) VirtualFree(navalCave, 0, MEM_RELEASE);
        freeTableCaves();
        LogNotPatched(rel, provinces, "the patches could not be applied (see above)");
        return false;
    }
    Log("province_limit: %d index map reads patched (%zu code changes) and the builder replaced: province ids are 32-bit; "
        "the index map takes 4 bytes per map pixel instead of 2",
        sites, patches.size() - before - allTableChanges);
    for (size_t t = 0; t < kTableCount; ++t)
        Log("province_limit: %s: %zu code changes: %s", kTables[t].title, tableChanges[t], kTables[t].applied);
    LogBorders(borderChanges);
    logNaval();
    LogScratch(scratch);
    g_definitionRows = csv.rows;
    if (!register_hidden_file((rel + L".fixed.csv").c_str(), &IsStaleFixedDefinitions))
        Log("province_limit: WARNING: a stale %s.fixed.csv from a run without province_limit would still be loaded",
            ModList::Narrow(rel).c_str());
    return true;
}
