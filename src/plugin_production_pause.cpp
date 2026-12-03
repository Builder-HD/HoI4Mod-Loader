// production_line_pause (engine tier): production lines that can be set to zero factories, and the
// rate at which such a paused line's efficiency decays (NOTES.md Part X).
//
// Two global flags, both opt-in; without them the production view and the decay stay vanilla:
//
//   set_global_flag = hoi4_loader_production_line_pause
//       The factory "-" button of a production line goes down to 0 instead of stopping at 1. The
//       line stays in the list with no factories (vanilla already keeps such lines when no
//       factories are free); "+" gives it factories again.
//
//   set_global_flag = { flag = hoi4_loader_paused_line_efficiency_loss value = 25 }
//       Every factory slot of a paused military line (0 factories requested) loses `value`
//       hundredths of an efficiency percentage point per day (25 = 0.25 points; 0 = no loss).
//       Without the flag a paused line loses the game's EFFICIENCY_LOSS_PER_UNUSED_DAY (1 point in
//       vanilla), as every unused slot does. Lines with factories are never changed. Naval lines
//       have no efficiency.
//
// Both are read at game entry, and in single player again every 30 frames (a decision, the console
// or on_game_loaded counts within a second). In multiplayer only at game entry: the decay changes
// game state in the daily tick, so every machine must use the same rate from the same day. Set them
// from on_startup (game rules) so they are in place before the entry is read.
#include <atomic>
#include <string>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"

namespace {

const char* const kFeature = "production_line_pause";
const char kPauseFlag[] = "hoi4_loader_production_line_pause";
const char kLossFlag[] = "hoi4_loader_paused_line_efficiency_loss";
int g_pauseToken = 0, g_lossToken = 0;

std::atomic<bool> g_pause{false};  // the minimum is 0 (main thread writes the code)
std::atomic<int> g_loss{-1};       // hundredths per day for paused lines, -1 = the game's define
std::atomic<bool> g_live{false};   // single player: the frame read is on
std::atomic<bool> g_off{false};    // a fault switched the feature off
int g_frames = 0;

void Intern() {
    g_pauseToken = Engine::Intern(kPauseFlag);
    g_lossToken = Engine::Intern(kLossFlag);
}

struct Read {
    bool pause = false;
    int loss = -1;
};

Read ReadFlags() {
    Read r;
    if (!g_pauseToken || !g_lossToken) return r;
    Engine::ForEachGlobalFlag(
        [](const Engine::FlagEntry& f, void* ctx) {
            Read* r = (Read*)ctx;
            if (f.token == g_pauseToken) r->pause = true;
            if (f.token == g_lossToken) r->loss = f.value < 0 ? 0 : f.value;
        },
        &r);
    return r;
}

// Main thread.
void Apply(const Read& r) {
    bool pause = r.pause && !g_off.load();
    if (g_pause.load() != pause) {
        if (Engine::SetLineMinimumZero(pause)) {
            g_pause.store(pause);
            Log(pause ? "%s: lines can be set to 0 factories (a mod set %s)" : "%s: factory minimum back to 1 (%s not set)", kFeature,
                kPauseFlag);
        }
    }
    int loss = g_off.load() ? -1 : r.loss;
    if (g_loss.exchange(loss) != loss) {
        if (loss < 0)
            Log("%s: paused lines lose the game's %d efficiency point(s) per day (%s not set)", kFeature,
                Engine::GameEfficiencyLossPerDay(), kLossFlag);
        else
            Log("%s: paused lines lose %d.%02d efficiency points per day (%s)", kFeature, loss / 100, loss % 100, kLossFlag);
    }
}

int Rate() { return g_loss.load(std::memory_order_relaxed); }

void OffOnMain(void* why) {
    Apply(Read{});
    FeatureDeactivate(kFeature, (const char*)why);
}

// Production tick (any thread): the main thread restores the minimum and clears the flag.
void OnFault(const char*) {
    g_off.store(true);
    g_loss.store(-1);
    if (!RunOnMainThread(&OffOnMain, (void*)"a fault in the efficiency hook")) Log("%s: switched off (no main-thread queue)", kFeature);
}

void OnEntering() {
    g_live.store(false);
    Apply(Read{});  // vanilla during the entry: no previous game's choice
}

void OnEntered(bool) {
    const char* why = "";
    g_live.store(SessionAllowsLocalWrites(&why));
    Read r = ReadFlags();
    Apply(r);
    if (!r.pause && r.loss < 0) Log("%s: neither %s nor %s set; production stays vanilla", kFeature, kPauseFlag, kLossFlag);
}

void Frame() {
    if (!g_live.load() || Engine::GameDateHours() <= 0 || ++g_frames % 30) return;
    Apply(ReadFlags());
}

}  // namespace

bool ProductionLinePauseInit() {
    if (!Engine::HaveProductionPause() || !Engine::HaveFlags() || !Engine::HaveTokens()) {
        Log("%s: required engine functions or fields missing", kFeature);
        return false;
    }
    if (!MainThreadQueueAvailable()) {
        Log("%s: the main-thread queue is unavailable (the flags could not be followed)", kFeature);
        return false;
    }
    if (!Engine::HookProductionPause(&Rate, &OnFault)) {
        Log("%s: the efficiency hook could not be queued", kFeature);
        return false;
    }
    OnLexerReady(&Intern);
    OnGameEntering(&OnEntering);
    OnGameEntered(&OnEntered);
    OnMainThreadFrame(&Frame);
    return true;
}
