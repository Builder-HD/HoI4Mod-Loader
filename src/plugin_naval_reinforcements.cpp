// naval_reinforcements (engine tier): which ships of a task force that reaches a running naval battle
// enter it, and which wait (NOTES.md Part AA).
//
//   # in a mod: common/hoi4_loader_naval_reinforcements/*.txt, every key optional
//   can_enter = my_ship_can_enter       # a scripted trigger, scope: the ship's country
//   max_fighting_ships = 20             # per side; or a country variable
//   priority = { carrier capital screen submarine support }
//   waiting_ships_give_aa = no          # default yes, as vanilla
//
// Script has no scope for a ship, so while can_enter is checked the reinforcing_ triggers hold the ship
// in question and the battle. A waiting ship stays in its task force and on its way in the battle; it is
// asked again every hour.
#include <windows.h>

#include <string>
#include <vector>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"
#include "native_script.h"
#include "naval_reinforcements.h"

namespace {

const char* const kFeature = "naval_reinforcements";
const char kFolder[] = "common/hoi4_loader_naval_reinforcements";
const LONG kLoggedDecisions = 40;  // per session; a long war has thousands

Navr::Rules g_rules;                   // read only after init
const void* g_canEnter = nullptr;      // the scripted trigger, looked up when a game is entered
volatile LONG g_logged = 0, g_evalFailed = 0;

struct Current {
    const Engine::NavalArrival* ship;
    int fighting, enemies;
};
// Set while can_enter is checked, on the thread that checks it: other threads may evaluate triggers.
thread_local const Current* t_current = nullptr;

void OffOnMain(void*) { FeatureDeactivate(kFeature, "a fault in a naval battle"); }

void OnFault() {
    if (!RunOnMainThread(&OffOnMain, nullptr)) Log("%s: switched off (no main-thread queue)", kFeature);
}

bool Allowed(const Engine::NavalArrival& a, int fighting, int enemies) {
    if (!g_canEnter || g_evalFailed || a.tag <= 0) return true;
    Current now{&a, fighting, enemies};
    bool result = true;
    t_current = &now;
    bool ok = Engine::EvalScriptedTrigger(g_canEnter, a.tag, &result);
    t_current = nullptr;
    if (ok) return result;
    if (!InterlockedExchange(&g_evalFailed, 1))
        Log("ERROR: %s: can_enter (%s) could not be evaluated; it is not asked again this session", kFeature, g_rules.canEnter.c_str());
    return true;
}

// In the game's hourly update of a naval battle; the same on every machine.
void Decide(Engine::NavalArrival* ships, size_t count, int fighting, int enemies) {
    if (!FeatureActive(kFeature)) return;
    std::vector<Navr::Arrival> arrivals(count);
    for (size_t i = 0; i < count; ++i) arrivals[i].type = ships[i].type;
    int entered = Navr::Decide(
        &arrivals, g_rules.priority, fighting,
        [&](size_t i) { return g_rules.maxVariable.empty() ? g_rules.maxShips : Engine::NavalVariable(ships[i].tag, g_rules.maxVariable.c_str()); },
        [&](size_t i, int now) { return Allowed(ships[i], now, enemies); });
    for (size_t i = 0; i < count; ++i) ships[i].enters = arrivals[i].enters;

    if (g_logged >= kLoggedDecisions) return;
    LONG n = InterlockedIncrement(&g_logged);
    if (n > kLoggedDecisions) return;
    std::string list;
    for (size_t i = 0; i < count && i < 12; ++i)
        list += (i ? ", " : "") + Engine::CountryTagName(ships[i].tag) + " " + Navr::ShipTypeName(ships[i].type) + (ships[i].enters ? " enters" : " waits");
    if (count > 12) list += ", ...";
    Log("%s: %d fighting against %d; %zu arrived, %d enter: %s%s", kFeature, fighting, enemies, count, entered, list.c_str(),
        n == kLoggedDecisions ? " (the last one logged)" : "");
}

// --- The triggers can_enter uses -----------------------------------------------------------------
bool Strength(const Args&, const Scope&, int64_t* out) {
    *out = t_current ? t_current->ship->strength : 0;
    return t_current != nullptr;
}
bool Organisation(const Args&, const Scope&, int64_t* out) {
    *out = t_current ? t_current->ship->organisation : 0;
    return t_current != nullptr;
}
bool SideShips(const Args&, const Scope&, int64_t* out) {
    *out = t_current ? t_current->fighting : 0;
    return t_current != nullptr;
}
bool EnemyShips(const Args&, const Scope&, int64_t* out) {
    *out = t_current ? t_current->enemies : 0;
    return t_current != nullptr;
}
bool Type(const Args& a, const Scope&) { return t_current && t_current->ship->type == a.i(0); }

bool RegisterTriggers() {
    const struct {
        const char* name;
        const char* help;
        NumericKind kind;
        bool (*value)(const Args&, const Scope&, int64_t*);
    } kValues[] = {
        {"reinforcing_ship_strength",
         "In naval_reinforcements' can_enter: the strength of the ship that wants to enter the battle, 0 to 1. False elsewhere. Also a "
         "game variable (0 elsewhere).",
         NumericKind::Ratio, &Strength},
        {"reinforcing_ship_organisation",
         "In naval_reinforcements' can_enter: the organisation of the ship that wants to enter the battle, 0 to 1. False elsewhere. "
         "Also a game variable (0 elsewhere).",
         NumericKind::Ratio, &Organisation},
        {"reinforcing_side_fighting_ships",
         "In naval_reinforcements' can_enter: how many ships fight on the ship's side, those let in before it this hour included. False "
         "elsewhere. Also a game variable (0 elsewhere).",
         NumericKind::Count, &SideShips},
        {"reinforcing_enemy_fighting_ships",
         "In naval_reinforcements' can_enter: how many ships fight on the other side. False elsewhere. Also a game variable (0 "
         "elsewhere).",
         NumericKind::Count, &EnemyShips},
    };
    bool ok = true;
    for (const auto& v : kValues)
        ok = register_native_numeric_trigger({v.name, v.help, v.kind, {}, ScopeMask::Country | ScopeMask::State, "value", v.value, nullptr}, kFeature) && ok;
    ParamSpec type{"type", ParamType::Choice, true};
    type.choices = Navr::kShipTypeChoices;
    return register_native_trigger({"reinforcing_ship_type",
                                    "In naval_reinforcements' can_enter: true if the ship that wants to enter the battle is of this kind. False elsewhere.",
                                    Form::Value, {type}, ScopeMask::Any, &Type, nullptr},
                                   kFeature) && ok;
}

// --- Definitions ---------------------------------------------------------------------------------
void LoadDefinitions() {
    ModList::FolderScan scan = ModList::ScanFolder(GameFolder(), UserFolder(), kFolder);
    if (!scan.modListRead) Log("%s: the launcher's mod list (dlc_load.json) is unreadable; only the game folder is searched", kFeature);
    for (const std::string& note : scan.notes) Log("%s: %s", kFeature, note.c_str());
    std::vector<Navr::Problem> problems;
    for (const ModList::FolderFile& f : scan.files) {
        std::string text;
        if (ModList::ReadWholeFile(f.path, &text))
            Navr::ParseFile(text, f.shown, &g_rules, &problems);
        else
            Log("%s: %s unreadable", kFeature, f.shown.c_str());
    }
    for (const Navr::Problem& p : problems) Log("%s: %s line %d: %s", kFeature, p.file.c_str(), p.line, p.message.c_str());

    if (!g_rules.maxVariable.empty() && !Engine::HaveNavalVariables()) {
        Log("%s: country variables can't be read on this build; max_fighting_ships ignored", kFeature);
        g_rules.maxVariable.clear();
    }
    if (!g_rules.canEnter.empty() && !Engine::HavePtabConditions()) {
        Log("%s: scripted triggers can't be used on this build; can_enter ignored", kFeature);
        g_rules.canEnter.clear();
    }
    if (!g_rules.any()) {
        Log("%s: nothing set in %zu file(s); every ship enters as in vanilla", kFeature, scan.files.size());
        return;
    }
    std::string order;
    for (int t : g_rules.priority) order += std::string(order.empty() ? "" : " ") + Navr::ShipTypeName(t);
    std::string limit = !g_rules.maxVariable.empty() ? "variable " + g_rules.maxVariable : g_rules.maxShips ? std::to_string(g_rules.maxShips) : "none";
    Log("%s: can_enter %s, max_fighting_ships %s, priority %s, waiting ships %s AA", kFeature, g_rules.canEnter.empty() ? "none" : g_rules.canEnter.c_str(),
        limit.c_str(), order.empty() ? "the game's order" : order.c_str(), g_rules.waitingAa ? "give" : "give no");
}

void OnEntered(bool) {
    if (!FeatureActive(kFeature)) return;
    InterlockedExchange(&g_logged, 0);
    if (const char* type = Engine::NavalTypesProblem()) {
        FeatureDeactivate(kFeature, (std::string("the game's ship type ") + type + " has another number than expected").c_str());
        return;
    }
    if (g_rules.canEnter.empty()) return;
    g_canEnter = Engine::PtabScriptedTrigger(g_rules.canEnter.c_str());
    if (!g_canEnter)
        Log("%s: %s line %d: there is no scripted trigger %s; ships enter without a condition", kFeature, g_rules.canEnterAt.file.c_str(),
            g_rules.canEnterAt.line, g_rules.canEnter.c_str());
}

}  // namespace

bool NavalReinforcementsInit() {
    if (!Engine::HaveNaval() || !Engine::HaveNumeric()) {
        Log("%s: required engine functions missing (naval battles %d, numeric triggers %d)", kFeature, Engine::HaveNaval(), Engine::HaveNumeric());
        return false;
    }
    if (!RegisterTriggers()) return false;
    LoadDefinitions();
    if (!g_rules.any()) return true;  // nothing set: naval battles are left alone
    if (!Engine::HookNaval(g_rules.decides() ? &Decide : nullptr, g_rules.waitingAa, &OnFault)) {
        Log("%s: the naval battle hooks could not be queued", kFeature);
        return false;
    }
    OnGameEntered(&OnEntered);
    return true;
}
