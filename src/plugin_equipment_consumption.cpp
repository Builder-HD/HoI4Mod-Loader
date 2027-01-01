// equipment_consumption (engine tier): divisions in land battles use up equipment (NOTES.md Part Y).
//
//   # in a mod: common/hoi4_loader_equipment_consumption/*.txt
//   artillery_shells = {      # an equipment archetype
//       attacking = 0.03      # share of a full load used per hour of fighting
//       defending = 0.02
//       weapon = { artillery_equipment }   # optional: only these use it ...
//       module = { shell_he }              # ... with one of these modules or module categories
//       empty = { soft_attack = -0.7 }     # optional: their stats at 0, nothing at a full load
//   }
//
//   torpedoes = {
//       per_ship = 0.25       # units from the country's stockpile per hour and ship in a naval battle
//       module = { ship_torpedo }          # with module: for each one fitted
//   }
//   bombs = {
//       per_plane = 0.002     # the same per plane flying a mission
//       mission = { cas strategic_bomber } # optional; without it every mission but training
//       when = battle         # optional: only when they attack something (fighters: in an air fight),
//                             # then per plane and attack; always (every hour in the air) is the default
//   }
//
// Everything else is the mod's ordinary script: the equipment, the battalions' `need` (a full load)
// and `essential` (a penalty on the whole battalion), production, starting stock, the AI.
#include <windows.h>

#include <string>
#include <vector>

#include "engine.h"
#include "equipment_consumption.h"
#include "equipment_designers.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"

namespace {

const char* const kFeature = "equipment_consumption";
const char kFolder[] = "common/hoi4_loader_equipment_consumption";

std::vector<Econs::Rule> g_rules;  // read only once the lexer is ready

std::string Words(const std::vector<std::string>& list) {
    std::string s;
    for (const std::string& w : list) s += (s.empty() ? "" : " ") + w;
    return s;
}

// What this build or the game can't do is left out, with a line in the log.
void Settle() {
    std::vector<Econs::Rule> kept;
    for (Econs::Rule& r : g_rules) {
        if (!r.modules.empty() && !Engine::HaveConsumptionModules()) {
            Log("%s: %s: modules can't be read on this build; skipped", kFeature, r.equipment.c_str());
            continue;
        }
        if (r.perShip && !Engine::HaveConsumptionShips()) {
            Log("%s: %s: ships can't be read on this build; per_ship ignored", kFeature, r.equipment.c_str());
            r.perShip = 0;
        }
        if (r.perPlane && !Engine::HaveConsumptionPlanes()) {
            Log("%s: %s: air wings can't be read on this build; per_plane ignored", kFeature, r.equipment.c_str());
            r.perPlane = 0;
        }
        if (r.perPlane && r.battle && !Engine::HaveConsumptionAirBattles()) {
            Log("%s: %s: air fights can't be seen on this build; per_plane ignored", kFeature, r.equipment.c_str());
            r.perPlane = 0;
        }
        if (!r.onLand() && !r.perShip && !r.perPlane) continue;
        std::vector<Econs::EmptyStat> stats;
        for (Econs::EmptyStat s : r.empty) {
            const char* key = Eqd::StatLocKey(s.stat);
            s.id = key ? Engine::StatIdByKey(key) : -1;
            if (!Engine::HaveConsumptionStats())
                Log("%s: %s: stats can't be changed on this build; %s stays", kFeature, r.equipment.c_str(), s.stat.c_str());
            else if (s.id < 0)
                Log("%s: %s line %d: %s: unknown stat %s; left out", kFeature, r.file.c_str(), r.line, r.equipment.c_str(), s.stat.c_str());
            else
                stats.push_back(s);
        }
        r.empty = stats;
        kept.push_back(r);
    }
    g_rules = kept;
}

void InternModules() {
    for (Econs::Rule& r : g_rules)
        for (const std::string& m : r.modules) r.moduleTokens.push_back(Engine::Intern(m.c_str()));
    Engine::ConsumptionRulesReady();
}

void LoadDefinitions() {
    ModList::FolderScan scan = ModList::ScanFolder(GameFolder(), UserFolder(), kFolder);
    if (!scan.modListRead) Log("%s: the launcher's mod list (dlc_load.json) is unreadable; only the game folder is searched", kFeature);
    for (const std::string& note : scan.notes) Log("%s: %s", kFeature, note.c_str());
    std::vector<Econs::Problem> problems;
    for (const ModList::FolderFile& f : scan.files) {
        std::string text;
        if (!ModList::ReadWholeFile(f.path, &text)) {
            Log("%s: %s unreadable", kFeature, f.shown.c_str());
            continue;
        }
        std::vector<Econs::Rule> rules;
        Econs::ParseFile(text, f.shown, &rules, &problems);
        Econs::Merge(&g_rules, rules, &problems);
    }
    for (const Econs::Problem& p : problems) Log("%s: %s line %d: %s", kFeature, p.file.c_str(), p.line, p.message.c_str());
    Settle();
    for (const Econs::Rule& r : g_rules) {
        if (r.onLand())
            Log("%s: %s: attacking %.5f, defending %.5f of a full load per hour", kFeature, r.equipment.c_str(),
                (double)r.attacking / Econs::kOne, (double)r.defending / Econs::kOne);
        if (r.perShip || r.perPlane)
            Log("%s: %s: %.5f per ship and hour, %.5f per plane and %s from the stockpile (missions 0x%x)", kFeature, r.equipment.c_str(),
                (double)r.perShip / Econs::kOne, (double)r.perPlane / Econs::kOne, r.battle ? "fight or attack" : "hour", r.missionMask());
        if (r.byDesign())
            Log("%s:   used by %s%s%s", kFeature, r.weapons.empty() ? "any equipment" : Words(r.weapons).c_str(),
                r.modules.empty() ? "" : " with ", Words(r.modules).c_str());
        for (const Econs::EmptyStat& s : r.empty)
            Log("%s:   without it %s changes by %.5f", kFeature, s.stat.c_str(), (double)s.atEmpty / Econs::kOne);
    }
    Log("%s: %zu equipment(s) from %zu file(s)", kFeature, g_rules.size(), scan.files.size());
}

void OnEntering() { Engine::StopConsumption(); }

void OnEntered(bool) {
    if (!FeatureActive(kFeature)) return;
    if (!Engine::StartConsumption()) FeatureDeactivate(kFeature, "the game's list of battles was not found");
}

void OnFault() { FeatureDeactivate(kFeature, "the hourly use faulted"); }

}  // namespace

bool EquipmentConsumptionInit() {
    if (!Engine::HaveConsumption()) {
        Log("%s: required engine functions missing", kFeature);
        return false;
    }
    LoadDefinitions();
    if (g_rules.empty()) return true;  // nothing listed: nothing is hooked
    if (!Engine::HookConsumption(&g_rules, &OnFault)) {
        Log("%s: the hourly hook could not be queued", kFeature);
        return false;
    }
    OnLexerReady(&InternModules);
    OnGameEntering(&OnEntering);
    OnGameEntered(&OnEntered);
    return true;
}
