// spirit_views (engine tier): a mod's Officer Corps spirit slots in a view of their own (NOTES.md
// U28.10). The slots stay the game's (idea categories of type army/navy/air_spirit, their entry
// "<slot>_entry" and picker item "<slot>_window_item_grid" templates); only the view they are shown in
// changes. Everything else is the game's: the picker, costs, swapping, tooltips, the AI.
//
//   # in a mod: common/hoi4_loader_spirit_views/*.txt
//   space = {                         # the view: space_spirits_view (with a gridbox spirit_grid)
//       slots = { space_command_spirit space_academy_spirit space_fleet_spirit }   # idea category slots
//   }
//
// The view is any container in countryofficercorpview.gui (also inside a section, e.g. a mod's own).
#include <windows.h>

#include <string>
#include <vector>

#include "engine.h"
#include "loader.h"
#include "mod_list.h"
#include "script_tree.h"

namespace {

const char* const kFeature = "spirit_views";
const char kFolder[] = "common/hoi4_loader_spirit_views";

struct Slot {
    std::string slot, view;
};
std::vector<Slot> g_slots;  // filled at init, read-only afterwards

const char* ViewFor(const char* slot) {
    for (const Slot& s : g_slots)
        if (ScriptTree::EqualsNoCase(s.slot, slot)) return s.view.c_str();
    return nullptr;
}

void ParseFile(const std::string& text, const std::string& shown) {
    std::vector<ScriptTree::Node> nodes;
    std::string error;
    int errorLine = 0;
    if (!ScriptTree::Parse(text, &nodes, &error, &errorLine)) {
        Log("%s: %s line %d: %s; file skipped", kFeature, shown.c_str(), errorLine, error.c_str());
        return;
    }
    for (const ScriptTree::Node& n : nodes) {
        if (!n.block || n.key.empty()) {
            Log("%s: %s line %d: expected a view block (name = { slots = { ... } })", kFeature, shown.c_str(), n.line);
            continue;
        }
        for (const ScriptTree::Node& c : n.children) {
            if (!ScriptTree::EqualsNoCase(c.key, "slots") || !c.block) {
                Log("%s: %s line %d: unknown key '%s' in %s (expected slots = { ... })", kFeature, shown.c_str(), c.line,
                    c.key.c_str(), n.key.c_str());
                continue;
            }
            for (const ScriptTree::Node& s : c.children) {
                const std::string& name = s.key.empty() ? s.value : s.key;
                if (name.empty() || s.block || !s.key.empty()) {
                    Log("%s: %s line %d: expected slot names in slots", kFeature, shown.c_str(), s.line);
                    continue;
                }
                bool dup = false;
                for (Slot& x : g_slots)
                    if (ScriptTree::EqualsNoCase(x.slot, name)) {
                        Log("%s: %s line %d: slot %s moved again (from %s to %s)", kFeature, shown.c_str(), s.line, name.c_str(),
                            x.view.c_str(), n.key.c_str());
                        x.view = n.key, dup = true;
                    }
                if (!dup) g_slots.push_back({name, n.key});
            }
        }
    }
}

void LoadDefinitions() {
    ModList::FolderScan scan = ModList::ScanFolder(GameFolder(), UserFolder(), kFolder);
    if (!scan.modListRead) Log("%s: the launcher's mod list (dlc_load.json) is unreadable; only the game folder is searched", kFeature);
    for (const std::string& note : scan.notes) Log("%s: %s", kFeature, note.c_str());
    for (const ModList::FolderFile& f : scan.files) {
        std::string text;
        if (!ModList::ReadWholeFile(f.path, &text)) {
            Log("%s: %s unreadable", kFeature, f.shown.c_str());
            continue;
        }
        ParseFile(text, f.shown);
    }
}

}  // namespace

bool SpiritViewsInit() {
    LoadDefinitions();
    if (g_slots.empty()) {
        Log("%s: no definitions; spirit slots stay in their type's views", kFeature);
        return true;
    }
    if (!Engine::HaveSpiritViews()) {
        Log("%s: required engine functions missing; spirit slots stay in their type's views", kFeature);
        return false;
    }
    if (!Engine::HookSpiritViews({&ViewFor})) {
        Log("%s: hooks could not be queued", kFeature);
        return false;
    }
    for (const Slot& s : g_slots) Log("%s: slot %s in %s_spirits_view", kFeature, s.slot.c_str(), s.view.c_str());
    return true;
}
