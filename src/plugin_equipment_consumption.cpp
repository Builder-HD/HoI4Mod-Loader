// equipment_consumption (engine tier): divisions in land battles use up equipment (NOTES.md Part Y).
//
//   # in a mod: common/hoi4_loader_equipment_consumption/*.txt
//   artillery_shells = {      # an equipment archetype
//       attacking = 0.03      # share of a full load used per hour of fighting
//       defending = 0.02
//   }
//
// Everything else is the mod's ordinary script: the equipment, the battalions' `need` (a full load)
// and `essential` (the penalty for running out), production, starting stock, the AI.
#include <windows.h>

#include <string>
#include <vector>

#include "engine.h"
#include "equipment_consumption.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"

namespace {

const char* const kFeature = "equipment_consumption";
const char kFolder[] = "common/hoi4_loader_equipment_consumption";

std::vector<Econs::Rule> g_rules;  // read only after init

const Econs::Rule* RuleFor(const char* archetype) {
    for (const Econs::Rule& r : g_rules)
        if (r.equipment == archetype) return &r;
    return nullptr;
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
    for (const Econs::Rule& r : g_rules)
        Log("%s: %s: attacking %.5f, defending %.5f of a full load per hour", kFeature, r.equipment.c_str(),
            (double)r.attacking / Econs::kOne, (double)r.defending / Econs::kOne);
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
    if (!Engine::HookConsumption(&RuleFor, &OnFault)) {
        Log("%s: the hourly hook could not be queued", kFeature);
        return false;
    }
    OnGameEntering(&OnEntering);
    OnGameEntered(&OnEntered);
    return true;
}
