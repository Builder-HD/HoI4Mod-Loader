# Developing hoi4_loader

Building, extending and releasing the loader. Players: [README.md](README.md). Mod authors:
[MODDING.md](MODDING.md). Reverse-engineering findings and what may break on game updates:
[NOTES.md](NOTES.md). Release history: [CHANGELOG.md](CHANGELOG.md).

## Build

Requirements: Visual Studio 2022 with **Desktop development with C++** (MSVC, MASM, CMake), plus
internet access on first configure (MinHook v1.3.3 is fetched from GitHub).

From a "x64 Native Tools Command Prompt for VS 2022":

```
cd <this repository>
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Output: `build\Release\version.dll` and `build\Release\loader_config.ini`. Add
`-DHOI4_LOADER_BUILD_TESTS=OFF` to skip the smoke-test executables.

Or in Visual Studio: **File > Open > Folder...**, pick this folder, choose `x64-Release`, then
**Build > Build All**.

## Install a development build

1. Quit HOI4. Copy `version.dll` and `loader_config.ini` into
   `C:\Program Files (x86)\Steam\steamapps\common\Hearts of Iron IV\`
   (or `cmake --install build --config Release --prefix "C:\Program Files (x86)\Steam\steamapps\common\Hearts of Iron IV"`).
2. Copy the test mod into `<Documents>\Paradox Interactive\Hearts of Iron IV\mod\` (with
   OneDrive often `C:\Users\<you>\OneDrive\Documents\...`):
   - `mod\hoi4_loader_test.mod` -> `...\mod\hoi4_loader_test.mod` (the launcher may rewrite its `path`)
   - `mod\hoi4_loader_test\`    -> `...\mod\hoi4_loader_test\`
3. Enable **HOI4 Loader Test** in the launcher playset.

## Layout

```
CMakeLists.txt                DLL + smoke-test executables (MinHook fetched at configure time)
loader_config.ini             supported hoi4.exe SHA-256 hashes (gates the engine tier)
src/main.cpp                  DllMain, version.dll forwarding, logging, startup sequence
src/hash.cpp                  SHA-256 of hoi4.exe, hash cache, supported-hash lookup
src/vfs.cpp                   virtual file API + CreateFileW/A hooks
src/sigscan.cpp               signature scanner over hoi4.exe .text
src/sigreport.cpp             read-only signature report (unlisted builds, signature_scan)
src/signatures.h              all engine-tier byte signatures
src/features.cpp              feature registry, tier gating, core detection files
src/plugin_engine_probe.cpp   engine_probe feature
src/plugin_region_names.cpp   region_names feature (flags, GetNameKey hook, native commands)
src/plugin_game_loaded.cpp    game_loaded feature (fires on_game_loaded after a save is loaded)
src/plugin_region_control.cpp, plugin_military_counts.cpp, plugin_army_condition.cpp,
src/plugin_production_data.cpp   data trigger features (numeric triggers)
src/plugin_region_scope.cpp   region_scope feature (strategic region scope blocks, iterators)
src/plugin_create_army.cpp    create_army and add_to_army features (armies under a chosen general)
src/plugin_air_scenarios.cpp  air_scenarios feature (mods' definition files, picking a scenario)
src/air_scenarios.cpp         air_scenarios without engine access: parser, mod list, matching (tested)
src/engine_air.cpp            engine access for air_scenarios (templates, the game's loader, scenario start)
src/plugin_equipment_designers.cpp  equipment_designers feature (definitions, tank window title, roles, slot windows)
src/equipment_designers.cpp   equipment_designers without engine access: definition parser, merging (tested)
src/engine_designers.cpp      engine access for equipment_designers (can-open hook, window open and refresh)
src/plugin_production_tabs.cpp  production_tabs feature (definitions, which tab lists which archetype)
src/production_tabs.cpp       production_tabs without engine access: definition parser, merging (tested)
src/engine_production_tabs.cpp  engine access for production_tabs (tab lists, button states, new tab buttons)
src/plugin_province_terrain.cpp  province_terrain feature (effects, triggers, hoi4_ptr flags, game entry)
src/engine_terrain.cpp        engine access for province_terrain (categories, masks, battles, supply)
src/plugin_engine_on_actions.cpp  engine_on_actions feature (on_action names, data commands)
src/engine_events.cpp         engine access for engine_on_actions (event hooks, marked passes, firing order)
src/plugin_map_adjacency.cpp  map_adjacency feature (border and state effects, trigger, hoi4_adj/hoi4_imp flags, game entry)
src/engine_adjacency.cpp      engine access for map_adjacency (neighbour entries' border type, state impassable flag)
src/script_tree.cpp           the Paradox script reader shared by the definition parsers
src/plugin_time_control.cpp   time_control feature (speed lock, pause block, hidden date; saved as flags)
src/engine_data.cpp           engine access for the data triggers (read-only game state)
src/engine_scope.cpp          engine access for scope blocks (vanilla iterator templates, child scopes)
src/engine_army.cpp           engine access for armies (create army, set leader, characters)
src/plugin_railways.cpp       railways and railway_queue features (downgrade_railway, queue_railway_dismantle)
src/engine_railway.cpp        engine access for railways (levels on both ends, supply refresh)
src/engine_time.cpp           engine access for time_control (game speed, pause, top bar date) and its hooks
src/plugin_province_buildings.cpp  province_building_removal feature (removal cross, deferred click)
src/engine_province_buildings.cpp  engine access for it (state view item hooks, button binding, removal)
src/gui_patch.cpp             the countrystateview.gui patch that adds the cross (pure text, tested)
src/plugin_equipment_conversion.cpp  equipment_conversion feature (opt-in tools: generations, cost, role mode)
src/engine_data.cpp           engine access for the data triggers (read-only game state)
src/engine_scope.cpp          engine access for scope blocks (vanilla iterator templates, child scopes)
src/engine_army.cpp           engine access for armies (create army, set leader, characters)
src/engine_conversion.cpp     engine access for equipment conversion (convert-from lists, generations)
src/plugin_attention_area.cpp attention_area feature (outlines on the map, camera focus, the area selector)
src/engine_attention.cpp      engine access for it (outlines, stripe texture, camera) and its hooks
src/plugin_globe.cpp          globe feature (the map as a planet: settings, set_globe_view, per-frame bend, picking)
src/globe.cpp                 its pure part: the settings file, the bend and its inverse, the map shader patch
src/globe_d3d.cpp             its shader constants: the loader's constant buffer on the game's DX11 device
src/engine_globe.cpp          engine access for it (map camera, engine cameras, visible area) and its hooks
src/area_select.h, .cpp       the area block (ids, state = this, owner/controller/coastal, random_provinces) and selection
src/engine_province_data.cpp  province data for selection (ids, rects, coastal, controller, state owner)
src/native_script.h, .cpp     native effect/trigger API: schemas, registration, parsing, docs
src/native_script_engine.cpp  native API engine binding (vtable clones, registries, Scope)
src/native_scope_engine.cpp   native API engine binding of scope blocks and iterators
src/native_binding.h          binding internals shared by the two binding files
src/engine.cpp, engine.h      engine access: all hoi4.exe functions/data the features use
src/lifecycle.cpp, .h         lexer-ready / game-entered callbacks, main-thread queue (lifecycle feature)
src/proxy.asm, version.def    version.dll export stubs
src/sha256.h                  self-contained SHA-256
tools/check_signatures.py     check src/signatures.h against hoi4.exe copies
tools/check_code_shapes.py    check the CODE shapes at their RTTI-found addresses on hoi4.exe copies
tools/make_stubs.py           write (or --check) stubs/ from the feature list
tools/make_release.py         build release/hoi4_loader-v<version>.zip and its SHA256SUMS
tests/                        out-of-game smoke test (stand-in hoi4.exe)
mod/                          companion test mod (the conversion opt-in mod is its own repository)
stubs/                        stub pack for mod authors (MODDING.md "Stub pack")
README.md                     players: install, uninstall, game patches, reporting problems
MODDING.md                    mod authors: guards, stubs, every script command
DEVELOPING.md                 this file
CHANGELOG.md                  release history
NOTES.md                      reverse-engineering findings and test results
PLAYERS.md                    pointer to README.md (0.5.0-beta shipped it as the player guide)
.github/ISSUE_TEMPLATE/       issue forms: bug report, question or request
```

## Configuration

`loader_config.ini` (next to `version.dll`):

```
[supported_hashes]
1.19.3_vanilla = 7dc947be34970da1e1c787bcddbe7f62b610ff258aebf8f06aa8b348f3a031d5
1.19.3_checksum_patched = 2d939e60d31aa15aeb70a9f6d4abd88b568b2f657990f0eeb9020e04f55221f8
1.19.4.2_vanilla = bccc62909b6a1ec2c1d5a46ef18608e4d0c7cdc89ad341b7402a23c40f7a8037
1.19.5_vanilla = 709f916afbebcfe64a26678702691aeb40945d206074c2a80de8e9d601fce148
1.20_vanilla = 1beb2a38fe2d747e5b7adb9b9648e350b0b851845dd228ffb87d2d2ac1b63a9f
1.20.1_vanilla = b6eac19f0ebf966a2bf2025c0fd1baa187468e4078ad15bcfbb712a26f65e432
1.20.2.1_checksum_patched = 1f8da1cc121c7c6b8fcd3655ede940f34b6394c701343475aa0825935b368962
```

The label is free text and is printed in `loader.log` when it matches. Before adding a new build,
run `python tools/check_signatures.py <copy of hoi4.exe>`: every signature must report exactly one
match. Also run `python tools/check_code_shapes.py <copy of hoi4.exe>`: every code shape the
numeric triggers rely on must report ok. Give both tools every listed build's copy at once, so a
fix for the new build is checked against the old ones too. Where the code differs and no single
pattern with wildcards covers every build, a pattern may list alternatives, `"A | B"`: the
matches of all alternatives together must be exactly one, and each alternative must keep the
offsets the code reads from the match (`src/sigscan.cpp`; `province_limit_sites.py` writes plain
patterns, so keep such a line when regenerating).

`[features]` switches single features off, e.g. `region_names = 0` (MODDING.md "Features").

Optional diagnostics:

```
[diagnostics]
trigger_timing = 1   ; time numeric triggers, scope blocks and iterators; loader.log summary every 10 in-game days
production_lines = 1 ; log the player's production lines on game entry
signature_scan = 1   ; write the signature report (below) on a listed build too
```

### Unknown game builds

On a hoi4.exe whose hash is not listed, the engine tier stays off and the loader writes a
**signature report** to `loader.log`. It only reads hoi4.exe's code; nothing is hooked or
patched.
- **Signatures and anchors:** `Signature report: N/<total> signatures and anchors match exactly
  once`, then one `FAILS` line per signature or anchor that does not, with its match count.
- **Code shapes:** the resolver runs with faults contained (an exception is logged, never
  raised), and `Signature report: N/<total> code shapes match where the resolver checks them`
  follows.
  - `FAILS` means the code was found but looks different.
  - `NOT CHECKED` means the code it belongs to was not found, usually because a signature or
    RTTI class before it failed.
- **What to send:** the log ends with the list: `loader.log`, `logs\error.log` and the game
  version from the main menu. The `my_build = <sha256>` line above it identifies the exe.
- **All matching** (N equal to the total in both lines) is necessary for listing a build, not sufficient. Offsets
  read out of the code can still differ, so a build is listed only after the in-game checks.
- `[diagnostics] signature_scan = 1` writes the same report on a listed build, for comparison.

### Hash cache

Hashing hoi4.exe (55 MB) takes about 140 ms. The result is cached in
`%LOCALAPPDATA%\hoi4_loader\hash_cache.ini`, keyed on the exe path, size and last-write time, so
an unchanged exe is not rehashed. `loader.log` says whether the cache was used, or why not.
Delete the file to force a rehash. The cache is a speed-up, not a security boundary.

## Logs and files

- `<Documents>\Paradox Interactive\Hearts of Iron IV\loader.log`: rewritten on every launch. If
  another hoi4.exe holds it open, the loader writes `loader.<pid>.log` instead. The environment
  variable `HOI4_LOADER_USER_DIR` replaces that folder (log, generated docs, `dlc_load.json`), but
  only in the smoke test's stand-in executables: they export `hoi4_loader_smoke_standin`
  (`tests/smoke.cpp`), and the loader ignores the variable in any exe without that export, the game
  included.
- `%TEMP%\hoi4_loader\`: generated virtual files (safe to delete).
- `%LOCALAPPDATA%\hoi4_loader\hash_cache.ini`: hash cache (safe to delete).

## Writing a native effect or trigger (for plugin authors)

Declare commands in your feature's init (see `src/plugin_region_names.cpp`); the API in
`src/native_script.h` handles parsing, registration, errors and docs:

```cpp
static void ExecSet(const Args& a, const Scope& s) { DoSomething(a.i(0), a.key(1)); }
static bool EvalHas(const Args& a, const Scope& s) { return g_table[a.i(0)].load() != nullptr; }

bool MyFeatureInit() {
    register_native_effect({"set_my_thing", "Help text shown in loader_script_docs.md.", Form::Block,
                            {{"region", ParamType::Int, true}, {"name", ParamType::Key, true}},
                            ScopeMask::Any, &ExecSet, /*tooltip*/ nullptr},
                           "my_feature");
    register_native_trigger({"has_my_thing", "Help text.", Form::Block, {{"region", ParamType::Int, true}},
                             ScopeMask::Country, &EvalHas, /*tooltip*/ nullptr},
                            "my_feature");
    return true;
}
```

- **Forms:**
  - `Form::Value` (`name = <value>`) takes exactly one required parameter.
  - `Form::Block` (`name = { key = value ... }`) takes named parameters.
  - Types: `Int`, `Bool` (`yes`/`no`), `Key` (one word, up to 255 characters), `Country` (a tag
    or THIS/ROOT/FROM/PREV, resolved per use), `Choice` (one of `ParamSpec::choices`, e.g.
    `"any|own|enemy"`; `Args::i` is the index), `Token` (a key interned at parse time;
    `Args::i` is the engine token, for lookups without allocation) and `Text` (free text, quoted
    in script if it has spaces, up to 255 bytes, no braces or control characters; e.g. army
    names).
  - `ParamSpec::fromScope` (`StrategicRegion`, `State`, `Country`, `RootCountry`): the parameter
    may be left out and then comes from the scope. Such a parameter is not `required`. Missing
    in the scope: effects do nothing, triggers are false (see MODDING.md, "Parameters from scope").
    `Args::fromScope(i)` tells whether the value came from the scope, e.g. for a tooltip that
    leaves out what the scope's header already names.
  - Unknown keys, type errors and missing required parameters are reported by the engine (with
    file and line) and logged once per command; that use then does nothing.
- **Numeric triggers:** `register_native_numeric_trigger` with
  `bool value(const Args&, const Scope&, int64_t* out)`.
  - **Kind:** `Count` (a whole number) or `Ratio` (fixed point, 100000 = 1.0).
  - **Comparisons:** the engine's own numeric trigger classes do the operators and variables.
    `name > x` works when every parameter can come from scope; otherwise
    `name = { ... <compareKey> > x }`.
  - **Game variables:** with every parameter from scope and country or state among the scopes,
    the trigger is also a game variable.
  - **Missing value:** return false when the value does not exist; the trigger is then false.
  - **`subject`:** optional, the start of the tooltip line. A parameter whose scope default the
    scope lacks arrives absent (`Args::has`): leave it out. If the subject reads the scope itself
    and finds nothing, call `out.markScopeMissing()`. Either way the line shows no current value.
- **Scope blocks and iterators:** `register_native_scope_block` (a block whose other keys run in
  the scope a `target` callback picks, e.g. `strategic_region`) and `register_native_iterator`
  (any / every / random over every object of a scope type, cloned from the game's state
  iterators). Only strategic region scopes are supported; see `src/plugin_region_scope.cpp`.
- **Effect blocks:** `register_native_effect_block` declares an effect whose children run in the
  current scope at the moment its execute callback calls `children.run()`, so a feature can act
  before and after them (`create_army` compares the country's divisions around the
  `create_unit` children; see `src/plugin_create_army.cpp`).
  - Only the effects listed in `children` may appear inside. Each must exist in the game, or the
    block is refused at engine registration. Any other key is the engine's "Unexpected token" and
    makes that use do nothing.
  - `run()` returns false if the children crashed (contained, logged once).
  - Tooltip: the `tooltip` callback's line, then the children's lines one level deeper. The
    callback can call `out.hideChildren()` to leave them out when the block will not run them
    (`create_army` does when the general is refused). An invalid use (parse error) shows nothing,
    its children included, since nothing runs.
- **When:** register from the feature's init only. Engine registration happens at lexer-ready,
  before any script is parsed; later calls are refused. The feature needs the engine tier and
  the `lifecycle` feature.
- **Name conflicts:** a name the game already has, or one the loader already registered, is
  refused, so vanilla commands are never replaced. One refused command makes
  `hoi4_loader_feature_<feature>` say `no`.
- **Callbacks:**
  - every callback runs under SEH; a crash is logged once, after which effects do nothing and
    triggers return false;
  - `Scope` offers read-only `stateId()`, `countryTag()`, `strategicRegionId()`, `types()` and
    `root()`/`from()`/`prev()`;
  - scopes are checked by the engine against the declared `ScopeMask`.
- **Tooltips:**
  - effects without a tooltip callback show no line;
  - triggers without one show `name: param=value ...`;
  - tooltip text is plain UTF-8 (colour codes allowed, no `{`);
  - **translatable text:** declare `LocText{key, english}` (placeholders as in the game:
    `$NAME$`, `$NAME|Y$`) and build the line with `native_localize(text, {{"NAME", value}})`.
    It uses the mod's localisation of `key` when one is loaded (the game fills the placeholders
    and formats them), else the English text. List the texts in `NativeEffect::texts` so
    `loader_script_docs.md` names the keys. `native_localize_key(key)` localises a plain key
    (for example a name key written in script).
- **Trigger performance:** `evaluate` (and a numeric `value`) runs for AI and UI, often,
  possibly on several threads at once.
  - It **may read game state**: all game-state writes are serial on the main thread, and
    vanilla's own triggers read the same data from AI worker threads (NOTES.md, "Threading
    model").
  - **No writes, no caching across calls, no locks, no allocation, no logging.** One
    flag-guarded line is fine.
  - Call only engine getters that just read: no function that needs the main thread (synced
    RNG, tick code), allocates or logs on its normal path. NOTES.md Part E lists the safe ones.
  - Validate ids before calling a getter, because several vanilla getters log on bad input.
  - Keep loops bounded by the data.
- **Determinism (multiplayer):** `execute` and `evaluate` may only read and write game state: no
  randomness, no wall-clock time, no file I/O, nothing thread-dependent. Every client runs the
  same script and must get the same result, or multiplayer desyncs. Display-only state, such as
  `region_names`' name table, must be derived from game state (its flags).

## Threads and hooks (for plugin authors)

The details are in NOTES.md, "Threading model".

**How the game uses threads:**
- **Main thread:** HOI4 changes game state only here, in serial code. That covers the tick
  (hourly, daily, weekly, monthly), on_actions, events, decisions and every flag change.
- **TBB worker threads:** the tick runs some sections in parallel on them, for example states,
  regions, diplomacy and parts of the country update. The main thread waits until they finish.
- **Other threads:** loading and audio.
- **No locks:** game state has none. Flags, for example, are a plain array that is reallocated
  when it grows.

**Rules:**
- **Assume a hook can run on any thread.** A hook into an engine function may run on a worker
  thread, a loading thread, or on the main thread in the middle of a tick: during long ticks the
  game draws frames between countries.
- **Don't read game state in a hook:** no flags, no countries, no lists you would iterate.
  Record what you saw (an atomic flag or counter) and return.
- **Do the work on the main thread.** Defer it with `lifecycle.h`:
  - `OnMainThreadFrame(fn)`: register at init. It runs at the start of every frame, at a safe
    point where no tick, parallel section or nested frame is running (main menu included). Keep
    it cheap: check your flag and return.
  - `RunOnMainThread(fn, ctx)`: runs `fn(ctx)` once at the next safe point. Callable from any
    thread.
  - `IsMainThread()`: true only on the main thread, and only once the first frame has run.
  - If `MainThreadQueueAvailable()` is false (the frame hook's signature was not found), none of
    this runs. A feature that depends on it must then stay off.
- **Callbacks that run on the main thread:** game-entered callbacks run there, outside the tick,
  so they may read and write game state. So do native effects.
- **Per-game decisions:** `OnGameEntering(fn)` runs right before every new game start or save
  load is entered, before the game's own entry (and its `on_startup`). Drop anything decided for
  the previous game there, e.g. "this session is single player"; `OnGameEntered` decides it anew.
- **Native triggers can be evaluated on any thread,** but unlike hooks they may *read* game state:
  they run where vanilla triggers run, never while game state is being written. They must not
  write, cache or allocate ("Trigger performance" above).
- **Example:** `region_names` does exactly this. Its flag hooks only set dirty bits; the rescan
  runs from `OnMainThreadFrame`.
- **Global hooks (shared engine functions):** `railway_queue` hooks two functions the whole UI
  uses, so every plugin's text goes through them:
  - `Localize` (localisation lookup): swaps `RAILWAY_UPGRADE_TOOLTIP` for the dismantle key only
    while a thread-local flag is set (the railway queue entry's tooltip is being built); otherwise
    one compare and a pass-through.
  - `SetText` (a text element's text): prefixes a marker only for the one title element recorded
    by the railway queue entry's update (thread-local); otherwise one pointer compare.

  Another plugin that hooks either one chains through these. Keep any check you add there just
  as cheap.
- **File patches run inside the global `CreateFileW`/`CreateFileA` hooks** (the virtual file API
  has always hooked them). A `register_file_patch` patcher runs on whichever thread first opens a
  matching file, under the VFS lock, once per original file; every other open costs a suffix
  compare. Keep patchers pure text work: no game state, no engine calls, no logging loops.
  `province_building_removal`'s patcher (`gui_patch.cpp`) is one, and it is covered by
  `gui_patch_test`.
- **Patched copies are cached for the session.** Each original file is patched on its first open
  and the copy in `%TEMP%\hoi4_loader` is served from then on. A modder who edits that file (for
  example `countrystateview.gui`) and reloads the interface in game keeps getting the first patched
  version; restart the game to see the edit. ANSI paths (`CreateFileA`) are converted with the
  ANSI code page before the file is read.

### Global hooks

Hooks on engine functions that the whole game calls, not just one class. Each detour calls the
original unchanged while no policy is set; a fault in the loader's part is caught (SEH), logged
once, and from then on the hooks do what the game does and the feature switches itself off.

| Feature | Function hooked | Called by | What the loader changes |
|---|---|---|---|
| `time_control` | `CGameState::SetGameSpeed(speed)` (0x140203f10 in 1.19.4.2) | the set / increase / decrease speed commands, main thread (the game asserts it) | while `force_game_speed` runs: any value becomes the locked speed; otherwise one atomic load |
| `time_control` | `CInGameIdler::TogglePause(mode)` (vtable slot read from the console command; 0x140e4e0b0) | the pause button and Space (mode 1), the console, `CAutomaticPause` (mode 0); main thread | while the lock blocks pausing: a mode-1 call that would pause returns without doing anything; mode 0 and unpausing pass |
| `time_control` | `CTopBar::UpdateDate()` (0x14192f460) | the top bar's game state listener on a date change, its setup | after the original: hides or shows the `DateText` widget, and the whole `time_control_window` (found by name through the top bar's root window), with the engine's own hide/show calls (UI, main thread) |
| `time_control` | `CTopBar` scalar deleting destructor (RTTI vtable slot 0) | the top bar's end | forgets the top bar pointer before the original runs |
| `equipment_conversion` | `BuildConvertFromList(type, database)` (0x140cf2490 in 1.19.4.2) | equipment database load, once per equipment type, before any game | nothing: after the original it records the type's earlier generations (read only) |
| `equipment_conversion` | `CanConvert(target design, source design)` (0x140c2cb00) | production line source rebuild, naval refits, production UI; any thread | refuses a pair the loader added while its flag is gone or naval is not allowed, and other roles during a "same role only" rebuild; otherwise passes |
| `equipment_conversion` | `ConversionCost(source, out, target, organisation, breakdown)` (0x140c29eb0) | production lines, conversion tooltips, AI production planning; any thread | with `hoi4_loader_conversion_generations` set: scales the IC of a pair two or more generations apart by the factor |
| `equipment_conversion` | `RebuildSources(line, tag)` (0x1419c2c30) | a production line's update (its vtable) | with `hoi4_loader_conversion_role_mode` and the type in "same role only": marks the rebuild (thread-local) for `CanConvert` and stores the designs left out for the tooltip |
| `equipment_conversion` | `CProductionLineMilitaryItem` convert click (0x141de8e30) | the production view, main thread | with the role-mode flag: Shift+click (single player) toggles the mode at the next safe point instead of the game's click |
| `equipment_conversion` | the convert button's tooltip (0x1419c2fd0) | the production view, main thread | with the role-mode flag: appends the mode line and the left-out designs (the game's own `std::string::append`) |
| `attention_area` | `CMapSecondaryMask` paint (0x141a6ecb0) | the gradient border update, throttled (main thread) | before the original: writes the areas' fill colours (and shader ids) into the stripe texture's colour per province; after an area change, gives back the game's colours and repaints everything |
| `attention_area` | the outline owner's `SetHoveredProvince` (0x140bbff00) | the construction queue and map hover, main thread | with railway_queue's hover mark: drops the hovered railway line's end provinces, so the game's hovered-item mark does not cover the loader's outline |
| `attention_area` | `CInGameIdler` centre-on-province (vtable slot after the id lookup, 0x140e3494b tail) | right-click on queue entries, goto_state | with the hover mark: a right-click on the hovered railway line fits the whole line instead (next frame) |
| `attention_area` | the map renderer's outline colour table build (0x14130b730) | once, in the map graphics setup | after the original: colour 14 white, 32 extra slots appended for the areas' line colours |
| `globe` | the map camera's visible-area update (0x1412f3c90 in 1.20) | the map camera's per-frame update, main thread (also the main menu's camera) | after the original, only for the in-game camera while the globe is wanted: publishes the bend for the shaders, opens the three engine cameras' frustum planes, widens the visible area, keeps the camera over the map (whole map widths); otherwise publishes "flat" |
| `globe` | the engine camera's screen-to-ray (0x142358dc0) | map picking (hover, clicks, objects), edge panning, zoom to the cursor; any engine camera | only for the in-game map camera's three cameras while bent: aims the ray from the camera at the flat map point the cursor sees on the planet (the wrap copies' rays shifted by a map width); past the rim: the map camera's own calls (by return address) get the rim point, picking gets a point far off the map |
| `globe` | the map camera's north/south edge clamp (0x1412f4550) | the camera's per-frame update | while bent: skipped (the eye passes unchanged), so the poles can be reached |
| `globe` | `d3d11.dll!D3D11CreateDevice`, then the immediate context's `VSSetShader` (vtable slot 11) | the game's device creation; every vertex shader the game sets | creates the loader's constant buffer (b13) and the mod's background image (t20, WIC) on the device; after each `VSSetShader` binds them to the vertex and pixel stages (the constants refreshed when they changed) |

The loader's own speed request, unpause and date refresh run from `OnMainThreadFrame`, outside
the tick. Each hook logs once which thread it runs on (`time_control: ... runs on thread`), the
evidence that the UI parts stay on the main thread.

The conversion lists themselves change only while a mod sets `hoi4_loader_conversion_generations`.
The loader's entries are written into each list's buffer beyond the count during the database load;
at runtime only the count changes (no buffer is allocated or freed after load), on game entry and,
in single player, from `OnMainThreadFrame`. In multiplayer the flags count at game entry only, the
same point on every machine. The hooks read equipment type data (fixed after load),
the loader's own tables (SRW locks) and atomics; the flags are read on the main thread. Nothing
touches graphics.

## Smoke test (no game needed)

```
cmake --build build --config Release
sh tests/run_smoke.sh build        # from Git Bash
```

It first runs `native_script_test`: the native script API core with a fake engine. Its last line
gives the number of checks. It covers:
- schema validation;
- duplicate, vanilla-name and late registrations;
- feature completeness;
- int, bool and key parsing and their errors;
- missing parameters;
- crash containment;
- generic tooltips;
- the exact docs file content;
- scope defaults, country, choice and token parameters, and numeric triggers;
- scope blocks and iterators;
- effect blocks (allowed children, before/after execution, crashes);
- free text parameters;
- translatable tooltip texts.

Then `gui_patch_test`: the countrystateview.gui patch on hand-written GUI snippets (where the
button goes, files left alone, comments, CRLF). Given file paths as arguments it also patches real
files, e.g. the game's `interface\countrystateview.gui`.

Then `shader_patterns_test`: the shader pattern stitching (NOTES.md M11) on vanilla-shaped
snippets, and the mod shaders' compile check (M15) with the system's `d3dcompiler_47.dll`: the
built-ins and the test mod's shaders pass, a broken shader, a fill using `BORDER_TILE` and a helper
name clash between a fill and a line fail. Given the game's `gfx\FX` folder as argument it also
patches the real `standardfuncsgfx.fxh` and `border.shader`. As a developer aid,
`shader_patterns_test --splice <fill|outline> <cached .scache> <pattern.hlsl> <name> <out.hlsl>`
applies a pattern to one of the game's cached, fully assembled shader sources
(`Documents\Paradox Interactive\Hearts of Iron IV\shadercache\dx11_win32\ps_5_0`), so it can be
compiled with the Windows SDK's `fxc /T ps_5_0 /E main` before trying it in game.

Next come repository checks:
- the test mod's stub clears every feature flag;
- MODDING.md's feature and stub tables list every feature, and the stub pack matches
  `src/features.cpp`;
- README.md has the disclaimer, and PLAYERS.md only points to README.md;
- no executables, debug files or analysis projects are tracked in git.

Then it runs two stand-in `hoi4.exe` builds through nine scenarios:
- engine tier on/off;
- the signature report (unknown hash, and `signature_scan = 1`);
- missing ini and missing signatures;
- cache hit/miss/mtime/size/corrupt.

Each one checks the served content, including the lazily generated guard triggers, and the log
lines. The stand-ins run with `HOI4_LOADER_USER_DIR` set to `build\smoke\userdir` (and
`LOCALAPPDATA` to `build\smoke\localappdata`), so the game's own `loader.log` is never touched; the
smoke run's log is `build\smoke\userdir\loader.log`.

## Release process

1. **Version and changelog.** Move the "Unreleased" entries in `CHANGELOG.md` under a new
   `## <version> (YYYY-MM-DD), script version N` heading, and set `LOADER_RELEASE` in
   `src/loader.h` to the same version. Raise `LOADER_VERSION` only for the changes MODDING.md
   "Versions and compatibility" lists.
2. **Build and test.** Build Release and run `sh tests/run_smoke.sh build`.
3. **Package.** Run `python -I tools/make_release.py`. It refuses a DLL that is older than `src/`
   or lacks the release string, a stale stub pack, and a release without a CHANGELOG entry. It
   writes to `release/`:
   - `hoi4_loader-v<version>.zip`, with one top folder of the same name: `game/` (`version.dll`,
     `loader_config.ini`), `README.md`, `MODDING.md`, `DEVELOPING.md`, `CHANGELOG.md`,
     `LICENSE.txt`, `mod/`, `stubs/` and `SHA256SUMS.txt`;
   - `SHA256SUMS.txt` (the zip's contents) and `<zip>.sha256` (the zip itself);
   - `RELEASE_NOTES.md`: the text for the GitHub release, made from the CHANGELOG entry, the
     builds listed in `loader_config.ini` and the zip's hash.

   Text files are stored with CRLF line ends and the date of the CHANGELOG entry, so the same
   tree gives the same zip.
4. **Install test.** Install the zip as README.md describes and run the in-game checks.
5. **Publish.** Tag the commit (`v0.5-beta` for 0.5.0-beta), push the branch and the tag, then
   create a GitHub release from the tag:
   - title `hoi4_loader <version>`, body `release/RELEASE_NOTES.md`;
   - attach the zip and `release/SHA256SUMS.txt`;
   - mark betas as pre-release.
