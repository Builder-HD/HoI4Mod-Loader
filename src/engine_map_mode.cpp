// Map modes (NOTES.md U26.9): the game's map mode dispatcher (CMapModeDispatcher) and the map mode bar
// (CMapModesInterface). For loader map modes built on a game one (the space mode: the naval map mode
// with a domain), the loader needs to set a mode, know the current one, know when the player picks one
// from the bar, and bind a button of its own in the bar.
//
// - The change: FUN_140ab9e60(dispatcher, mode, flag) on 1.20.1 (kSigMapModeSet); its 70 callers
//   include the bar's click. The current mode: *(*(dispatcher + 8)).
// - The bar's click: FUN_141614310(bar, button) (kSigMapBarClick): the slot's mode from the bar's
//   table, the dispatcher from its global getter, then the change (kCodeMapBarClickSet).
// - The bar's setup: FUN_141614ed0(bar) (kSigMapBarSetup): its root window at bar + disp; elements
//   found by name through the root's lookup slots (kCodeMapBarFind: buttons; the setup's first
//   lookup: windows, whose element part the setup hides as `window + 0x30`).
#include <windows.h>

#include <atomic>
#include <string.h>
#include <stdint.h>

#include "engine.h"
#include "loader.h"
#include "signatures.h"

namespace Engine {
namespace {

template <typename T>
T Rd(const void* p, size_t off) {
    return *(const T*)((const uint8_t*)p + off);
}

using SetMode_t = void(__fastcall*)(void* dispatcher, int mode, uint8_t flag);
using Dispatcher_t = void*(__fastcall*)();
using BarClick_t = void(__fastcall*)(uint8_t* bar, void* button);
using BarSetup_t = void(__fastcall*)(uint8_t* bar);
struct NameView {
    const char* p;
    size_t n;
};
using Find_t = void*(__fastcall*)(void* container, const NameView* name, int report);

uint8_t* g_setMode = nullptr;
SetMode_t g_setModeOrig = nullptr;
Dispatcher_t g_dispatcher = nullptr;
uint8_t* g_barClick = nullptr;
BarClick_t g_barClickOrig = nullptr;
uint8_t* g_barSetup = nullptr;
BarSetup_t g_barSetupOrig = nullptr;
uint32_t g_barRoot = 0, g_buttonSlot = 0, g_iconSlot = 0;
uint8_t* g_bar = nullptr;  // the bar last set up (main thread)
void** g_vtDispatcher = nullptr;
MapModeHooks g_hooks = {};
std::atomic<bool> g_off{false};
thread_local bool t_ours = false;  // a change the loader asked for

const uint32_t kDispatcherCurrent = 8;  // -> the current mode (FUN_140ab9e60: `**(int**)(dispatcher + 8)`)

int CurrentOf(void* d) {
    const int* cur = d ? Rd<const int*>(d, kDispatcherCurrent) : nullptr;
    return cur ? *cur : -1;
}

int CurrentSafe(void* d) {
    __try {
        return CurrentOf(d);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

void NotifyChange(int from, int to, bool ours) {
    __try {
        if (g_hooks.changed) g_hooks.changed(from, to, ours);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_off = true;
        Log("ERROR: map modes: fault in a map mode change listener; the loader's map modes are off for this session");
    }
}

void __fastcall HookSetMode(void* d, int mode, uint8_t flag) {
    int from = g_off ? -1 : CurrentSafe(d);
    g_setModeOrig(d, mode, flag);
    if (g_off) return;
    NotifyChange(from, CurrentSafe(d), t_ours);
}

void __fastcall HookBarClick(uint8_t* bar, void* button) {
    if (!g_off && g_hooks.barClicked) {
        __try {
            g_hooks.barClicked();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_off = true;
            Log("ERROR: map modes: fault in the map mode bar's click listener; the loader's map modes are off for this session");
        }
    }
    g_barClickOrig(bar, button);
}

void __fastcall HookBarSetup(uint8_t* bar) {
    g_barSetupOrig(bar);
    if (g_off || !bar) return;
    g_bar = bar;
    if (g_hooks.barReady) {
        __try {
            g_hooks.barReady();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_off = true;
            Log("ERROR: map modes: fault in the map mode bar's setup listener; the loader's map modes are off for this session");
        }
    }
}

void* FindNamed(void* container, uint32_t slot, const char* name) {
    if (!container || !name || !*name || !slot) return nullptr;
    Find_t find = (Find_t)(*(void***)container)[slot / 8];
    static const char kNone[] = "hoi4_loader_no_such_element";
    NameView none{kNone, sizeof kNone - 1};
    void* missing = find(container, &none, 0);  // what a name the container lacks gives (a placeholder)
    NameView nv{name, strlen(name)};
    void* e = find(container, &nv, 0);
    return e && e != missing ? e : nullptr;
}

}  // namespace

void ResolveMapModes() {
    uint8_t* set = SigFindUnique("map_mode_set", kSigMapModeSet);
    uint8_t* click = SigFindUnique("map_bar_click", kSigMapBarClick);
    uint8_t* setup = SigFindUnique("map_bar_setup", kSigMapBarSetup);
    uint8_t* cs = click ? SigFindIn(click, 0x400, kCodeMapBarClickSet) : nullptr;
    uint8_t* fb = setup ? SigFindIn(setup, 0x800, kCodeMapBarFind) : nullptr;
    size_t n = 0;
    g_vtDispatcher = FindVtableByRtti(".?AVCMapModeDispatcher@@", &n);
    if (!set || !click || !setup || !cs || !fb || SigFollowRel32(cs + kCodeMapBarClickSetCall) != set || !g_vtDispatcher) {
        Log("map modes: the map mode change or the map mode bar is not as analysed; the loader's map modes are off");
        return;
    }
    uint32_t root = Rd<uint32_t>(setup, kSigMapBarSetupRoot), icon = Rd<uint32_t>(setup, kSigMapBarSetupIconSlot);
    uint8_t button = Rd<uint8_t>(fb, kCodeMapBarFindSlot);
    if (root < 0x100 || root > 0x10000 || icon % 8 || icon > 0x800 || button % 8) {
        Log("map modes: the map mode bar reads unexpected offsets (root +0x%x, slots +0x%x / +0x%x); the loader's map modes are off",
            root, button, icon);
        return;
    }
    g_setMode = set, g_barClick = click, g_barSetup = setup;
    g_dispatcher = (Dispatcher_t)SigFollowRel32(cs + kCodeMapBarClickSetGetter);
    g_barRoot = root, g_buttonSlot = button, g_iconSlot = icon;
    Log("map modes: change %s, bar root +0x%x, lookups +0x%x (buttons) / +0x%x (icons)", SigDescribe(set).c_str(), root, button, icon);
}

bool HaveMapModes() { return g_setMode && g_dispatcher && g_barClick && g_barSetup; }

bool HookMapModes(const MapModeHooks& hooks) {
    if (!HaveMapModes()) return false;
    g_hooks = hooks;
    bool ok = HookQueue(g_setMode, (void*)&HookSetMode, (void**)&g_setModeOrig, "map_mode_set") &&
              HookQueue(g_barClick, (void*)&HookBarClick, (void**)&g_barClickOrig, "map_bar_click") &&
              HookQueue(g_barSetup, (void*)&HookBarSetup, (void**)&g_barSetupOrig, "map_bar_setup");
    if (!ok) {
        HookUnqueue(g_setMode), HookUnqueue(g_barClick), HookUnqueue(g_barSetup);
        g_hooks = {};
    }
    return ok;
}

int MapModeCurrent() {
    if (!HaveMapModes() || g_off) return -1;
    __try {
        void* d = g_dispatcher();
        return d && *(void***)d == g_vtDispatcher ? CurrentOf(d) : -1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

bool MapModeSet(int mode) {
    if (!HaveMapModes() || g_off || !g_setModeOrig) return false;
    void* d = nullptr;
    __try {
        d = g_dispatcher();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        d = nullptr;
    }
    if (!d || *(void***)d != g_vtDispatcher) return false;
    t_ours = true;
    HookSetMode(d, mode, 1);  // as a bar click does (its listeners told, the loader's flag on)
    t_ours = false;
    return true;
}

void* MapBarElement(const char* name, bool button) {
    if (!g_bar || g_off) return nullptr;
    uint32_t part = GuiWindowElementOffset();
    if (!button && !part) return nullptr;
    __try {
        void* root = Rd<void*>(g_bar, g_barRoot);
        uint8_t* e = (uint8_t*)FindNamed(root, button ? g_buttonSlot : g_iconSlot, name);
        return e && !button ? e + part : e;  // a window: its element part (as the setup hides its own)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

}  // namespace Engine
