// Engine access for engine-tier features: everything inside hoi4.exe that the loader calls or
// reads, resolved once from src/signatures.h (no hardcoded addresses). See NOTES.md, Part B1.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <functional>
#include <string>
#include <vector>

// MSVC std::string as laid out inside hoi4.exe (release STL): 16-byte inline buffer or heap
// pointer, then size and capacity. The loader only reads engine strings and only hands out
// strings it owns and never frees while the game runs.
struct EngineString {
    union {
        char buf[16];
        char* ptr;
    };
    uint64_t size;
    uint64_t cap;
    const char* c_str() const { return cap > 15 ? ptr : buf; }
};
static_assert(sizeof(EngineString) == 32, "EngineString must match MSVC std::string");

namespace Engine {

// Resolves every symbol. Returns false only if nothing usable was found; individual groups
// report their own availability below. Logs each failure. Call once, from DllMain.
bool Resolve();

// --- Hook targets (null if not found) ---------------------------------------------------------
extern void* pLexerSync;        // void ()
extern void* pGameEntered;      // void (CInGameIdler*)
extern void* pAppDoFrame;       // void (CApplication*, bool topLevel); main thread, every frame
extern void* pRegionGetNameKey; // const EngineString* (CStrategicRegion*)
extern void* pFlagSet;          // void (CScriptFlags*, int token, short value, short days)
extern void* pFlagClear;        // void (CScriptFlags*, int token)

// --- Groups ----------------------------------------------------------------------------------
bool HaveLifecycle();  // LexerSync + GameEntered + IsLoadedFromSave
bool HaveTokens();     // intern + token -> string
bool HaveFlags();      // gamestate + flags container + set/clear
bool HaveRegions();    // gamestate + region array + GetNameKey
bool HaveLocalize();
bool HaveRegistry();   // effect registry + set_province_name entry layout

// --- Game state ------------------------------------------------------------------------------
void* GameState();  // null before a game exists
void** GameStateSlot();  // where the engine keeps the gamestate pointer (cross-checks), or null
bool IsLoadedFromSave(void* gameState);

// --- Tokens (only after the lexer is synchronized, see Lifecycle) ----------------------------
int Intern(const char* s);              // string -> token (creates dynamic tokens)
const char* TokenName(int token);       // token -> string ("" for unknown)

// --- Global flags (main/game thread only) ----------------------------------------------------
struct FlagEntry {
    int token;
    int setDate;  // date of the last set (larger = later)
    short value;
    short days;   // > 0: the engine removes the flag when its daily countdown reaches 0
};
// Calls fn for every global flag. Returns false if flags are unavailable.
bool ForEachGlobalFlag(void (*fn)(const FlagEntry&, void*), void* ctx);
void* GlobalFlags();              // the global CScriptFlags container (null without a game)
bool SetGlobalFlag(int token);    // value 1, no expiry
bool ClearGlobalFlag(int token);

// --- Country flags (set_country_flag; the same container layout as the global flags) ---------
// Finds the country object's flag container (kSigCountryFlagsUse). Call from a feature's init.
bool ResolveCountryFlags();
bool HaveCountryFlags();
// Is the flag set on this country object (CountryByTag, or supply's country pointer)? Reads only;
// game thread, or while the game state is not being changed.
bool CountryHasFlag(const void* country, int token);

// --- Strategic regions -----------------------------------------------------------------------
int RegionCount();             // valid ids are 1 .. RegionCount()-1
void* RegionById(int id);      // CStrategicRegion* or null
int RegionTemplateId(void* region);  // id stored in the region's template, -1 if unreadable

// --- Localisation / UI -----------------------------------------------------------------------
// The localised text for key (engine Localize()), or null if the localisation has no entry.
// The returned string is never freed: callers cache it and may hand it to the engine.
const EngineString* LocalizeKey(const char* key);
// Localize() with $NAME$ arguments (the engine's CPdxLocalizeKeyValuePair, string values), so the
// localisation's own formatting ($NAME|Y$) applies. False if the key has no entry, the call
// faulted, or the self-test on first use failed (then always false). Main thread (UI) only.
struct LocalizeArg {
    const char* name;
    const char* value;
};
bool LocalizeWithArgs(const char* key, const LocalizeArg* args, int count, std::string* out);
// A key filter on every Localize() call: the key to read instead (a string that stays valid), or null
// to leave it. Filters run in the order added, the first replacement wins; while they run (and the
// Localize calls they make) no filter runs. Init only (one shared hook, queued with the first filter);
// at most 8. Any thread the game localises on.
using LocalizeKeyFilter_t = const char* (*)(const char* key);
bool AddLocalizeKeyFilter(LocalizeKeyFilter_t filter);
void MarkMapNamesDirty();  // the refresh set_state_name triggers

// --- Effect registry -------------------------------------------------------------------------
struct EffectEntry {          // CEffectEntry<T>: { vtable, help text }
    void** vtable;
    const char* help;
};
bool RegisterEffect(int token, EffectEntry* entry);
// CEffectEntry<CRenameProvinceEffect> vtable (slot 1 = factory) and the effect's own vtable.
extern void** pRenameProvinceEntryVtable;
extern void** pRenameProvinceEffectVtable;
extern size_t renameProvinceEffectVtableSlots;

// RTTI: vtable for a class name such as ".?AVCSetGlobalFlagEffect@@" (complete object, offset 0).
void** FindVtableByRtti(const char* rttiName, size_t* slots);

// --- Native script binding (NOTES.md C1) -----------------------------------------------------
// Everything below is resolved together; HaveNativeScript() is false if any piece is missing.
bool HaveNativeScript();

struct Vtable {
    void** vt = nullptr;
    size_t slots = 0;
};
extern Vtable effectBase;          // .?AVCEffect@@
extern Vtable triggerBase;         // .?AVCTrigger@@
extern Vtable effectTemplate;      // .?AVCRenameProvinceEffect@@ (object 0x80, block, any scope)
extern Vtable effectValueReader;   // .?AVCSetStateNameEffect@@ (slot 3 reads a single value)
extern Vtable triggerTemplate;     // .?AVCAlwaysTrigger@@ (object 0x60; slot 5 reads a single value)
extern void** effectTemplateEntryVtable;   // CEffectEntry<CRenameProvinceEffect> (slot 1 = factory)
extern void** triggerTemplateEntryVtable;  // CTriggerEntry<CAlwaysTrigger>

// Numeric trigger templates (NOTES.md E1/E2): CNumOfFactoriesTrigger (CIntTrigger: op +0x58,
// int +0x60, variable +0x68 with flag +0x70) and CHasStabilityTrigger (CValueTrigger: op +0x58,
// CScopedVariable +0x60, range-checked 0..1). Objects come from operator new + constructor.
struct NumericTemplate {
    Vtable vt;
    size_t size = 0;
    void* (*alloc)(size_t) = nullptr;
    void (*ctor)(void*) = nullptr;
};
extern NumericTemplate numericCount, numericRatio;
// Evaluates a CScopedVariable (number or variable) in a scope: fixed point, 100000 = 1.
using ScriptValueEval_t = int64_t*(__fastcall*)(void* holder, int64_t* out, const void* scope, int, bool);
extern ScriptValueEval_t scriptValueEval;
extern int tokGreater, tokLess;  // parser operator tokens for '>' and '<'
bool HaveNumeric();

// Read-only lookup in the engine's effect / trigger registry (std::map<int, entry*>).
bool EffectRegistered(int token);
bool TriggerRegistered(int token);
bool RegisterTrigger(int token, void* entry);  // entry: { vtable, help, byte flag, ... }

// Parser helpers.
void ParserReadString(void* parser, EngineString* out);  // out: zeroed, cap 15
void ParserUnexpected(void* parser);                      // "Unexpected token" + skip
// Builds an engine-owned std::string on raw storage (the engine frees it with its allocator).
void ConstructEngineString(EngineString* raw, const char* p, size_t n);

// --- On actions and the game session (game_loaded; NOTES.md Part D) --------------------------
bool HaveOnActions();  // on_action database, find, fire, event scope, player tag, synced RNG
bool HaveSession();    // session getter, its server object and hot-join flag

// The local game session as the engine's own telemetry classifies it (main thread, while a game
// is running). known = false if anything was unreadable; callers must then assume multiplayer.
struct SessionInfo {
    bool known = false;
    const char* serverClass = "?";  // class of the session's server object, e.g. "CDummyServer"
    bool singlePlayer = false;      // server is a CDummyServer (no network)
    bool hotJoin = false;           // CSession::bIsHotjoin: this machine joined a running game
};
SessionInfo QuerySession(void* idler);

// Local player's country tag (> 0), or 0 when observing. Main thread only.
int PlayerCountryTag();
// "FRA" etc.; the number as text if the name is unavailable.
std::string CountryTagName(int tag);
// True if some script defined an on_action of this name (on_action keys are dynamic).
bool OnActionDefined(const char* name);
// --- Data triggers (engine_data.cpp, NOTES.md Part E) -----------------------------------------
// Read-only, callable from any thread (native trigger evaluate). Fixed point: 100000 = 1.
void ResolveData();
bool HaveCountries();      // tag -> country, tag -> index
bool HaveRegionControl();  // air power, naval dominance, war relations
void* CountryByTag(int tag);
// "GER" -> tag (> 0) from the engine's static tag database; 0 if unknown or not loaded yet.
// Pure read; safe while scripts are parsed.
int TagFromText(const char* text);
bool AtWar(int tagA, int tagB);  // a war between them that has not ended
// Air power in a strategic region from a country's side: its side and the enemy side.
bool AirPower(int tag, int regionId, int64_t* our, int64_t* enemy);
// Naval dominance in a strategic region: friendly (own + allied) and enemy (at war) sums, as
// has_naval_control adds them. Land regions: true with both 0.
bool NavalDominance(int tag, int regionId, int64_t* friendly, int64_t* enemy);
std::string RegionName(int regionId);  // display name (custom name included); tooltips only

bool HaveMilitaryCounts();  // states, province unit/combat lists, country divisions
bool HavePlanes();          // + air wings and their base regions
enum class AreaKind { State, StrategicRegion };
// Which units count, by their owner. Each set field (a country tag > 0) must hold: owner is that
// country, owner is at war with enemyOf, owner is an ally of alliedWith (the engine's IsFriendly
// relation test that naval control uses; alliedWith itself excluded). All 0: every unit.
struct UnitFilter {
    int owner = 0;
    int enemyOf = 0;
    int alliedWith = 0;
};
void* StateById(int id);
bool IsSameCountry(int a, int b);
bool HaveAlliance();  // alliedWith is available (IsFriendly resolved)
// Counts in a state / strategic region. False if the area does not exist.
bool CountDivisions(AreaKind kind, int id, const UnitFilter& f, int64_t* out);
bool CountShips(AreaKind kind, int id, const UnitFilter& f, int64_t* out);
// Distinct combats located in the area's provinces, plus (unless locationOnly) the combats of the
// divisions standing in its provinces wherever those combats are located.
bool CountBattles(AreaKind kind, int id, bool locationOnly, int64_t* out);
bool CountBattlesInvolving(int tag, int64_t* out);         // distinct combats of its divisions
bool CountPlanesStationed(int regionId, int tag, int64_t* out);  // its planes based in the region
// The country's divisions, and the land units in an area (with their owner tag).
bool ForEachDivision(int tag, void (*fn)(void* division, void* ctx), void* ctx);
bool ForEachAreaDivision(AreaKind kind, int id, void (*fn)(void* division, int owner, void* ctx), void* ctx);
void ResolveArmyCondition();
bool HaveDivisionCondition();  // CArmy strength / organisation getters
// Strength and organisation of a division as ratios (100000 = full). False if not a CArmy.
bool DivisionRatios(void* unit, int64_t* strength, int64_t* org);

int GameDateHours();  // current game date in hours (0 without a game); time_control's lock ends by it
uint32_t GameDateOffset();  // CGameState -> that hour count (0 if unresolved; cross-checks)
void ResolveProduction();
bool HaveProduction();  // production lines, equipment database
// Equipment type or archetype by name token (null if unknown or not loaded yet).
const void* EquipmentByToken(int token);
// Factories assigned to the country's military and naval production lines (dockyards for ships);
// only lines producing `equipment` (a type, or any type of an archetype) unless it is null.
bool FactoriesAssigned(int tag, const void* equipment, int64_t* out);
// Diagnostics ([diagnostics] production_lines = 1): logs the country's lines, their factories and
// equipment names. Main thread.
void LogProductionLines(int tag);
// Field offsets production_data resolved (0 if not), for other resolvers' cross-checks.
uint32_t EquipmentTypeOffset();  // design (line equipment) -> CEquipmentType
uint32_t TypeArchetypeOffset();  // CEquipmentType -> its archetype
uint32_t LineEquipmentOffset();  // production line -> the design it makes (military and naval lines)
void** NavalLineVtable();        // CNavalProductionLine, null if its layout differs

// --- Equipment conversion (equipment_conversion; engine_conversion.cpp, NOTES.md Part J) -------
// Types are CEquipmentType (infantry_equipment_1, light_tank_chassis_2); designs are the variants
// stockpiles and production lines hold (each has a type).
void ResolveConversion();
bool HaveConversion();
extern void* pConvertListBuild;  // void (CEquipmentType*, database): builds the type's convert-from list
extern void* pCanConvert;        // bool (targetDesign, sourceDesign)
// int64_t* (sourceDesign, out cost {int64 IC, resources...}, targetDesign, organisation, int64 breakdown[8] or null)
extern void* pConversionCost;
const void* DesignType(const void* design);
const void* DesignRoot(const void* design);   // the first design of its parent chain
const void* TypeParent(const void* type);     // the previous generation (`parent =`), null for a root
const void* TypeArchetype(const void* type);
bool TypeIsArchetype(const void* type);
int TypeDepth(const void* type);              // parent hops, as the engine computes them at load
bool TypeIsNaval(const void* type);           // the engine's own test (naval refits require it)
const char* TypeName(const void* type);
// How many generations source is behind target along target's parent chain; 0 if it is not on it.
int GenerationsBack(const void* target, const void* source);
// The convert-from list: types whose designs may be converted into designs of this type.
int ConvertListCount(const void* type);
const void* ConvertListAt(const void* type, int i);
// Appends with the list's own allocator (the type's destructor frees it); may reallocate and free
// the old buffer, so only during the database load (no conversion test runs yet).
bool ConvertListAppend(void* type, const void* const* add, int n);
int ConvertListCapacity(const void* type);
// Sets the count within the capacity, without allocating: entries already written beyond the count
// become visible, or entries are hidden again. The buffer itself never changes.
bool ConvertListSetCount(void* type, int count);
// The role mode (Shift+click on a line's convert button), optional:
bool HaveRoleMode();
extern void* pLineRebuild;     // void (line, const int* tag): rebuilds the line's conversion sources
extern void* pConvertClick;    // void (CProductionLineMilitaryItem*): the convert button's click
extern void* pConvertTooltip;  // void (line, ?, std::string* out): the convert button's tooltip
uint64_t DesignRole(const void* design);  // unit-type bits from its modules (fighter, cas, ...)
const void* LineTarget(const void* line);  // the design a production line makes
void* ItemLine(const void* item);          // the production line of a line UI item
// std::string::append in the game's own STL (the string may reallocate with the game's heap).
void AppendEngineString(EngineString* s, const char* p, size_t n);
// The convert tooltip's list of left-out designs (optional on top of the role mode):
bool HaveSkippedList();
// Would the line's stockpile walk use this design once CanConvert says yes? (the game's rule:
// marked for conversion (obsolete), or foreign and not friendly). Any thread.
bool StockpileUses(const void* design, int tag);
std::string DesignName(const void* design);  // the name the game shows; main thread only

// --- Region data (region_scope; engine_data.cpp) ----------------------------------------------
bool HaveRegionData();  // province lists of states and regions, the region's sea share
// The region has a sea province (the engine's own test in its region console command).
bool RegionIsSea(int regionId, bool* sea);
// The state has a province in the region. False if either does not exist.
bool RegionHasState(int regionId, int stateId, bool* has);
// The region holding the state's first province (0 if none).
int RegionOfState(int stateId);
// Valid state ids are 1 .. StateCount()-1 (0 without a game). Main thread or trigger reads.
int StateCount();
// The CProvince objects of a state or strategic region, in the engine's list order. False if the
// area does not exist or the list layout is unresolved.
bool AreaProvinceObjects(AreaKind kind, int id, std::vector<void*>* out);
// The CProvince list of a state object (as AreaProvinceObjects, without a copy). False if unresolved.
bool StateObjectProvinces(const void* state, void* const** data, int* count);
// The combats located in a province (CProvince object). False if unresolved.
bool ProvinceCombatObjects(const void* province, void* const** data, int* count);

// --- Province data (area selection; engine_province_data.cpp, NOTES.md M14) ---------------------
// Resolved on its own: attention_area uses it, and a general area selector can.
void ResolveProvinceData();  // after ResolveRailways (the controller offset)
bool HaveProvinceIds();      // CProvince -> id (from goto_state)
bool HaveProvinceData();     // province objects, ids, rects, controller, coastal, state owner
// Main thread or trigger reads; ids 1 .. ProvinceCount()-1.
int ProvinceCount();
void* ProvinceById(int id);                  // the CProvince object, null if none or unresolved
// The static map province of an id (map/definition.csv's data, loaded once at start and kept
// between games; CProvince's map province is the same object). Null if none or unresolved.
void* MapProvinceById(int id);
int ProvinceIdOf(const void* province);      // CProvince -> id, 0 if unreadable
bool ProvinceIsCoastal(int id);
int ProvinceController(int id);              // tag, 0 if unknown
int StateOwner(int stateId);                 // tag, 0 if unknown
int StateObjectOwner(const void* state);     // the same for a state object
bool ProvinceRect(int id, int rect[4]);      // map pixels {x, y, width, height}

// --- Ship domains (ship_domains; engine_ship_domains.cpp, NOTES.md U14) -------------------------
// A mod's ship domains (e.g. ships in space beside the navy at sea) kept apart: where built ships go,
// and the naval commands that would put two domains together. Domain 0 is every ship and base no
// domain claims.
void ResolveShipDomains();  // after ResolveProduction and ResolveProvinceData
bool HaveShipDomains();
struct ShipDomainHooks {
    int (*archetypeDomain)(const void* archetype);  // a ship archetype's domain (0: none); any thread
    int (*provinceDomain)(int provinceId);           // a naval base province's domain (0: none); any thread
    // Ships delivered elsewhere than the game would have (to = 0: into the stockpile, no base of the
    // domain); any thread the production update runs on.
    void (*delivered)(int tag, const void* design, int count, int domain, int from, int to);
    void (*refused)(int command);  // a command refused (0 move ships, 1 detach and merge, 2 set fleet,
                                   // 3 fleet home base, 4 deployment target, 5 reorganize, 6 create fleet, 7 merge task forces, 8 a theater's new fleet,
                                   // 9 an air wing at an air base of another domain: moved or deployed,
                                   // 10 a fleet into a theater's reserve,
                                   // 11 an admiral on a fleet of another domain); main thread
    // The provinces of a domain (> 0) in ascending id order, where its naval bases can be; any thread.
    int (*domainProvinces)(int domain, const int** ids);
    // A sea zone's domain (its provinces are the domain's waters) by its CStrategicRegion or that
    // region's CNavalRegionDominance (RegionDominanceObject), 0: none; UI thread. Optional.
    int (*regionDomain)(const void* regionOrDominance);
    // While a tooltip of a zone of a domain's waters is written: the localisation key to read
    // instead of `key` (null: `key`). UI thread. Optional.
    const char* (*waterKey)(int domain, const char* key);
    // The archetypes of the domains, one by one: the domain (> 0) of the index'th and the archetype,
    // -1 past the last. Any thread. Optional (without it wing types have no domain: deploying by type
    // is not checked).
    int (*archetypeAt)(int index, const void** archetype);
    // A domain's admirals: the token of the character flag that marks them (0: the domain has none:
    // its fleets take any admiral). Any thread. Optional.
    int (*leaderFlag)(int domain);
    // A domain's own Officer Corps roster buttons (names in countryofficercorpview.gui): which 0 its
    // admirals', 1 its ships' captains'; null for none (its admirals and ships stay in Navy Command's
    // lists). Main thread. Optional.
    const char* (*rosterButton)(int domain, int which);
    // A navy leader became a domain's admiral through the loader (a promoted captain), right after
    // its character got the domain's flag. Game thread (the command). Optional.
    void (*admiralJoined)(void* leader, int domain);
    // A domain's air bases (land bases on its continents, its ships with a hangar) also take planes of
    // no domain (open_air_bases = yes). Any thread. Optional (without it: only the domain's planes).
    bool (*openAirBases)(int domain);
};
// The game's scope setter for a navy leader (every_navy_leader's), null if unresolved.
void* NavyLeaderScopeSetter();
const void* RegionDominanceObject(int regionId);  // the region's CNavalRegionDominance, null if unresolved
bool HookShipDomains(const ShipDomainHooks& hooks);
// The domain whose map mode is on (0: none; the naval mode then shows domain 0). Main thread.
void SetMapModeDomain(int domain);
int MapModeDomain();
// After each country's daily update (FUN_1407303a0, main thread; engine_events' research update, one
// hook for both): listener(country). Init only, at most four. False if it can't be hooked.
using CountryDailyListener_t = void (*)(void* country);
bool AddCountryDailyListener(void* countryDaily, CountryDailyListener_t listener);

// --- Map modes (engine_map_mode.cpp, NOTES.md U26.9) --------------------------------------------
// The game's map mode change, the map mode bar's click and setup; for loader map modes built on a
// game mode (the space mode: the naval map mode for a domain). Main thread.
const int kMapModeNaval = 2;  // the game's strategic navy map mode (its bar's naval button sets it: logged, 1.20.1)
struct MapModeHooks {
    void (*changed)(int from, int to, bool loader);  // after any change call (loader: MapModeSet's)
    void (*barClicked)();                            // a bar button clicked (before its change)
    void (*barReady)();                              // the bar was set up (its elements can be found)
    // A loader button's tooltip is the naval button's, its keys read through this: the key to read
    // instead (stays valid) or null. Any thread the game localises on (only while that tooltip builds).
    const char* (*tooltipKey)(int domain, const char* key);
};
void ResolveMapModes();
bool HaveMapModes();
bool HookMapModes(const MapModeHooks& hooks);  // init only
int MapModeCurrent();                           // -1 unknown
bool MapModeSet(int mode);                      // false when the dispatcher isn't there yet
// An element of the map mode bar's window by name: a button (also in the bar's layout windows, the
// active one first), else a window (its element part, for SetElementVisible); null if none.
// A loader button of the bar for a domain's map mode: its tooltip is the naval button's (through
// tooltipKey). Main thread, after the bar's setup.
void MapBarRegisterButton(void* button, int domain);
// The naval button's selected look hidden (a domain's mode is on; the mod's unselected look of it is
// shown instead), or back as the game has it. Main thread.
void MapBarNavalLook(bool selected);
// The theater the naval UI shows (its fleets and admirals at the bottom): when the shown one is not
// of the map mode's domain (MapModeDomain), the first one that is. Main thread.
void SelectTheaterForMapMode();
void* MapBarElement(const char* name, bool button);

// --- Terrain speed (terrain_speed; engine_terrain_speed.cpp, NOTES.md U24) ----------------------
struct TerrainSpeedHooks {
    // A ship's speed factor in a terrain, 1/100000 (100000: unchanged), by its design's modules (module
    // name and category tokens, `count` modules). Any thread the game's movement runs on.
    int64_t (*factor)(const void* terrain, const int* moduleTokens, const int* categoryTokens, int count);
};
void ResolveTerrainSpeed();  // after ResolveTerrain
bool HaveTerrainSpeed();
bool HookTerrainSpeed(const TerrainSpeedHooks& hooks);  // init only: the deploy function and 5 commands
// --- Spirit views (spirit_views; engine_spirit_views.cpp, NOTES.md U28.10) ---------------------------
struct SpiritViewHooks {
    // The view (its name before "_spirits_view") a spirit slot's entry goes into instead of its type's,
    // or nullptr to leave it. Main thread, while the Officer Corps builds its spirit views.
    const char* (*viewFor)(const char* slot);
};
void ResolveSpiritViews();
bool HaveSpiritViews();
bool HookSpiritViews(const SpiritViewHooks& hooks);  // init only: the builder and the entry constructor
void* ContinentByToken(int token);    // the continent entry of a name token, null if none (main thread)
void* StateContinent(int stateId);  // the continent entry a state is on (as the continent trigger reads it)
int ShipDesignDomain(const void* design);  // its archetype's domain (archetypeDomain), 0 without one

// --- Globe view (globe; engine_globe.cpp, NOTES.md Part S) -------------------------------------
// The map camera ("map camera": the UI's, UiMapCamera()) holds three engine cameras (the main one
// and two copies shifted by the map width for the wrap); each engine camera has its position,
// matrices and frustum planes.
void ResolveGlobe();
bool HaveGlobe();  // every signature, offsets cross-checked
struct GlobeHooks {
    // After the map camera's per-frame update (main thread; any map camera, also the main menu's).
    void (*afterUpdate)(void* mapCamera);
    // After an engine camera made a screen ray; may replace it. Any thread the game calls it on.
    // fromCamera: asked by the map camera itself (pan direction, zoom), not by picking.
    void (*screenRay)(void* engineCamera, float dir[3], float origin[3], bool fromCamera);
    // True: skip the map camera's north/south edge clamp (the eye is passed through unchanged).
    bool (*skipEdgeClamp)(void* mapCamera);
    // True: the map icons' update sees the cameras far up (every icon hides by its own cutoff).
    bool (*hideIcons)();
    // True: the terrain's per-block and per-patch choices see the main camera's planes open (every part
    // of the terrain drawn) for those calls alone. Only called when GlobeHaveBlocks().
    bool (*openBlocks)(void* mapCamera);
};
bool GlobeInstall(const GlobeHooks& hooks);  // queues the three hooks; init only
void* GlobeEngineCamera(void* mapCamera, int which);  // 0 main, 1 and 2 the wrap copies
bool GlobeMapSize(float* width, float* height);       // false before the map is loaded
// The map camera's eye and look-at (x, y, z).
bool GlobeCameraPose(void* mapCamera, float eye[3], float look[3]);
void GlobeHideCopies(void* mapCamera);                // the two wrap copies off for this frame
void GlobeShiftCamera(void* mapCamera, float dx, float dz);  // eye, look-at and their targets moved by (dx, dz)
// Where the camera glides to (its eye and look-at targets: the game's own moves, a jump to a unit or
// a province included), and the camera put there at once (1% of the way left, so the game still
// updates its view).
bool GlobeCameraTarget(void* mapCamera, float eye[3], float look[3]);
void GlobeSnapToTarget(void* mapCamera);
void GlobeOpenFrustum(void* engineCamera);            // the six planes accept everything
bool GlobeHaveBlocks();                               // the terrain's block choice is hooked (openBlocks)
void GlobeSetCameraHeight(void* mapCamera, float height);  // eye and its target, keeping the camera's angle
// The visible area's four corners pushed out from (cx, cz) by `factor`.
void GlobeWidenArea(void* mapCamera, float cx, float cz, float factor);
// The lowest and highest z of the visible area's four corners (as the game computed them for the
// flat map: read before GlobeWidenArea).
void GlobeAreaZRange(void* mapCamera, float* zmin, float* zmax);
void GlobeAreaXRange(void* mapCamera, float* xmin, float* xmax);

// --- Attention areas (attention_area; engine_attention.cpp, NOTES.md Part M) -------------------
void ResolveAttention();     // after ResolveProvinceData
bool HaveAttentionCamera();  // UI, camera, centre on province, look-at, target height
void* UiMapCamera();         // the in-game UI's map camera (main thread), null if none
// Stripes (NOTES.md M9): the diagonal stripes the map draws for occupation and battle-plan orders,
// in a chosen colour per province set, in every map mode. Colour bytes b, g, r, a (a: stripe strength).
struct StripeArea {
    uint32_t rgba = 0;
    std::vector<int> provinces;
};
bool HookStripes();   // queues the stripe paint hook; false if its signature was not found
bool HaveStripes();   // the hook is in place
void SetStripes(const std::vector<StripeArea>& areas);  // replaces the set; applied at the next paint
void ForgetStripes();  // a new game is entered
// The fill ids the patched fill shader decodes (alpha 255 - n for n = 1 .. ids; 0: not patched).
// While set, a game alpha in that range in a province no area holds is moved just outside it at
// each paint (and logged once per value), so the game's stripes never read as a loader fill.
void SetStripeIdRange(int ids);
// Province group outlines (the thin lines construction mode draws around build targets): one
// outline at a time for the UI. Main thread. Palette index: BORDER_COLOR_CUSTOM_HIGHLIGHTS.
bool HaveHighlight();
int HighlightPaletteSize();               // colours in the palette (0 if unknown)
int HighlightPaletteColourId(int index);  // the colour id of palette colour `index`
// Queues the hook that appends the loader's colour slots to the renderer's outline colour table
// when it is built (once, at the map's graphics setup); no vanilla colour is changed. Call from a
// feature's init.
bool HookOutlineColourTable();
// The outline owner's hovered item (a hovered queue entry's province): drawn before every outline,
// so it covers an outline's edges. The filter sees each province the game sets (UI, main thread)
// and returns true to set nothing instead. Queues a hook.
using HoverFilter_t = bool (*)(int provinceId);
bool HookHoveredProvince(HoverFilter_t filter);
// Main thread: clears the hovered item now if it is a province the filter accepts. True if cleared.
bool ClearHoveredProvinceIf(HoverFilter_t filter);
bool ShowHighlight(const std::vector<int>& provinces, int colourId);  // replaces the previous one
// Any number of outlines (script areas): one game outline per handle, shown while it is held.
struct OutlineRef {
    void* obj = nullptr;
    void* ctrl = nullptr;  // the shared_ptr's control block
};
bool CreateOutline(const std::vector<int>& provinces, int colourId, int priority, OutlineRef* out);  // replaces *out
void ReleaseOutline(OutlineRef* ref);
// Colour ids in the loader's own slots: the hover mark's white (a slot of its own, never handed
// out; -1 before the colour table is built or if it could not be extended), and a slot holding this
// colour (-1 if none is free or the table could not be extended). Main thread.
int HoverWhiteId();
int OutlineColourId(float r, float g, float b, float a);
void ResetOutlineColours();  // the colour slots may be handed out again (not the hover's white)
void HideHighlight();
// Main thread, at a safe point: centre the camera on the box (map pixels) and set the target
// height (height <= 0: fit the box, times fitFactor). `ref` and `ref2` are provinces of the area
// used to calibrate the map -> camera mapping through the game's own centre-on-province. False if
// not possible now (no game UI).
bool FocusCamera(const int box[4], int ref, int ref2, float height, float fitFactor);
// The UI's centre-on-province (right-click on a construction queue entry, goto_state, ...): the
// filter sees each call's province id (UI, main thread) and returns true to take it over (the
// game's centring is then skipped). Not called for FocusCamera's own calibration. Queues a hook.
using CentreFilter_t = bool (*)(int provinceId);
bool HookCentreOnProvince(CentreFilter_t filter);

// --- Railways (railways; engine_railway.cpp, NOTES.md Part H) ---------------------------------
// Main thread only: the effect that uses them runs there, and DowngradeRailway writes game state.
void ResolveRailways();
bool HaveRailways();   // every railway field and function resolved (no game needed)
bool RailwaysReady();  // HaveRailways() and a game with a railway manager exists
// The supply system's "province changed" notification (marks the province and its railway
// neighbours for the next supply update), as railway changes use it. Main thread, in a game.
bool HaveSupplyNotify();
bool SupplyProvinceChanged(int province);
// Switches railways off for the rest of the session (the plugin's self-check failed): nothing
// changes a railway any more, dismantle entries in the queue pause (no progress, not finished,
// kept in the queue and in saves), and the map badges are vanilla again.
void DisableRailways();
// May the country dismantle along the path: the game rules (or without the relation tests, the
// engine's build permission), as a queued entry's daily step checks it. -1 if unknown.
int RailwayDismantleAllowed(int tag, const std::vector<int>& path);
// Read-only consistency check of the railway data as resolved: every stored link agrees with the
// per-neighbour level and with its other end. False (with the first problem) if anything is off.
bool RailwaySelfCheck(int* linksChecked, std::string* problem);
// The railway level of the link between neighbouring provinces a and b (0: none).
int RailwayLevel(int a, int b);
// The existing railway path with the fewest links from `from` to `to` (both ends included);
// false if no railway connects them. Deterministic: the same on every machine.
bool RailwayPath(int from, int to, std::vector<int>* path);
// True if railway links of at least minLevel connect the two provinces. Read only and safe in a
// trigger: no allocation per call (per-thread work arrays that grow once).
bool RailwayConnected(int from, int to, int minLevel);
// Lowers every link along the path by `levels` (not below 0), on both ends, updates the provinces'
// rail_way buildings and marks the provinces dirty in the supply system. Returns the links changed.
int DowngradeRailway(const std::vector<int>& path, int levels);
// Removes the shortest route completely, again and again, until no railway connects the two
// provinces. Returns the links removed; *routes = the number of routes removed.
int RemoveAllRailwayRoutes(int from, int to, int* routes);
// Queued dismantling: a railway construction line with its target below its base level, run by
// hooks on the line's daily step, progress and finished check (NOTES.md H3).
bool HaveRailwayLines();   // every line field, function and vtable slot resolved
bool HookRailwayLines();   // queues the three hooks; call from a feature's init
// Adds a dismantle line to the country's construction queue (at the end): every link of `path`
// above `to` is lowered one level at a time down to `to`, each level costing a share of building
// it (SetRailwayDismantleCost). `from` is the highest level on the path. Main thread (an effect).
bool QueueRailwayDismantle(int tag, const std::vector<int>& path, int from, int to);
// The construction queue's tooltip for a dismantle entry uses this key (placeholders as
// RAILWAY_UPGRADE_TOOLTIP: $START_LEVEL$, $RAILWAY_NAME$, $TARGET_LEVEL$) when the loaded
// localisation defines it. Queues the tooltip and Localize hooks; false if not found.
const char kRailwayDismantleTooltipKey[] = "HOI4_LOADER_RAILWAY_DISMANTLE_TOOLTIP";
bool HookRailwayTooltip();
// Called with a railway queue entry's province path each time the game builds its tooltip (the
// player points at the entry; UI, main thread). Needs HookRailwayTooltip first; false otherwise.
using RailwayHover_t = void (*)(const int* path, int count);
bool SetRailwayHoverHandler(RailwayHover_t handler);
// Railway entries' titles in the queue start with a marker: vanilla's red down triangle text icon
// for dismantling, its green up triangle for building and upgrading, or the localisation of these
// keys if a mod defines them. Queues the entry-update and SetText hooks; needs HookRailwayTooltip
// first (the shared line lookup).
const char kRailwayDismantlePrefixKey[] = "HOI4_LOADER_RAILWAY_DISMANTLE_PREFIX";
const char kRailwayBuildPrefixKey[] = "HOI4_LOADER_RAILWAY_BUILD_PREFIX";
// The railway badge tooltip on a segment being dismantled: a line after the engine's text
// ($LEVEL$ = the target level) and the click hints that replace vanilla's. Built-in English
// without these keys.
const char kRailwayDismantlingKey[] = "HOI4_LOADER_RAILWAY_DISMANTLING";
const char kRailwayDismantleHintsKey[] = "HOI4_LOADER_RAILWAY_DISMANTLE_HINTS";
bool HookRailwayEntryTitle();
// Where the player's dismantling (map badges, the queued line's daily check) is allowed besides
// provinces the country controls itself: a bit mask the plugin computes from global flags a mod
// sets from its game rules. Without the relation tests (signatures missing) the engine's build
// permission applies instead.
enum : int { kRailRuleAllies = 1, kRailRuleSubjects = 2, kRailRuleOverlord = 4 };
using RailwayRules_t = int (*)();
void SetRailwayDismantleRules(RailwayRules_t rules);
// The player-facing changes to vanilla railways run only while this is on (a mod's opt-in flag):
// Alt+Shift on the map badges, the green marker on build entries, badges split where the level
// changes, lines covering part of a segment, and the hover handler. Off (the default) those hooks
// pass straight to the engine. Dismantle entries' own display stays on (only a mod creates them).
// Main thread.
void SetRailwayDismantleUi(bool on);
bool RailwayDismantleUi();
// What dismantling a level costs, in percent of building it (default 30). `cost` is asked once per
// dismantle line per day and per queue change (main thread); it returns -1 for the default.
const int kRailwayDismantleDefaultPercent = 30;
using RailwayCost_t = int (*)();
void SetRailwayDismantleCost(RailwayCost_t cost);
// Railway map badges (the level circle on each segment): while Alt+Shift is held they show a red
// X where the player may dismantle, and a Alt+Shift+click calls onClick(segment path, deepen)
// instead of vanilla's upgrade when onClick returns true. On a segment with the player's dismantle
// entry the badge shows its target in red with the under-construction mark, and a click or right
// click calls onClick(path, lessen), Shift+click or Shift+right click onClick(path, stop), instead
// of vanilla (whose level change would turn the entry into a rebuild). UI thread; onClick must
// defer game-state changes.
enum class RailwayClick : int { kDeepen, kLessen, kStop };
using RailwayIconClick_t = bool (*)(const std::vector<int>& path, RailwayClick action);
bool HookRailwayMapIcons(RailwayIconClick_t onClick);
// One dismantle level less on a segment (kLessen), or no dismantling there at all (kStop): the
// country's dismantle entry for this path (or one sharing a link with it) goes one level up, or is
// cancelled when nothing would be left to dismantle (the queue drops it at the next daily update).
// Returns 2 cancelled, 1 one level less, 0 no entry. Main thread, at a safe point.
int LessenRailwayDismantle(int tag, const std::vector<int>& path, bool stop);
// One more dismantle level on a segment: deepens the country's dismantle entry for exactly this
// path by one level (adding that level's cost), or queues a new one (top level -> top - 1).
// Returns 2 deepened, 1 queued, 0 nothing to do. Main thread, at a safe point.
int QueueOrDeepenRailwayDismantle(int tag, const std::vector<int>& path);

// The province object's controller tag offset (kSigRailController; 0 if unresolved). Resolved by
// ResolveRailways, also used by province building removal.
uint32_t ProvinceControllerOffset();

// --- Province building removal (province_building_removal; engine_province_buildings.cpp, I3) ---
// A cross on the state view's province building entries (supply hub, naval base, bunkers, ...):
// the entry's `remove` button, which the loader adds to countrystateview.gui through a file patch.
// Resolved after ResolveRailways (needs the controller offset).
void ResolveProvinceBuildings();
bool HaveProvinceBuildingRemoval();  // every function, field and vtable resolved (no game needed)
// The engine's hide/show idiom for a GUI element (kSigGuiHideShow), shared with other UI features.
bool HaveElementVisibility();
void SetElementVisible(void* element, bool visible);
// A click handler on a GUI button the game itself doesn't bind (the engine's CButtonWrapper, as the
// province building cross uses it). The wrapper is never freed: it lives as long as the button may
// call it. Main thread.
bool HaveButtonClick();
bool BindButtonClick(void* button, std::function<void()> click);
bool ElementVisible(const void* element);  // its hidden flag is clear
// UI thread. `allowed`: may the cross show at all (the plugin: single player only). `onClick`: the
// player clicked the cross of `type` (a CBuildingType*) in `province` (a province object) of `state`;
// must defer the change (RemoveProvinceBuildingLevel) and return true if it did.
using ProvinceRemoveAllowed_t = bool (*)();
using ProvinceRemoveClick_t = bool (*)(void* province, void* type, void* state);
// `onFault`: a fault inside the loader's part of a hook or the removal (contained) has switched
// the feature off for the session; `where` names the hook. Main thread.
using ProvinceRemoveFault_t = void (*)(const char* where);
// Queues the update, tooltip and destructor hooks. Call from a feature's init.
bool HookProvinceBuildingRemoval(ProvinceRemoveAllowed_t allowed, ProvinceRemoveClick_t onClick,
                                 ProvinceRemoveFault_t onFault);
// Init only: takes out every hook HookProvinceBuildingRemoval queued (a later init step failed),
// so nothing of the feature is applied.
void UnhookProvinceBuildingRemoval();
// Main thread, at a safe point: removes one level of the province's building of `type` as
// remove_building does (SetLevel with notify, so supply follows), if it still has a level, the local
// player controls the province and the removal cooldown allows it. Returns the new level, or -1
// (and *why) if nothing was removed.
int RemoveProvinceBuildingLevel(void* province, void* type, void* state, std::string* why);
// The patch that adds the `remove` button to province_building_entry (countrystateview.gui). Empty
// if the file has no such entry or already has the button. Pure text; tests call it directly.
std::string PatchCountryStateViewGui(const std::string& original);
// equipment_designers: adds the missing slot window positions (pos_custom_module_slot_window_N up
// to N = maxWindows - 1, and the same for pos_fixed_module_slot_window_N) next to the existing ones
// in a designer view GUI (ship, tank, plane), each at window 0's position. *customBefore / *fixedBefore: how many
// the file had (0, 1, 2, ... without a gap). Empty if nothing was added. Pure text (gui_patch.cpp).
std::string PatchDesignerViewGui(const std::string& original, int maxWindows, int* customBefore, int* fixedBefore);
const char kProvinceBuildingRemoveTooltipKey[] = "BUILDING_SLOT_REMOVE_BUILDING_LEVEL";
// --- Scope blocks and iterators (region_scope; engine_scope.cpp, NOTES.md F5) -----------------
// The vanilla state iterators the region iterators are cloned from. keys: the block keys the
// vanilla item handler reads itself (decoded from its compare chain); limitKey: the one whose
// handler reads the embedded `limit` trigger (every / random).
struct IteratorTemplate {
    Vtable vt;
    void** entryVtable = nullptr;  // CTriggerEntry<T> / CEffectEntry<T>: slot 1 = factory
    int keys[8] = {};
    int keyCount = 0;
    int limitKey = 0;
};
extern IteratorTemplate anyStateTemplate, everyStateTemplate, randomStateTemplate;
extern Vtable andTrigger;  // .?AVCAndTrigger@@: slot 21 = empty own line, slot 22 = AND of the children
void ResolveScopeBlocks();
bool HaveScopeBlocks();
// Child scopes as the vanilla iterators build them: a copy of the parent with the parent's ROOT
// and FROM and PREV = the parent. ScopeSetRegion makes it a strategic region scope (the other
// scope fields cleared). The buffer is kScopeBuffer bytes, 16-byte aligned; ScopeEnd destroys it.
const size_t kScopeBuffer = 0x400;
void ScopeBegin(void* buf, const void* parent);
void ScopeSetRegion(void* scope, void* region);
void ScopeEnd(void* buf);
// Frees an engine-owned std::string (tooltip temporaries the engine hands back), leaving it empty.
void FreeEngineString(EngineString* s);
// Object layout of the cloned iterators (checked by kCodeTargetEffectExecute / Limit).
const size_t kIterCount = 0x78;       // any: `count` (CScopedVariable); `tooltip` key at +0x58
const size_t kIterLimit = 0x78;       // every / random: the embedded `limit` trigger
const size_t kIterCandidates = 0xd0;  // every / random: CPdxArray { T** data, int cap, int count, allocator* }
// engine.cpp: the CEventScope destructor (player_scope's), null if unresolved.
void* EventScopeDestructor();

// --- Armies (create_army; engine_army.cpp, NOTES.md G1) ---------------------------------------
// Game state writes: main thread only (effect execution), never from triggers or tooltips.
void ResolveArmies();
bool HaveArmies();
// The country's divisions in the engine's list order (engine_data.cpp, the army.daily list).
bool HaveCountryDivisions();
bool CountryDivisionList(int tag, std::vector<void*>* out);
int UnitOwnerTag(const void* unit);
// The character with this id token among the country's own characters (has_character's lookup),
// or null. Works in new games and after loading a save.
void* CountryCharacterByToken(int tag, int token);
// The character with this id token from recruit_character's table, or null. Only filled for new
// games (in the 1.19.3 test it found nothing after loading a save). Used to tell why a character
// is not available.
void* CharacterByToken(int token);
int CharacterCountry(const void* character);   // tag of the country that has recruited it, 0 if none
void* ArmyLeaderRole(const void* character);   // its army leader role (CUnitLeader), or null
// Which of the game's can-change-leader refusals applies (read only to choose a message; the
// refusal itself is the engine's check). Unknown: the fields were not found, or none is set.
enum class LeaveBlock { None, Unknown, Deploying, Withdrawing, BorderWar };
struct LeaderState {
    int roleType = -1;          // 0 field marshal, 1 corps commander (general); >= 2 is not an army leader
    bool captured = false;
    void* leads = nullptr;      // the army or army group it leads, or null
    bool leadsArmyGroup = false;
    bool canLeave = true;       // its army may change leader now (the game's own check)
    LeaveBlock whyNot = LeaveBlock::None;  // when !canLeave: why
};
bool ReadLeader(void* leader, LeaderState* out);  // false if the leader is unreadable (logged)
std::string LeaderName(const void* leader);       // the leader's name text, "" if unreadable
// A new army of the country from these of its divisions, as the UI's "create army" (divisions
// leave their old army; old armies left empty are deleted). Null on failure (logged).
void* CreateArmy(int tag, const std::vector<void*>& divisions);
// Makes `leader` the army's general, as start_border_war does: links both ways (his previous army
// keeps its divisions without a general), then the leader's refresh. True if the army then has him.
bool SetArmyLeader(void* army, void* leader);
void SetArmyName(void* army, const char* name);
std::string ArmyName(const void* army);
// The layout create_army relies on, checked with a country's own data: its army manager carries
// its tag, and its divisions' handles resolve back to them. False and *why on a mismatch.
bool ArmySelfCheck(int tag, int* divisions, const char** why);

// --- Joining an army (add_to_army; engine_army.cpp, NOTES.md G4) -------------------------------
uint32_t UnitOwnerOffset();  // engine_data.cpp: unit -> owner tag (cross-check)
// The game's move into an existing army and its cleanup of emptied armies (as the UI's "assign
// to army" command uses them), the division getter of division scopes, and the border war field.
bool HaveJoinArmy();
// The land division (CArmy) of a division scope, or null (no unit, or not a land division).
void* ScopeDivision(const void* engineScope);
void* DivisionArmy(const void* division);  // the army it belongs to, or null
bool ArmyInBorderWar(const void* army);
// Moves the division into `army` of its own country, as the UI's assignment does: it leaves its
// old army, which is deleted if left without divisions (*oldDeleted). The old army's name is read
// first (*oldName). False if refused (army group, other country) or if the move did not happen.
bool JoinArmy(void* army, void* division, std::string* oldName, bool* oldDeleted);
// The layout add_to_army relies on: each of the country's divisions that has an army is in that
// army's member list, and the army carries the division's tag. False and *why on a mismatch.
bool JoinSelfCheck(int tag, int* armies, const char** why);

// --- Air scenarios (air_scenarios; engine_air.cpp, NOTES.md Part L) ------------------------------
// The 3D air animations on the map. The game builds one template per scenario slot
// (fighter_1_patrol, bomber_1_CAS, ...) from the entity "<slot>_entity"; the loader builds more
// templates from other entities with the game's own loader and swaps one into a scenario when it
// starts. Graphics only: nothing here reads or writes game state beyond equipment data.
void ResolveAirScenarios();
bool HaveAirScenarios();
int AirSlotCount();
const char* AirSlotName(int slot);  // the game's name table entry
bool AirEntityExists(const char* name);  // the entity database's lookup (logs nothing)
void* AirVanillaTemplate(int slot);      // the game's template for the slot, once built
int AirTemplateNodes(const void* tmpl, bool defenders);
const void* AirTemplateEntity(const void* tmpl);
// Builds a template for `entity` (ending in "_entity") in `slot` with the game's loader: the
// slot's name table entry is swapped for that call only. Call only from the templates-built
// callback. Null on failure (logged).
void* AirBuildTemplate(int slot, const std::string& entity);
// A scenario side: the game's list of plane designs (may be null).
int AirListCount(const void* list);
const void* AirListDesign(const void* list, int i);
// A plane design's equipment type name, its archetype's name ("" if unknown) and the creator tag
// the game uses for the plane model (0 if unknown).
bool AirReadDesign(const void* design, std::string* equipment, std::string* archetype, int* creatorTag);
using AirBuilt_t = void (*)();  // after the game built its templates (every time it does)
// When a scenario starts: a template to play instead of the slot's own, or null for the game's.
using AirPick_t = void* (*)(int slot, const void* attackers, const void* defenders);
bool HookAirScenarios(AirBuilt_t built, AirPick_t pick);  // all hooks or none
void DisableAirScenarios();  // after a fault: the game's own templates from now on

// --- Map connections (map_adjacency; engine_adjacency.cpp, NOTES.md Part R) ---------------------
// A border's type is a byte in each of the two provinces' neighbour entries (0 plain, 1 sea, ...,
// ImpassableBorderType() = the csv's "impassable"); a state's impassable flag is a byte in its
// definition. Both are static data the game reads live. All functions here: main thread.
void ResolveAdjacency();  // after ResolveProvinceData
bool HaveAdjacency();
int ImpassableBorderType();
int BorderType(int a, int b);                    // a's entry for neighbour b; -1 if b is no neighbour of a
bool SetBorderType(int a, int b, int type);      // a's entry only (callers set both directions)
int StateImpassable(int stateId);                // 1, 0, or -1 if no such state
bool SetStateImpassable(int stateId, bool impassable);
// Once per game: the states' definition objects are distinct (the flag is per state).
bool AdjacencySelfCheck(std::string* problem);
// The game's follow-ups after a change (NOTES.md R6), each optional (false: unresolved, no such
// province/state, or turned off after a fault). Main thread, in a running game.
bool HaveAdjacencyMapLines();
bool HaveAdjacencyResistance();
bool RefreshProvinceBorders(int provinceId);  // its border lines get their type again (next frame)
bool RefreshStateBorders(int stateId);        // the same for every province of the state
bool RefreshStateResistance(int stateId);     // resistance active again from should_initiate_resistance

// --- Province terrain (province_terrain; engine_terrain.cpp, NOTES.md Part P) --------------------
// A province's terrain category (CTerrainType, common/terrain) is the pointer in its static map
// province; the game also keeps per-state and per-country terrain masks (has_terrain) and a copy
// in each battle. All functions here: main thread.
void ResolveTerrain();  // after ResolveProvinceData, ResolveRailways and ResolveMilitaryCounts
bool HaveTerrain();     // every terrain field resolved and the province, state, combat, supply parts
// Once per game (game entered): finds the water bit (the bit every sea province's terrain has) and
// checks the state masks against the provinces, except the states of `skip` (provinces whose
// terrain was restored before the entry: the game may have built their masks earlier). False and
// *problem if the layout looks different.
bool TerrainSelfCheck(const std::vector<int>& skip, std::string* problem);
const void* TerrainByToken(int token);          // a valid category by name token, null if none
int TerrainToken(const void* terrain);          // its name token
bool TerrainIsWater(const void* terrain);       // is_water (after TerrainSelfCheck)
const void* ProvinceTerrain(int province);      // the province's category now, null if none
// Only the map province's pointer, no game needed (restoring before a game is entered). The game
// builds its masks before that point, so refresh the province with SetProvinceTerrain once the game
// is entered. False if the province does not exist.
bool SetMapTerrain(int province, const void* terrain);
// In a game: the pointer, then the province's state mask, its owner's country mask, the battles in
// the province and the supply notification (also with the province's current terrain: a refresh).
// False if the province does not exist or a fault was contained. *battles (optional): the battles
// in the province that got the terrain.
bool SetProvinceTerrain(int province, const void* terrain, int* battles = nullptr);
// The state's province ids (empty if none). Main thread.
bool StateProvinceIds(int stateId, std::vector<int>* out);
// Any province of the state is of that category. Trigger reads (no allocation).
bool StateHasTerrain(int stateId, const void* terrain);

// --- Production tabs (production_tabs; engine_production_tabs.cpp, NOTES.md Part O) --------------
// The production view's "add production line" tabs: the four vanilla ones (0 infantry, 1 armor,
// 2 air, 3 naval) and the mod's new ones (4 and up). Which designs a tab lists and the buttons'
// state; UI only (the add-line command doesn't check the tab), main thread.
void ResolveProductionTabs();  // after ResolveData (production_data's type offsets)
bool HaveProductionTabs();
// Is a design of `archetype` in `tab`? `types`: the design's type mask (its archetype's types and its
// modules' add_equipment_type); `vanilla`: the game's own answer (its type matches a vanilla tab;
// always false for new tabs).
using PtabMember_t = bool (*)(int tab, const void* archetype, uint64_t types, bool vanilla);
using PtabFault_t = void (*)(const char* where);  // a contained fault; the game's own tabs from now on
// A tab's condition of a kind: a scripted trigger template (PtabScriptedTrigger), or null (none:
// always shown / enabled).
enum PtabConditionKind { kPtabVisible = 0, kPtabEnabled = 1 };
using PtabCondition_t = const void* (*)(int tab, int kind);
struct PtabNewTab {
    const char* name;    // for messages
    const char* button;  // element names in the production view (glow: null or empty for none)
    const char* glow;
};
// changed[i]: vanilla tab i has add / remove (else the game alone lists it). All hooks or none.
bool HookProductionTabs(const bool changed[4], const PtabNewTab* tabs, int count, PtabMember_t member, PtabCondition_t condition,
                        PtabFault_t fault);
// Scripted triggers (`visible`, `enabled`): the template of a scripted trigger by name, or null (no such trigger,
// or HavePtabConditions false). Main thread, after the game loaded its scripted triggers.
bool HavePtabConditions();
const void* PtabScriptedTrigger(const char* name);
const void* PtabArchetypeOf(const void* type);  // the archetype of an equipment type (itself for one)
// The type mask bit of an equipment type name (`type = { ... }` names), 0 if the game has no such type
// or the lookup is unavailable (HavePtabTypes false: not found, or its check against the tank tab failed).
bool HavePtabTypes();
uint64_t PtabTypeMask(const char* name);

// --- Equipment designers (equipment_designers; engine_designers.cpp, NOTES.md Part N) -----------
// Lets equipment the game gives no designer (e.g. type infantry) open a designer window (ship,
// tank or plane), and changes that window's title, role dropdown and slot window positions. UI
// only, main thread. Types are CEquipmentType; a view is a CEquipmentDesignerView.
void ResolveDesigners();  // after ResolveData (production_data's type offsets)
bool HaveDesigners();
// A container window's GUI element part (+offset; the one SetElementVisible takes), as the designers
// resolve it (kCodeEqdSlotGuiBase); 0 if unresolved.
uint32_t GuiWindowElementOffset();
// Window kinds, as the game numbers them (view kind, TitleText).
const int kDesignerShip = 0, kDesignerTank = 1, kDesignerPlane = 2;
// The window the plugin wants for a type (or its archetype), or -1: such a type may open that
// window when it has slots, the window's DLC is there, the game's window picker sends its type to
// that window and the game finds its equipment_designer_<archetype> layout.
using DesignerFind_t = int (*)(const void* type);
using DesignerOpened_t = void (*)(void* view, const void* archetype);     // a design was opened
using DesignerRefreshed_t = void (*)(void* view, const void* archetype);  // after the slot windows were assigned
using DesignerFault_t = void (*)(const char* where);                      // a contained fault; hooks idle from now on
bool HookDesigners(DesignerFind_t find, DesignerOpened_t opened, DesignerRefreshed_t refreshed, DesignerFault_t fault);
// Optional parts, hooked only when a definition uses them (call after HookDesigners):
// statsFor(view kind, archetype, panel 0 base / 1 combat / 2 misc, &count): the panel's {int id;
// int8 kind} entries (8 bytes each, kept alive by the plugin), or null for the window's own list.
// xpFor(type): the experience pool of a listed type (0 army, 1 navy, 2 air) or -1 for the game's.
// A game rule: the variant commands then pay from that pool on every machine.
using DesignerStats_t = const uint64_t* (*)(int kind, const void* archetype, uint64_t designMask, int panel, int* count);
using DesignerXp_t = int (*)(const void* type);
bool HaveDesignerStats();
bool HaveDesignerXp();
bool HaveDesignerButtons();  // `hide` can be kept up when the game updates the window's buttons
// afterButtons(view, archetype): after the window updated its buttons (it may show elements again).
bool HookDesignerExtras(DesignerStats_t statsFor, DesignerXp_t xpFor, DesignerRefreshed_t afterButtons);
// Roles (tank window): rolesFor(archetype, &count): the type masks of its roles in order (kept alive
// by the plugin), or null for the game's own roles; roleName(archetype token, mask): the loc key of
// that role's name, or null for the game's.
using DesignerRoles_t = const uint64_t* (*)(const void* archetype, int* count);
using DesignerRoleName_t = const char* (*)(int token, uint64_t mask);
bool HaveDesignerRoles();
bool HookDesignerRoles(DesignerRoles_t rolesFor, DesignerRoleName_t roleName);
uint64_t DesignerTypeMask(const void* type);  // an equipment type's mask, as the role dropdown compares it
int StatIdByKey(const char* key);          // the game's stat id for a STAT_* loc key, -1 if unknown
void DesignerSetShownXp(void* view, int pool);  // the window shows a design paying from this pool (-1: the game's)
bool DesignerShowXp(void* view, int pool); // the window's experience line for that pool
void* DesignerElement(void* view, const char* name);  // an element of the window by name (null: none)
const void* TypeArchetypeOf(const void* type);  // the type itself for an archetype
// The archetype a type belongs to, through duplicate_archetypes copies (role twins) to the one they
// were made from (as the role dropdown reads it; TypeArchetypeOf without the roles' offsets).
const void* DesignerBaseArchetype(const void* type);
int DesignerWindowOf(const void* type);         // the game's window picker: the kind it sends this type to, -1 none
bool DesignerWindowUnlocked(int kind);          // the window's DLC (Man the Guns, No Step Back, By Blood Alone)
bool DesignerDesignable(const void* type);      // the game's own test: it would open a designer anyway (DLC and slots)
int TypeSlotCount(const void* type);            // module slots, in definition order
const char* TypeSlotName(const void* type, int i);
int DesignerKind(const void* view);             // kDesignerShip / Tank / Plane, -1 unknown
void DesignerSetTitle(void* view, const EngineString* text);
void DesignerShowRoles(void* view, bool show);  // the tank window's role dropdown (others: nothing)
// Slot windows: `fixed` for the fixed_* group. The game gives a type's slots the windows in
// definition order (fixed_* slots the fixed group, the others the custom group).
int DesignerSlotWindows(const void* view, bool fixed);
void DesignerPlaceSlot(void* view, bool fixed, int i, int x, int y);
bool DesignerResetSlot(void* view, bool fixed, int i);  // back to its positionType in the GUI file
bool DesignerSlotAssigned(const void* view, bool fixed, int i);  // holds a slot (else the game draws it locked)
void DesignerShowSlot(void* view, bool fixed, int i, bool show);

// --- Time control (time_control; engine_time.cpp, NOTES.md Part K) -----------------------------
void ResolveTimeControl();
bool HaveGameSpeed();    // game speed field, its only writer, the speed request, the in-game idler
bool HavePause();        // the idler's pause toggle and paused getter
bool HaveDateDisplay();  // the top bar's date update, widget hide/show, the top bar destructor
bool HaveGameCalendar(); // the game date's hour count and its base (year 0)
bool HaveTimePanel();    // the top bar's time_control_window (date, pause, speed buttons) can be hidden
// Queues the four hooks (top bar destructor, date update, speed writer, pause toggle). Call from
// the feature's init. False if a part is unresolved or a hook could not be queued.
bool HookTimeControl();
// Speeds as the UI shows them: 1..GameSpeedCount(). 0 = unknown / no game.
int GameSpeedCount();
int GameSpeed();
bool IsPaused();  // false without a game
// Main thread, in game: what the speed buttons / the pause button do (single player: applied at
// once or by the next command run). False if not possible now.
bool RequestGameSpeed(int speed);
bool TogglePause();
// Policies the hooks apply (any thread may set them; main thread reads them):
//   lock 1..n: every speed change sets this speed instead (0 = off);
//   blockPause: the player's pause (mode 1: button, Space, console) is refused while running;
//   automatic pauses (event popups, mode 0) and the Esc menu still pause;
//   dateHidden: the top bar's date text is hidden;
//   timePanelHidden: the whole time panel (date, pause and speed buttons) is hidden.
void SetSpeedLock(int speed, bool blockPause);
void SetDateHidden(bool hidden);
void SetTimePanelHidden(bool hidden);
// Main thread: re-runs the live top bar's date update now (so a change shows while paused).
bool RefreshDateDisplay();
// A detour faulted (logged once); the hooks then do what the game does. The feature switches off.
bool TimeHooksFaulted();
// Game date in hours <-> year.month.day.hour (365-day years as the game counts, hour 1..24 as the
// top bar shows it). False on an invalid date or without the calendar.
bool DateToHours(int year, int month, int day, int hour, int* out);
bool HoursToDate(int hours, int* year, int* month, int* day, int* hour);
// Global flag with a value and an engine countdown in days (0 = none). Main/game thread.
bool SetGlobalFlagValue(int token, short value, short days);

// Fires the on_action like the engine fires on_startup: synced-RNG seed, events, random events
// and effect. countryTag > 0: ROOT = that country; 0: no scope. name: at most 15 characters.
// Returns false (and logs) on failure; an exception inside is contained.
bool FireOnAction(const char* name, int countryTag);
// An on_action's list by name (any length; looked up once, keep it), null if no script defines it.
void* OnActionListByName(const char* name);
bool HaveStateScopes();  // FROM can be a state
// Fires a list as the engine does: ROOT = rootTag's country; FROM = fromTag's country, else the
// state fromState, else none. Main thread, serial code. False (logged) on failure.
bool FireOnActionList(void* list, int rootTag, int fromTag, int fromState);
// Fires a list with ROOT = a unit leader, put into the scope by `setLeader(scope, leader, true)` (a
// scope setter of the game's, e.g. NavyLeaderScopeSetter()). Main thread or the game's serial code.
bool FireOnActionListLeader(void* list, void* setLeader, void* leader);

// --- Engine events (engine_on_actions; engine_events.cpp, NOTES.md Part Q) ---------------------
enum class EngineEventKind : int {
    Construction,       // a construction level finished: tag, state, province (province buildings), token = type
    Technology,         // a technology researched (level rose): tag, token = technology, level
    BattleStarted,      // per country in a new battle: tag, fromTag = the other side's first country, province
    BattleWon,          // per country of the winning side when a land battle ends: tag, fromTag, province
    BattleLost,         // per country of the losing side
    DivisionTrained,    // a trained division deployed: tag
    DivisionDestroyed,  // a division destroyed in battle: tag
    NavalBattleWon,     // per country of the winning side when a naval battle ends (admirals, else units): tag, fromTag
    NavalBattleLost,    // per leader country of the losing side
    ShipSunk,           // a ship sunk: tag = owner, fromTag = who sank it
    DecisionTaken,      // a decision taken: tag, name = the decision
    ProvinceCaptured,   // a province changed controller: tag = new, fromTag = old, province
    FocusCompleted,     // a national focus completed: tag, name = the focus id
    Count
};
struct EngineEvent {
    EngineEventKind kind = EngineEventKind::Count;
    int tag = 0;       // ROOT
    int fromTag = 0;   // FROM country (0: none)
    int state = 0;     // FROM state when fromTag is 0 (0: none)
    int province = 0;  // 0: none
    int token = 0;     // building type / technology name token
    int level = 0;
    char name[64] = {};  // decision name
};
void ResolveEngineEvents();  // after ResolveData (unit owner) and ResolveOnActions
bool HaveEngineEvent(EngineEventKind kind);
// Called on the main thread when an event is to fire (the plugin fires the on_action there).
using EngineEventSink_t = void (*)(const EngineEvent& ev);
// Queues the hooks of the resolved events. Recording starts with SetEngineEventsRunning(true).
bool HookEngineEvents(EngineEventSink_t sink);
void SetEngineEventsRunning(bool running);  // true while a game runs (after its entry)
// Calls fn with a CEventScope whose ROOT and THIS are the country (constructed with seed 0, not
// through the synced RNG: for UI conditions only, nothing that changes the game). False if the scope
// functions are unresolved or a fault was contained (then *result is unset).
bool WithCountryScope(int tag, bool (*fn)(const void* scope, void* ctx), void* ctx, bool* result);

}  // namespace Engine
