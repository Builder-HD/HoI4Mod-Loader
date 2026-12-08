// Shared declarations for hoi4_loader. See DEVELOPING.md / NOTES.md for the big picture.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <functional>
#include <string>

// Script contract version, exposed to script as global variable hoi4_loader_version. It goes up
// only when something script-visible that already existed changes or goes away (MODDING.md
// "Versions and compatibility"); new features are announced by their guard triggers instead.
// 1: presence detection. 2: per-feature flags, file/engine tiers.
// 3: set_strategic_region_name no longer accepts the `id` alias (only `region`).
#define LOADER_VERSION 3
// Release version of the DLL package (CHANGELOG.md). Independent of LOADER_VERSION.
#define LOADER_RELEASE "0.7.1-beta"

// ---------------------------------------------------------------------------
// main.cpp
// ---------------------------------------------------------------------------
void Log(const char* fmt, ...);
// <Documents>\Paradox Interactive\Hearts of Iron IV\<fileName> (where loader.log lives).
std::wstring LoaderOutputPath(const wchar_t* fileName);
// The game's user folder (<Documents>\Paradox Interactive\Hearts of Iron IV) and the game folder
// (where hoi4.exe is), without a trailing backslash; "" if unknown.
std::wstring UserFolder();
std::wstring GameFolder();

// ---------------------------------------------------------------------------
// hash.cpp
// ---------------------------------------------------------------------------
// SHA-256 of `exePath` as lowercase hex, using %LOCALAPPDATA%\hoi4_loader\hash_cache.ini
// (keyed on path, size and last-write time) to skip rehashing an unchanged file.
bool GetExeHash(const wchar_t* exePath, char hexOut[65]);
// True if `hash` is one of the values under [supported_hashes] in the ini. `label` receives
// the matching key (e.g. "1.19.3_checksum_patched"), `entries` the number of hashes checked.
bool IsHashSupported(const wchar_t* iniPath, const char* hash, wchar_t* label, size_t labelCch, int* entries);

// ---------------------------------------------------------------------------
// vfs.cpp: virtual file API (file tier)
// ---------------------------------------------------------------------------
// Produces the replacement content. Called exactly once: in VfsStart(), or on the first served
// read for lazy files.
using ContentGenerator = std::function<std::string()>;

// Serve generated content instead of any existing file whose path ends with `pathSuffix`
// (e.g. "common/scripted_triggers/foo.txt"; either slash, case-insensitive, matched on a path
// component boundary). Only read-only OPEN_EXISTING opens of files that really exist are
// redirected. Must be called before VfsStart(). `lazy`: generate the content on the first read
// that is served (so it can reflect state that only exists later, e.g. native registration)
// instead of at startup.
bool register_virtual_file(const wchar_t* pathSuffix, ContentGenerator generator, bool lazy = false);
// Patches existing files instead of replacing them: on the first read of each existing file whose
// path ends with `pathSuffix` (vanilla's and every mod's copy separately), `patcher` gets that
// file's bytes and returns the patched content, or an empty string to serve the original. Must be
// called before VfsStart(). Runs on the thread that opens the file, under a lock. Several features
// may patch the same file: their patchers run in registration order, each on the previous result.
using FilePatcher = std::string (*)(const std::string& original);
bool register_file_patch(const wchar_t* pathSuffix, FilePatcher patcher);
// Hides existing files from the game without touching them: for a file whose path ends with
// `pathSuffix` and for which `hide` returns true, read opens (OPEN_EXISTING, no write access) fail
// with ERROR_FILE_NOT_FOUND, GetFileAttributesW / GetFileAttributesExW report it missing (PhysFS's
// exists and stat) and directory listings (FindFirstFile(Ex)W / FindNextFileW) skip it. Writes and
// deletes pass through, so the file stays on disk and the game can still replace it. `hide` gets the full path and the file's bytes; it runs once per
// existing path (again after the game opened that path for writing), under a lock, and should log its
// decision. It must not open files itself. Must be called before VfsStart().
using HidePredicate = bool (*)(const std::wstring& path, const std::string& content);
bool register_hidden_file(const wchar_t* pathSuffix, HidePredicate hide);

// Generates every registered file once, writes them to %TEMP%\hoi4_loader and queues the
// CreateFileW/A hooks (applied by main.cpp). Requires MH_Initialize() to have succeeded.
bool VfsStart();

// ---------------------------------------------------------------------------
// main.cpp: hooks
// ---------------------------------------------------------------------------
// Creates a MinHook hook and queues it for enabling; main.cpp applies all queued hooks at once
// after the features and the VFS are set up. Logs failures.
bool HookQueue(void* target, void* detour, void** original, const char* name);
// Takes a queued hook out again; only during init, before the queue is applied.
void HookUnqueue(void* target);

// ---------------------------------------------------------------------------
// sigscan.cpp
// ---------------------------------------------------------------------------
// Finds `pattern` ("48 8B ?? ..." hex bytes, ?? = wildcard) in hoi4.exe's .text section.
// Returns the address only if there is exactly one match; logs and returns nullptr otherwise.
uint8_t* SigFindUnique(const char* name, const char* pattern);
// True if `pattern` matches at `p` (inside .text). For code reached through RTTI vtables: a
// known address whose bytes must still look as analysed.
bool SigMatchAt(const uint8_t* p, const char* pattern);
// The first match of `pattern` in [start, start + len) (clipped to .text), or nullptr. For code
// shapes inside a function reached through RTTI whose exact offset may move between builds.
// Recorded for the signature report like SigMatchAt.
uint8_t* SigFindIn(const uint8_t* start, size_t len, const char* pattern);
// Follows a rel32 call/jmp: `insn` points at the E8/E9 opcode.
uint8_t* SigFollowRel32(uint8_t* insn);
// Target of a RIP-relative operand: rel32 at insn+relOffset, instruction length insnLen.
uint8_t* SigRipTarget(uint8_t* insn, size_t relOffset, size_t insnLen);
// The single `lea r64,[rip+x]` in .text that references the unique NUL-terminated string
// `text` in .rdata. Logs and returns nullptr unless both are unique.
uint8_t* AnchorFindLea(const char* name, const char* text);
// A section of hoi4.exe's in-memory image (".text", ".rdata", ".data").
bool ImageSection(const char* name, uint8_t** begin, size_t* size);
// "hoi4.exe+0x1234" style description of an address, for logs.
std::string SigDescribe(const void* p);
// "<module>+0x1234" for any address (crash reports).
std::string DescribeAddress(const void* p);
// Read-only counts for the signature report: matches of `pattern` in .text (-1 if it cannot be
// scanned); for an anchor, its string's occurrences in .rdata (*strHits) and, if that is 1, the
// lea references to it.
int SigCount(const char* pattern);
int AnchorCount(const char* text, int* strHits);
// While on, SigMatchAt records per pattern whether it matched wherever it was checked.
void SigRecordShapes(bool on);
// 1 matched, 0 checked but never matched, -1 not checked since the last SigRecordShapes(true).
int SigShapeResult(const char* pattern);

// ---------------------------------------------------------------------------
// sigreport.cpp: read-only signature report (unlisted builds, [diagnostics] signature_scan)
// ---------------------------------------------------------------------------
// Begin: counts every SIG and ANCHOR of signatures.h and logs the result; starts recording code
// shapes. Resolve: runs Engine::Resolve with faults contained (for builds the engine tier does
// not run on). End: logs the code shapes and, for an unlisted build, what to send in a report.
void SigReportBegin(bool unlisted);
bool SigReportResolve();
void SigReportEnd(bool unlisted);

// ---------------------------------------------------------------------------
// features.cpp
// ---------------------------------------------------------------------------
// File tier: only uses the virtual file API; runs on any hoi4.exe.
// Engine tier: hooks or patches code inside hoi4.exe; runs only on a supported hash.
enum class Tier { File, Engine };

// Decides which features run (engine tier only if `engineAllowed`; any feature can be turned
// off with `<name> = 0` under [features] in the ini), initialises them and registers the core
// detection files. Must run before VfsStart().
void FeaturesInit(bool engineAllowed, const wchar_t* iniPath);
// Comma-separated feature names in the given tier, for logs.
std::string FeatureNames(Tier tier);

bool FeatureActive(const char* name);
// Runtime failure after init (e.g. a self-check once the game exists): marks the feature
// inactive and clears its script flag.
void FeatureDeactivate(const char* name, const char* reason);

// Plugin entry points (one file each). Return false to stay inactive; must leave the game
// unmodified in that case.
bool EngineProbeInit();
bool LifecycleFeatureInit();  // features.cpp -> lifecycle.cpp
bool RegionNamesInit();       // plugin_region_names.cpp
bool GameLoadedInit();        // plugin_game_loaded.cpp
bool RegionControlInit();     // plugin_region_control.cpp
bool MilitaryCountsInit();    // plugin_military_counts.cpp
bool ArmyConditionInit();     // plugin_army_condition.cpp
bool ProductionDataInit();    // plugin_production_data.cpp
bool RegionScopeInit();       // plugin_region_scope.cpp
bool CreateArmyInit();        // plugin_create_army.cpp
bool AddToArmyInit();         // plugin_create_army.cpp
bool RailwaysInit();          // plugin_railways.cpp
bool RailwayQueueInit();      // plugin_railways.cpp
bool TimeControlInit();       // plugin_time_control.cpp
bool ProvinceBuildingRemovalInit();  // plugin_province_buildings.cpp
bool AirScenariosInit();      // plugin_air_scenarios.cpp
bool EquipmentDesignersInit();  // plugin_equipment_designers.cpp
bool ProductionTabsInit();      // plugin_production_tabs.cpp
bool ProvinceTerrainInit();     // plugin_province_terrain.cpp
bool EngineOnActionsInit();     // plugin_engine_on_actions.cpp
bool MapAdjacencyInit();        // plugin_map_adjacency.cpp
bool EquipmentConversionInit();  // plugin_equipment_conversion.cpp
bool AttentionAreaInit();        // plugin_attention_area.cpp
bool GlobeInit();                // plugin_globe.cpp
bool LargeMapInit();             // plugin_large_map.cpp
bool ProvinceLimitInit();        // plugin_province_limit.cpp
bool CameraRangeInit();          // plugin_camera_range.cpp
bool MapDistanceInit();          // plugin_map_distance.cpp
// map_distance's counters for [diagnostics] game_speed: calls and table slots filled since the last call.
void MapDistanceCount(bool on);
void MapDistanceStats(long long* calls, long long* fills);
bool NearestBuildingsInit();     // plugin_nearest_buildings.cpp
// [diagnostics] nearest_check: every update also builds in full and compares. Stats for game_speed.
void NearestBuildingsSetCheck(bool on);
void NearestBuildingsStats(char* buf, size_t size);
bool TheatreQueriesInit();       // plugin_theatre_queries.cpp
void TheatreQueriesSetCheck(bool on);
void TheatreQueriesStats(char* buf, size_t size);
bool AiStateResourcesInit();     // plugin_ai_state_resources.cpp
void AiStateResourcesSetCheck(bool on);
void AiStateResourcesStats(char* buf, size_t size);
bool TicksPerFrameInit();      // plugin_ticks_per_frame.cpp
void TicksPerFrameReadConfig(const wchar_t* iniPath);
void TicksPerFrameStats(char* buf, size_t size);
bool SupplyInactiveInit();       // plugin_supply_inactive.cpp
void SupplyInactiveStats(char* buf, size_t size);
// perf_diagnostics.cpp: [diagnostics] call_counts, distance_pairs and supply_sizes, reported with game_speed.
bool PerfDiagnosticsInit(const wchar_t* iniPath);
void PerfDiagnosticsDay();
void PerfDiagnosticsRestart();
void PerfDiagnosticsReport(int days);
bool ShipDomainsInit();          // plugin_ship_domains.cpp
bool TerrainSpeedInit();         // plugin_terrain_speed.cpp
bool SpiritViewsInit();          // plugin_spirit_views.cpp
