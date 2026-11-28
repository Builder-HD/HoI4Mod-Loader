// terrain_speed (engine tier): ships' travel speed in a terrain, by their designs' modules
// (NOTES.md U24). A fleet moves at its slowest ship's speed, as in the game.
//
//   # in a mod: common/hoi4_loader_terrain_speed/*.txt
//   space_hyperlane = {                     # a terrain (common/terrain)
//       naval_speed = -0.75                 # every ship in a province of it: speed x (1 - 0.75)
//       modules = {                         # instead, a ship whose design has one of these
//           space_hyper_engine_light = 2.0  # (a module or a module category): speed x 3
//       }
//   }
#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"
#include "script_tree.h"

namespace {

const char* const kFeature = "terrain_speed";
const char kFolder[] = "common/hoi4_loader_terrain_speed";
const int64_t kOne = 100000;

struct ModuleEntry {
    std::string name;
    double value = 0;
    int token = 0;
};
struct TerrainEntry {
    std::string name, file;
    int line = 0;
    bool hasBase = false;
    double base = 0;
    std::vector<ModuleEntry> modules;
};
std::vector<TerrainEntry> g_defs;

// Built before each game entry, read-only while the game runs (any thread).
struct Resolved {
    const void* terrain = nullptr;
    int64_t base = 0;  // 1/100000, added to 1
    std::vector<std::pair<int, int64_t>> modules;
};
std::vector<Resolved> g_table;
std::atomic<bool> g_ready{false};

int64_t Fixed(double v) { return (int64_t)llround(v * (double)kOne); }

int64_t Factor(const void* terrain, const int* moduleTokens, const int* categoryTokens, int count) {
    if (!g_ready.load(std::memory_order_acquire) || !terrain) return kOne;
    for (const Resolved& r : g_table) {
        if (r.terrain != terrain) continue;
        bool found = false;
        int64_t best = 0;
        for (int i = 0; i < count; ++i)
            for (const auto& m : r.modules)
                if (m.first && (m.first == moduleTokens[i] || m.first == categoryTokens[i]) && (!found || m.second > best))
                    best = m.second, found = true;
        int64_t f = kOne + (found ? best : r.base);
        return f < kOne / 100 ? kOne / 100 : f;  // at least 1% of the speed
    }
    return kOne;
}

bool Number(const ScriptTree::Node& n, double* out) {
    if (n.block || n.value.empty()) return false;
    char* end = nullptr;
    double v = strtod(n.value.c_str(), &end);
    if (!end || *end || !std::isfinite(v)) return false;
    *out = v;
    return true;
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
            Log("%s: %s line %d: expected a terrain block (name = { ... })", kFeature, shown.c_str(), n.line);
            continue;
        }
        TerrainEntry e;
        e.name = n.key, e.file = shown, e.line = n.line;
        for (const ScriptTree::Node& c : n.children) {
            if (ScriptTree::EqualsNoCase(c.key, "naval_speed")) {
                if (!Number(c, &e.base)) Log("%s: %s line %d: naval_speed needs a number", kFeature, shown.c_str(), c.line);
                else e.hasBase = true;
            } else if (ScriptTree::EqualsNoCase(c.key, "modules") && c.block) {
                for (const ScriptTree::Node& m : c.children) {
                    ModuleEntry me;
                    me.name = m.key;
                    if (m.key.empty() || !Number(m, &me.value)) {
                        Log("%s: %s line %d: expected module = number", kFeature, shown.c_str(), m.line);
                        continue;
                    }
                    e.modules.push_back(me);
                }
            } else {
                Log("%s: %s line %d: unknown key '%s' in %s", kFeature, shown.c_str(), c.line, c.key.c_str(), e.name.c_str());
            }
        }
        bool merged = false;
        for (TerrainEntry& x : g_defs)
            if (ScriptTree::EqualsNoCase(x.name, e.name)) {
                if (e.hasBase) x.hasBase = true, x.base = e.base;
                x.modules.insert(x.modules.end(), e.modules.begin(), e.modules.end());
                merged = true;
            }
        if (!merged) g_defs.push_back(e);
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

// Before each game entry (the terrains exist): terrains by name, modules as name tokens.
void Resolve() {
    g_ready.store(false, std::memory_order_release);
    g_table.clear();
    for (const TerrainEntry& e : g_defs) {
        const void* t = Engine::TerrainByToken(Engine::Intern(e.name.c_str()));
        if (!t) {
            Log("%s: %s line %d: terrain %s not found (common/terrain); skipped", kFeature, e.file.c_str(), e.line, e.name.c_str());
            continue;
        }
        Resolved r;
        r.terrain = t, r.base = e.hasBase ? Fixed(e.base) : 0;
        for (const ModuleEntry& m : e.modules) r.modules.push_back({Engine::Intern(m.name.c_str()), Fixed(m.value)});
        Log("%s: %s: naval_speed %+.2f, %zu module(s)", kFeature, e.name.c_str(), e.hasBase ? e.base : 0.0, r.modules.size());
        g_table.push_back(r);
    }
    g_ready.store(true, std::memory_order_release);
}

}  // namespace

bool TerrainSpeedInit() {
    LoadDefinitions();
    if (g_defs.empty()) {
        Log("%s: no definitions; ships move as in the game", kFeature);
        return true;
    }
    if (!Engine::HaveTerrainSpeed()) {
        Log("%s: required engine functions or fields missing", kFeature);
        return false;
    }
    if (!Engine::HookTerrainSpeed({&Factor})) {
        Log("%s: hooks could not be queued", kFeature);
        return false;
    }
    OnGameEntering(&Resolve);
    Log("%s: %zu terrain(s) from %s", kFeature, g_defs.size(), kFolder);
    return true;
}
