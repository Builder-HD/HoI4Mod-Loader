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
// All of it or nothing: if any of the code is not found exactly as analysed, nothing is patched and
// the log says why. A map within 65,536 provinces (rows and ids) leaves the code alone. Runtime only:
// hoi4.exe on disk is never touched.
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
};

bool CountDefinitions(const std::wstring& path, CsvCount* out) {
    std::string text;
    if (path.empty() || !ModList::ReadWholeFile(path, &text)) return false;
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
            }
        }
        i = end + 1;
    }
    return true;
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
    uint8_t bytes[8];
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

}  // namespace

bool ProvinceLimitInit() {
    std::wstring rel = L"map\\" + ModList::DefaultMapFile(GameFolder(), UserFolder(), "definitions", L"definition.csv");
    std::wstring path = ModList::WinningFile(GameFolder(), UserFolder(), rel);
    CsvCount csv;
    if (!CountDefinitions(path, &csv)) {
        Log("province_limit: cannot read %s; left alone", ModList::Narrow(rel).c_str());
        return true;
    }
    if (csv.rows <= 0x10000 && csv.maxId <= 0xFFFF) {
        Log("province_limit: %lld provinces (ids up to %lld) fit the engine's 16-bit index map; left alone", csv.rows,
            csv.maxId);
        return true;
    }
    Log("province_limit: %s has %lld provinces (ids up to %lld): the index map needs 32-bit ids",
        ModList::Narrow(path).c_str(), csv.rows, csv.maxId);

    // Find everything first; patch only if all of it is there.
    int sites = (int)(sizeof kSites / sizeof kSites[0]);
    if (sites != kExpectedSites) {
        Log("province_limit: the site table has %d entries, expected %d; nothing patched", sites, kExpectedSites);
        return false;
    }
    uint8_t* build = SigFindUnique("province_index_build", kSigProvinceIndexBuild);
    // The definition append (a vector push_back the game has many copies of): the builder's call.
    uint8_t* call = build ? SigFindIn(build, 0x400, kCodeProvinceDefinitionAddCall) : nullptr;
    uint8_t* add = call ? SigFollowRel32(call + kCodeProvinceDefinitionAddCallOffset) : nullptr;
    if (add && !SigMatchAt(add, kCodeProvinceDefinitionAdd)) add = nullptr;
    std::vector<Patch> patches;
    int missing = 0;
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
    if (!build || !add || missing) {
        Log("province_limit: %d of %d index map reads%s%s not found as analysed; nothing patched, provinces above "
            "65,535 will be wrong",
            missing, sites, build ? "" : ", the builder", add ? "" : ", the definition append");
        return false;
    }
    g_addDefinition = (AddDefinitionFn)add;

    // Make every patched byte writable before writing any of them.
    size_t made = 0;
    for (; made < patches.size(); ++made)
        if (!VirtualProtect(patches[made].at, patches[made].len, PAGE_EXECUTE_READWRITE, &patches[made].oldProtect))
            break;
    if (made < patches.size()) {
        DWORD err = GetLastError(), dummy;
        for (size_t i = made; i-- > 0;) VirtualProtect(patches[i].at, patches[i].len, patches[i].oldProtect, &dummy);
        Log("province_limit: cannot make %s writable (error %lu); nothing patched", SigDescribe(patches[made].at).c_str(),
            err);
        return false;
    }
    if (!HookQueue(build, (void*)&BuildDetour, (void**)&g_origBuild, "province_index_build")) {
        DWORD dummy;
        for (size_t i = patches.size(); i-- > 0;) VirtualProtect(patches[i].at, patches[i].len, patches[i].oldProtect, &dummy);
        Log("province_limit: cannot hook the index map builder; nothing patched");
        return false;
    }
    for (Patch& p : patches) memcpy(p.at, p.bytes, p.len);
    for (size_t i = patches.size(); i-- > 0;) {
        DWORD dummy;
        VirtualProtect(patches[i].at, patches[i].len, patches[i].oldProtect, &dummy);
        FlushInstructionCache(GetCurrentProcess(), patches[i].at, patches[i].len);
    }
    Log("province_limit: %d index map reads patched (%zu code changes) and the builder replaced: province ids are 32-bit; "
        "the index map takes 4 bytes per map pixel instead of 2",
        sites, patches.size());
    return true;
}
