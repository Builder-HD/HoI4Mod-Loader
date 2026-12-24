// continuous_research (engine tier): technologies that start over in their research slot each time
// they complete (NOTES.md Part Z).
//
//   # in a mod: common/hoi4_loader_continuous_research/*.txt
//   technologies = { my_improve_armor_speed my_other_tech }
//   # optional: a country variable that multiplies a technology's cost (unset or 0: 1)
//   cost_variable = { my_improve_armor_speed = my_armor_cost }
//   # optional: stopping throws the current cycle's progress away (without it, progress is kept)
//   reset_on_stop = { my_improve_armor_speed }
//   # optional: the wide box with the name in the research tree, as technologies with equipment have
//   wide_box = { my_improve_armor_speed }
//
// Everything else is the mod's ordinary technology: research_cost and the folder position, `allow`
// (the game empties the slot once it is false, so it caps the number of cycles), and
// on_research_complete for what a cycle gives (bonuses, an event as the popup). The technology never
// counts as researched.
#include <windows.h>

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"
#include "script_tree.h"

namespace {

const char* const kFeature = "continuous_research";
const char kFolder[] = "common/hoi4_loader_continuous_research";

// Technology names, from the definition files; read only after init.
std::unordered_set<std::string> g_names, g_resetNames, g_wideNames;
std::unordered_map<std::string, std::string> g_costNames;  // technology -> variable

void ReadDefinitions(const std::string& text, const std::string& file) {
    std::vector<ScriptTree::Node> nodes;
    std::string error;
    int line = 0;
    if (!ScriptTree::Parse(text, &nodes, &error, &line))
        Log("%s: %s line %d: %s", kFeature, file.c_str(), line, error.c_str());
    for (const ScriptTree::Node& n : nodes) {
        std::vector<std::string> list;
        std::string why;
        if (n.key == "cost_variable" && n.block) {
            for (const ScriptTree::Node& c : n.children) {
                if (c.key.empty() || c.value.empty() || c.value.size() > 60)
                    Log("%s: %s line %d: cost_variable: expected <technology> = <variable>", kFeature, file.c_str(), c.line);
                else
                    g_costNames[c.key] = c.value;
            }
        } else if (n.key == "reset_on_stop") {
            if (!ScriptTree::ListOf(n, &list, &why))
                Log("%s: %s line %d: reset_on_stop: %s", kFeature, file.c_str(), n.line, why.c_str());
            else
                g_resetNames.insert(list.begin(), list.end());
        } else if (n.key == "wide_box") {
            if (!ScriptTree::ListOf(n, &list, &why))
                Log("%s: %s line %d: wide_box: %s", kFeature, file.c_str(), n.line, why.c_str());
            else
                g_wideNames.insert(list.begin(), list.end());
        } else if (n.key != "technologies") {
            Log("%s: %s line %d: unknown key %s (expected technologies, cost_variable, reset_on_stop or wide_box)", kFeature, file.c_str(), n.line,
                ScriptTree::Label(n).c_str());
        } else if (!ScriptTree::ListOf(n, &list, &why)) {
            Log("%s: %s line %d: technologies: %s", kFeature, file.c_str(), n.line, why.c_str());
        } else {
            g_names.insert(list.begin(), list.end());
        }
    }
}

void LoadDefinitions() {
    ModList::FolderScan scan = ModList::ScanFolder(GameFolder(), UserFolder(), kFolder);
    if (!scan.modListRead) Log("%s: the launcher's mod list (dlc_load.json) is unreadable; only the game folder is searched", kFeature);
    for (const std::string& note : scan.notes) Log("%s: %s", kFeature, note.c_str());
    for (const ModList::FolderFile& f : scan.files) {
        std::string text;
        if (ModList::ReadWholeFile(f.path, &text))
            ReadDefinitions(text, f.shown);
        else
            Log("%s: %s unreadable", kFeature, f.shown.c_str());
    }
    Log("%s: %zu continuous technology(ies) from %zu file(s)", kFeature, g_names.size(), scan.files.size());
}

bool Listed(const std::unordered_set<std::string>& names, const char* technology) {
    return FeatureActive(kFeature) && names.count(technology) != 0;
}
bool Repeats(const char* technology) { return Listed(g_names, technology); }
bool Resets(const char* technology) { return Listed(g_resetNames, technology); }
bool Wide(const char* technology) { return Listed(g_wideNames, technology); }

const char* CostVariable(const char* technology) {
    if (!FeatureActive(kFeature)) return nullptr;
    auto it = g_costNames.find(technology);
    return it == g_costNames.end() ? nullptr : it->second.c_str();
}

void OffOnMain(void*) { FeatureDeactivate(kFeature, "a research hook faulted"); }

// In a hook: the main thread clears the feature and its flag at the next frame.
void OnFault(const char*) {
    if (!RunOnMainThread(&OffOnMain, nullptr)) Log("%s: switched off (no main-thread queue)", kFeature);
}
}  // namespace

bool ContinuousResearchInit() {
    if (!Engine::HaveContinuousResearch()) {
        Log("%s: required engine functions missing", kFeature);
        return false;
    }
    LoadDefinitions();
    if (g_names.empty() && g_costNames.empty() && g_resetNames.empty() && g_wideNames.empty()) return true;  // nothing listed: research is left alone
    if (!Engine::HookContinuousResearch(&Repeats, &OnFault)) {
        Log("%s: hooks could not be queued", kFeature);
        return false;
    }
    if (!g_costNames.empty()) {
        if (!Engine::HaveResearchCost())
            Log("%s: cost_variable is unavailable on this build; ignored", kFeature);
        else if (!Engine::HookResearchCost(&CostVariable))
            Log("%s: cost_variable: hooks could not be queued; ignored", kFeature);
    }
    if (!g_resetNames.empty()) Engine::SetResearchReset(&Resets);
    if (!g_wideNames.empty() && (!Engine::HaveResearchWideBox() || !Engine::HookResearchWideBox(&Wide)))
        Log("%s: wide_box is unavailable on this build; ignored", kFeature);
    OnGameEntering(&Engine::ResetResearchCost);
    return true;
}
