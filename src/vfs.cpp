// Virtual file API: serves generated content in place of existing game/mod files by
// redirecting CreateFileW/A to a generated file in %TEMP%\hoi4_loader.
//
// HOI4 reads every script file through PhysFS, whose Windows backend opens files with
// CreateFileW and probes each search root in turn (see NOTES.md).
#include "loader.h"

#include <wchar.h>
#include <type_traits>
#include <vector>

#include "MinHook.h"

struct VirtualFile {
    std::wstring suffix;      // lowercase, backslashes, no leading separator
    ContentGenerator generator;
    bool lazy;                // generate on first read instead of in VfsStart
    std::wstring servedPath;  // generated file, set by VfsStart
    volatile LONG state;      // 0 = not generated yet (lazy), 1 = ready, 2 = generation failed
};

// Written only before the hooks are enabled; afterwards only `state` changes (under g_genLock).
static std::vector<VirtualFile> g_files;
static bool g_started = false;
static SRWLOCK g_genLock = SRWLOCK_INIT;

// Patched files: each existing file with the suffix (vanilla or any mod's copy) is read, patched and
// served from its own generated copy, so mods that change the same file keep their version.
struct PatchedCopy {
    std::wstring original;  // folded full path of the original
    std::wstring served;    // empty: serve the original (patch declined or failed)
};
struct FilePatch {
    std::wstring suffix;    // folded like VirtualFile::suffix
    std::vector<FilePatcher> patchers;  // applied in registration order (features sharing a file)
    std::vector<PatchedCopy> copies;  // under g_genLock
};
static std::vector<FilePatch> g_patches;
static std::wstring g_tempDir;

// Hidden files: each existing path with the suffix is checked once by the feature's predicate.
struct HiddenFile {
    std::wstring suffix;  // folded like VirtualFile::suffix
    HidePredicate hide;
    std::vector<std::pair<std::wstring, bool>> decided;  // folded full path -> hidden; under g_genLock
};
static std::vector<HiddenFile> g_hidden;
// Directory listings that may return a hidden file: search handle -> the listed directory.
static std::vector<std::pair<HANDLE, std::wstring>> g_listings;
static SRWLOCK g_listLock = SRWLOCK_INIT;

static wchar_t FoldChar(wchar_t c) {
    if (c == L'/') return L'\\';
    if (c >= L'A' && c <= L'Z') return (wchar_t)(c - L'A' + L'a');
    return c;
}

// True if `path` ends with `suffix` (already folded) on a path-component boundary, ignoring
// ASCII case and slash direction. Works for wide and ANSI paths (suffixes are ASCII).
template <typename Ch>
static bool EndsWithPath(const Ch* path, const std::wstring& suffix) {
    size_t len = 0;
    while (path[len]) ++len;
    if (len < suffix.size()) return false;
    const Ch* tail = path + len - suffix.size();
    auto fold = [](Ch c) { return FoldChar((wchar_t)(std::make_unsigned_t<Ch>)c); };
    if (tail != path && fold(tail[-1]) != L'\\') return false;
    for (size_t i = 0; i < suffix.size(); ++i)
        if (fold(tail[i]) != suffix[i]) return false;
    return true;
}

static bool FileExists(const wchar_t* path) { return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES; }
static bool FileExists(const char* path) { return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES; }

template <typename Ch>
static bool ContainsAscii(const Ch* s, const char* needle) {
    for (; *s; ++s) {
        size_t i = 0;
        while (needle[i] && s[i] == (Ch)needle[i]) ++i;
        if (!needle[i]) return true;
    }
    return false;
}

bool register_virtual_file(const wchar_t* pathSuffix, ContentGenerator generator, bool lazy) {
    if (g_started) {
        Log("ERROR: register_virtual_file(%ls) called after start; ignored", pathSuffix ? pathSuffix : L"(null)");
        return false;
    }
    if (!pathSuffix || !generator) return false;
    std::wstring s;
    for (const wchar_t* p = pathSuffix; *p; ++p) s += FoldChar(*p);
    size_t start = s.find_first_not_of(L'\\');
    s = start == std::wstring::npos ? L"" : s.substr(start);
    // Relative suffixes only, no empty components or "..".
    if (s.empty() || s.back() == L'\\' || s.find(L':') != std::wstring::npos || s.find(L"\\\\") != std::wstring::npos ||
        s.find(L"..") != std::wstring::npos) {
        Log("ERROR: register_virtual_file: invalid path suffix '%ls'", pathSuffix);
        return false;
    }
    for (const VirtualFile& f : g_files) {
        if (f.suffix == s) {
            Log("ERROR: register_virtual_file: '%ls' is already registered", pathSuffix);
            return false;
        }
    }
    g_files.push_back({s, generator, lazy, L"", 0});
    return true;
}

static bool FoldSuffix(const wchar_t* pathSuffix, std::wstring* out) {
    if (!pathSuffix) return false;
    std::wstring s;
    for (const wchar_t* p = pathSuffix; *p; ++p) s += FoldChar(*p);
    size_t start = s.find_first_not_of(L'\\');
    s = start == std::wstring::npos ? L"" : s.substr(start);
    if (s.empty() || s.back() == L'\\' || s.find(L':') != std::wstring::npos || s.find(L"\\\\") != std::wstring::npos ||
        s.find(L"..") != std::wstring::npos)
        return false;
    *out = s;
    return true;
}

bool register_file_patch(const wchar_t* pathSuffix, FilePatcher patcher) {
    std::wstring s;
    if (g_started || !patcher || !FoldSuffix(pathSuffix, &s)) {
        Log("ERROR: register_file_patch(%ls): %s", pathSuffix ? pathSuffix : L"(null)",
            g_started ? "called after start" : "invalid arguments");
        return false;
    }
    for (const VirtualFile& f : g_files)
        if (f.suffix == s) {
            Log("ERROR: register_file_patch: '%ls' is already a virtual file", pathSuffix);
            return false;
        }
    for (FilePatch& p : g_patches)
        if (p.suffix == s) {  // a second feature patches the same file: runs after the first
            p.patchers.push_back(patcher);
            return true;
        }
    g_patches.push_back({s, {patcher}, {}});
    return true;
}

bool register_hidden_file(const wchar_t* pathSuffix, HidePredicate hide) {
    std::wstring s;
    if (g_started || !hide || !FoldSuffix(pathSuffix, &s)) {
        Log("ERROR: register_hidden_file(%ls): %s", pathSuffix ? pathSuffix : L"(null)",
            g_started ? "called after start" : "invalid arguments");
        return false;
    }
    for (const VirtualFile& f : g_files)
        if (f.suffix == s) {
            Log("ERROR: register_hidden_file: '%ls' is already a virtual file", pathSuffix);
            return false;
        }
    for (const FilePatch& p : g_patches)
        if (p.suffix == s) {
            Log("ERROR: register_hidden_file: '%ls' is already patched", pathSuffix);
            return false;
        }
    for (const HiddenFile& h : g_hidden)
        if (h.suffix == s) {
            Log("ERROR: register_hidden_file: '%ls' is already registered", pathSuffix);
            return false;
        }
    g_hidden.push_back({s, hide, {}});
    return true;
}

static bool WriteWholeFile(const std::wstring& path, const std::string& content) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(f, content.data(), (DWORD)content.size(), &written, nullptr);
    CloseHandle(f);
    return ok && written == content.size();
}

// ---------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------
using CreateFileW_t = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using GetFileAttributesW_t = DWORD(WINAPI*)(LPCWSTR);
using GetFileAttributesExW_t = BOOL(WINAPI*)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
using FindFirstFileW_t = HANDLE(WINAPI*)(LPCWSTR, LPWIN32_FIND_DATAW);
using FindFirstFileExW_t = HANDLE(WINAPI*)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
using FindNextFileW_t = BOOL(WINAPI*)(HANDLE, LPWIN32_FIND_DATAW);
using FindClose_t = BOOL(WINAPI*)(HANDLE);
static CreateFileW_t g_origCreateFileW = nullptr;
static CreateFileA_t g_origCreateFileA = nullptr;
static GetFileAttributesW_t g_origGetFileAttributesW = nullptr;
static GetFileAttributesExW_t g_origGetFileAttributesExW = nullptr;
static FindFirstFileW_t g_origFindFirstFileW = nullptr;
static FindFirstFileExW_t g_origFindFirstFileExW = nullptr;
static FindNextFileW_t g_origFindNextFileW = nullptr;
static FindClose_t g_origFindClose = nullptr;
static volatile LONG g_scriptOpensLogged = 0;

// Runs the generator and writes the file. Returns false (and logs) on failure.
static bool Generate(VirtualFile& f, const char* when) {
    std::string content;
    try {
        content = f.generator();
    } catch (...) {
        Log("ERROR: content generator for '%ls' threw; file not served", f.suffix.c_str());
        return false;
    }
    if (!WriteWholeFile(f.servedPath, content)) {
        Log("ERROR: cannot write %ls (error %lu); file not served", f.servedPath.c_str(), GetLastError());
        return false;
    }
    Log("Virtual file '%ls' (%zu bytes, %s) -> %ls", f.suffix.c_str(), content.size(), when, f.servedPath.c_str());
    return true;
}

// Lazy files: generated once, on the first open that will be served.
static bool EnsureGenerated(const VirtualFile& cf) {
    if (cf.state == 1) return true;
    auto& f = const_cast<VirtualFile&>(cf);
    AcquireSRWLockExclusive(&g_genLock);
    if (f.state == 0) f.state = Generate(f, "generated on first read") ? 1 : 2;
    ReleaseSRWLockExclusive(&g_genLock);
    return f.state == 1;
}

// Virtual file to serve for this open, or nullptr. Only plain read opens of existing files qualify.
template <typename Ch>
static const VirtualFile* FindVirtualFile(const Ch* name, DWORD access, DWORD disposition, const char* api) {
    if (!name || disposition != OPEN_EXISTING || (access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)))
        return nullptr;
    // Diagnostic: show that ordinary script files reach this API too.
    if (g_scriptOpensLogged < 3 && ContainsAscii(name, "common\\scripted_triggers\\") &&
        InterlockedIncrement(&g_scriptOpensLogged) <= 3)
        Log(sizeof(Ch) == 1 ? "Observed script open via %s: %hs" : "Observed script open via %s: %ls", api, name);
    for (const VirtualFile& f : g_files) {
        if (f.servedPath.empty() || !EndsWithPath(name, f.suffix)) continue;
        // The engine probes every search root (game dir, DLC, tweakergui_assets, mods) for each
        // file; only a copy that really exists gets replaced.
        if (!FileExists(name)) return nullptr;
        if (!EnsureGenerated(f)) return nullptr;  // serve the original file instead
        Log(sizeof(Ch) == 1 ? "Serving virtual file for %hs (via %s)" : "Serving virtual file for %ls (via %s)", name, api);
        return &f;
    }
    return nullptr;
}

static bool ReadWholeFile(const std::wstring& path, std::string* out) {
    HANDLE f = g_origCreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    bool ok = GetFileSizeEx(f, &size) && size.QuadPart >= 0 && size.QuadPart < (64LL << 20);
    if (ok) {
        out->resize((size_t)size.QuadPart);
        DWORD read = 0;
        ok = out->empty() || (ReadFile(f, &(*out)[0], (DWORD)out->size(), &read, nullptr) && read == out->size());
    }
    CloseHandle(f);
    return ok;
}

// The path as UTF-16: a CreateFileA name is in the ANSI code page (CP_ACP), as CreateFileA reads it.
static std::wstring WidePath(const wchar_t* name) { return name; }
static std::wstring WidePath(const char* name) {
    int n = MultiByteToWideChar(CP_ACP, 0, name, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_ACP, 0, name, -1, &w[0], n);
    w.resize((size_t)n - 1);
    return w;
}

// The patched copy to serve for this open, or nullptr (not patched, or serve the original).
template <typename Ch>
static const wchar_t* FindPatchedFile(const Ch* name, DWORD access, DWORD disposition) {
    if (!name || disposition != OPEN_EXISTING || (access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)) ||
        g_tempDir.empty())
        return nullptr;
    for (FilePatch& p : g_patches) {
        if (!EndsWithPath(name, p.suffix) || !FileExists(name)) continue;
        const std::wstring path = WidePath(name);
        if (path.empty()) return nullptr;
        std::wstring full;
        for (wchar_t c : path) full += FoldChar(c);
        AcquireSRWLockExclusive(&g_genLock);
        const wchar_t* served = nullptr;
        bool known = false;
        for (const PatchedCopy& c : p.copies)
            if (c.original == full) {
                known = true;
                served = c.served.empty() ? nullptr : c.served.c_str();
                break;
            }
        if (!known) {
            // Each original gets its own copy: vanilla and every mod's version are patched separately.
            PatchedCopy copy{full, L""};
            std::string original, patched;
            bool read = ReadWholeFile(path, &original);
            // Each patcher gets the previous one's result; one that declines ("") leaves it as it is.
            std::string current = original;
            bool changed = false;
            if (read)
                for (FilePatcher patcher : p.patchers) {
                    std::string next;
                    try {
                        next = patcher(current);
                    } catch (...) {
                        next.clear();
                        Log("ERROR: a file patch for '%ls' threw; that patch is skipped", p.suffix.c_str());
                    }
                    if (!next.empty()) current.swap(next), changed = true;
                }
            if (changed) patched.swap(current);
            if (!read) {
                Log("ERROR: file patch: cannot read %ls; serving the original", path.c_str());
            } else if (patched.empty()) {
                Log("File patch '%ls': %ls left as it is", p.suffix.c_str(), path.c_str());
            } else {
                wchar_t prefix[24];
                swprintf_s(prefix, L"patch%02zu_%02zu_", (size_t)(&p - g_patches.data()), p.copies.size());
                std::wstring flat = p.suffix;
                for (wchar_t& c : flat)
                    if (c == L'\\') c = L'_';
                std::wstring out = g_tempDir + L"\\" + prefix + flat;
                if (WriteWholeFile(out, patched)) {
                    copy.served = out;
                    Log("File patch '%ls': %ls (%zu -> %zu bytes) -> %ls", p.suffix.c_str(), path.c_str(), original.size(),
                        patched.size(), out.c_str());
                } else {
                    Log("ERROR: cannot write %ls (error %lu); serving the original", out.c_str(), GetLastError());
                }
            }
            p.copies.push_back(copy);
            served = p.copies.back().served.empty() ? nullptr : p.copies.back().served.c_str();
        }
        ReleaseSRWLockExclusive(&g_genLock);
        return served;
    }
    return nullptr;
}

static bool IsReadOpen(DWORD access, DWORD disposition) {
    return disposition == OPEN_EXISTING && !(access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA));
}

static std::wstring FoldedPath(const std::wstring& path) {
    std::wstring full;
    for (wchar_t c : path) full += FoldChar(c);
    return full;
}

// True if the game must not see this existing file (register_hidden_file). Reads and stats with the
// original functions, so it never re-enters the hooks.
template <typename Ch>
static bool IsHidden(const Ch* name) {
    if (!name || g_hidden.empty()) return false;
    for (HiddenFile& h : g_hidden) {
        if (!EndsWithPath(name, h.suffix)) continue;
        const std::wstring path = WidePath(name);
        if (path.empty() || !g_origGetFileAttributesExW) return false;
        const std::wstring full = FoldedPath(path);
        AcquireSRWLockExclusive(&g_genLock);
        int state = -1;
        for (const auto& d : h.decided)
            if (d.first == full) {
                state = d.second ? 1 : 0;
                break;
            }
        if (state < 0) {
            WIN32_FILE_ATTRIBUTE_DATA a;
            state = 0;
            // Only existing files are decided (and remembered): one created later is checked then.
            if (g_origGetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &a) &&
                !(a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string content;
                bool hide = false;
                if (!ReadWholeFile(path, &content)) {
                    Log("ERROR: hidden file check: cannot read %ls; the game sees it", path.c_str());
                } else {
                    try {
                        hide = h.hide(path, content);
                    } catch (...) {
                        Log("ERROR: the hidden file check for '%ls' threw; the game sees %ls", h.suffix.c_str(), path.c_str());
                    }
                }
                if (hide) Log("Hidden file: %ls is hidden from the game (it stays on disk)", path.c_str());
                h.decided.push_back({full, hide});
                state = hide ? 1 : 0;
            }
        }
        ReleaseSRWLockExclusive(&g_genLock);
        return state == 1;
    }
    return false;
}

// The game opens a hidden file's path for writing: its new content is checked again on the next read.
template <typename Ch>
static void ForgetHidden(const Ch* name) {
    if (!name || g_hidden.empty()) return;
    for (HiddenFile& h : g_hidden) {
        if (!EndsWithPath(name, h.suffix)) continue;
        const std::wstring full = FoldedPath(WidePath(name));
        AcquireSRWLockExclusive(&g_genLock);
        for (size_t i = 0; i < h.decided.size(); ++i)
            if (h.decided[i].first == full) {
                h.decided.erase(h.decided.begin() + i);
                break;
            }
        ReleaseSRWLockExclusive(&g_genLock);
        return;
    }
}

static HANDLE WINAPI Hook_CreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                      DWORD disposition, DWORD flags, HANDLE templ) {
    if (!IsReadOpen(access, disposition)) {
        ForgetHidden(name);
    } else if (IsHidden(name)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (const VirtualFile* f = FindVirtualFile(name, access, disposition, "CreateFileW"))
        name = f->servedPath.c_str();
    else if (const wchar_t* patched = FindPatchedFile(name, access, disposition))
        name = patched;
    return g_origCreateFileW(name, access, share, sa, disposition, flags, templ);
}

// KernelBase!CreateFileA does not go through CreateFileW, so it needs its own hook.
static HANDLE WINAPI Hook_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                      DWORD disposition, DWORD flags, HANDLE templ) {
    if (!IsReadOpen(access, disposition)) {
        ForgetHidden(name);
    } else if (IsHidden(name)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (const VirtualFile* f = FindVirtualFile(name, access, disposition, "CreateFileA"))
        return g_origCreateFileW(f->servedPath.c_str(), access, share, sa, disposition, flags, templ);
    if (const wchar_t* patched = FindPatchedFile(name, access, disposition))
        return g_origCreateFileW(patched, access, share, sa, disposition, flags, templ);
    return g_origCreateFileA(name, access, share, sa, disposition, flags, templ);
}

// PhysFS's exists and stat (and std::filesystem) ask GetFileAttributesExW.
static BOOL WINAPI Hook_GetFileAttributesExW(LPCWSTR name, GET_FILEEX_INFO_LEVELS level, LPVOID info) {
    if (IsHidden(name)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return FALSE;
    }
    return g_origGetFileAttributesExW(name, level, info);
}

static DWORD WINAPI Hook_GetFileAttributesW(LPCWSTR name) {
    if (IsHidden(name)) {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_FILE_ATTRIBUTES;
    }
    return g_origGetFileAttributesW(name);
}

// Directory listings (PhysFS's enumerate, the game's checksum of every listed file) skip hidden files.
// Only listings of a directory a hidden suffix's directory part ends with are tracked.
static bool ListingMayHide(const std::wstring& dir) {
    const std::wstring folded = FoldedPath(dir);
    for (const HiddenFile& h : g_hidden) {
        size_t slash = h.suffix.rfind(L'\\');
        if (slash == std::wstring::npos) return true;
        const std::wstring part = h.suffix.substr(0, slash);
        if (folded.size() >= part.size() && folded.compare(folded.size() - part.size(), part.size(), part) == 0 &&
            (folded.size() == part.size() || folded[folded.size() - part.size() - 1] == L'\\'))
            return true;
    }
    return false;
}

static bool EntryHidden(const std::wstring& dir, const WIN32_FIND_DATAW* data) {
    if (data->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    return IsHidden((dir + L"\\" + data->cFileName).c_str());
}

static bool ListingDir(HANDLE h, std::wstring* dir) {
    bool found = false;
    AcquireSRWLockShared(&g_listLock);
    for (const auto& l : g_listings)
        if (l.first == h) {
            *dir = l.second;
            found = true;
            break;
        }
    ReleaseSRWLockShared(&g_listLock);
    return found;
}

static void ForgetListing(HANDLE h) {
    AcquireSRWLockExclusive(&g_listLock);
    for (size_t i = 0; i < g_listings.size(); ++i)
        if (g_listings[i].first == h) {
            g_listings.erase(g_listings.begin() + i);
            break;
        }
    ReleaseSRWLockExclusive(&g_listLock);
}

// A new listing: tracked if it may hold a hidden file, its first entries skipped while hidden.
static HANDLE FilterFirst(HANDLE h, LPCWSTR pattern, WIN32_FIND_DATAW* data) {
    if (h == INVALID_HANDLE_VALUE || !pattern || !data) return h;
    std::wstring dir = pattern;
    size_t slash = dir.find_last_of(L"\\/");
    dir = slash == std::wstring::npos ? L"." : dir.substr(0, slash);
    if (!ListingMayHide(dir)) return h;
    AcquireSRWLockExclusive(&g_listLock);
    g_listings.push_back({h, dir});
    ReleaseSRWLockExclusive(&g_listLock);
    while (EntryHidden(dir, data)) {
        if (!g_origFindNextFileW(h, data)) {
            // Nothing else listed: as FindFirstFile reports an empty match.
            ForgetListing(h);
            g_origFindClose(h);
            SetLastError(ERROR_FILE_NOT_FOUND);
            return INVALID_HANDLE_VALUE;
        }
    }
    return h;
}

static HANDLE WINAPI Hook_FindFirstFileW(LPCWSTR pattern, LPWIN32_FIND_DATAW data) {
    return FilterFirst(g_origFindFirstFileW(pattern, data), pattern, data);
}

static HANDLE WINAPI Hook_FindFirstFileExW(LPCWSTR pattern, FINDEX_INFO_LEVELS level, LPVOID data, FINDEX_SEARCH_OPS op,
                                           LPVOID filter, DWORD flags) {
    HANDLE h = g_origFindFirstFileExW(pattern, level, data, op, filter, flags);
    // Both info levels fill a WIN32_FIND_DATAW.
    if (level != FindExInfoStandard && level != FindExInfoBasic) return h;
    return FilterFirst(h, pattern, (WIN32_FIND_DATAW*)data);
}

static BOOL WINAPI Hook_FindNextFileW(HANDLE h, LPWIN32_FIND_DATAW data) {
    BOOL ok = g_origFindNextFileW(h, data);
    std::wstring dir;
    if (!ok || !data || !ListingDir(h, &dir)) return ok;
    while (ok && EntryHidden(dir, data)) ok = g_origFindNextFileW(h, data);
    return ok;  // at the end, the original's ERROR_NO_MORE_FILES
}

static BOOL WINAPI Hook_FindClose(HANDLE h) {
    ForgetListing(h);
    return g_origFindClose(h);
}

// Hooks the KernelBase implementation (what kernel32's export forwards to), else kernel32's.
static void* CreateApiHook(const char* name, void* detour, void** orig) {
    const wchar_t* modules[] = {L"kernelbase.dll", L"kernel32.dll"};
    for (const wchar_t* m : modules) {
        HMODULE mod = GetModuleHandleW(m);
        void* target = mod ? (void*)GetProcAddress(mod, name) : nullptr;
        if (!target) continue;
        return HookQueue(target, detour, orig, name) ? target : nullptr;
    }
    Log("ERROR: %s not found", name);
    return nullptr;
}

bool VfsStart() {
    g_started = true;
    wchar_t tmp[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (!n || n > MAX_PATH - 1) {
        Log("ERROR: GetTempPathW failed");
        return false;
    }
    std::wstring dir = std::wstring(tmp) + L"hoi4_loader";
    CreateDirectoryW(dir.c_str(), nullptr);
    g_tempDir = dir;
    for (const FilePatch& p : g_patches) Log("File patch '%ls' registered (each copy patched on its first read)", p.suffix.c_str());
    for (const HiddenFile& h : g_hidden) Log("Hidden file '%ls' registered (each copy checked on its first lookup)", h.suffix.c_str());

    // Eager files are generated now, exactly once; lazy ones on their first served read. A file
    // that fails is simply not served.
    int ready = 0;
    for (size_t i = 0; i < g_files.size(); ++i) {
        VirtualFile& f = g_files[i];
        // e.g. %TEMP%\hoi4_loader\00_common_scripted_triggers_hoi4_loader_detect.txt
        wchar_t prefix[8];
        swprintf_s(prefix, L"%02zu_", i);
        std::wstring flat = f.suffix;
        for (wchar_t& c : flat)
            if (c == L'\\') c = L'_';
        f.servedPath = dir + L"\\" + prefix + flat;
        if (f.lazy) {
            Log("Virtual file '%ls' registered (generated on first read)", f.suffix.c_str());
        } else if (Generate(f, "generated at startup")) {
            f.state = 1;
        } else {
            f.servedPath.clear();
            continue;
        }
        ++ready;
    }
    if (!ready) {
        Log("ERROR: no virtual files could be generated");
        return false;
    }

    // Queued only; main.cpp applies all queued hooks in one go (each apply suspends all threads).
    void* w = CreateApiHook("CreateFileW", (void*)&Hook_CreateFileW, (void**)&g_origCreateFileW);
    void* a = w ? CreateApiHook("CreateFileA", (void*)&Hook_CreateFileA, (void**)&g_origCreateFileA) : nullptr;
    // Only with hidden files: the attribute queries are frequent and need no hook otherwise.
    if (w && a && !g_hidden.empty()) {
        struct {
            const char* name;
            void* detour;
            void** orig;
        } const hide[] = {
            {"GetFileAttributesExW", (void*)&Hook_GetFileAttributesExW, (void**)&g_origGetFileAttributesExW},
            {"GetFileAttributesW", (void*)&Hook_GetFileAttributesW, (void**)&g_origGetFileAttributesW},
            {"FindFirstFileW", (void*)&Hook_FindFirstFileW, (void**)&g_origFindFirstFileW},
            {"FindFirstFileExW", (void*)&Hook_FindFirstFileExW, (void**)&g_origFindFirstFileExW},
            {"FindNextFileW", (void*)&Hook_FindNextFileW, (void**)&g_origFindNextFileW},
            {"FindClose", (void*)&Hook_FindClose, (void**)&g_origFindClose},
        };
        void* queued[ARRAYSIZE(hide)] = {};
        size_t done = 0;
        while (done < ARRAYSIZE(hide) &&
               (queued[done] = CreateApiHook(hide[done].name, hide[done].detour, hide[done].orig)) != nullptr)
            ++done;
        if (done < ARRAYSIZE(hide)) {
            // All or none: the files stay visible; everything else works as before.
            for (size_t i = 0; i < done; ++i) MH_RemoveHook(queued[i]);
            g_origGetFileAttributesExW = nullptr;
            Log("ERROR: the hidden file hooks failed; %zu hidden file(s) stay visible", g_hidden.size());
            g_hidden.clear();
        }
    }
    if (w && a) {
        Log("Virtual file hooks queued (%d file(s), %zu hidden)", ready, g_hidden.size());
        return true;
    }
    if (w) MH_RemoveHook(w);
    return false;
}
