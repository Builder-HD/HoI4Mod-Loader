// ship_domains (engine tier): navies that never mix. A mod names domains of ships (e.g. ships in
// space beside the navy at sea), each with its ship archetypes and the continents its naval bases are
// on; every other ship and base is domain 0. The loader keeps them apart (NOTES.md U14):
// - a built ship (production line, delivered equipment, create_ship) is delivered to a naval base,
//   task force or fleet of its domain: the line's target if it fits, else the best base of the domain
//   the country may use (the game's own rule: the highest level), else into the stockpile;
// - moving ships into a task force, task forces into a fleet, a fleet's home base and a naval line's
//   deployment target are refused when they would put two domains together (the command can't be
//   executed, as for any command the game refuses);
// - the map's tooltips of a sea zone of the domain's waters (provinces of its terrains) read any
//   localisation key K as K_<domain> when the mod defines that (NOTES.md U20).
//
//   # in a mod: common/hoi4_loader_ship_domains/*.txt
//   space = {
//       archetypes = { space_hull_light space_hull_cruiser space_hull_heavy }   # ship archetypes
//       continents = { space }                         # continents (map/continent.txt) of its bases
//       terrains = { space_deep space_asteroids }      # its waters: sea provinces of these terrains
//       leader_flag = space_admiral                    # optional: its admirals have this character flag
//       open_air_bases = yes                           # optional: its air bases and carriers take planes of
//                                                      # no domain too (default: only the domain's planes)
//       map_mode = {                                   # optional: a map mode of its own (NOTES.md U26)
//           button = hl_space_map_mode_button          # a buttonType in the mod's mapmodes_interface.gui
//           glow = hl_space_map_mode_glow              # optional: a containerWindowType shown while it is on
//           naval_look = hl_space_naval_button         # optional: a buttonType over the naval button, its
//                                                      # unselected look, shown while it is on
//       }
//       # on_domain_admiral (common/on_actions): ROOT = an admiral the loader made the domain's (U30)
//       officer_corps = {                              # optional: its own Officer Corps roster buttons (U29)
//           admirals = commander_roster_space          # buttons in countryofficercorpview.gui: its admirals
//           captains = commander_roster_space_ship     # and its ships' captains; Navy Command's list the rest
//       }
//   }
// A domain's map mode is the game's naval map mode for its ships and waters: its button turns it on
// (the naval mode, the camera to the space map) and off; any button of the map mode bar or another
// mode turns it off.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "engine.h"
#include "globe.h"
#include "lifecycle.h"
#include "loader.h"
#include "mod_list.h"
#include "script_tree.h"

namespace {

const char* const kFeature = "ship_domains";
const char kFolder[] = "common/hoi4_loader_ship_domains";
const int kMaxDomains = 15;

struct Entry {
    std::string name, file;
    int line = 0;
};
struct Domain {
    std::string name;
    std::vector<Entry> archetypes, continents, terrains;
    std::string modeButton, modeGlow, modeNaval;  // its map mode (empty: none)
    std::string leaderFlag;                       // its admirals' character flag (empty: none)
    std::string rosterAdmirals, rosterCaptains;   // its own Officer Corps roster buttons (empty: none)
    bool openAirBases = false;                    // its air bases take planes of no domain too
    int leaderToken = 0;                         // its token (interned before each game entry)
    void* buttonEl = nullptr;                     // bound in the current bar (main thread)
    void* glowEl = nullptr;
    void* navalEl = nullptr;
};
int g_modeOn = 0;  // the domain whose map mode is on (0: none; main thread)
std::vector<Domain> g_domains;  // domain i + 1

// Built before each game entry, read-only while the game runs (production may update on several
// threads): archetype -> domain, sorted by address; per province id its domain.
std::vector<std::pair<const void*, int>> g_archetypes;
std::vector<unsigned char> g_provinces;
std::vector<std::vector<int>> g_domainProvinces;  // per domain (index domain - 1), ascending ids
std::vector<std::pair<void*, int>> g_continents;  // continent entry -> domain
std::vector<std::pair<const void*, int>> g_terrains;  // terrain category -> domain (its waters)
std::vector<unsigned char> g_waters;                   // per province id: the domain whose waters it is
std::vector<std::pair<const void*, int>> g_regions;    // a zone of waters (its region, its dominance) -> domain
// Per domain: a key -> the key read instead in its waters' tooltips ("" none). Values never move
// (node-based map), so their c_str() can be handed to the game.
std::vector<std::unordered_map<std::string, std::string>> g_waterKeys;
std::mutex g_waterKeyLock;
std::atomic<bool> g_ready{false};
std::atomic<int> g_logged{0};

int ArchetypeDomain(const void* archetype) {
    if (!g_ready.load(std::memory_order_acquire)) return 0;
    size_t lo = 0, hi = g_archetypes.size();
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (g_archetypes[mid].first < archetype) lo = mid + 1;
        else hi = mid;
    }
    return lo < g_archetypes.size() && g_archetypes[lo].first == archetype ? g_archetypes[lo].second : 0;
}

int ArchetypeAt(int index, const void** archetype) {
    if (!g_ready.load(std::memory_order_acquire) || index < 0 || (size_t)index >= g_archetypes.size()) return -1;
    *archetype = g_archetypes[(size_t)index].first;
    return g_archetypes[(size_t)index].second;
}

int ProvinceDomain(int id) {
    if (!g_ready.load(std::memory_order_acquire)) return 0;
    return id > 0 && (size_t)id < g_provinces.size() ? g_provinces[(size_t)id] : 0;
}

int DomainProvinces(int domain, const int** ids) {
    if (!g_ready.load(std::memory_order_acquire) || domain < 1 || (size_t)domain > g_domainProvinces.size()) return 0;
    const std::vector<int>& v = g_domainProvinces[(size_t)domain - 1];
    *ids = v.data();
    return (int)v.size();
}

int RegionDomain(const void* region) {
    if (!g_ready.load(std::memory_order_acquire) || !region) return 0;
    auto it = std::lower_bound(g_regions.begin(), g_regions.end(), std::make_pair(region, 0));
    return it != g_regions.end() && it->first == region ? it->second : 0;
}

const char* WaterKey(int domain, const char* key) {
    if (domain < 1 || (size_t)domain > g_waterKeys.size() || !key || !*key) return nullptr;
    std::lock_guard<std::mutex> lock(g_waterKeyLock);
    std::unordered_map<std::string, std::string>& m = g_waterKeys[(size_t)domain - 1];
    auto it = m.find(key);
    if (it == m.end()) {
        std::string alt = std::string(key) + "_" + g_domains[(size_t)domain - 1].name;
        bool has = Engine::LocalizeKey(alt.c_str()) != nullptr;  // the filter does not run inside
        if (has) Log("%s: %s's waters: %s read as %s", kFeature, g_domains[(size_t)domain - 1].name.c_str(), key, alt.c_str());
        it = m.emplace(key, has ? alt : std::string()).first;
    }
    return it->second.empty() ? nullptr : it->second.c_str();
}

const char* DomainName(int d) { return d > 0 && (size_t)d <= g_domains.size() ? g_domains[(size_t)d - 1].name.c_str() : "none"; }

void Delivered(int tag, const void* design, int count, int domain, int from, int to) {
    if (g_logged.fetch_add(1) >= 40) return;
    std::string name = Engine::CountryTagName(tag);
    (void)design;
    if (to > 0)
        Log("%s: %s: %d %s ship(s) delivered at province %d (a base of their domain) instead of %d", kFeature, name.c_str(), count,
            DomainName(domain), to, from);
    else
        Log("%s: %s: %d %s ship(s) into the stockpile: no naval base of their domain the country may use", kFeature, name.c_str(),
            count, DomainName(domain));
}

// A domain's admirals' flag token (interned before each game entry); 0 none (also before that: the
// flag's name is known, so a domain with one counts at the hooks' setup as 1).
int LeaderFlag(int domain) {
    if (domain < 1 || (size_t)domain > g_domains.size()) return 0;
    const Domain& d = g_domains[(size_t)domain - 1];
    if (d.leaderFlag.empty()) return 0;
    int t = d.leaderToken;
    return t > 0 ? t : -1;
}

// on_domain_admiral (ROOT = the admiral): fired when a navy leader becomes a domain's admiral through the
// loader (a promoted captain), after its character got the domain's flag. Looked up before each game.
void* g_onDomainAdmiral = nullptr;

void AdmiralJoined(void* leader, int domain) {
    if (!g_onDomainAdmiral) return;
    if (!Engine::FireOnActionListLeader(g_onDomainAdmiral, Engine::NavyLeaderScopeSetter(), leader))
        Log("%s: on_domain_admiral could not be fired for an admiral of %s", kFeature, DomainName(domain));
}

// A domain's own Officer Corps roster button (which 0 admirals, 1 captains), null for none.
const char* RosterButton(int domain, int which) {
    if (domain < 1 || (size_t)domain > g_domains.size()) return nullptr;
    const std::string& b = which ? g_domains[(size_t)domain - 1].rosterCaptains : g_domains[(size_t)domain - 1].rosterAdmirals;
    return b.empty() ? nullptr : b.c_str();
}

bool OpenAirBases(int domain) { return domain > 0 && (size_t)domain <= g_domains.size() && g_domains[(size_t)domain - 1].openAirBases; }

void Refused(int command) {
    static const char* const kNames[] = {"moving ships into a task force", "detaching ships into a task force",
                                         "putting task forces into a fleet", "a fleet's home base", "a naval line's deployment target",
                                         "reorganizing a fleet's ships", "a new fleet from task forces and ships",
                                         "merging task forces", "a fleet into a theater",
                                         "an air wing at an air base", "a fleet into a theater's reserve",
                                         "an admiral on a fleet of another domain"};
    // The game asks again while its UI shows the choice: one line per command and second.
    static int lastCommand = -1;
    static ULONGLONG lastTick = 0;
    ULONGLONG now = GetTickCount64();
    if (command == lastCommand && now - lastTick < 1000) return;
    lastCommand = command, lastTick = now;
    if (g_logged.fetch_add(1) >= 40) return;
    Log("%s: %s refused: it would put two ship domains together", kFeature, command >= 0 && command < 12 ? kNames[command] : "a command");
}

// --- The definitions ----------------------------------------------------------------------------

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
            Log("%s: %s line %d: expected a domain block (name = { ... })", kFeature, shown.c_str(), n.line);
            continue;
        }
        Domain* d = nullptr;
        for (Domain& x : g_domains)
            if (ScriptTree::EqualsNoCase(x.name, n.key)) d = &x;
        if (!d) {
            if ((int)g_domains.size() >= kMaxDomains) {
                Log("%s: %s line %d: more than %d domains; %s skipped", kFeature, shown.c_str(), n.line, kMaxDomains, n.key.c_str());
                continue;
            }
            g_domains.push_back({n.key, {}, {}, {}, {}, {}, {}});
            d = &g_domains.back();
        }
        for (const ScriptTree::Node& c : n.children) {
            if (ScriptTree::EqualsNoCase(c.key, "leader_flag")) {
                if (c.block || c.value.empty()) Log("%s: %s line %d: leader_flag = <character flag>", kFeature, shown.c_str(), c.line);
                else d->leaderFlag = c.value;
                continue;
            }
            if (ScriptTree::EqualsNoCase(c.key, "open_air_bases")) {
                if (c.block || (!ScriptTree::EqualsNoCase(c.value, "yes") && !ScriptTree::EqualsNoCase(c.value, "no")))
                    Log("%s: %s line %d: open_air_bases = yes | no", kFeature, shown.c_str(), c.line);
                else d->openAirBases = ScriptTree::EqualsNoCase(c.value, "yes");
                continue;
            }
            if (ScriptTree::EqualsNoCase(c.key, "officer_corps")) {
                if (!c.block) {
                    Log("%s: %s line %d: officer_corps is a block (admirals = ..., captains = ...)", kFeature, shown.c_str(), c.line);
                    continue;
                }
                for (const ScriptTree::Node& m : c.children) {
                    if (ScriptTree::EqualsNoCase(m.key, "admirals") && !m.block) d->rosterAdmirals = m.value;
                    else if (ScriptTree::EqualsNoCase(m.key, "captains") && !m.block) d->rosterCaptains = m.value;
                    else Log("%s: %s line %d: unknown key '%s' in officer_corps", kFeature, shown.c_str(), m.line, m.key.c_str());
                }
                continue;
            }
            if (ScriptTree::EqualsNoCase(c.key, "map_mode")) {
                if (!c.block) {
                    Log("%s: %s line %d: map_mode is a block (button = ..., glow = ...)", kFeature, shown.c_str(), c.line);
                    continue;
                }
                for (const ScriptTree::Node& m : c.children) {
                    if (ScriptTree::EqualsNoCase(m.key, "button") && !m.block) d->modeButton = m.value;
                    else if (ScriptTree::EqualsNoCase(m.key, "glow") && !m.block) d->modeGlow = m.value;
                    else if (ScriptTree::EqualsNoCase(m.key, "naval_look") && !m.block) d->modeNaval = m.value;
                    else Log("%s: %s line %d: unknown key '%s' in map_mode", kFeature, shown.c_str(), m.line, m.key.c_str());
                }
                continue;
            }
            std::vector<Entry>* list = ScriptTree::EqualsNoCase(c.key, "archetypes")   ? &d->archetypes
                                       : ScriptTree::EqualsNoCase(c.key, "continents") ? &d->continents
                                       : ScriptTree::EqualsNoCase(c.key, "terrains")   ? &d->terrains
                                                                                        : nullptr;
            std::vector<std::string> names;
            std::string why;
            if (!list) {
                Log("%s: %s line %d: unknown key '%s' in %s", kFeature, shown.c_str(), c.line, c.key.c_str(), d->name.c_str());
                continue;
            }
            if (!ScriptTree::ListOf(c, &names, &why)) {
                Log("%s: %s line %d: %s", kFeature, shown.c_str(), c.line, why.c_str());
                continue;
            }
            for (const std::string& name : names) list->push_back({name, shown, c.line});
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

// Before each game entry (the equipment database and the map are loaded): the archetypes and
// continents. Until the provinces are read after the entry every answer is "no domain", so nothing
// is moved (the game places what its setup creates).
void ResolveBeforeEntry() {
    g_ready.store(false, std::memory_order_release);
    g_logged = 0;
    g_onDomainAdmiral = Engine::NavyLeaderScopeSetter() ? Engine::OnActionListByName("on_domain_admiral") : nullptr;
    g_archetypes.clear();
    for (Domain& d : g_domains)
        if (!d.leaderFlag.empty()) d.leaderToken = Engine::Intern(d.leaderFlag.c_str());
    g_continents.clear();
    g_terrains.clear();
    std::vector<std::pair<void*, int>>& continents = g_continents;
    for (size_t i = 0; i < g_domains.size(); ++i) {
        const Domain& d = g_domains[i];
        int domain = (int)i + 1, archetypes = 0, found = 0;
        for (const Entry& e : d.archetypes) {
            const void* type = Engine::EquipmentByToken(Engine::Intern(e.name.c_str()));
            if (!type) {
                Log("%s: %s (%s line %d): archetype %s not found; skipped", kFeature, d.name.c_str(), e.file.c_str(), e.line, e.name.c_str());
                continue;
            }
            const void* arch = *(const void* const*)((const uint8_t*)type + Engine::TypeArchetypeOffset());
            if (arch && arch != type) {
                Log("%s: %s (%s line %d): %s is an equipment type; its archetype is used", kFeature, d.name.c_str(), e.file.c_str(),
                    e.line, e.name.c_str());
                type = arch;
            }
            bool taken = false;
            for (const auto& a : g_archetypes) taken = taken || a.first == type;
            if (taken) {
                Log("%s: %s (%s line %d): %s is in another domain already; skipped", kFeature, d.name.c_str(), e.file.c_str(), e.line,
                    e.name.c_str());
                continue;
            }
            g_archetypes.push_back({type, domain});
            ++archetypes;
        }
        for (const Entry& e : d.continents) {
            void* c = Engine::ContinentByToken(Engine::Intern(e.name.c_str()));
            if (!c) {
                Log("%s: %s (%s line %d): continent %s not found (map/continent.txt); skipped", kFeature, d.name.c_str(), e.file.c_str(),
                    e.line, e.name.c_str());
                continue;
            }
            continents.push_back({c, domain});
            ++found;
        }
        int terrains = 0;
        for (const Entry& e : d.terrains) {
            const void* t = Engine::HaveTerrain() ? Engine::TerrainByToken(Engine::Intern(e.name.c_str())) : nullptr;
            if (!t) {
                Log("%s: %s (%s line %d): terrain %s %s; skipped", kFeature, d.name.c_str(), e.file.c_str(), e.line, e.name.c_str(),
                    Engine::HaveTerrain() ? "not found (common/terrain)" : "can't be read (the terrain parts are missing)");
                continue;
            }
            g_terrains.push_back({t, domain});
            ++terrains;
        }
        Log("%s: %s: %d archetype(s), %d continent(s), %d terrain(s)%s", kFeature, d.name.c_str(), archetypes, found, terrains,
            d.openAirBases ? "; its air bases take planes of no domain too" : "");
    }
    std::sort(g_archetypes.begin(), g_archetypes.end());
}

// After the entry (the game's states exist): each province's domain by its state's continent.
void ResolveAfterEntry(bool) {
    int count = Engine::ProvinceCount(), states = Engine::StateCount();
    g_provinces.assign(count > 0 ? (size_t)count : 0, 0);
    g_domainProvinces.assign(g_domains.size(), {});
    int bases = 0, readable = 0;
    for (int id = 1; id < states; ++id) {
        void* c = Engine::StateContinent(id);
        if (!c) continue;
        ++readable;
        int domain = 0;
        for (const auto& x : g_continents)
            if (x.first == c) domain = x.second;
        if (!domain) continue;
        void* const* provinces = nullptr;
        int n = 0;
        if (!Engine::StateObjectProvinces(Engine::StateById(id), &provinces, &n)) continue;
        for (int k = 0; k < n; ++k) {
            int pid = provinces[k] ? Engine::ProvinceIdOf(provinces[k]) : 0;
            if (pid > 0 && pid < count) g_provinces[(size_t)pid] = (unsigned char)domain, ++bases;
        }
    }
    for (int pid = 1; pid < count; ++pid)
        if (g_provinces[(size_t)pid]) g_domainProvinces[(size_t)g_provinces[(size_t)pid] - 1].push_back(pid);
    // The domains' waters: provinces of their terrains.
    g_waters.assign(count > 0 ? (size_t)count : 0, 0);
    g_regions.clear();
    int waters = 0;
    if (!g_terrains.empty()) {
        for (int pid = 1; pid < count; ++pid) {
            const void* t = Engine::ProvinceTerrain(pid);
            for (const auto& x : g_terrains)
                if (t && x.first == t) g_waters[(size_t)pid] = (unsigned char)x.second, ++waters;
        }
        // The zones of waters: a sea region whose first province is a domain's water (the map maker
        // keeps a zone of one terrain), by its region object and its dominance object.
        std::vector<void*> provs;
        for (int rid = 1; rid < Engine::RegionCount(); ++rid) {
            provs.clear();
            if (!Engine::AreaProvinceObjects(Engine::AreaKind::StrategicRegion, rid, &provs) || provs.empty()) continue;
            int pid = Engine::ProvinceIdOf(provs[0]);
            int d = pid > 0 && pid < count ? g_waters[(size_t)pid] : 0;
            if (!d) continue;
            if (void* r = Engine::RegionById(rid)) g_regions.push_back({r, d});
            if (const void* dom = Engine::RegionDominanceObject(rid)) g_regions.push_back({dom, d});
        }
        std::sort(g_regions.begin(), g_regions.end());
        g_regions.erase(std::unique(g_regions.begin(), g_regions.end()), g_regions.end());
        Log("%s: %d province(s) in the domains' waters, %zu zone object(s) (regions and their dominance)", kFeature, waters,
            g_regions.size());
    }
    Log("%s: %d province(s) in states on the domains' continents (%d of %d state(s) with a continent)", kFeature, bases, readable,
        states > 0 ? states - 1 : 0);
    g_ready.store(true, std::memory_order_release);
}

// --- A domain's map mode (NOTES.md U26.9) -----------------------------------------------------------

void ShowModeGlows() {
    for (size_t i = 0; i < g_domains.size(); ++i) {
        bool on = g_modeOn == (int)i + 1;
        if (g_domains[i].glowEl) Engine::SetElementVisible(g_domains[i].glowEl, on);
        if (g_domains[i].navalEl) Engine::SetElementVisible(g_domains[i].navalEl, on && Engine::MapModeCurrent() == Engine::kMapModeNaval);
    }
}

void SetMode(int domain) {
    if (g_modeOn == domain) return;
    g_modeOn = domain;
    Engine::SetMapModeDomain(domain);
    ShowModeGlows();
    Engine::MapBarNavalLook(domain == 0);  // a domain's mode: its own button shows it
    if (Engine::MapModeCurrent() == Engine::kMapModeNaval) Engine::SelectTheaterForMapMode();
    Log("%s: %s", kFeature, domain ? ("the " + g_domains[(size_t)domain - 1].name + " map mode on").c_str() : "the domain map mode off");
}

void ModeClicked(int domain) {
    if (g_modeOn == domain) {
        SetMode(0);  // a second click: the naval mode as it is
        return;
    }
    SetMode(domain);
    if (Engine::MapModeCurrent() != Engine::kMapModeNaval) Engine::MapModeSet(Engine::kMapModeNaval);
    Engine::MapBarNavalLook(false);
    ShowModeGlows();
    Engine::SelectTheaterForMapMode();
    Globe::RequestSpaceView();
}

void ModeChanged(int /*from*/, int to, bool loader) {
    if (g_modeOn && !loader && to >= 0 && to != Engine::kMapModeNaval) SetMode(0);
    if (g_modeOn && to == Engine::kMapModeNaval) Engine::MapBarNavalLook(false);  // the game shows it selected again
    if (g_modeOn) ShowModeGlows();
}

void ModeBarClicked() {
    if (g_modeOn) SetMode(0);
}

void ModeBarReady() {
    for (size_t i = 0; i < g_domains.size(); ++i) {
        Domain& d = g_domains[i];
        d.buttonEl = d.glowEl = d.navalEl = nullptr;
        if (d.modeButton.empty()) continue;
        void* button = Engine::MapBarElement(d.modeButton.c_str(), true);
        if (!button) {
            Log("%s: %s: no button %s in the map mode bar (add a buttonType of that name to mapmodes_interface.gui, in "
                "MapmodesInterface_Ingame); its map mode is off", kFeature, d.name.c_str(), d.modeButton.c_str());
            continue;
        }
        int domain = (int)i + 1;
        if (!Engine::BindButtonClick(button, [domain]() { ModeClicked(domain); })) {
            Log("%s: %s: its map mode button could not be bound", kFeature, d.name.c_str());
            continue;
        }
        d.buttonEl = button;
        Engine::MapBarRegisterButton(button, domain);
        // The mod's unselected look of the naval button: a click on it is a click on the naval button
        // while the mode is on (the naval mode, the domain's off).
        if (!d.modeNaval.empty()) {
            void* nb = Engine::MapBarElement(d.modeNaval.c_str(), true);
            if (nb && Engine::BindButtonClick(nb, []() { SetMode(0); })) d.navalEl = nb;
            else Log("%s: %s: no button %s in the map mode bar; the naval button shows as selected in its map mode", kFeature, d.name.c_str(), d.modeNaval.c_str());
        }
        if (!d.modeGlow.empty() && !(d.glowEl = Engine::MapBarElement(d.modeGlow.c_str(), false)))
            Log("%s: %s: no window %s in the map mode bar; its map mode shows no glow", kFeature, d.name.c_str(), d.modeGlow.c_str());
        Log("%s: %s: map mode button %s bound%s", kFeature, d.name.c_str(), d.modeButton.c_str(), d.glowEl ? " (with glow)" : "");
    }
    ShowModeGlows();
}

}  // namespace

bool ShipDomainsInit() {
    LoadDefinitions();
    if (g_domains.empty()) {
        Log("%s: no domain definitions; ships and naval bases are left alone", kFeature);
        return true;
    }
    if (!Engine::HaveShipDomains()) {
        Log("%s: required engine functions or fields missing", kFeature);
        return false;
    }
    g_waterKeys.assign(g_domains.size(), {});
    if (!Engine::HookShipDomains({&ArchetypeDomain, &ProvinceDomain, &Delivered, &Refused, &DomainProvinces, &RegionDomain, &WaterKey, &ArchetypeAt, &LeaderFlag, &RosterButton, &AdmiralJoined, &OpenAirBases})) {
        Log("%s: hooks could not be queued", kFeature);
        return false;
    }
    bool modes = false;
    for (const Domain& d : g_domains) modes = modes || !d.modeButton.empty();
    if (modes) {
        if (!Engine::HaveMapModes() || !Engine::HaveButtonClick() || !Engine::HaveElementVisibility())
            Log("%s: the map mode bar or button binding is not available; the domains' map modes are off", kFeature);
        else if (!Engine::HookMapModes({&ModeChanged, &ModeBarClicked, &ModeBarReady, &WaterKey}))
            Log("%s: the map mode hooks could not be queued; the domains' map modes are off", kFeature);

    }
    OnGameEntering(&ResolveBeforeEntry);
    OnGameEntered(&ResolveAfterEntry);
    Log("%s: %zu domain(s) from %s", kFeature, g_domains.size(), kFolder);
    return true;
}
