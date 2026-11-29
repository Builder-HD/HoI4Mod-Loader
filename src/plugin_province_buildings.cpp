// province_building_removal (engine tier): a cross on the state view's province building entries
// (supply hub, naval base, bunkers, coastal bunkers, ...), as vanilla shows one on the shared slot
// buildings. A click opens vanilla's "Remove Building" dialog; OK removes one level of that building
// in that province, as remove_building does, so the supply system follows for hubs (NOTES.md Part I).
//
// The cross is a `remove` button the loader adds to province_building_entry by patching
// interface/countrystateview.gui when the game reads it (vanilla's copy or a mod's). It shows where
// the local player owns the state, controls the province and the building has a level, enabled unless vanilla's
// wartime removal cooldown blocks it. Single player only: a click happens on one machine, so in
// multiplayer the cross stays hidden.
//
// Opt-in: the cross shows only while a mod has set the global flag
// hoi4_loader_province_building_dismantling (the separate mod Province Building Dismantle does).
// Without it the state view stays vanilla: the patched button is kept hidden and clicks do nothing.
#include <atomic>
#include <string>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"

namespace {

const char* const kFeature = "province_building_removal";
std::atomic<int> g_generation{0};  // a new game or a loaded save: pending clicks no longer apply

// --- The opt-in flag -------------------------------------------------------------------------
// Read at game entry, and in single player every 30 frames (a mod's on_game_loaded, a decision or
// the console counts within a second). The cross is single player only, so multiplayer never
// shows it whatever the flag says.
const char kOptInFlag[] = "hoi4_loader_province_building_dismantling";
int g_optInToken = 0;
std::atomic<bool> g_optIn{false};      // read by Allowed() on the UI thread
std::atomic<bool> g_optInLive{false};  // single player: the frame read is on
int g_optInFrames = 0;

void InternOptIn() { g_optInToken = Engine::Intern(kOptInFlag); }

bool ReadOptIn() {
    bool on = false;
    if (g_optInToken)
        Engine::ForEachGlobalFlag(
            [](const Engine::FlagEntry& f, void* ctx) {
                if (f.token == g_optInToken) *(bool*)ctx = true;
            },
            &on);
    return on;
}

void SetOptIn(bool on) {
    if (g_optIn.exchange(on) != on)
        Log(on ? "%s: cross ON (a mod set %s)" : "%s: cross off: vanilla state view (%s not set)", kFeature, kOptInFlag);
}

bool Allowed() {
    if (!g_optIn.load()) return false;
    const char* why = nullptr;
    return CurrentSessionSinglePlayer(&why);
}

struct Click {
    int generation;
    void* province;
    void* type;
    void* state;
};

void RemoveClicked(void* ctx) {
    Click* c = (Click*)ctx;
    if (c->generation != g_generation.load()) {
        Log("province_building_removal: click from before the last game start or load ignored");
    } else {
        std::string why;
        int level = Engine::RemoveProvinceBuildingLevel(c->province, c->type, c->state, &why);
        if (level >= 0)
            Log("province_building_removal: one level removed (now %d)", level);
        else
            Log("province_building_removal: nothing removed: %s", why.c_str());
    }
    delete c;
}

// UI thread: the change waits for the next safe point on the main thread.
bool OnClick(void* province, void* type, void* state) {
    if (!Allowed()) return false;
    Click* c = new Click{g_generation.load(), province, type, state};
    if (!RunOnMainThread(&RemoveClicked, c)) {
        delete c;
        return false;
    }
    return true;
}

std::string PatchGui(const std::string& original) { return Engine::PatchCountryStateViewGui(original); }

// The engine switched itself off after a contained fault: clear the feature's flag too.
void OnFault(const char* where) {
    FeatureDeactivate(kFeature, (std::string("fault in the ") + where).c_str());
}

void OnEntering() {
    g_optInLive.store(false);
    SetOptIn(false);  // no previous game's choice during the entry
}

void OnEntered(bool) {
    ++g_generation;
    const char* why = "";
    g_optInLive.store(SessionAllowsLocalWrites(&why));
    bool on = ReadOptIn();
    SetOptIn(on);
    if (!on) Log("%s: %s not set; the state view stays vanilla (no cross)", kFeature, kOptInFlag);
}

void Frame() {
    if (!g_optInLive.load() || Engine::GameDateHours() <= 0 || ++g_optInFrames % 30) return;
    SetOptIn(ReadOptIn());
}

}  // namespace

bool ProvinceBuildingRemovalInit() {
    if (!Engine::HaveProvinceBuildingRemoval()) {
        Log("%s: required engine functions or fields missing", kFeature);
        return false;
    }
    if (!MainThreadQueueAvailable()) {
        Log("%s: the main-thread queue is unavailable (clicks could not be deferred)", kFeature);
        return false;
    }
    // Hooks and file patch together or not at all. Without the hooks a patched button would show
    // and do nothing, so a failed hook leaves the file unpatched (features register their files
    // from init only, before VfsStart). Without the patch the hooks are taken out again, so a UI
    // mod's own `remove` button in the entry is not bound while the feature reports off.
    if (!Engine::HookProvinceBuildingRemoval(&Allowed, &OnClick, &OnFault)) {
        Log("%s: hooks could not be queued", kFeature);
        return false;
    }
    if (!register_file_patch(L"interface/countrystateview.gui", &PatchGui)) {
        Log("%s: countrystateview.gui patch could not be registered; hooks taken out, no cross", kFeature);
        Engine::UnhookProvinceBuildingRemoval();
        return false;
    }
    OnLexerReady(&InternOptIn);
    OnGameEntering(&OnEntering);
    OnGameEntered(&OnEntered);
    OnMainThreadFrame(&Frame);
    return true;
}
