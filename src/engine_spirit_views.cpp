// spirit_views (engine tier): a mod's Officer Corps spirit slots in a view of their own (NOTES.md
// U28.10). The game's builder (FUN_141dace80 on 1.20.1) fills army/navy/air_spirits_view: an entry
// per idea category of the view's type, from "<slot>_entry", added to the view's spirit_grid; the entry
// stays the game's (picker, costs, swapping, tooltips, AI). Hooked: the entry constructor, which only the
// builder calls; for a slot the mod moves, the controller's grid field points at the mod's view's grid
// until the next entry, so the builder adds the entry there. Before a builder run, the mod's grids it
// filled before are emptied (the grid owns its entries, as vanilla's).
#include <windows.h>

#include <atomic>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>

#include "engine.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {
namespace {

struct NameView {
    const char* p;
    size_t n;
};
using Build_t = void(__fastcall*)(uint8_t* ctrl, void* a2, uint8_t* window, void* prefix);
using Entry_t = uint8_t*(__fastcall*)(void* mem, void* a2, void* name, void* callback, uint8_t* slot, uint8_t* category,
                                      uint8_t* ctrl);
using Find_t = uint8_t*(__fastcall*)(void* window, const NameView* name, bool a, bool b);
using Clear_t = void(__fastcall*)(uint8_t* grid);

uint8_t* g_build = nullptr;
Build_t g_buildOrig = nullptr;
uint8_t* g_entry = nullptr;
Entry_t g_entryOrig = nullptr;
Find_t g_findView = nullptr, g_findGrid = nullptr;
Clear_t g_clear = nullptr;
uint32_t g_gridField = 0, g_slotName = 0;
SpiritViewHooks g_hooks = {};
std::atomic<bool> g_off{false};

// The current builder run (main thread).
uint8_t* g_runCtrl = nullptr;
uint8_t* g_runWindow = nullptr;
uint8_t* g_savedGrid = nullptr;  // the controller's own grid while the field points at a mod's

// The mod's views an entry went into, by the controller that made it (to empty them before its next run).
struct Filled {
    std::string view;
    uint8_t* ctrl;
};
std::vector<Filled> g_filled;
std::vector<std::string> g_missingLogged;

template <typename T>
T Rd(const void* p, size_t off) {
    return *(const T*)((const uint8_t*)p + off);
}

// MSVC std::string: the text inline (capacity < 16) or at a pointer; size at +0x10, capacity at +0x18.
std::string StdString(const uint8_t* s) {
    size_t n = Rd<size_t>(s, 0x10), cap = Rd<size_t>(s, 0x18);
    if (n > 256 || cap < n) return std::string();
    const char* p = cap > 15 ? Rd<const char*>(s, 0) : (const char*)s;
    return p ? std::string(p, n) : std::string();
}

// The mod's view's grid in the Officer Corps window: <view>_spirits_view, its spirit_grid.
uint8_t* ViewGrid(uint8_t* window, const std::string& view) {
    std::string name = view + "_spirits_view";
    NameView nv = {name.c_str(), name.size()};
    uint8_t* w = g_findView(window, &nv, true, true);
    if (!w) {
        for (const std::string& m : g_missingLogged)
            if (m == view) return nullptr;
        g_missingLogged.push_back(view);
        Log("spirit_views: no %s in the Officer Corps (countryofficercorpview.gui); its slots stay in their type's view", name.c_str());
        return nullptr;
    }
    static const char kGrid[] = "spirit_grid";
    NameView gv = {kGrid, sizeof(kGrid) - 1};
    uint8_t* g = g_findGrid(w, &gv, true, true);
    if (!g) {
        for (const std::string& m : g_missingLogged)
            if (m == view) return nullptr;
        g_missingLogged.push_back(view);
        Log("spirit_views: %s has no gridbox spirit_grid; its slots stay in their type's view", name.c_str());
    }
    return g;
}

void RestoreGrid() {
    if (g_savedGrid && g_runCtrl) *(uint8_t**)(g_runCtrl + g_gridField) = g_savedGrid;
    g_savedGrid = nullptr;
}

void BeforeBuild(uint8_t* ctrl, uint8_t* window) {
    g_runCtrl = ctrl, g_runWindow = window, g_savedGrid = nullptr;
    for (size_t i = 0; i < g_filled.size();) {
        if (g_filled[i].ctrl != ctrl) {
            ++i;
            continue;
        }
        if (uint8_t* g = ViewGrid(window, g_filled[i].view)) g_clear(g);
        g_filled.erase(g_filled.begin() + i);
    }
}

// After an entry is made: the next grid add goes to the mod's view for a moved slot, else the type's.
void AfterEntry(uint8_t* slot, uint8_t* ctrl) {
    if (ctrl != g_runCtrl || !g_runWindow) return;
    RestoreGrid();
    if (!slot) return;
    std::string name = StdString(slot + g_slotName);
    const char* view = name.empty() ? nullptr : g_hooks.viewFor(name.c_str());
    if (!view) return;
    uint8_t* grid = ViewGrid(g_runWindow, view);
    if (!grid) return;
    g_savedGrid = Rd<uint8_t*>(ctrl, g_gridField);
    *(uint8_t**)(ctrl + g_gridField) = grid;
    bool known = false;
    for (const Filled& f : g_filled) known = known || (f.ctrl == ctrl && f.view == view);
    if (!known) g_filled.push_back({view, ctrl});
}

bool BeforeBuildSafe(uint8_t* ctrl, uint8_t* window) {
    __try {
        BeforeBuild(ctrl, window);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: spirit_views: fault before building the spirit views; mods' slots stay in their type's views");
        return false;
    }
}

void AfterEntrySafe(uint8_t* slot, uint8_t* ctrl) {
    __try {
        AfterEntry(slot, ctrl);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        RestoreGrid();
        Log("ERROR: spirit_views: fault while placing a spirit slot; mods' slots stay in their type's views");
    }
}

void __fastcall HookBuild(uint8_t* ctrl, void* a2, uint8_t* window, void* prefix) {
    if (g_off || !ctrl || !window || !BeforeBuildSafe(ctrl, window)) {
        g_buildOrig(ctrl, a2, window, prefix);
        return;
    }
    g_buildOrig(ctrl, a2, window, prefix);
    RestoreGrid();
    g_runCtrl = nullptr, g_runWindow = nullptr;
}

uint8_t* __fastcall HookEntry(void* mem, void* a2, void* name, void* callback, uint8_t* slot, uint8_t* category, uint8_t* ctrl) {
    uint8_t* e = g_entryOrig(mem, a2, name, callback, slot, category, ctrl);
    if (!g_off && g_runCtrl) AfterEntrySafe(slot, ctrl);
    return e;
}

}  // namespace

void ResolveSpiritViews() {
    uint8_t* b = SigFindUnique("spirit_views", kSigSpiritViewBuild);
    if (!b) return;
    const size_t kLen = 0x700;
    uint8_t* view = SigFindIn(b, kLen, kCodeSpiritViewFind);
    uint8_t* grid = SigFindIn(b, kLen, kCodeSpiritGridFind);
    uint8_t* clear = SigFindIn(b, kLen, kCodeSpiritGridClear);
    uint8_t* make = SigFindIn(b, kLen, kCodeSpiritEntryMake);
    uint8_t* add = SigFindIn(b, kLen, kCodeSpiritEntryAdd);
    if (!view || !grid || !clear || !make || !add) {
        Log("spirit_views: the spirit view builder's shape is not as analysed (view %d, grid %d, clear %d, entry %d, add %d)",
            !!view, !!grid, !!clear, !!make, !!add);
        return;
    }
    uint32_t field = grid[kCodeSpiritGridField];
    if (field != clear[kCodeSpiritClearField] || field != add[kCodeSpiritAddField] || field < 0x10 || field > 0x40) {
        Log("spirit_views: the controller's grid field differs (+0x%x, +0x%x, +0x%x)", field, clear[kCodeSpiritClearField],
            add[kCodeSpiritAddField]);
        return;
    }
    g_findView = (Find_t)SigFollowRel32(view + kCodeSpiritFindCall);
    g_findGrid = (Find_t)SigFollowRel32(grid + kCodeSpiritFindCall);
    g_clear = (Clear_t)SigFollowRel32(clear + kCodeSpiritClearCall);
    g_entry = SigFollowRel32(make + kCodeSpiritEntryCtor);
    if (!g_findView || !g_findGrid || !g_clear || !g_entry || g_findView == g_findGrid) {
        g_findView = nullptr;
        Log("spirit_views: the builder's calls could not be followed");
        return;
    }
    g_build = b, g_gridField = field, g_slotName = make[kCodeSpiritSlotName];
    Log("spirit_views: builder %s, entry %s, grid +0x%x, slot name +0x%x", SigDescribe(b).c_str(), SigDescribe(g_entry).c_str(),
        g_gridField, g_slotName);
}

bool HaveSpiritViews() { return g_build && g_entry && g_findView && g_findGrid && g_clear; }

bool HookSpiritViews(const SpiritViewHooks& hooks) {
    if (!HaveSpiritViews() || !hooks.viewFor) return false;
    g_hooks = hooks;
    if (!HookQueue(g_build, (void*)&HookBuild, (void**)&g_buildOrig, "spirit_views build")) return false;
    if (HookQueue(g_entry, (void*)&HookEntry, (void**)&g_entryOrig, "spirit_views entry")) return true;
    HookUnqueue(g_build);
    return false;
}

}  // namespace Engine
