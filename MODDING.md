# hoi4_loader for mod authors

Everything script-facing: how to detect the loader and its features, the stub pack, and every
command it adds. Players: [README.md](README.md). Building or extending the loader:
[DEVELOPING.md](DEVELOPING.md).

## Detection

Game script can detect it:

- scripted trigger `hoi4_loader_present` evaluates to `yes`
- scripted effect `hoi4_loader_init` sets global flag `hoi4_loader_present`, global variable
  `hoi4_loader_version` (currently **3**, see "Versions and compatibility"), and one flag
  `hoi4_loader_plugin_<name>` per active feature. It clears the flag of every inactive feature.

Mods ship stub versions of the trigger and effect (see the test mod). The loader serves its own
content in their place, so mods work, and stay error-free, with or without the loader.

## Features

| Tier | What it may do | Runs on |
|---|---|---|
| **file** | Serve virtual files only (`register_virtual_file`) | any hoi4.exe |
| **engine** | Hook or patch code inside hoi4.exe (signature-located) | only hoi4.exe builds whose SHA-256 is in `loader_config.ini` |

Current features:

| Feature | Tier | Script flag | What it does |
|---|---|---|---|
| core detection | file | `hoi4_loader_present` | the trigger/effect above |
| `engine_probe` | engine | `hoi4_loader_plugin_engine_probe` | diagnostic only: resolves two PhysFS signatures and cross-checks them; patches nothing |
| `lifecycle` | engine | `hoi4_loader_plugin_lifecycle` | "lexer ready" and "game entered" (new game *and* loaded save) callbacks for other features; refreshes the plugin flags right after a save is loaded |
| `region_names` | engine (needs `lifecycle`) | `hoi4_loader_plugin_region_names` | runtime strategic region names, see below |
| `game_loaded` | engine (needs `lifecycle`) | `hoi4_loader_plugin_game_loaded` | the `on_game_loaded` on_action, see below |
| `region_control` | engine (needs `lifecycle`) | `hoi4_loader_plugin_region_control` | `air_superiority`, `naval_dominance` (data triggers, see below) |
| `military_counts` | engine (needs `lifecycle`) | `hoi4_loader_plugin_military_counts` | `battles_count`, `divisions_count`, `ships_count`, `planes_count` |
| `army_condition` | engine (needs `lifecycle`) | `hoi4_loader_plugin_army_condition` | `avg_division_strength`, `avg_division_organisation` |
| `production_data` | engine (needs `lifecycle`) | `hoi4_loader_plugin_production_data` | `factories_assigned` |
| `region_scope` | engine (needs `lifecycle`) | `hoi4_loader_plugin_region_scope` | `strategic_region`, `any_`/`every_`/`random_strategic_region` and the region identity triggers, see below |
| `create_army` | engine (needs `lifecycle`) | `hoi4_loader_plugin_create_army` | `create_army`: spawn divisions as an army under a chosen general, see below |
| `add_to_army` | engine (needs `create_army`) | `hoi4_loader_plugin_add_to_army` | `add_to_army`: put a division into a general's army, see below |
| `railways` | engine (needs `lifecycle`) | `hoi4_loader_plugin_railways` | `downgrade_railway`: lower or remove a railway; `has_railway_between` trigger, see below |
| `railway_queue` | engine (needs `railways`) | `hoi4_loader_plugin_railway_queue` | `queue_railway_dismantle`: dismantling as a construction queue entry; Alt+Shift dismantling on the railway map only once a mod sets `hoi4_loader_railway_dismantling`, see below |
| `time_control` | engine (needs `lifecycle`) | `hoi4_loader_plugin_time_control` | `force_game_speed`, `release_game_speed`, `hide_date_display`, `hide_time_controls`, `has_forced_game_speed`: lock the game speed (and the pause) for a while, hide the top bar's date; single player, see below |
| `province_building_removal` | engine (needs `lifecycle`) | `hoi4_loader_plugin_province_building_removal` | a removal cross on the state view's province buildings (supply hub, naval base, bunkers); no script commands, see below |
| `equipment_conversion` | engine (needs `lifecycle`) | `hoi4_loader_plugin_equipment_conversion` | tools a mod switches on with global flags: "Convert from Stockpile" from every earlier generation, a cost factor, "same role only"; off until a mod sets them, see below |
| `air_scenarios` | engine | `hoi4_loader_plugin_air_scenarios` | new air scenarios (the 3D air animations on the map) for chosen missions, planes and countries, defined in `common/hoi4_loader_air_scenarios/`; no script commands, see below |
| `equipment_designers` | engine | `hoi4_loader_plugin_equipment_designers` | designer windows for equipment the game gives none (e.g. `type = infantry`, `air_transport`, `convoy`): the tank, plane or ship designer window with the mod's title, slots, stats, experience and hidden elements, defined in `common/hoi4_loader_equipment_designers/`; no script commands, see below |
| `production_tabs` | engine | `hoi4_loader_plugin_production_tabs` | which archetypes the production screen's "add production line" tabs list (`add` / `remove` per tab), and new tabs with the mod's own buttons, defined in `common/hoi4_loader_production_tabs/`; no script commands, see below |
| `province_terrain` | engine (needs `lifecycle`) | `hoi4_loader_plugin_province_terrain` | `set_province_terrain`, `reset_province_terrain`, `province_has_terrain`, `state_has_terrain`: change provinces' terrain category at runtime (movement, combat, supply, attrition; not the map's look), saved, see below |
| `engine_on_actions` | engine (needs `lifecycle`) | `hoi4_loader_plugin_engine_on_actions` | on_actions vanilla never fires: `on_construction_finished`, `on_technology_researched`, `on_battle_started`, `on_battle_won`, `on_battle_lost`, `on_division_trained`, `on_division_destroyed`, `on_naval_battle_won`, `on_naval_battle_lost`, `on_ship_sunk`, `on_decision_taken`, `on_province_captured`, `on_focus_completed`, and the data commands `constructed_building`, `researched_technology`, `taken_decision`, `completed_focus`, `constructed_province`, `battle_province`, `captured_province`, see below |
| `map_adjacency` | engine (needs `lifecycle`) | `hoi4_loader_plugin_map_adjacency` | `set_province_adjacency`, `reset_province_adjacency`, `province_adjacency_passable`, `set_state_impassable`, `reset_state_impassable`: close and open borders between provinces and whole states at runtime (as `map/adjacencies.csv`'s and `history/states`' impassable), saved, see below |
| `attention_area` | engine (needs `lifecycle`) | `hoi4_loader_plugin_attention_area` | `add_attention_area`, `remove_attention_area`, `focus_attention_area`, `has_attention_area`: mark any set of provinces on the map (a line and a fill shader each, built-in or a mod's own) and move the camera to it; display only, not saved, see below |
| `globe` | engine (needs `lifecycle`) | `hoi4_loader_plugin_globe` | the map as a planet when zoomed out, turned on by a mod's `common/hoi4_loader_globe/` file; `set_globe_view` (saved), `is_globe_view`; display only, DX11 only, see below |
| `camera_range` | engine (needs `lifecycle`) | `hoi4_loader_plugin_camera_range` | a raised `NFrontend.CAMERA_MAX_HEIGHT` works: the map camera's far plane follows it, see below |
| `map_distance` | engine | `hoi4_loader_plugin_map_distance` | faster: the game's map distances (supply's reach, ...) from an exact table instead of its slow square root; the same numbers, see below |
| `nearest_buildings` | engine (needs `lifecycle`) | `hoi4_loader_plugin_nearest_buildings` | faster: when a province changes hands, a country's table of its nearest buildings is updated from what changed instead of rebuilt for every province; the same table, see below |
| `theatre_queries` | engine | `hoi4_loader_plugin_theatre_queries` | faster: the AI theatres' naval base queries, which one worker answers while the whole game waits, answered from batches computed in parallel; the same answers, see below |
| `ai_state_resources` | engine | `hoi4_loader_plugin_ai_state_resources` | faster: when the AI adds up a state's resources it looks up the same state record and its two factors once per resource type; they are looked up once per sum instead, the same answers, see below |
| `ticks_per_frame` | engine | `hoi4_loader_plugin_ticks_per_frame` | faster at the top speed, single player only: several in-game hours per frame instead of one, set by the player in `loader_config.ini` (off by default), see below |
| `supply_inactive` | engine (needs `lifecycle`) | `hoi4_loader_plugin_supply_inactive` | faster: countries a mod marks with the country flag `hoi4_loader_supply_inactive` get their supply recomputed weekly instead of hourly (their armies keep the last result), see below |
| `ship_domains` | engine (needs `lifecycle`) | `hoi4_loader_plugin_ship_domains` | navies that never mix (e.g. ships in space beside the navy at sea): built ships go to bases and fleets of their own domain, commands that would mix them are refused, see below |
| `terrain_speed` | engine (needs `lifecycle`) | `hoi4_loader_plugin_terrain_speed` | ships' travel speed in a terrain by their designs' modules (e.g. a hyper engine fast in hyperlanes), see below |
| `spirit_views` | engine | `hoi4_loader_plugin_spirit_views` | a mod's Officer Corps spirit slots shown in a view of their own (e.g. a section the mod adds) instead of their type's, see below |
| `large_map` | engine | `hoi4_loader_plugin_large_map` | maps with more pixels than vanilla's (more than about 5632 x 2327): the engine's 50 MB map scratch buffer is sized to the map, see below |
| `province_limit` | engine | `hoi4_loader_plugin_province_limit` | big maps: the borders are 32-bit on every map, the scratch buffer is sized for the buildings, and above 65,535 provinces the engine's province index map, supply, land unit paths and the AI's province searches are 32-bit; naval distances take up to 65,534 sea nodes on every map; tested up to 6 copies of the test map (83,210 provinces: moves, fights, fleets, half a year of AI play), see below |

On an unknown build the file tier stays on, the engine tier is off, and `loader.log` lists the
disabled features and prints the exact line to add to `loader_config.ini`. A feature whose init
fails (for example a signature not found) is left inactive and its flag stays cleared. Any
feature can also be switched off by hand in `loader_config.ini`:

```
[features]
region_names = 0
```

### Checking for features in script

```
# Is the loader there at all? (Only true when the loader served the trigger this session.)
hoi4_loader_present = yes

# Is a feature usable right now? (Never stale; the mod must ship the stub file, see below.)
hoi4_loader_feature_region_names = yes

# Was a feature active when hoi4_loader_init last ran? (Saved with the game; can be stale.)
has_global_flag = hoi4_loader_plugin_engine_probe
```

**Feature guard triggers** `hoi4_loader_feature_<feature>` exist for every feature. A mod that
uses one ships a stub, one file per feature:

```
# common/scripted_triggers/hoi4_loader_feature_region_names.txt
hoi4_loader_feature_region_names = { always = no }
```

The loader serves `hidden_trigger = { always = yes }` instead, but only if that feature is active
**and** every native command it declares was registered this session. Otherwise it serves
`hidden_trigger = { always = no }`, with the reason as a comment. `hoi4_loader_present` is served
the same way.
- **No tooltip line:** the served guards are hidden, so they add no "Always true" line to
  tooltips. A failed guard is hidden too, which leaves the player without a visible reason; to
  show one, wrap the guard in `custom_trigger_tooltip`:
  ```
  available = {
      custom_trigger_tooltip = {
          tooltip = my_mod_requires_hoi4_loader_tt
          hoi4_loader_feature_region_scope = yes
      }
      strategic_region = { region = 42 naval_dominance > 0.5 }
  }
  ```
  ```yaml
   my_mod_requires_hoi4_loader_tt:0 "Requires hoi4_loader (strategic region scopes)"
  ```
  The line shows ticked when the feature is there and crossed when it isn't, including when the
  loader is missing. Your stub's `always = no` stays inside the `custom_trigger_tooltip`, so
  its "Always false" line doesn't show either.
- **Generated late:** the content is generated on the first read of the file. Native commands
  are registered when the lexer becomes ready, before any script file is read (about 2.5 s into
  startup, against about 6 s for the first script file in the tests). If the file were ever read
  before registration, it gets `no` (fail closed) and `loader.log` says
  `read BEFORE native registration ran`.
- **Never stale:** guard triggers are read from script each session and never saved, so they
  can't go stale.
- **Unknown features:** a mod that ships a stub for a feature the installed loader doesn't know
  keeps its stub (`no`). Either way there's no undefined-trigger error.

When to call `hoi4_loader_init` (the test mod's `common/on_actions` file shows both):
- from `on_startup`, inside a country scope such as `every_country = { limit = { is_ai = no } ... }`,
  because `on_startup` effects have no scope. This covers a **new game**.
- from `on_weekly` (country scope, `limit = { is_ai = no }`). `on_startup` does **not** fire
  when a save is loaded, so flags in a loaded save stay as they were saved. The weekly call
  corrects them within 7 in-game days.

Have your stub `hoi4_loader_init` clear the flags too, one `clr_global_flag` per feature in the
table above (the test mod's stub lists them all), so a save loaded without the loader loses them
at the next weekly refresh. `hoi4_loader_present = yes` is always current. With the
`lifecycle` feature the loader refreshes the plugin flags itself right after a save is loaded, in
single player. In multiplayer (and after a hot join) it doesn't, because a change made on one
machine only would desync the game; there the weekly refresh does it. On builds without
`lifecycle`, a `hoi4_loader_plugin_*` flag can lag up to a week after loading a save.

### Stub pack

`stubs/` (also in the release zip) holds every stub file a mod may need, in the folder layout
of a mod. Copy the ones you use into your mod, keeping the paths. Stubs are what the game reads
when the loader is missing or a feature is off. Without them, using a loader trigger is an
"unknown trigger" error.

| You use in script | Copy from `stubs/common/` |
|---|---|
| `hoi4_loader_present` | `scripted_triggers/hoi4_loader_detect.txt` |
| `hoi4_loader_init` (version variable, `hoi4_loader_plugin_*` flags) | `scripted_effects/hoi4_loader_detect.txt` |
| anything from `engine_probe` | `scripted_triggers/hoi4_loader_feature_engine_probe.txt` |
| anything from `lifecycle` | `scripted_triggers/hoi4_loader_feature_lifecycle.txt` |
| `set_`/`reset_strategic_region_name`, `strategic_region_has_custom_name` | `scripted_triggers/hoi4_loader_feature_region_names.txt` |
| the `on_game_loaded` on_action | `scripted_triggers/hoi4_loader_feature_game_loaded.txt` |
| `air_superiority`, `naval_dominance` | `scripted_triggers/hoi4_loader_feature_region_control.txt` |
| `battles_count`, `divisions_count`, `ships_count`, `planes_count` | `scripted_triggers/hoi4_loader_feature_military_counts.txt` |
| `avg_division_strength`, `avg_division_organisation` | `scripted_triggers/hoi4_loader_feature_army_condition.txt` |
| `factories_assigned` | `scripted_triggers/hoi4_loader_feature_production_data.txt` |
| `strategic_region`, `any_`/`every_`/`random_strategic_region`, `strategic_region_id`, `is_sea_region`, `region_has_state` | `scripted_triggers/hoi4_loader_feature_region_scope.txt` |
| `create_army` | `scripted_triggers/hoi4_loader_feature_create_army.txt` |
| `add_to_army` | `scripted_triggers/hoi4_loader_feature_add_to_army.txt` |
| `downgrade_railway`, `has_railway_between` | `scripted_triggers/hoi4_loader_feature_railways.txt` |
| `queue_railway_dismantle` | `scripted_triggers/hoi4_loader_feature_railway_queue.txt` |
| `force_game_speed`, `release_game_speed`, `hide_date_display`, `hide_time_controls`, `has_forced_game_speed` | `scripted_triggers/hoi4_loader_feature_time_control.txt` |
| a check that `province_building_removal` is on (it has no script commands) | `scripted_triggers/hoi4_loader_feature_province_building_removal.txt` |
| `equipment_conversion` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_equipment_conversion.txt` |
| `air_scenarios` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_air_scenarios.txt` |
| `equipment_designers` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_equipment_designers.txt` |
| `production_tabs` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_production_tabs.txt` |
| `set_province_terrain`, `reset_province_terrain`, `province_has_terrain`, `state_has_terrain` | `scripted_triggers/hoi4_loader_feature_province_terrain.txt` |
| the engine on_actions, `constructed_building`, `researched_technology`, `taken_decision`, `completed_focus`, `constructed_province`, `battle_province`, `captured_province` | `scripted_triggers/hoi4_loader_feature_engine_on_actions.txt` |
| `set_province_adjacency`, `reset_province_adjacency`, `province_adjacency_passable`, `set_state_impassable`, `reset_state_impassable` | `scripted_triggers/hoi4_loader_feature_map_adjacency.txt` |
| `add_attention_area`, `remove_attention_area`, `focus_attention_area`, `has_attention_area` | `scripted_triggers/hoi4_loader_feature_attention_area.txt` |
| `set_globe_view`, `is_globe_view` | `scripted_triggers/hoi4_loader_feature_globe.txt` |
| `large_map` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_large_map.txt` |
| `province_limit` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_province_limit.txt` |
| `camera_range` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_camera_range.txt` |
| `map_distance` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_map_distance.txt` |
| `nearest_buildings` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_nearest_buildings.txt` |
| `theatre_queries` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_theatre_queries.txt` |
| `ai_state_resources` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_ai_state_resources.txt` |
| `ticks_per_frame` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_ticks_per_frame.txt` |
| `supply_inactive` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_supply_inactive.txt` |
| `ship_domains` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_ship_domains.txt` |
| `terrain_speed` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_terrain_speed.txt` |
| `spirit_views` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_spirit_views.txt` |

- **Combinations:** a block that combines features needs each feature's stub and guard, e.g.
  `air_superiority` inside `strategic_region` needs both `region_control` and `region_scope`.
- **The `hoi4_loader_init` stub** clears every `hoi4_loader_plugin_*` flag. Keep it complete
  when you update: a newer stub pack may clear more flags.
- **Updating:** `tools/make_stubs.py` writes the pack from the feature list. `run_smoke.sh`
  fails when `stubs/` or this table misses a feature.

### Warning players when a required feature is off

Guarded content simply disappears when a feature is missing, for example after a game patch,
when the engine tier switches itself off. To tell the player why, show an event once. Copy the
three pieces below and replace `my_mod`, the features and the texts. Ship the guard stubs of
those features (see "Stub pack").

```
# common/scripted_effects/my_mod_requirements.txt
my_mod_check_requirements = {
	if = {
		limit = {
			OR = {
				NOT = { hoi4_loader_feature_region_scope = yes }
				NOT = { hoi4_loader_feature_region_control = yes }
			}
			NOT = { has_country_flag = my_mod_requirements_warned }
		}
		set_country_flag = my_mod_requirements_warned
		country_event = { id = my_mod_requirements.1 hours = 1 }
	}
	else_if = {
		limit = {
			hoi4_loader_feature_region_scope = yes
			hoi4_loader_feature_region_control = yes
		}
		clr_country_flag = my_mod_requirements_warned  # re-arm: warn again if they go missing later
	}
}
```

```
# common/on_actions/my_mod_requirements_on_actions.txt
on_actions = {
	on_startup = {      # new game (no scope, so enter the human countries)
		effect = { every_country = { limit = { is_ai = no } my_mod_check_requirements = yes } }
	}
	on_game_loaded = {  # loaded save, loader with game_loaded present (single player); ROOT = player
		effect = { my_mod_check_requirements = yes }
	}
	on_weekly = {       # fallback: no loader, engine tier off after a patch, or multiplayer
		effect = { if = { limit = { is_ai = no } my_mod_check_requirements = yes } }
	}
}
```

```
# events/my_mod_requirements.txt
add_namespace = my_mod_requirements
country_event = {
	id = my_mod_requirements.1
	title = my_mod_requirements.1.t
	desc = my_mod_requirements.1.d
	picture = GFX_report_event_generic_read_write
	is_triggered_only = yes
	option = { name = my_mod_requirements.1.a }
}
```

```yaml
 my_mod_requirements.1.t:0 "hoi4_loader Features Missing"
 my_mod_requirements.1.d:0 "This mod needs hoi4_loader with its region_scope and region_control features. Without them, the parts that use them are switched off. If you just updated the game, hoi4_loader may not support the new version yet."
 my_mod_requirements.1.a:0 "Understood"
```

**When it shows:**

| Situation | When |
|---|---|
| New game | at the start (`on_startup`) |
| Loaded save, loader present but a feature off (e.g. `loader_config.ini`) | right after loading (`on_game_loaded`) |
| Loaded save without the loader, or after a game patch | within 7 in-game days (`on_weekly`); `on_game_loaded` does not fire then |
| Multiplayer | within 7 days (`on_weekly`) |

- **Once per country:** the flag is saved. A save made after the warning doesn't warn again until
  the features were back in between, and that clears the flag.
- **The test mod** uses the same pieces (`hoi4_loader_test_requirements*` files). Its event also
  lists each feature as available or missing, with scripted localisation.

## Native script commands

Features can add real script effects and triggers. Every registered command, with its
parameters, scopes and help, is listed in
`<Documents>\Paradox Interactive\Hearts of Iron IV\loader_script_docs.md`, written at each start.

**Without the loader** (or on an unsupported build, or with the feature off) the game doesn't
know these commands and logs `Unknown effect` / `Unknown trigger` while parsing. What that
means differs:
- **An unknown effect** is dropped: nothing happens. That's safe.
- **An unknown trigger** is dropped too. Its condition disappears, so the surrounding `visible`,
  `available`, `limit` or `trigger` block can become **true**.

So every native trigger needs the feature guard **in the same AND block**:

```
visible = {
    hoi4_loader_feature_region_names = yes
    strategic_region_has_custom_name = { region = 42 }
}
```

The plugin flag `has_global_flag = hoi4_loader_plugin_region_names` is **not** a safe guard:
- Global flags are saved with the game. A save made with the loader keeps the flag when it is
  loaded without the loader, or on a build where the engine tier is off (no lifecycle refresh),
  until the weekly refresh runs.
- In that window the native trigger has been dropped and the flag is still set, so the condition
  is true.
- `hoi4_loader_feature_region_names` is read from script each session, so it is `no` from the
  first frame. The test mod's "UNGUARDED" decision demonstrates the difference.

**NOT and OR:** keep the guard next to the native trigger, never let the native trigger stand
alone in a block:

```
# "Region 42 has its original name", false without the loader (fail closed):
hoi4_loader_feature_region_names = yes
NOT = { strategic_region_has_custom_name = { region = 42 } }

# Same, but true without the loader (no loader = no custom names):
OR = {
    NOT = { hoi4_loader_feature_region_names = yes }
    NOT = { strategic_region_has_custom_name = { region = 42 } }
}

# OR with other conditions: wrap the native trigger with its guard.
OR = {
    has_war = yes
    AND = {
        hoi4_loader_feature_region_names = yes
        strategic_region_has_custom_name = { region = 42 }
    }
}
```

If a native trigger fails at runtime (a plugin bug), it evaluates to false and `loader.log`
gets one line. Inside `NOT` that counts as true.

**Parameters from scope.** Some parameters may be left out; the docs mark them "optional: from
<scope>" (e.g. `region` inside a strategic region scope, the country from ROOT).
- If the scope doesn't provide the value, an effect does nothing and a trigger is **false**.
  Under `NOT` it is therefore **true**, the same as a dropped trigger.
- `loader.log` notes it once per command ("... not given and not available from the scope").
- **Tooltips** leave the missing part out and show no current value, e.g. "Air superiority of
  FRA above 50%" under `any_strategic_region`'s header, where the region is only known per
  region.
- So write the parameter explicitly wherever the scope isn't certain, or wrap the trigger together
  with a condition that guarantees the scope.

**Other parameter forms** (the docs file names them per parameter):
- **number:** a decimal, `alpha = 0.8`, `width = 2.5`.
- **may be written several times:** each value counts, `province = 994 province = 1038`. Lists in
  braces (`province = { 994 1038 }`) are not read.
- **block:** a nested `key = { ... }` with its own keys, e.g. `area = { owner = CHI coastal = yes }`.
  A wrong key inside is the game's own "Unexpected token" error with file and line, and that use
  does nothing. A country inside a block may be a tag or THIS/ROOT/FROM/PREV.

## Versions and compatibility

There are two version numbers:

| Number | Where | Changes when |
|---|---|---|
| **Release** (`0.7.1-beta`) | zip name, `CHANGELOG.md`, first line of `loader.log` | every published build |
| **Script version** (`global.hoi4_loader_version`, now **3**) | script, `loader.log` | something script-visible that already existed changes or goes away |

**What raises the script version:** removing or renaming a command, a parameter, a guard
trigger, a flag or a variable, or changing what an existing one means (its result, its scope,
when it fires).
- History:
  - **1:** presence detection.
  - **2:** per-feature flags and the file/engine tiers.
  - **3:** `set_strategic_region_name` no longer accepts the `id` alias, only `region`. The alias
    was dropped in Part C without a bump. Version 3 records that.

**What does not raise it:**
- **New features, commands or optional parameters.** Script finds them through their guard
  trigger (`hoi4_loader_feature_<name> = yes`), which is the recommended check anyway.
- **Tooltip and log wording.** Serving the guards as `hidden_trigger` (so they print no "Always
  true" line) is an example: their results are unchanged.
- **Bug fixes** that restore the documented behaviour.

So check features with guards, and check the version only to detect a change listed above,
e.g. `check_variable = { global.hoi4_loader_version > 2 }`.

**Compatibility rules:**
- **Guards are forever.** `hoi4_loader_feature_<name>` keeps working for every feature ever
  released. If a feature is removed, the loader stops serving its file, so your stub (`always =
  no`) answers: the feature reads as missing, never as an unknown trigger. Stubs never need to
  be deleted.
- **Deprecation before removal.** A command or parameter that is to go away first keeps working
  for at least one more release.
  - While it is deprecated, `loader.log` says so once per session and names the replacement,
    and MODDING.md and `CHANGELOG.md` mark it. Nothing is deprecated in 0.7.
  - It is removed in a later release, and that release raises the script version.
  - During 0.x the window is one release; from 1.0 on it is one major version.
- **Saves.** The loader stores nothing outside vanilla flags and variables (e.g. `hoi4_srn_*`),
  so saves load with and without it, and with any later loader release.
- **Game versions.**
  - The engine tier runs only on hoi4.exe builds listed in `loader_config.ini`.
  - After a game patch it switches itself off until a release (or you) lists the new hash. A
    list entry is a SHA-256 of hoi4.exe, and only builds that were checked are listed.
  - The file tier (detection, guards, virtual files) keeps working on any build, so mods see
    the features as missing rather than broken.
  - `loader.log` then reports which signatures still match (see [DEVELOPING.md](DEVELOPING.md), "Unknown game builds").

## Strategic region names (`region_names`)

Rename a strategic region (id from `map/strategicregions/*.txt`) to a localisation key, and back:

```
set_strategic_region_name = { region = 42 name = MY_LOC_KEY }
reset_strategic_region_name = { region = 42 }
```

These are native effects, usable in any effect block (decisions, events, focuses, on_actions,
`meta_effect`). They exist only while `region_names` is active. Without the loader, or on an
unsupported build, the game logs `Unknown effect` for every use when parsing. Only `region` is
accepted; the `id` alias of earlier versions is gone.

There is also a native trigger, true while the region shows a loader-provided name:

```
hoi4_loader_feature_region_names = yes             # guard: required, see "Native script commands"
strategic_region_has_custom_name = { region = 42 }
```

Its requirement line reads e.g. "Strategic region Loader Test Sea A (42) has a custom name"
(negated: "does NOT have a custom name").

**Timing:** a rename shows from the next frame. The loader applies flag changes on the main
thread at the start of a frame, not inside the effect (see [DEVELOPING.md](DEVELOPING.md), "Threads and hooks"). So right after
`set_strategic_region_name`, in the same effect block, the trigger still answers for the old
name.

**Storage: a plain global flag per region**, `hoi4_srn_<region id>_<localisation key>`. The
native effects only manage these flags: set clears the region's other `hoi4_srn` flags, then
sets its own; reset clears them. Consequences:
- **Persistence:** names survive save and load, because flags are saved.
- **No loader or unsupported build:** the flags are inert and every region shows its original
  name. The engine's own name field is never written, so saves stay vanilla.
- **Loader back:** loading the same save on a supported build with the loader shows the names
  again.

**Mods that must also run without the loader** can use the flags directly, with no native
effect and therefore no parse errors:

```
clr_global_flag = hoi4_srn_42_MY_OLD_KEY   # clear the previous name yourself
set_global_flag = hoi4_srn_42_MY_LOC_KEY   # rename
```

If several `hoi4_srn` flags exist for one region, the most recently set one wins.

**Rules:**
- The key may contain `A-Z a-z 0-9 _ . -` and be up to 100 characters long, and it must exist
  in the localisation.
  - Both `-` and the full length (a 112-character `hoi4_srn` flag) are tested in game,
    including script parsing of the flag in `has_global_flag`.
  - Long display names are cut off in labels and tooltips the same way vanilla's long sea zone
    names are.
- Invalid region ids, malformed or missing keys are ignored with a line in `loader.log`; the
  region keeps its name.
- **Tooltips:**
  - With `region` written, they are worded like vanilla's province renames, e.g. "**Bay of
    Biscay** is renamed to **Loader Test Sea A**." / "**Bay of Biscay** gets its original name
    back."
  - Inside a strategic region scope (`region` left out), they are worded like vanilla's state
    renames: "Changes name to **Loader Test Sea A**." / "Gets its original name back." The
    scope's header already names the region. An `every_strategic_region` block also builds its
    lines only once, for its first region, so a named line would mention only that one.
  - The loader shows English unless a loaded mod defines the keys, so no loc file is needed. To
    translate them, add to your mod's localisation for each language:
    ```yaml
     HOI4_LOADER_SET_STRATEGIC_REGION_NAME:0 "$OLDNAME|Y$ wird zu $NAME|Y$ umbenannt."
     HOI4_LOADER_RESET_STRATEGIC_REGION_NAME:0 "$NAME|Y$ erhält seinen ursprünglichen Namen zurück."
     HOI4_LOADER_SET_STRATEGIC_REGION_NAME_IN_SCOPE:0 "Ändert den Namen zu $NAME|Y$."
     HOI4_LOADER_RESET_STRATEGIC_REGION_NAME_IN_SCOPE:0 "Erhält seinen ursprünglichen Namen zurück."
    ```
  - `$OLDNAME$` is the name shown now, `$NAME$` the new one; the game formats them (`|Y`). The
    keys are also listed in `loader_script_docs.md`.
- Avoid `{` in localisation text: HOI4 treats it as markup.

**Where the name shows:** everything that asks the engine for the region's name. That includes
map-mode and region tooltips, the region panel, air and naval mission screens, task forces,
naval invasion and blockade texts, radar, theaters, trigger tooltips and map labels.

**Multiplayer:** names are cosmetic; the flags are ordinary game state set by script on every
client. All players need the loader anyway, because it changes the files the game reads, which
affects the checksum.

## `on_game_loaded` (`game_loaded`)

Vanilla `on_startup` fires for new games only. `on_game_loaded` is its counterpart for loaded
saves. Use it like any on_action; any number of files and mods can add to it:

```
on_actions = {
    on_game_loaded = {
        effect = { ... }
    }
}
```

**Semantics (permanent):**
- **When:** it fires each time a saved game is loaded: from the main menu, Continue, from the
  in-game menu, and ironman. It never fires for a new game; use `on_startup` for that.
- **Order:** it runs after the loader's own refresh (plugin flags, region names), so the
  effect sees current state.
- **Scope:** once per **human-controlled country**, in alphabetical tag order, with ROOT = that
  country. `country_event`, country flags and so on work directly, with no `every_country`
  workaround. If no country is human-controlled (observer), it fires once without scope, like
  `on_startup`.

**This version fires in single player only.** In multiplayer (host, client or hot join) it
doesn't fire, and `loader.log` says why. Firing from the loader happens on one machine. In
multiplayer every machine would have to do it at the same moment, and a hot-joining player
loads alone, so the game would desync. See NOTES.md Part D.

**Without the loader** the game accepts the `on_game_loaded` block silently (on_action names
are free-form) and simply never fires it. There is no error.

**Guard:** `hoi4_loader_feature_game_loaded = yes` (ship the stub, see "Checking for features
in script") means **supported, not fired**. It is `yes` in multiplayer too, where the on_action
never fires. Use it for UI ("this loader can run migrations on load"), never to decide whether
something already happened.

**Pattern for save migrations:** store a data version in the save, and make the migration
idempotent: the first run migrates, every later run does nothing. Run it from
`on_game_loaded` **and** from a fallback such as `on_weekly`:

```
# common/scripted_effects/my_mod_migrate.txt
my_mod_migrate = {
    if = {
        limit = { NOT = { check_variable = { global.my_mod_data_version > 1 } } }
        # ... convert version 1 data to version 2 ...
        set_variable = { global.my_mod_data_version = 2 }
    }
}

# common/on_actions/my_mod_on_actions.txt
on_actions = {
    on_startup = { effect = { set_variable = { global.my_mod_data_version = 2 } } }  # new games are current
    on_game_loaded = { effect = { my_mod_migrate = yes } }             # right after loading, with the loader
    on_weekly = { effect = { if = { limit = { is_ai = no } my_mod_migrate = yes } } }  # fallback
}
```

**Do not** skip the fallback when `hoi4_loader_feature_game_loaded = yes`. Without the loader,
in multiplayer, or with the feature switched off, the fallback is the only thing that runs.
The test mod's "Save migration" decisions are built exactly this way.

**Switch off:** `[features] game_loaded = 0` in `loader_config.ini`. Every
`on_game_loaded` block then stays silent and the fallbacks take over.

## Data triggers (numeric)

Four features add numeric triggers. They read values the game already computes and compare them
like vanilla numeric triggers. Each feature has its own guard trigger, so one broken signature
after a game update only switches off its own group.

| Feature | Trigger | Value |
|---|---|---|
| `region_control` | `air_superiority` | ratio: the region panel's air superiority bar, own side / (own + enemy) air power; 0 if neither side flies there |
| `region_control` | `naval_dominance` | ratio: naval dominance of the country and its friends / (friends + countries at war with it), the sums `has_naval_control` uses; 0 in land regions |
| `military_counts` | `battles_count` | battles in a state / strategic region: located there or fought by divisions standing there, each once (`location = only`: located there only); or the battles a country's divisions fight in (`involving`) |
| `military_counts` | `divisions_count`, `ships_count` | divisions / ships in a state or strategic region; filters `owner = <country>/any`, `enemy_of = <country>`, `allied_with = <country>` |
| `military_counts` | `planes_count` | a country's planes based (by air base) in a strategic region; `owner = <country>` only (`enemy_of`, `allied_with` reserved) |
| `army_condition` | `avg_division_strength`, `avg_division_organisation` | ratio: average over the country's whole army (country scope) or the divisions in a state |
| `production_data` | `factories_assigned` | factories on the country's production lines (dockyards on naval lines), optionally for one equipment type or archetype |

**Syntax:**

```
air_superiority > 0.6                                        # inside a strategic region scope (country = ROOT)
air_superiority = { region = 19 country = GER value > 0.6 }  # block form; `value` holds the comparison
naval_dominance = { region = 42 value < global.my_threshold } # variables work on the right side
battles_count = { involving = ROOT count > 0 }
divisions_count = { state = 16 enemy_of = ROOT count > 5 }
16 = { divisions_count = { owner = ROOT count > 0 } }        # state from the scope
battles_count = { region = 7 location = only count > 0 }    # only battles located there
avg_division_strength < 0.7                                  # country scope: the whole army
factories_assigned = { equipment = infantry_equipment count > 10 }
```

**Comparisons, exactly as vanilla:**
- **Ratios** (`air_superiority`, `naval_dominance`, the averages): values 0..1, shown in
  percent in tooltips. Use `<` (below) or `>` (above). **`=` also means above**, which is
  vanilla's behaviour for fractional triggers such as `has_stability = 0.5`. The right side must
  be within 0..1.
- **Counts** (`*_count`, `factories_assigned`): `>`, `<`, and `=` meaning **equal**.
- **The right side** may be a number or a variable (`global.x`, a country variable, ...).

**Defaults:**
- Without `region` / `state` the triggers use the current strategic region or state scope.
- Without `country` they use ROOT, else the country scope (the averages and `factories_assigned`
  use the country scope). `planes_count` takes its country from `owner` the same way.

**Unit filters** (`divisions_count`, `ships_count`): all optional, combined with AND; a country is
a tag, THIS, ROOT, FROM or PREV.
- `owner = <country>`: units of that country; `owner = any` (or no `owner`): every unit.
- `enemy_of = <country>`: units of countries at war with it.
- `allied_with = <country>`: units of its allies, as naval control counts allies (faction
  members, subjects and overlords); the country itself is not included.

**Battles in an area** count each battle once, if it is located in the area's provinces or a
division standing in the area fights in it (an attack from Western Germany into Northern France
counts for both regions). `location = only` counts only the battles located there.
- If a value cannot be determined (unknown region, missing scope, an unknown equipment name, no
  divisions to average), the trigger is **false**, and true under `NOT` (see above).

**Tooltips:** e.g. "Air superiority of FRA over Northern France (19) above 60% (currently
64%)".

**Game variables:** triggers whose parameters can all come from a country or state scope are also
game variables of the same name: `avg_division_strength`, `avg_division_organisation`,
`factories_assigned`. Example: `set_variable = { my_strength = avg_division_strength }`.
Strategic region values can't be variables, because HOI4 has no region-scope variables.

**Resource deficits are not here: vanilla already has them.**
- `has_resources_in_country = { resource = steel amount < 0 }` compares the balance.
- The variable `resource@steel` is the surplus (negative = deficit).
- `resource_produced@`, `resource_imported@`, `resource_exported@` and `resource_consumed@` give
  the parts: needed = consumed + exported, available = produced + imported.

**Cost:**
- Counts and ratios over an area read the area's provinces and units.
- `battles_count = { involving = ... }` and the country-wide averages loop over every division of
  the country.
- Measured (vanilla 1.19.3, 1936, speed 5). The test mod's AI probe made every AI country
  evaluate six of the triggers in `ai_will_do`, and that cost **about 1.8 ms per in-game day in
  total**. Speed 5 runs about 620 ms per day, so that is roughly 0.3%. Time per evaluation:

  | Trigger | per evaluation |
  |---|---|
  | `naval_dominance`, `air_superiority` | 0.2-0.3 µs |
  | `battles_count` | 0.4 µs |
  | `factories_assigned` | 0.7 µs |
  | `divisions_count` (strategic region) | 0.8 µs |
  | `avg_division_organisation` (country) | 0.8 µs |
  | `avg_division_strength` (country) | 1.5 µs |
  | `planes_count` | 1.6 µs |

  The country-wide averages and `involving` grow with the number of divisions (France: 74). Even a
  few hundred divisions stay in the µs range, so no caching is needed. Hovering a tooltip
  re-evaluates it every frame; that costs nothing noticeable either.
- With `[diagnostics] trigger_timing = 1` in `loader_config.ini`, `loader.log` reports
  evaluations, time per evaluation and time per in-game day every 10 days, so you can measure your
  own mod. Details are in NOTES.md (Part E, in-game results).

**Multiplayer:** all values are game state that every machine computes the same way (integer
fixed point, no floats), so the triggers are as deterministic as vanilla's.

## Strategic region scopes (`region_scope`)

Vanilla script has no way to enter a strategic region scope; only the game's C++ code creates
one (NOTES.md Part F). The `region_scope` feature adds it, plus three triggers about the region
in scope:

| Command | Kind | What it does |
|---|---|---|
| `strategic_region = { region = 42 ... }` | trigger | true if all triggers inside are true in region 42 |
| `strategic_region = { region = 42 ... }` | effect | runs the effects inside in region 42 |
| `any_strategic_region = { ... }` | trigger | as `any_state`: true if a region (or `count` regions) meets all triggers inside |
| `every_strategic_region = { limit = { ... } ... }` | effect | as `every_state`: runs the effects in every region that meets `limit` |
| `random_strategic_region = { limit = { ... } ... }` | effect | as `random_state`: runs the effects in one random region that meets `limit` |
| `strategic_region_id = 42` | trigger, region scope | the region in scope is region 42 |
| `is_sea_region = yes` | trigger, region scope | the region has sea provinces (`no`: a land region) |
| `region_has_state = 16` | trigger, region scope | state 16 has a province in the region |

```
# Inside, the data triggers and set_strategic_region_name take the region from the scope:
strategic_region = { region = 19 air_superiority > 0.5 divisions_count = { enemy_of = ROOT count < 10 } }
16 = { strategic_region = { naval_dominance > 0.5 } }       # no region: the state's region
any_strategic_region = { count = 3 is_sea_region = yes naval_dominance > 0.6 }
every_strategic_region = {
    limit = { is_sea_region = yes air_superiority > 0.5 }
    display_individual_scopes = yes
    add_to_variable = { global.my_air_regions = 1 }
}
random_strategic_region = {
    limit = { OR = { strategic_region_id = 16 strategic_region_id = 18 } }
    set_strategic_region_name = { name = MY_SEA_NAME }
}
```

- **Which region:** `region = <id>` (a number). Without it: the strategic region scope, else the
  state scope's region (the region of the state's first province). With no region the trigger is
  false (true under `NOT`) and the effect does nothing.
- **Inside the blocks:** only commands that work in any scope or in the strategic region scope.
  That includes `global.` variables, flags, `if`, `NOT`, `OR`, the loader's data triggers and
  `set_strategic_region_name`. The engine reports others with file and line, as it does for a
  state trigger inside `GER = { }`. HOI4 has no region-scope variables, so use `global.` ones.
- **Iterators:** the game's own `any_state` / `every_state` / `random_state` code, with regions
  instead of states.
  - `count`, `tooltip`, `limit`, `random_select_amount` and `display_individual_scopes` behave
    as there.
  - Regions are checked in id order (1, 2, 3, ...).
  - `random_strategic_region` picks with the game's synced random numbers, so it is
    multiplayer-safe.
  - `prioritize` (a list of state ids) is not supported: it is a parse error, and the rest of
    the block still works.
- **Tooltips:**
  - `strategic_region` shows "Bay of Biscay:" with the lines inside indented below it, each
    marked in that region, like `GER = { }`.
  - `any_strategic_region` shows "Any strategic region" ("At least 3 of ..." with `count`) and
    the lines inside, as `any_state` does. A mod can translate the header with the localisation
    key `HOI4_LOADER_ANY_STRATEGIC_REGION_STARTS`. Without that key the loader shows the English
    text, so no loc file is needed. `tooltip = key` replaces the header as in vanilla.
  - **Under `NOT`** the header keeps its wording and the lines inside are negated, exactly as
    the game does for `any_state`; its localisation has no "none of" text. So
    `NOT = { any_strategic_region = { count = 99 is_sea_region = yes } }` (fewer than 99 sea
    regions) reads "At least 99 of Any strategic region: Is a land region", which says
    something else. Give such a block its own header:
    ```
    NOT = { any_strategic_region = { tooltip = my_fewer_than_99_sea_regions_tt count = 99 is_sea_region = yes } }
    ```
    ```yaml
     my_fewer_than_99_sea_regions_tt:0 "Fewer than 99 sea regions"
    ```
  - `every_` / `random_strategic_region` show the region names and the effects, as vanilla does
    for states. For random, that is the region that will be picked: the tooltip and the
    execution make the same draw from the same scope seed.
    - The pick changes only when the candidate list changes, or when the decision's own record
      changes after it was taken. It does not change with the date.
    - It can differ from the tooltip in two cases. The first is when `limit` gives a different
      result by the time the decision is taken.
    - The second is when an effect earlier in the same block draws a random number only when it
      runs and not for its tooltip. Put `random_strategic_region` first if that matters.
    - Details in NOTES.md F9.
- **Without the loader** the blocks are unknown commands, which the game logs and drops. A
  dropped trigger block counts as **true**, so guard it with
  `hoi4_loader_feature_region_scope = yes` in the same AND block (see "Checking for features in
  script").
- **Cost:** a block costs what its contents cost, plus building one scope. An iterator checks its
  contents in each of the 304 regions, so `any_strategic_region` with a data trigger inside costs
  up to 304 evaluations of that trigger. `trigger_timing` reports both.
  - **Measured** (1939, France, vanilla 1.19.3):
    - `strategic_region` with a few triggers inside: about 1.7 µs per evaluation.
    - `any_strategic_region = { is_sea_region = yes air_superiority > 0.5 }`: 27 µs per
      evaluation in peacetime and 49 µs at war (about 90–160 ns per region). With every country
      evaluating it as an AI weight, that added 4.5–11 ms per in-game day.
    - Use it in AI weights and frequently checked triggers only when needed; prefer
      `strategic_region = { region = <id> ... }` when the region is known.

## Armies under a chosen general (`create_army`)

Vanilla `create_unit` spawns divisions without an army, and no vanilla effect puts given divisions
under a given general. `create_army` does both: it runs vanilla `create_unit` blocks and makes the
divisions they create a new army led by the general you name.

```
55 = {                                   # a state, as for vanilla create_unit (55: Nassau)
    create_army = {
        leader = GER_erwin_rommel        # character id (required)
        name = "1. Panzerarmee"          # army name (optional; else the game's default "Nth Army")
        reassign = yes                   # optional, see "General already leads an army"
        country = GER                    # optional: the army's country (default ROOT)
        create_unit = {
            division = "division_template = \"Infanterie-Division\" start_experience_factor = 0.5 start_equipment_factor = 1.0"
            owner = ROOT
            prioritize_location = 6488   # Frankfurt
            count = 8
        }
        create_unit = {
            division = "division_template = \"Panzer-Division\" start_experience_factor = 0.5"
            owner = ROOT
            prioritize_location = 6488
            count = 2
        }
    }
}
```

- **Scope:** a state, exactly where vanilla `create_unit` must be used (`55 = { ... }`,
  `capital_scope = { ... }`, `random_owned_state = { ... }`). The divisions spawn in that state.
- **The army's country:** `country` (a tag, ROOT, THIS, FROM or PREV), by default ROOT. In a
  decision, event or focus that is the country taking it.
- **Inside:** only `leader`, `name`, `reassign`, `country` and any number of `create_unit` blocks.
  - The `create_unit` blocks are vanilla, with all their keys (`division`, `owner`,
    `prioritize_location`, `allow_spawning_on_enemy_provs`, `country_score`, `count`, `id`,
    `divisional_commander_xp`).
  - Any other key is a parse error: `error.log` names the file and line ("Unexpected token"),
    and that `create_army` does nothing. That keeps it exact which divisions join the army: the
    ones its `create_unit` blocks created.
- **Which divisions join:** every division the blocks created for the army's country, so give
  `create_unit` the same `owner` (usually `owner = ROOT`). Divisions created for another owner
  stay outside the army.
- **Where they spawn:** in the state in scope, wherever `create_unit` puts them by its own rules:
  `prioritize_location` if that province of the state works, otherwise the state's owned
  provinces first, then friendly ones, enemy ones only with `allow_spawning_on_enemy_provs =
  yes`. Divisions of one army may stand in different provinces, as in any army. An army spread
  over several states needs one `create_army` per state; they make separate armies.
- **Size:** no limit. More divisions than the general's cap (vanilla
  `NMilitary.CORPS_COMMANDER_DIVISIONS_CAP` and `FIELD_MARSHAL_DIVISIONS_CAP`, both 24) is
  allowed, as in the game, and reduces the general's bonuses ("Commanding too many divisions").
- **Command power:** none is charged (vanilla's `start_border_war` creates its armies the same
  way). If your mod wants a cost, add vanilla `add_command_power = -20` in the same effect block.

**The general (`leader`).** The character must be:
- an army leader: a general (corps commander) or a field marshal (a field marshal may lead a
  single army, as in the game);
- recruited by the army's country;
- not captured, and not leading an army group.

If any of these fails, **nothing spawns**. `loader.log` says why, and the tooltip shows a red line
such as "Loader Test Admiral cannot lead a new army: not a general or field marshal. Nothing is
created."

**General already leads an army.**
- **Default:** refused. Nothing spawns, logged, red tooltip line "... already leads an army".
- **`reassign = yes`:** the general leaves the army they lead now and takes the new one. The old
  army keeps its divisions without a general. The tooltip adds "... leaves <old army>, which keeps
  its divisions without a general."
- Refused either way in the cases the game's own "assign general" button refuses: the loader runs
  the game's own check on the army the general leads now. The red line names the case, in the
  game's words:
  - "their army <name> is currently being deployed";
  - "their army <name> is currently being withdrawn";
  - "their army <name> is in a border war" (e.g. after vanilla `start_border_war` picked this
    general).
- **AI countries' generals usually lead armies already:** use `reassign = yes`, or pick a
  general who is free.

To show the condition in the decision itself, check it with vanilla triggers:

```
my_mod_raise_panzer_army = {
    visible = { hoi4_loader_feature_create_army = yes }
    available = {
        hoi4_loader_feature_create_army = yes
        has_character = GER_erwin_rommel
        GER_erwin_rommel = {
            is_army_leader = yes
            is_leading_army = no            # leave out with reassign = yes
            is_leading_army_group = no
            is_general_captured = no
        }
    }
    complete_effect = {
        capital_scope = {
            create_army = { leader = GER_erwin_rommel name = "1. Panzerarmee" create_unit = { ... } }
        }
    }
}
```

**When nothing is created.** Logged in `loader.log`; no crash, nothing half done:

| Case | Result |
|---|---|
| General not available (any reason above) | nothing spawns; red tooltip line, without the `create_unit` lines |
| `create_unit` creates nothing (unknown template, no valid province) | no army; the general is unchanged; `create_unit`'s own error in `error.log` |
| A key that is not allowed inside | parse error at load; this `create_army` does nothing |
| The game refuses to create the army | the divisions stay without an army |

**Tooltip.**
- "Creates a new army led by **Erwin Rommel**." With `name`: "Creates the army
  **1. Panzerarmee** led by **Erwin Rommel**." Below it each `create_unit` adds its own vanilla
  line, e.g. "Create 10 Italian unit in Lazio". When the general is not available, only the red
  line shows: nothing will be created, so the `create_unit` lines are left out.
- **The preview shows the general as things are when the player hovers.** If the same effect
  block makes the general available first, the line is red although taking it works. For
  example, `recruit_character` or freeing the general earlier in the block. Recruit the general
  in an earlier decision, event or focus for an accurate preview.
- All texts can be translated with the keys listed in `loader_script_docs.md`:
  - `HOI4_LOADER_CREATE_ARMY`, `_NAMED`, `_LEAVES` and `_UNAVAILABLE`;
  - one key per reason, e.g. `HOI4_LOADER_CREATE_ARMY_LEADS_ARMY`.

**AI countries.**
- The game's AI rearranges its own armies by front. It moves divisions between them and assigns
  generals.
- **For an AI country the army is only a starting point.** In the test (Italy, 1936), the AI:
  - moved the general to another front at once (the Ethiopian front);
  - kept the 10 divisions together for a few days and added others to them;
  - had split them over its own armies after about a month, regrouping again whenever it changed
    its theatres.

  So the general does not stay with the divisions. Use `create_army` for player countries, or
  for an AI country when only the initial setup matters.
- Players' armies are not touched.

**Multiplayer:** built so that every machine runs the same effect and gets the same army: the
army is created by the game's own functions, called the way vanilla's `start_border_war` calls
them, and `create_unit` places divisions with the game's synced random numbers. **Not tested in
multiplayer yet.**

**Saves:** the army, its divisions, its name and its general are saved by the game itself. A save
loaded without the loader keeps them (they are ordinary armies).

**Without the loader:** `create_army` is an unknown effect. The game logs it once per use when
parsing, and the whole block, `create_unit`s included, does nothing. Guard decisions with
`hoi4_loader_feature_create_army = yes` (stub: `stubs/common/scripted_triggers/hoi4_loader_feature_create_army.txt`).

### Adding divisions to a general's army (`add_to_army`)

`create_army` makes an army from new divisions. `add_to_army` puts **existing** divisions into the
army a general leads, the way the player assigns divisions to an army in the game. If the general
leads no army yet, the first division forms one under them.

```
every_country_division = {               # vanilla division scope
    limit = { division_has_majority_template = cavalry }
    add_to_army = {
        leader = GER_erwin_rommel        # character id (required)
        name = "1. Panzerarmee"          # optional: only used when a new army is formed
    }
}
```

- **Scope:** a division, e.g. inside `every_country_division`, `random_country_division`,
  `every_state_division` or `random_state_division`. Anywhere else the effect does nothing.
- **What happens:**
  - The division joins the army the general leads, through the game's own assignment. It leaves
    its old army; an old army left without divisions is disbanded, as when the player reassigns
    divisions in the game.
  - **The general leads no army:** a new army is formed from this division, led by the general
    and named `name` if given. The next divisions of the same `every_country_division` then join it.
  - **The division is already in that army:** nothing happens.
- **Orders:** the division joins without the army's front or other orders. Give the army its
  orders in game.
- **Command power:** none is charged (the game's own assignment costs none either).

**The general (`leader`)** must be, as for `create_army`:
- an army leader (general or field marshal);
- recruited by the **division's** country;
- not captured, and not leading an army group.

**When nothing happens.** That division is left as it is; `loader.log` says why (a reason that
repeats for every division of an `every_country_division` is logged once and then counted), and
the tooltip shows a red line such as "Cannot join the army of Erwin Rommel: not recruited."

| Case | Reason |
|---|---|
| The general is unknown, not recruited, serves another country, is not an army leader, is captured, or leads an army group | as for `create_army` |
| The division's army is in a border war | "its army <name> is in a border war" (the game's own assignment refuses this too) |
| The general's army is in a border war | "their army <name> is in a border war" (stricter than the game, so a script can't change the strength of a running border war) |
| The scope is not a land division | "this is not a land division" |

**Tooltip.**
- "Joins the army of **Erwin Rommel**."
- "Forms a new army under **Erwin Rommel**." (with `name`: "Forms the army **1. Panzerarmee**
  under **Erwin Rommel**.") when the general leads no army at the moment of hovering.
- Inside `every_country_division` the game shows the line once, for the iterator as a whole; the
  general is then checked against the scope's country.
- The texts can be translated: `HOI4_LOADER_ADD_TO_ARMY`, `_NEW`, `_NEW_NAMED`, `_UNAVAILABLE`,
  `HOI4_LOADER_ADD_TO_ARMY_NOT_DIVISION`, `HOI4_LOADER_ADD_TO_ARMY_DIVISION_BORDER_WAR`, and the
  `create_army` reason keys (`loader_script_docs.md` lists them).

**AI countries:** as for `create_army`, the AI rearranges its own armies, so for an AI country
the result is only a starting point. Players' armies are not touched.

**Multiplayer:** an ordinary effect that runs the game's own assignment on every machine in the
same order. **Not tested in multiplayer yet.**

**Saves:** the armies are saved by the game itself; a save loaded without the loader keeps them.

**Without the loader:** `add_to_army` is an unknown effect. The game logs it once when parsing and
skips it; the other effects in the same block still run. Guard with
`hoi4_loader_feature_add_to_army = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_add_to_army.txt`).

## Lowering railways (`railways`)

Vanilla script can build railways (`build_railway`) but never lower them:
`remove_building = { type = rail_way }` only changes a hidden building that mirrors the level,
not the railway itself (NOTES.md Part H). The `railways` feature adds a native effect and a
trigger:

```
downgrade_railway = { start_province = 6521 target_province = 6282 }                   # one level
downgrade_railway = { start_province = 6521 target_province = 6282 levels = 2 }        # two levels
downgrade_railway = { start_province = 6521 target_province = 6282 levels = all }      # remove it
downgrade_railway = { start_province = 6521 target_province = 6282 all_routes = yes }  # disconnect
has_railway_between = { start_province = 6521 target_province = 6282 }                 # trigger
has_railway_between = { start_province = 6521 target_province = 6282 min_level = 3 }
```

- **Which links:** the existing railway with the fewest links from `start_province` to
  `target_province` (province ids from `map/definition.csv`). Every link on it loses `levels`
  levels (default 1, at least 1). A link that reaches 0 is removed; `levels = all` removes the
  whole route.
- **Every route:** `all_routes = yes` removes the shortest route completely, then the next one,
  until no railway connects the two provinces. That includes detours, which may run far away or
  through other countries, so use it where the network is known. `levels` is ignored with it.
- **What is updated:** both ends of each link, each province's `rail_way` building (which
  `has_railway_level` reads) and the supply system, which recalculates supply and redraws the
  railway as it does after `build_railway`.
- **Nothing to lower:** if no railway connects the two provinces (or they are the same), nothing
  changes and `loader.log` says so.
- **Construction:** the effect is immediate. A railway construction line on the same links keeps
  building upwards from the new level.
- **Tooltip:** "Railway from province 6521 to province 6282 (3 links) loses 1 level(s)." A mod
  can translate it with the keys `HOI4_LOADER_DOWNGRADE_RAILWAY` (placeholders `$FROM$`, `$TO$`,
  `$LINKS$`, `$LEVELS$`), `HOI4_LOADER_REMOVE_RAILWAY` (`levels = all`; `$FROM$`, `$TO$`,
  `$LINKS$`), `HOI4_LOADER_REMOVE_ALL_RAILWAYS` (`all_routes`; the same, `$LINKS$` of the
  shortest route) and `HOI4_LOADER_DOWNGRADE_RAILWAY_NONE` (`$FROM$`, `$TO$`).
- **The trigger:** `has_railway_between` is true if any railway route connects the two provinces;
  with `min_level`, only links of at least that level count ("is there a level 3 line all the
  way?"). Vanilla's `has_railway_connection` answers the plain question too (and also takes states
  and `build_only_on_allied`), but has no level. Tooltip keys: `HOI4_LOADER_HAS_RAILWAY_BETWEEN`,
  `HOI4_LOADER_HAS_RAILWAY_BETWEEN_LEVEL`, `HOI4_LOADER_HAS_NO_RAILWAY_BETWEEN` and
  `HOI4_LOADER_HAS_NO_RAILWAY_BETWEEN_LEVEL` (`$FROM$`, `$TO$`, `$LEVEL$`). Put the guard in the
  same AND block: without the loader it is an unknown trigger.
- **Scope:** any. The provinces are always written explicitly.
- **Guard:** `hoi4_loader_feature_railways = yes` (ship the stub). Without the loader the effect is
  an unknown effect and does nothing.
- **Self-check:** on every game entry the loader compares each stored railway link with its
  other end. On a mismatch (e.g. a game patch moved the data) the feature switches itself off,
  its guard and flag read as missing, and `loader.log` names the first bad link.
- **Multiplayer:** the effect only reads and writes game state and picks the path
  deterministically, so it runs the same on every machine; all players need the loader.
- **Game version:** the railway signatures were found on 1.19.4.2. They are not yet checked on the
  listed 1.19.3 builds; there the feature may report missing signatures and stay off.

### Dismantling through the construction queue (`railway_queue`)

**The railway UI stays vanilla until a mod opts in.** Without the global flag
`hoi4_loader_railway_dismantling` the loader changes nothing a player sees on vanilla railways:

| With `hoi4_loader_railway_dismantling` set | Without it (vanilla) |
|---|---|
| Alt+Shift on the railway map shows the removal cross; Alt+Shift+click queues dismantling | Alt+Shift+click is vanilla's (maximum level, last in the queue) |
| Railway build entries in the queue start with a green up triangle | Build entries' titles as vanilla |
| Badges are split where the railway level changes | Badges as the engine builds them (a merged stretch shows its lowest level) |
| A badge shows and changes a queued line that covers only part of its segment | Only lines for exactly the badge's segment |
| The `attention_area` hover outline on railway queue entries | No outline |

What stays on without the flag, since only a mod creates it: `downgrade_railway`,
`has_railway_between`, `queue_railway_dismantle`, and the display of dismantle entries (their
daily progress and cost, the red down triangle, the "Dismantling" tooltip, a badge showing the
segment being dismantled and its click and right click to dismantle less).

- **Set it** at `on_startup` (global flags are saved with the game), from a game rule or
  unconditionally. The separate mod **HoI4Mod Loader: Railway Dismantle** does that. Setting it
  on a loader without this switch is harmless.
- **When a change counts:** at game entry everywhere (a new game after `on_startup`, a loaded
  save, a hot join). In single player also mid-game: the loader reads it every 30 frames, so a
  decision or the console counts within a second. In multiplayer only at game entry.

```
queue_railway_dismantle = { start_province = 6521 target_province = 6282 }             # one level
queue_railway_dismantle = { start_province = 6521 target_province = 6282 levels = all }  # all of it
```

- **What it does:** adds an entry to the **scope country's** construction queue (railway tab, at
  the end of the queue) for the same path `downgrade_railway` would take. The entry lowers the
  links one level at a time, in path order, down to the path's highest level minus `levels`
  (default 1); links already at or below that stay as they are.
- **Cost and time:** each level costs 30% of what building that level costs (the game's own
  railway cost, with the country's modifiers), so with the same factories it takes 30% of the
  time. Factories are assigned to it like to any construction. A mod can change the share with a
  game rule, see "Dismantling cost" below.
- **In the queue:** its progress bar is filled from the dismantling cost (how the entry's level
  text looks is not checked in game yet). Cancelling it works as for any line and keeps what was
  dismantled so far.
- **Don't use the queue's level buttons on it:** the engine raises the target back to at least the
  starting level, which turns the entry into a normal railway line that rebuilds lowered links up
  to that level.
- **Stops by itself:** like a railway being built, if the path is no longer usable (lost control
  of a province on it), the entry is cancelled.
- **Saves:** the entry is saved with the game. Without the loader the game sees a railway line
  whose target is below the railway, and finishes it the next day without changing anything
  (expected from the engine's code; the in-game check is still open, NOTES.md H3).
- **If `railways` switches itself off** (its self-check on game entry fails), `railway_queue` goes
  off with it for the rest of the session. Entries already in the queue **pause** (no progress,
  not finished) and stay in the queue and in the save, so they carry on in a later session where
  the feature works. Nothing else changes railways meanwhile, and the map badges are vanilla.
- **Where the country may not dismantle:** `queue_railway_dismantle` still adds the entry, but its
  first daily step cancels it (see "Where the player may dismantle" below). The effect's tooltip
  then adds a red line (`HOI4_LOADER_QUEUE_RAILWAY_DISMANTLE_NOT_ALLOWED`) and `loader.log` says so
  when it runs.
- **Scope:** country. **Guard:** `hoi4_loader_feature_railway_queue = yes` (ship the stub). The
  feature needs `railways` and has its own guard, so a game update that breaks only the queue
  signatures leaves `downgrade_railway` working.
- **Tooltip** key: `HOI4_LOADER_QUEUE_RAILWAY_DISMANTLE` (`$FROM$`, `$TO$`, `$LINKS$`, `$LEVEL$`).
- **The entry's own tooltip** in the construction queue is vanilla's "Upgrading ... railways ... to
  level ...". If the loaded localisation defines `HOI4_LOADER_RAILWAY_DISMANTLE_TOOLTIP`, dismantle
  entries use it instead (other railway entries keep the vanilla text). Same placeholders as
  vanilla's `RAILWAY_UPGRADE_TOOLTIP`: `$START_LEVEL$`, `$RAILWAY_NAME$`, `$TARGET_LEVEL$`.
  ```yaml
   HOI4_LOADER_RAILWAY_DISMANTLE_TOOLTIP:0 "§RDismantling§! level $START_LEVEL|H$ railways in $RAILWAY_NAME|H$ to level $TARGET_LEVEL|H$"
  ```
  Without the key the vanilla upgrade text shows. `loader.log` says which on first use.
- **On the map (single player):** in the railway construction view, hold **Alt+Shift**: the
  level circle on every railway segment you may dismantle shows vanilla's removal cross (the one
  on the state view's buildings; a red **X** if the text icon cannot be used). **Alt+Shift+click**
  it to add one dismantle level for that segment to the construction queue; click again for
  another level (the same entry goes one level deeper, down to 0). Vanilla reads three keys on
  those circles: Shift (upgrade to the maximum level), Ctrl (first in the queue) and Alt (last in
  the queue). Only Alt+Shift+click (vanilla: maximum level, last in the queue) on a circle you may
  dismantle is taken over; every other combination, and Ctrl+Alt+Shift, stays vanilla. In
  multiplayer the click is ignored (a click happens on one machine only; it would desync), and
  `loader.log` says so once.
- **A segment being dismantled** looks like one being upgraded: its circle shows the dismantle
  entry's target level in red with vanilla's under-construction mark, and the tooltip adds
  "Currently dismantling Railway Connection to level N" plus its own click hints. A **click** or
  **right click** on it dismantles one level less (the entry goes one level up); **Shift+click** or
  Shift+right click stops dismantling there (the entry is cancelled and leaves the queue at the
  next daily update). Vanilla's own click there would turn the entry into a rebuild, so it is not
  used. Single player, like Alt+Shift+click. The texts are built-in English; a mod can define
  ```yaml
   HOI4_LOADER_RAILWAY_DISMANTLING:0 "Currently dismantling §YRailway Connection§! to level §Y$LEVEL$§!"
   HOI4_LOADER_RAILWAY_DISMANTLE_HINTS:0 "§GClick§! or §GRight-Click§! to dismantle one level less\n§GShift+Click§! to stop dismantling\n§GAlt+Shift+Click§! to dismantle one more level"
  ```
- **Where the player may dismantle** (the X, Alt+Shift+click, and every day for a queued entry): every
  province of the segment must be controlled by the player's country, or by a country these
  global flags allow:

  | Global flag | Also allowed |
  |---|---|
  | `hoi4_loader_railway_dismantle_allies` | members of the country's faction |
  | `hoi4_loader_railway_dismantle_subjects` | the country's subjects |
  | `hoi4_loader_railway_dismantle_overlord` | the country's overlord |

  A queued entry is cancelled (what was dismantled stays dismantled) once that no longer holds,
  e.g. a province changes hands or an alliance ends. The usual way to set the flags is a game
  rule per flag, read at `on_startup` (`has_game_rule`) to set the flag. Note that 1.19.4.2
  accepts `desc` only inside a rule's `option` / `default` blocks, not on the rule itself
  ("Unexpected token: desc" in `error.log`). Script may also set or clear them at any time. The effects (`downgrade_railway`, `queue_railway_dismantle`) are
  not limited by them: script decides where it uses those.
- **Dismantling cost:** 30% of the building cost per level by default. A global flag
  `hoi4_loader_railway_dismantle_cost_<percent>` (0 to 1000, e.g. `..._cost_50` for half) changes
  it for every queued dismantle, Alt+Shift+click and `queue_railway_dismantle` alike; with several set,
  the most recently set one counts. It is read every day, so an entry already in the queue
  follows a change (its progress so far is kept, capped at the new total). The rules-only mod has
  a game rule "Cost" (10, 20, 30, 50, 75 or 100%) that sets the flag at game start; it is last in the
  rules' own "Dismantle Railways" group (`group = "RULE_GROUP_HOI4_LOADER_RAILWAY_DISMANTLE"`, a
  new group needs only that string and a localisation key for its header).
  `downgrade_railway` is immediate and has no cost.
- **Railway entries' titles** ("Berlin - Stettin") start with a marker: vanilla's red down triangle
  text icon (`£decrease_texticon£`) for dismantling, its green up triangle (`£increase_texticon£`)
  for building and upgrading. A mod can replace them by defining
  `HOI4_LOADER_RAILWAY_DISMANTLE_PREFIX` / `HOI4_LOADER_RAILWAY_BUILD_PREFIX` (the text goes in
  front of the title; include the trailing space). Without them the loader's built-in markers
  show; no mod needs to define anything for that.

## Game speed and the date display (`time_control`)

Lock the game speed from script for a while, optionally without pause, and hide the date in the
top bar. **Single player only.**

```
force_game_speed = {
    speed = 2                 # 1-5, as the speed buttons count (required)
    days = 2                  # optional: for this long, days and/or hours ...
    hours = 12
    until = "1940.5.10.12"    # ... or until this date: year.month.day or year.month.day.hour
    lock_pause = no           # optional; default yes: the player cannot pause meanwhile
}
release_game_speed = yes      # ends the lock now
hide_date_display = yes       # hides the date and time in the top bar; `= no` shows it again
hide_time_controls = yes      # hides the whole time panel; `= no` shows it again
has_forced_game_speed = yes   # trigger: a lock is running (`= no`: none)
```

- **The lock:** while it runs, every speed change gives the locked speed. That covers the speed
  buttons, the +/- keys and the console's `gamespeed`. The buttons still click; the speed stays.
- **How long:** `until` a date, or `days` and/or `hours` from now, or without them until
  `release_game_speed = yes`. `until` must be in the future. The hour is 1-24 as the top bar
  shows it ("12:00"); without it the lock ends at the start of that day. When the time is up the
  lock ends by itself.
- **When it ends** (time up or released), the speed the player had before the lock comes back. A
  new `force_game_speed` while one runs replaces it and keeps that original speed.
- **Pause:** with `lock_pause = yes` (the default) the player's pause is refused: the pause button,
  Space and the console. Still allowed:
  - unpausing, always;
  - the game's own automatic pauses (event popups with "pause on event" in the settings);
  - the Esc menu, which pauses as usual.
- **If the game is paused** when `force_game_speed` runs (for example a decision taken while
  paused), it is unpaused.
- **Date display:** `hide_date_display = yes` hides the date and time text in the top bar (the
  pause button and the speed steps stay). It changes at once, also while paused.
- **Time panel:** `hide_time_controls = yes` hides the whole panel: the date, the pause button,
  the −/+ buttons and the five speed steps. The top bar's empty frame stays. It is independent of
  `hide_date_display`, and a running `force_game_speed` holds either way. Whether the panel's
  keys (Space, numpad +/−) still act while it is hidden is not tested yet; the lock refuses them
  anyway.
- **Tooltips:** "The game speed is locked at **2** for **2** days. Meanwhile the game cannot be
  paused.", "The date is hidden." The texts can be translated with the keys in
  `loader_script_docs.md` (`HOI4_LOADER_FORCE_GAME_SPEED`, `_UNTIL`, `_DAYS`, `_HOURS`,
  `_NO_PAUSE`, `HOI4_LOADER_RELEASE_GAME_SPEED`, `HOI4_LOADER_HIDE_DATE_DISPLAY`,
  `HOI4_LOADER_SHOW_DATE_DISPLAY`, `HOI4_LOADER_HIDE_TIME_CONTROLS`, `HOI4_LOADER_SHOW_TIME_CONTROLS`).

```
my_mod_operation_weserubung = {
    visible = { hoi4_loader_feature_time_control = yes }
    available = { has_forced_game_speed = no }
    complete_effect = {
        force_game_speed = { speed = 1 days = 7 }   # a week at the slowest speed, no pause
    }
}
```

**Saves:** saved with the game as global flags:
- `hoi4_loader_time_lock`: the lock;
- `hoi4_loader_date_hidden`: the hidden date;
- `hoi4_loader_time_controls_hidden`: the hidden time panel.

A mod may test the last two with `has_global_flag`. After loading, all three come back; a loaded game stays paused until the
player unpauses. A timed lock's end is rounded to whole days after loading (it may end up to a
day later than it would have). A save loaded without the loader runs at normal speeds with the
date shown; the flags do nothing there.

**Not from `on_startup`:** it runs before the loader has checked that the game is single player,
so the effects do nothing there (logged). Fire an event from `on_startup` with `hours = 1` (or use
a decision or focus) and run them in that event.

**Multiplayer:** not supported. The effects do nothing there (logged once), and a save's lock or
hidden date is ignored when it is loaded in multiplayer.

**Without the loader:** the effects and the trigger are unknown to the game (logged once per use
when parsing) and do nothing. Guard them with `hoi4_loader_feature_time_control = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_time_control.txt`).

## Removing province buildings (`province_building_removal`)

No script commands: this feature changes the UI.

- **What the player sees:** in the state view's province row (supply hub, naval base, bunker,
  coastal bunker and the other province buildings), each building gets the same red cross that
  vanilla shows on dockyards and factories in the shared slots. Clicking it asks for confirmation
  (below); OK removes one level of that building in that province, as vanilla's removal does for
  state buildings.
- **When the cross shows:** the province has a level of the building, the local player's country
  owns the state (as vanilla requires for the shared slot cross) and controls the province. So
  there is no cross in an occupied enemy province, nor in an owned province the enemy occupies.
  During a war, vanilla's removal cooldown applies: the cross is
  greyed out and its tooltip says until when. A removal starts the cooldown, as for state
  buildings. The tooltip is vanilla's `BUILDING_SLOT_REMOVE_BUILDING_LEVEL` ("Remove the
  building.").
- **Confirmation:** a click opens vanilla's "Remove Building" dialog ("Are you sure you want to
  remove this Building?"), as on dockyards, and OK removes the level. If the building is gone, the
  player loses the state or the province, or the cooldown starts while the dialog is open, it
  closes without removing anything. (If the dialog's engine functions are not found on a build,
  the cross removes without asking; `loader.log` says which.)
- **Supply hubs:** the supply system follows the removal (the same notification
  `remove_building` sends): the hub stops supplying at the next supply update.
- **Single player only:** a click happens on one machine, so in multiplayer the cross stays hidden.
- **Fail-safe:** if anything in the loader's part faults, the feature logs it and switches itself
  off for the session. The crosses hide (also in state views opened afterwards), clicks do
  nothing, and `hoi4_loader_feature_province_building_removal` turns false.
- **Saves:** nothing of the loader's own is saved. A removal changes only what vanilla's removal
  changes (the building level, and the state's last removal date for the cooldown), so saves load
  the same without the loader.
- **How the cross gets there:** the loader patches `interface/countrystateview.gui` as the game
  reads it, adding a `remove` button (`GFX_cancel_conversion_button`) at the end of
  `province_building_entry`. It patches whichever copy the game loads, vanilla's or a mod's, so a
  UI mod that changes that file keeps its version. If the entry already has a `remove` button, or
  there is no `province_building_entry`, the file is left as it is. Without the loader, or with
  the feature off from the start, the file is not patched and there is no button at all. If the
  feature switches itself off during a game, the patched file stays loaded and the loader keeps
  the button hidden.
- **Script:** use vanilla `remove_building = { type = supply_node level = 1 province = N }`; it
  updates supply too. `hoi4_loader_feature_province_building_removal = yes` (ship the stub) tells
  whether the cross is available, for example for a hint in a decision's description.
## Converting earlier generations (`equipment_conversion`)

Tools for a mod about equipment conversion. **The loader changes nothing on its own:** until a mod
sets the flags below, conversion is exactly the base game's, AI included. The separate mod
**HoI4Mod Loader: Equipment Conversion** (its own repository) sets them from game rules.

Vanilla's **Convert from Stockpile** on a production line only takes the equipment that the
target's `can_convert_from` list names, or other variants of the same equipment. So Infantry
Equipment 0 never becomes Infantry Equipment II, and a mod that wants it writes a
`can_convert_from` pair for every equipment it has, and cannot cover other mods' equipment.

**The flags** (global flags; set them at `on_startup`, from game rules or however the mod likes):

| Flag | What it switches on |
|---|---|
| `hoi4_loader_conversion_generations` | every equipment type also converts from all of its earlier generations: the types along its `parent =` chain within the same archetype (`infantry_equipment_0` and `_1` into `_2`, `light_tank_chassis_1` designs into `light_tank_chassis_2` designs). For every archetype and every mod that defines `parent`, with nothing else to write |
| `hoi4_loader_conversion_factor_<percent>` | with generations on: the cost factor per generation beyond the first (0-100; the most recently set counts; none: 75) |
| `hoi4_loader_conversion_existing_loader_cost` | with generations on: the factor also applies to pairs the game or a mod already allows (default: their game cost) |
| `hoi4_loader_conversion_naval` | with generations on: earlier ship hulls too (refits); without it ships refit only as the game allows |
| `hoi4_loader_conversion_role_mode` | Shift+click on a line's convert button toggles "same role only", see below |

- **When a flag change counts:** always at game entry (a new game after `on_startup`, a loaded
  save, a hot join), so a flag set at `on_startup` counts at once. In **single player** also
  mid-game: the loader reads the flags every 30 frames (a decision or the console counts within a
  second). In **multiplayer only at game entry:** a flag a mod sets or clears mid-game counts from
  the next load, so every machine changes at the same point. Clearing
  `hoi4_loader_conversion_generations` removes the loader's pairs again.
- Without `hoi4_loader_conversion_generations` the conversion lists stay the game's; with it the
  loader adds the pairs at a safe point (no tick running) and checks them.

**Which stock the game takes** (unchanged by the loader): a country's own designs convert only
once they are **decommissioned** (the production view's "Decommission"); foreign designs
(captured, from a country that is not friendly) always.

**Cost:** the game's own conversion cost (the `NProduction` conversion defines, modules,
upgrades). For a source one generation back that is all. Each further generation back multiplies
it by the factor: with 75%, two back costs 75% and three back 56%. Strategic resources stay as the
game computes them. A pair the game or a mod already allows (a `can_convert_from` entry between
generations, such as older light tanks into light tank artillery) keeps the game's cost unless
`hoi4_loader_conversion_existing_loader_cost` is set; it is never refused.

**Who:** every country, AI included: the extra pairs are in the game's own conversion data, which
the AI's production planning reads too.

**Same role only** (`hoi4_loader_conversion_role_mode`; Shift+click on a line's convert button,
single player): vanilla converts every stockpiled design of the same airframe, chassis or hull, so
a fighter line also uses up CAS and naval bomber designs. Shift+click switches that equipment type
between "every role" (the default) and "same role only": a source design converts only if it has
the same role as the line's design (the unit types its modules give it, `add_equipment_type`:
fighters from fighters, CAS from CAS). The convert button's tooltip shows the mode, and in "same
role only" mode lists the designs it leaves out, greyed (HoI4 text has no strikethrough).
- It counts for every line of that equipment type of your country, from the line's next rebuild
  (at once in testing).
- It is saved as the global flag `hoi4_loader_conversion_role_<TAG>_<equipment type>`; a mod can
  set it too. Without the loader the flag does nothing.
- Without the opt-in flag, Shift+click is the game's normal click and the tooltip is the game's.
- In multiplayer, Shift+click is the game's normal click (logged once).
- The tooltip text: `HOI4_LOADER_CONVERSION_MODE_ALL` / `HOI4_LOADER_CONVERSION_MODE_ROLE`, and
  `HOI4_LOADER_CONVERSION_LEFT_OUT` / `HOI4_LOADER_CONVERSION_LEFT_OUT_ENTRY` (`$VARIANT$`) for the
  left-out list, from the mod's localisation; without them the loader's English text.

**The mod HoI4Mod Loader: Equipment Conversion** (its own repository, not part of the loader; group
"Equipment Conversion" in the game rules screen):

| Rule | Options (default first) | Sets |
|---|---|---|
| Convert Earlier Generations | allowed, blocked | `hoi4_loader_conversion_generations` when allowed |
| Cost per Extra Generation | 75%, 100%, 90%, 50%, 25% | `hoi4_loader_conversion_factor_<percent>` (none for 75) |
| Conversions the Game Already Allows | game cost, factor applies | `hoi4_loader_conversion_existing_loader_cost` |
| Same Role Only (Shift+Click) | allowed, blocked | `hoi4_loader_conversion_role_mode` when allowed |
| Earlier Ship Hulls | blocked, allowed | `hoi4_loader_conversion_naval` |

- New games: `on_startup` sets the flags from the rules (scripted effect
  `hoi4_loader_conversion_apply_rules`).
- **Existing saves, or switching during a game, from the console** (hidden events; nothing
  shows, the loader picks the flags up within a second):
  - `event hoi4_loader_equipment_conversion.1`: opt in, the flags as the game rules say;
  - `event hoi4_loader_equipment_conversion.2`: opt out, every flag cleared (the loader removes
    its pairs; the per-country "same role only" choices are kept).

**Multiplayer:** the extra pairs come from the equipment files and the flags are saved game state,
so every machine with the loader computes the same. **Not tested in multiplayer yet;** every player
needs the loader.

**Saves:** the loader saves nothing; the flags are the mod's. A line's sources are rebuilt from the
stockpile, so a save loaded without the loader converts only what the game allows.

**Without the loader:** the flags do nothing; the mod's rules show and do nothing.

## Air scenarios (`air_scenarios`)

The 3D air animations on the map (patrols, dogfights, interceptions, CAS and bombing runs) are
"air scenarios". The game has a fixed list of 21. A mod can replace one, by defining an entity
of the same name, but can't add any. With the loader, a mod can add **new air scenarios** and say
**which planes** they play for: a mission (the slot), the attacking or defending planes'
equipment, and their country.

A new scenario has three parts. The first two are written exactly as for vanilla's scenarios
(`gfx/entities/planes.gfx` and `units_planes.asset`):

1. **The mesh** (`gfx/entities/*.gfx`): an animated skeleton whose joints the planes are attached
   to, with its animations by id.
   ```
   objectTypes = {
       pdxmesh = {
           name = "my_gunship_orbit_mesh"
           file = "gfx/models/units/planes/my_gunship_orbit.mesh"
           animation = { id = "default" type = "my_gunship_orbit_animation" }
       }
   }
   ```
2. **The entity** (`gfx/entities/*.asset`): uses the mesh, with one state per result. Its events
   make the planes fire, bomb or crash: `a_...` is the attacking side, `d_...` the defending side.
   The name must end with `_entity`, as all of the game's scenario entities do.
   ```
   entity = {
       name = "my_gunship_orbit_entity"
       pdxmesh = "my_gunship_orbit_mesh"
       state = { name = "default" animation = "default"
           event = { time = 0.5 id = a_fire }
           event = { time = 1.5 id = a_idle }
       }
   }
   ```
3. **The entry** (`common/hoi4_loader_air_scenarios/*.txt`, the only new part): where it plays.
   ```
   my_gunship_orbit = {
       entity = my_gunship_orbit_entity
       slot = bomber_1_CAS                   # the game's scenario: mission + number of planes
       attacker = {                          # optional
           equipment = { CAS_gunship_unique_1 }   # equipment types or archetypes
           country = { GER }                       # country tags
       }
       defender = { ... }                    # optional, same keys; only for the "_vs_" slots
       weight = 1                            # optional: chance against other matching entries
   }
   ```

**Which entry plays:**
- When the game starts a scenario, the candidates are the entries for its slot whose conditions
  all hold. Within a side, **one matching plane is enough**: the plane's equipment type or its
  archetype is listed, and its country is listed. A missing list, key or block matches anything.
- With candidates, one is picked by `weight` and plays **instead of** the game's scenario. With
  none, the game's own scenario plays.
- **The country** is the plane equipment's creator, as the game uses it for the plane model
  (`<tag>_<equipment>_entity`). For planes a country built itself, that is its own tag.
  Licensed or captured planes show their creator's tag.
- Types and archetypes as in `common/units/equipment/`: e.g. `fighter_equipment_1` or
  `small_plane_cas_airframe_1` (types), `small_plane_airframe` (an archetype, all its types).
  Names are compared without case.

**Slots.** The number in a slot's name is **how many planes fly in the scene**, not a plane
generation. A new scenario needs the slot's **joints** (the mesh's attachment points) and
**states**; the game decides per slot how many planes there are and which side they are on.

| Slot | Mission | Attacker joints (`a_...`) | Defender joints (`d_...`) | States |
|---|---|---|---|---|
| `fighter_1_patrol`, `fighter_3_patrol` | patrol (air superiority) | `fighter` / `fighter_1..3` | - | `default` |
| `scout_1_patrol`, `scout_3_patrol` | scouting | `fighter` / `fighter_1..3` | - | `default` |
| `bomber_1_CAS`, `bomber_3_CAS` | close air support | `fighter` / `fighter_1..3` | - | `default` |
| `bomber_1_bombing`, `bomber_3_bombing` | strategic bombing | `bomber` / `bomber_1..3` | - | `default` |
| `bomber_1_carpetbombing`, `bomber_3_carpetbombing` | heavier strategic bombers | `bomber` / `bomber_1..3` | - | `default` |
| `bomber_1_firebombing`, `bomber_3_firebombing` | the heaviest strategic bombers | `bomber` / `bomber_1..3` | - | `default` |
| `fighter_1_vs_bomber_1` | interception: the fighter attacks the bomber | `fighter` | `bomber` | `pass`, `success` |
| `fighter_1_vs_transport_1` | interception of a transport plane | `fighter` | `bomber` (the transport) | `pass`, `success` |
| `fighter_1_vs_fighter_1` | dogfight, 1 vs 1 | `fighter1` | `fighter2` | `pass`, `success`, `fail` |
| `fighter_3_vs_fighter_3` | dogfight, 3 vs 3 | `fighter_1..3` | `defender_1..3` | `pass`, `success`, `fail` |
| `fighter_1_kamikaze`, `fighter_3_kamikaze` | kamikaze | `fighter_1` / `fighter_1..3` | - | `default`, `success` |
| `missile_1_bombing` | V2 rocket | `rocket` | - | `idle` |
| `transport_1_supplying`, `transport_3_supplying` | air supply | `bomber` / `bomber_1..3` | - | `default` |

- **Attacker and defender** are the two sides of the animation, not of the war. In an
  interception, the fighter is the attacker and the bomber the defender, whichever country
  started the raid.
- **The result** is seen from the attacker: `pass` (nobody falls; in an interception the bomber
  gets through), `success` (the attacker wins), `fail` (the defender wins).
- In the 1 vs 1 and 3 vs 3 dogfights both sides are fighters; which of them the game puts on the
  attacking joints is not known yet.

**Files and mods:**
- The loader reads `common/hoi4_loader_air_scenarios/*.txt` from the game folder and from every
  mod enabled in the launcher (`dlc_load.json` in the game's documents folder), in that order.
  - A file of the same name in a later mod replaces the earlier one, as the game does.
  - An entry of the same name replaces an earlier entry.
  - A mod with `replace_path = "common/hoi4_loader_air_scenarios"` drops the earlier mods' files.
  - Zipped (`archive=`) mods can't be read.
- The files use the game's script syntax: `#` comments, quoted or bare words.

**Checks and messages** (`loader.log`, when the game builds its scenarios at game start):
- Each entry that is ready: `air_scenarios: my_gunship_orbit: my_gunship_orbit_entity plays in
  bomber_1_CAS (...)`.
- **Skipped**, with file, line and reason:
  - a syntax error or an unknown key;
  - a missing `entity` or `slot`;
  - an unknown slot or entity;
  - a `defender` block on a slot without defenders.
- **A missing joint** is reported by the game itself in `error.log` ("Airplane animation analyze -
  failed to find attachment node: fighter1"), as when a vanilla scenario is replaced with a wrong
  mesh. The plane then has no flight path.
- **The first time an entry plays:** `air_scenarios: my_gunship_orbit plays for the first time
  (bomber_1_CAS, 2 candidate(s))`.

**Testing:** play the mission in a game (e.g. fighters on air superiority where the enemy flies,
CAS where your divisions fight) and watch `loader.log`:
- `air_scenarios: my_gunship_orbit plays for the first time (...)`: your entry played;
- `air_scenarios: bomber_1_CAS started without a matching entry (attackers: small_plane_airframe_2
  (small_plane_airframe, GER); defenders: none)`: a scenario of that slot started, but no entry
  matched these planes. The line names their equipment type, archetype and country, so you can
  compare them with your entry. Once per slot.

The game's console command `airc` (vanilla's own scenario test, listed in `units_planes.asset`)
is for Paradox's developers only and doesn't run in the Steam game, not even with `-debug`.
The test mod has four entries (`common/hoi4_loader_air_scenarios/hoi4_loader_test_air.txt`) built
from vanilla's meshes and animations.

**Multiplayer:** graphics only. Each machine picks for itself, so they may show different
scenarios; nothing in the game state changes.

**Saves:** nothing is saved.

**Without the loader:** the entries are ignored (a folder the game doesn't read); the game's own
scenarios play. The mod's extra entities are unused. Guard: `hoi4_loader_feature_air_scenarios`.

## Equipment designers (`equipment_designers`)

The game has three designer windows: tank, ship and plane. Which one a piece of equipment opens
is fixed by its `type`: armor (and the tank roles) the tank designer, ships the ship designer,
planes the plane designer. Every other type opens no designer, only the old "Create Variant"
upgrade window, even with `module_slots`. That is why modular infantry or artillery equipment in
mods has to pretend to be `type = armor`, and then sits in the tank production tab, pays like a
tank and counts as armor wherever the game asks for the type (NOTES.md N3/N4 has the tests).

With the loader, a mod lists archetypes that should open a designer window (**tank**, **plane**
or **ship**) while keeping their real type. For each such designer the mod also chooses the
**window title**, **where each slot sits** (up to 20 normal plus 20 `fixed_` slots), the **stats**,
the **experience** and which **elements** show.

**Which window, by type.** The game sends a type to one window (its own test, unchanged by the
loader) but makes only some types designable there (by DLC). The loader opens the window for the
other types, if the window's DLC is there:

| `window` | the type must be one the game sends there, e.g. | DLC | vanilla types without a designer (tested in game, 1.19.5) |
|---|---|---|---|
| `land` (tank window) | `infantry`, `armor`, `motorized`, ... | No Step Back | `infantry`, `train`, `railway_gun` |
| `air` (plane window) | `air_transport`, the missile types, `fighter`, ... (no land or naval type with it) | By Blood Alone | `air_transport`, `missile`, `ballistic_missile`, `nuclear_missile`, `sam_missile`, `emplacement_gun_ammo` |
| `naval` (ship window) | `convoy`, `support_ship`, `floating_harbor`, `capital_ship`, ... | Man the Guns | `convoy`, `support_ship`, `floating_harbor` |

An archetype vanilla already designs (a tank chassis, a plane airframe, a ship hull) can be listed
too: it opens as before and gets your title, slots, stats, `xp` and `hide`.

**Backgrounds and module pictures are vanilla** (no loader key): the archetype's layout window is
put into the window's blueprint area (508 x 248). Make its **first** element a full-size picture to
cover the generic blueprint background, and give each module (or its GFX or category) a window
inside its slot's window in `module_slots`, with the pictures that module adds, e.g. a bayonet at the
muzzle or a pod under the wing. The test mod does both
(`interface/equipmentdesigner/hoi4_loader_test_small_arms.gui`, `hoi4_loader_test_drone.gui`).

**What the archetype needs** (vanilla script, no loader keys):
- `module_slots` and modules, as for tanks (`_documentation.md` in `common/units/equipment`).
- **A type the window serves** (table above). For the tank window `infantry` works (tested);
  vanilla's towed artillery is `type = { artillery infantry }` for the same reason. Pure
  `artillery` or `anti_tank` is not listed in any production tab by the game; give it `infantry`
  as well. The loader logs it when an archetype's type goes to another window.
- **A blueprint layout:** a window `equipment_designer_<archetype>` (or `_<type>`, optionally with
  `_<TAG>`) in `interface/equipmentdesigner/*.gui`, with a `module_slots` child, exactly as
  vanilla's tanks have (`interface/equipmentdesigner/_documentation.info`). The game opens no
  designer without one.
- **The window's DLC** (table above); without it the old window opens, as in vanilla.
- **Slot names** are vanilla localisation: `EQ_MOD_SLOT_<slot>_TITLE`; module categories
  `EQ_MOD_CAT_<category>_TITLE`.

**The designer** (`common/hoi4_loader_equipment_designers/*.txt`, the only new part):
```
small_arms_designer = {
    archetypes = { infantry_equipment support_equipment }   # required
    window = land                          # optional: land (default), air or naval
    title = SMALL_ARMS_DESIGNER_TITLE      # optional loc key instead of "Tank Designer"
    hide_roles = yes                       # optional, default yes: hide the tank role dropdown
    slots = {                              # optional: where each slot window goes
        small_arms_slot = { x = 1 y = 1 }
        fixed_sight_slot = { x = 293 y = 300 }
    }
    stats = {                              # optional: the stat rows of the three panels
        base = { reliability maximum_speed build_cost_ic }
        combat = { soft_attack hard_attack ap_attack defense breakthrough }
        misc = { }                         # an empty panel
    }
    xp = army                              # optional: army | navy | air (a game rule, see below)
    hide = { select3d_button }             # optional: elements of the tank window to hide
    roles = {                              # optional, land window: the role dropdown (see "Roles")
        infantry_equipment = { name = ROLE_RIFLE }
        infantry_equipment_smg = { name = ROLE_SMG stats = { combat = { soft_attack breakthrough } } }
    }
}
```
- `archetypes`: archetype names (not their `_1`, `_2` types).
- `window`: `land` (the tank window, default), `air` (the plane window), `naval` (the ship window).
- `title`: a localisation key; without one, or if it has no localisation, the window keeps its title.
- `hide_roles`: the tank designer's role dropdown (Light Tank, Tank Destroyer, ...) names roles by
  armor type and reads "unknown" for other types. Hidden unless you set `no`. Tank window only:
  the plane window's role line is the element `plane_role` (hide it with `hide`).
- `slots`: `x` and `y` in the window's own slot coordinates. The vanilla grids: tank `x` = 1, 74,
  147, 220, 293, 366 and `y` = 1 (top row) or 300 (bottom row), the round button right of the top
  row at `x` = 439; plane the same columns (up to 439) with the `fixed_` slots on the top row and
  the others on the bottom row; ship see `interface/equipmentdesignerview.gui`. Values from -4000
  to 4000.
- `stats`: per panel (`base`, `combat`, `misc`) the stats shown, in that order, by the names
  `add_stats` uses (the list below). A panel you leave out keeps the window's own rows; `{ }`
  empties it. The values are the design's own, as the game computes them. The comparison panels
  (the design you started from) show the same rows.
- `xp`: the experience the design costs. Without it the game decides by type (army for land
  types). With it, the window's experience line, the cost texts and the save itself use that pool.
- `hide`: element names from the window's GUI file (`interface/tank_designer_view.gui`,
  `plane_designer_view.gui`, `equipmentdesignerview.gui`), e.g. `select3d_button` for "Select
  Model", `historical_design_button`, `designer_title`, `production_value`, `plane_role`; buttons,
  texts, icons and container windows. Hidden while this designer's design is shown and shown again
  for every other design. A name the window doesn't have is logged once.
- `roles`: the entries of the tank window's role dropdown, in order (see "Roles" below). With
  `roles` the dropdown shows (`hide_roles` doesn't apply).

**Roles.** In vanilla a role (Light Tank, Tank Destroyer, ...) is a **copy of the archetype with
its own types**, made with `duplicate_archetypes` (`common/units/equipment/x_tank_chassis.txt`).
Choosing a role in the designer gives the design that copy's types, so the design belongs to the
copy, and units ask for the copy (`need = { light_tank_destroyer_chassis = 40 }`). The game's
dropdown only knows its seven tank roles and their fixed names; `roles` lists yours instead:
```
# common/units/equipment/my_field_gun.txt
equipments = {
    my_field_gun = { is_archetype = yes type = { artillery infantry } module_slots = { ... } ... }
    my_field_gun_1 = { archetype = my_field_gun ... }
}
# common/units/equipment/x_my_field_gun.txt (read after the archetype's file)
duplicate_archetypes = {
    my_field_gun_at = { archetype = my_field_gun type = { anti_tank infantry } }
    my_field_gun_aa = { archetype = my_field_gun type = { anti_air infantry } }
}
# common/hoi4_loader_equipment_designers/my_designers.txt
artillery_designer = {
    archetypes = { my_field_gun }
    title = ARTILLERY_DESIGNER
    roles = {
        my_field_gun = { name = ROLE_HOWITZER }                                   # the default role
        my_field_gun_at = { name = ROLE_ANTI_TANK stats = { combat = { hard_attack ap_attack } } }
        my_field_gun_aa = { name = ROLE_ANTI_AIR }
    }
}
```
- Each role is the archetype or a `duplicate_archetypes` copy of it, and **each role needs its own
  type set**: the game tells roles apart by type (a role with the same types as another is logged
  and left out).
- **Which roles a design may take** stays vanilla (all three are needed, as for tank roles):
  - a type the archetype doesn't have must be allowed by a module (`allow_equipment_type =
    anti_tank` on the AT barrel), and a module can forbid one; a disabled role's tooltip is the loc
    key `<name>_role_disallowed` (vanilla's naming);
  - the role's equipment must be researched (`enable_equipments = { my_field_gun_at_1 }`; the copies
    of the `_1`, `_2` types are named like that);
  - the country must have a **battalion that uses the role's equipment** (`need = { my_field_gun_at
    = 12 }`, unlocked). Otherwise the game refuses the switch and writes `Failed to change role to
    "Anti-Tank" on "..."` to `error.log`.
- A copy gets the archetype's `default_modules`; give it its own (e.g. the AT barrel) so the game's
  default design of that role is valid.
- `name`: a loc key; without it the role equipment's own name. `stats`: that role's panels
  (the same form as `stats` above); a panel left out uses the designer's `stats`, then the window's.
- Each role equipment can have its own blueprint layout (`equipment_designer_<role equipment>`), as
  vanilla's tank destroyers have; the window shows the layout of the design's role.
- Units, techs and production use the copies by name, as for vanilla tank roles
  (`enable_equipments`, `need`); designs of each role are listed apart in production.
- UI only: the role is the design's types, saved by the game's own command.

**What happens:**
- **Production tab:** the game lists equipment by its type, so an `infantry` archetype is in the
  infantry/artillery tab. (`interface_category` doesn't decide this; the game uses it for the
  existing production lines.) The design icon on its entry now opens the designer.
- **The window** is the chosen designer window with your title (in the tank window without the role
  dropdown), and with your archetype's slots at your positions. Only the windows that hold a slot
  show.
- **Slots:** the game gives the archetype's slots the slot windows in `module_slots` order: names
  starting with `fixed_` go to a second group. The loader adds windows to the window's GUI file
  (whichever copy the game reads, at load) up to 20 per group. Vanilla's files have: tank 9 normal
  and no `fixed_`, plane 7 and 5, ship 7 and 7. **Give every slot a position** when you have more
  slots than that: the added windows start at the first slot's place.
- **Experience:** without `xp` the game charges the type's experience (army for land types). With
  `xp` the loader answers the game's experience questions for the archetype: which pool the save is
  checked against and paid from (on every machine, in the game's own save command), which pool the
  window shows, and which icon the cost texts use. **A game rule:** in multiplayer every player needs
  the loader and the same mods, or the games go out of sync.
- **Stats:** without `stats` the window shows its own stats; with it, your rows.
- **Every other design** (vanilla tanks, planes and ships, other mods' ones) looks as without the
  loader: its title, role line and slot places come back, and the added windows stay hidden. A
  window no definition uses is left alone entirely.

**Stat names** (`stats`), the game's 78 stats; the row shows the game's own label (`STAT_*`):
`default_morale`, `defense`, `breakthrough`, `hardness`, `soft_attack`, `hard_attack`,
`recon`, `entrenchment`, `initiative`, `casualty_trickleback`, `supply_consumption_factor`, `supply_consumption`,
`suppression`, `suppression_factor`, `experience_loss_factor`, `equipment_capture_factor`, `fuel_capacity`, `recovery_rate`,
`additional_collateral_damage`, `surface_detection`, `sub_detection`, `surface_visibility`, `sub_visibility`, `carrier_sub_detection`,
`carrier_surface_detection`, `lg_attack`, `lg_armor_piercing`, `hg_attack`, `hg_armor_piercing`, `torpedo_attack`,
`sub_attack`, `anti_air_attack`, `amphibious_defense`, `naval_speed`, `naval_range`, `mines_planting`,
`mines_sweeping`, `naval_light_gun_hit_chance_factor`, `naval_heavy_gun_hit_chance_factor`, `naval_torpedo_hit_chance_factor`, `naval_torpedo_damage_reduction_factor`, `naval_torpedo_enemy_critical_chance_factor`,
`naval_weather_penalty_factor`, `convoy_raiding_coordination`, `patrol_coordination`, `search_and_destroy_coordination`, `air_range`, `air_defence`,
`air_attack`, `air_agility`, `air_bombing`, `air_superiority`, `naval_strike_attack`, `naval_strike_targetting`,
`air_ground_attack`, `air_visibility_factor`, `railway_gun_attack`, `railway_gun_attack_range`, `railway_gun_annex_ratio`, `railway_gun_hours_to_redistribute`,
`max_organisation`, `max_strength`, `maximum_speed`, `armor_value`, `ap_attack`, `reliability`,
`reliability_factor`, `weight`, `thrust`, `fuel_consumption`, `fuel_consumption_factor`, `strategic_attack`,
`carrier_size`, `submarine_carrier_size`, `acclimatization_hot_gain`, `acclimatization_cold_gain`, `night_penalty`, `build_cost_ic`

**Files and mods:** as for air scenarios: the game folder, then every enabled mod in launcher order;
a file of the same name replaces the earlier one, an entry of the same name the earlier entry,
`replace_path = "common/hoi4_loader_equipment_designers"` drops the earlier mods' files, zipped mods
can't be read. An archetype listed by two designers goes to the later one (logged).

**Checks and messages** (`loader.log`):
- At start: `equipment_designers: 1 designer(s) for 1 archetype(s) from 1 file(s) ...` and, when the
  game reads a used window, `interface/tank_designer_view.gui: 9 custom and 0 fixed slot window(s)
  before, 20 each now`.
- Before the game starts: `equipment_designers: small_arms_designer serves infantry_equipment in the
  tank window (10 slot(s), 1 fixed_, 11 placed by the definition)` (plus `; the game designs it
  anyway` for a vanilla-designable archetype), or why an archetype is skipped: not found, not an
  archetype, no `module_slots`, `the game sends archetype ... to the plane window, not the tank
  window`; and `the plane designer is not unlocked (By Blood Alone)` when a used window's DLC is
  missing.
- A slot that lands on an added window without a position, a position for a slot the archetype
  doesn't have, a title key without localisation.
- Problems in the files, with file and line: syntax, unknown keys, values out of range, unknown
  stat names, an `xp` other than army, navy or air, `roles` outside the land window.
- With `roles`: `small_arms_designer: 2 role(s) in the dropdown`, or why a role is left out (not the
  archetype or a copy of it, the same types as another role).
- When `xp` is used: `` `xp` is used: designs pay from the chosen pool; in multiplayer every player
  needs the loader and these mods``. If a part can't be resolved on a build, that option is logged
  as ignored and the rest works.
- Without definitions the feature stays idle: `no designer definitions; the designer windows are
  left alone` (no hooks, no file patch).

**Multiplayer:** everything but `xp` is UI only: designs are saved with the game's own command, which
checks only experience and modules, so every machine accepts them, with or without the loader.
`xp` changes which pool that command pays from, so with it every player needs the loader.

**Saves:** designs are ordinary equipment variants. Without the loader they stay in the save and
in production; editing them opens the old upgrade window.

**Without the loader:** the definition files are ignored (a folder the game doesn't read); the
equipment behaves as vanilla does for its type. Guard: `hoi4_loader_feature_equipment_designers`.

**Test mod:** the decision "Unlock the test small arms" (any country, No Step Back and By Blood
Alone) researches two archetypes and gives 50 army, navy and air experience
(`common/hoi4_loader_equipment_designers/hoi4_loader_test_designer.txt`):
- Production > infantry/artillery: "Test Small Arms" (`type = infantry`, ten slots and one `fixed_`)
  opens the "Small Arms Designer" with eleven slots in two rows, its own stats (3 base, 5 combat, no
  misc), navy experience, without the "Select Model" and historical design buttons, on the mod's
  own background; barrel, bayonet, grenades and scope add their pictures.
- Production > air: "Test Drone" (`type = air_transport`) opens the "Drone Designer" (plane window)
  with the engine at the top left and three cargo slots on the right of the bottom row, 4 base and
  2 combat stats, air experience, without the role line and the historical design button, on its
  own background; a cargo pod adds its picture.
Modules have no icons (a pink "?").

## Production tabs (`production_tabs`)

The production screen has four buttons for adding a production line: infantry/artillery, armor,
air and naval. Which equipment each one lists is fixed in the game by the equipment's `type`
(towed artillery is `type = { artillery infantry }` only so that the infantry tab lists it; pure
`artillery` or `anti_tank` is listed nowhere). Mods can't add a fifth button that does anything
(NOTES.md Part O).

With the loader, a mod changes **which archetypes a tab lists**, for the vanilla tabs and for
**new tabs** with its own buttons. Per tab, `add` and `remove` lists of archetypes, and
`add_types` and `remove_types` lists of equipment types (the names of `type = { ... }`: `infantry`,
`armor`, `artillery`, `anti_tank`, ..., including a mod's own types); everything else is the mod's
choice:
- **move** an archetype: `add` it to one tab, `remove` it from the tab the game lists it in;
- **copy** it into a second tab: `add` only;
- **hide** it from a tab: `remove` only (e.g. a tab of its own for the guns, without them in
  infantry).

**The definitions** (`common/hoi4_loader_production_tabs/*.txt`):
```
# The vanilla tabs are infantry | armor | air | naval; any other name is a new tab.
artillery_tab = {
    button = artillery_tab_button        # required for a new tab: a buttonType in the production view
    glow = artillery_tab_button_glow     # optional iconType, shown while a design of the tab is new
    add = { artillery_equipment anti_tank_equipment anti_air_equipment }
}
infantry = {
    remove = { artillery_equipment anti_tank_equipment anti_air_equipment }
}
# By type: every design whose types include one of these, from any mod, without listing archetypes.
guns_tab = {
    button = guns_tab_button
    add_types = { artillery anti_tank anti_air }
}
infantry = { remove_types = { artillery anti_tank anti_air } }
```
- **A design is in a tab** by the most specific entry: its archetype in the tab's `remove` (out),
  in `add` (in); else its types in `remove_types` (out), in `add_types` (in); else, for a vanilla tab,
  whether the game lists it there. Within a level `remove` wins, also across mods. So an archetype
  can be kept in a tab that removes its type, and the other way round.
- **Types** are a design's types as the game counts them: its archetype's `type` and the
  `add_equipment_type` of its modules. A type hits everything that has it: `remove_types = {
  motorized }` takes trucks, armored cars (`type = motorized`) and support equipment (`type = {
  infantry motorized support }`) out. A name the game doesn't know as a type is logged and skipped.
- **Archetypes** by name (`is_archetype = yes`), with all their designs. `duplicate_archetypes`
  copies (vanilla's `light_tank_destroyer_chassis`, ...) are archetypes of their own: list them too.
  An archetype may be in any number of tabs.
- **Ships and the rest:** a new tab whose archetypes are all ships opens the dockyard list (as the
  naval tab), every other one the military factory list. A list never shows designs of the other
  kind: a ship added to `armor`, or a tank to `naval`, is not listed there.
- **A condition** (`visible = <scripted trigger>`, any tab, vanilla ones too): the button and its
  glow show only while the trigger is true for the player's country (ROOT and THIS). Write the
  trigger in `common/scripted_triggers` as usual:
  ```
  my_artillery_tab_visible = { has_tech = gwtank }          # common/scripted_triggers/...
  artillery_tab = { button = artillery_tab_button visible = my_artillery_tab_visible add = { ... } }
  naval = { visible = my_has_navy_tabs }                    # hide a vanilla tab under a condition
  ```
  It is evaluated when the production screen updates its buttons (opening it, adding lines, the
  game's own refreshes), locally and without the game's synced random numbers, so it never touches
  multiplayer. A hidden tab's list that is open stays open until closed. An unknown trigger name is
  logged and the tab always shows.
- **Greyed out** (`enabled = <scripted trigger>`, any tab, vanilla ones too): the button stays but
  is disabled while the trigger is false (the game's own disabled look, no glow), e.g. a tab that
  is seen from the start and unlocks with research:
  ```
  my_rocket_tab_enabled = { has_tech = rocket_artillery }   # common/scripted_triggers/...
  rocket_tab = { button = rocket_tab_button enabled = my_rocket_tab_enabled add = { ... } }
  air = { enabled = my_has_air_tabs }                       # grey out a vanilla tab
  ```
  Evaluated as `visible` (same moments, locally). It only ever disables: a tab without designs or
  factories stays disabled as before. With both, `visible` wins (a hidden button stays hidden). The
  open tab keeps its list and "selected" look until closed. The tooltip is the button's own
  `pdx_tooltip` and doesn't change with the trigger; say in its text what unlocks the tab. An
  unknown trigger name is logged and the tab is always enabled.
- **Vanilla rules stay:** research, `can_be_produced`, `is_buildable`, the "show outdated" box, the
  designer button on each entry. The buttons behave as the vanilla ones: disabled when the country
  has no design of the tab (or no factories / dockyards), the glow while one is new, "selected"
  while open. The list a line's own equipment button opens (to switch a line) stays the game's.

**The button** is the mod's: add a `buttonType` (and optionally an `iconType` for the glow) to
`interface/countryproductionlineview.gui`, as for any GUI change; sprite, position and
`pdx_tooltip` are yours. The loader finds them by name anywhere in the production view; next to
the vanilla buttons (`production_win_top`) is the natural place. The vanilla row has room for one
more button at `x = 265`:
```
buttonType = {
    name = "artillery_tab_button"
    position = { x=265 y=122 }
    quadTextureSprite ="GFX_add_prod_inf_art_line"
    pdx_tooltip = "ARTILLERY_TAB"
    clicksound = click_checkbox
}
iconType = {
    name = "artillery_tab_button_glow"
    position = { x = 268 y = 123 }
    spriteType = "GFX_prod_new_equipment_glow"
    alwaystransparent = yes
}
```
More buttons need room (move the vanilla ones in the same file). At most 16 new tabs.

**Files and mods:** the game folder, then every enabled mod in launcher order; a file of the same
name replaces the earlier one, `replace_path = "common/hoi4_loader_production_tabs"` drops the
earlier mods' files, zipped mods can't be read. The **same tab in several files or mods merges**:
their `add` and `remove` lists add up, so a submod can add its equipment to its parent mod's tab.
`button`, `glow`, `visible` and `enabled` keep the first definition's (a different later one is
logged).

**Checks and messages** (`loader.log`):
- At start: `production_tabs: 1 new tab(s), 1 vanilla tab(s) changed, from 1 file(s) ...`.
- When the production view is built: `production_tabs: artillery_tab: button artillery_tab_button
  bound (with glow)`, or `no button ... in the production view ...; looked up again when the
  buttons update, the tab is off until then`.
- Before the game starts: per tab `N archetype(s) added, M removed; types added 0x8, removed 0x0`,
  and every name that is not found, is an equipment type instead of an archetype, or is not a type;
  `visible while <trigger>` / `enabled while <trigger>`, or `no scripted trigger ...; the tab
  always shows` / `... is always enabled`.
- Problems in the files, with file and line: syntax, unknown keys, `button` on a vanilla tab, a new
  tab without `button`, the same archetype in a tab's `add` and `remove`.
- Without definitions the feature stays idle: `no tab definitions; the production tabs are left
  alone` (no hooks).

**Multiplayer:** UI only. Adding a line goes through the game's own command, which checks the
country and the design, never the tab; each player sees the tabs of their own mods.

**Without the loader:** the definition files are ignored (a folder the game doesn't read); a new
tab's button shows but does nothing. Guard: `hoi4_loader_feature_production_tabs`.

**Test mod** (`common/hoi4_loader_production_tabs/hoi4_loader_test_tabs.txt`): towed artillery,
rocket artillery, anti-tank and anti-air move from the infantry tab to a "Towed guns" tab; the test
small arms (decision "Unlock the test small arms") also show in the armor tab; every `motorized`
design moves from infantry to armor by type; a ship tab takes the submarines out of the naval tab
and also lists the destroyers. The guns and the naval tab have `visible = hoi4_loader_test_tabs_visible`
(no country flag `hoi4_loader_test_hide_tabs`): the decisions "Tabs: hide the guns and naval tabs" and
"Tabs: show them again" toggle it. The ship tab and the air tab have `enabled =
hoi4_loader_test_tabs_enabled` (no country flag `hoi4_loader_test_lock_tabs`): "Tabs: lock the ship
and air tabs" greys both out, "Tabs: unlock them" enables them again. The test mod doesn't ship a copy of `countryproductionlineview.gui`:
add the elements above with the names `hoi4_loader_test_guns_button` /
`hoi4_loader_test_guns_button_glow` (tooltip `HOI4_LOADER_TEST_GUNS_TAB`) and
`hoi4_loader_test_ships_button` (`HOI4_LOADER_TEST_SHIPS_TAB`) to test the new tabs; without them
only the vanilla tab changes apply.

## Province terrain (`province_terrain`)

Change a province's terrain category at runtime, e.g. a decision turns plains into marsh. Vanilla
reads a province's terrain only from `map/definition.csv` and has no effect to change it, nor a
trigger for one province's terrain (`has_terrain` is country scope).

```
# one or several provinces
set_province_terrain = { province = 1234 terrain = marsh }
set_province_terrain = { province = 1234 province = 1235 if_terrain = plains terrain = marsh }  # only if plains now
# the provinces of a state that have one of the if_terrain categories (in a state scope, or state = 42)
42 = { set_province_terrain = { if_terrain = plains if_terrain = forest terrain = marsh } }
set_province_terrain = { state = 42 if_terrain = plains terrain = marsh }
# back to map/definition.csv's terrain
reset_province_terrain = { province = 1234 }
reset_province_terrain = { state = 42 }      # every changed province of the state (or in a state scope)

# triggers (guard them, see "Native script commands")
hoi4_loader_feature_province_terrain = yes
province_has_terrain = { province = 1234 terrain = marsh }   # the province's terrain now
state_has_terrain = { terrain = plains }                     # any province of the state (state scope or state = 42)
```

Pick the states with vanilla's state scopes, e.g. every owned state with plains turns them into marsh:
```
every_owned_state = {
    limit = { hoi4_loader_feature_province_terrain = yes state_has_terrain = { terrain = plains } }
    set_province_terrain = { if_terrain = plains terrain = marsh }
}
```

- **`terrain` and `if_terrain`** are category names from `common/terrain` (`categories = { ... }`),
  vanilla's or a mod's. Only land categories: a water category (`is_water = yes`: ocean, lakes,
  the `water_` ones) is refused, and sea and lake provinces are skipped. Land and sea are a
  separate layer of the map (coasts, naval movement, strategic regions).
- **Which provinces:** `province` (may be written several times), else the state (`state = N`,
  else the state scope). Both given: the provinces only. A state needs `if_terrain` (several
  allowed); without it nothing changes and `loader.log` says why, so a state is never switched
  wholesale by accident. With `province`, `if_terrain` is an optional check ("only if it is still
  plains").
- **What follows at once** (inside the effect): movement cost, combat (combat width, the unit
  modifiers of the category), attrition, the province tooltip ("A Marsh province in Brandenburg")
  and `has_terrain`; supply from its next update (the province is marked for it, as railway changes
  do); the AI reads the terrain when it plans. **Battles already
  running in the province switch too**: their terrain, combat width and modifiers change on the
  spot (the battle window shows it; its picture changes when it is opened again).
- **Not the map's look:** trees, ground textures and the terrain map mode come from
  `map/terrain.bmp` and the terrain textures, which the game builds at start. The map still looks
  like plains.
- **Buildings:** levels above the new category's `buildings_max_level` stay.
- **Tooltips:** "The terrain of province 1234 becomes Marsh.", "Its Plains provinces become Marsh."
  (in a state scope; the game puts the state's name in front), "Brandenburg has Plains terrain",
  "Province 1234 has Jungle terrain". Translatable: `HOI4_LOADER_SET_PROVINCE_TERRAIN`,
  `..._IF`, `HOI4_LOADER_SET_STATE_TERRAIN`, `..._IN_SCOPE`, `HOI4_LOADER_RESET_PROVINCE_TERRAIN`,
  `HOI4_LOADER_RESET_STATE_TERRAIN`, `..._IN_SCOPE` (texts in `loader_script_docs.md`).

**Storage: a global flag per changed province**, `hoi4_ptr_<province>_<category>` (e.g.
`hoi4_ptr_6487_jungle`); the effects set and clear them. Loading a save applies its flags (the most
recently set one per province). A reset clears them. Without the loader, or with the feature off,
the flags do nothing and every province has its `map/definition.csv` terrain: saves stay vanilla.
A flag set by hand (`set_global_flag`) takes effect when the save is next loaded; use the effects.

**Multiplayer:** this changes the game itself (movement, combat, supply), so **every player needs
the loader and the mods**, as with `equipment_designers`' `xp`. The change runs inside the effect,
at the same tick on every machine, and a loaded save (also a hot join) rebuilds it from the
saved flags, so all machines agree. Not tested in multiplayer yet.

**Timing:** after loading a save, the flags are applied when the game is entered, after
`on_startup`; in `on_game_loaded` (feature `game_loaded`) the terrain is already back.

**Checks and messages** (`loader.log`):
- At start: `Province terrain: province -> map +0xb8 -> terrain +0xa8, ...` (the resolved layout).
- Each game: `Province terrain: 14 categories, water bit 0x2 (... sea and ... land provinces), 1081
  state masks match`, then `province_terrain: save loaded: 37 province(s) changed by saved flags`.
  If the check fails, the feature switches itself off for the session (`DEACTIVATED`, guard `no`).
- Each change: `set_province_terrain: state 64: 4 province(s) -> marsh, 0 battle(s) switched`
  (only when something changed). Errors: an unknown or water category, a state without
  `if_terrain`, a province id that does not exist, water provinces skipped.

**Test mod** (`common/decisions/hoi4_loader_test_terrain_decisions.txt`, any country):
"Terrain: status (hover)" shows the triggers; "Brandenburg's plains become marsh" (state 64, four
provinces); "province 6487 becomes jungle" (then `has_terrain = jungle` is true); "Ethiopia becomes
marsh" (with the Italian-Ethiopian war's battles); "reset every state"; "invalid uses (see
loader.log)".

## Engine on_actions (`engine_on_actions`)

On_actions for moments vanilla never fires one for. Write them like any vanilla on_action, in
`common/on_actions/*.txt`; nothing to register. An on_action no file defines costs nothing.

```
on_actions = {
    on_construction_finished = {          # ROOT = the country, FROM = the state
        effect = {
            if = {
                limit = { constructed_building = arms_factory }
                ...
            }
        }
    }
    on_technology_researched = {          # ROOT = the country
        effect = { if = { limit = { researched_technology = basic_train } ... } }
    }
    on_battle_started = { ... }           # land battles: ROOT = each country in it, FROM = the other side's first
    on_battle_won = { ... }               # land battles: ROOT = each country of the winning side, FROM = the loser's first
    on_battle_lost = { ... }              # ROOT = each country of the losing side, FROM = the winner's first
    on_division_trained = { ... }         # ROOT = the country (a trained division deployed)
    on_division_destroyed = { ... }       # ROOT = the country (a division destroyed in battle)
    on_naval_battle_won = { ... }         # ROOT = each country of the winning side, FROM = the loser's first
    on_naval_battle_lost = { ... }        # ROOT = each country of the losing side, FROM = the winner's first
    on_ship_sunk = { ... }                # ROOT = the ship's country, FROM = the country that sank it
    on_decision_taken = {                 # ROOT = the country
        effect = { if = { limit = { taken_decision = my_decision } ... } }
    }
    on_province_captured = { ... }        # ROOT = the new controller, FROM = the old one
    on_focus_completed = {                # ROOT = the country
        effect = { if = { limit = { completed_focus = GER_rhineland } ... } }
    }
}
```

| On_action | When | ROOT | FROM | Data |
|---|---|---|---|---|
| `on_construction_finished` | a level of a building finishes in the construction queue | the country | the state | `constructed_building = <type>`, `constructed_province` (province buildings; 0 for state buildings) |
| `on_technology_researched` | a technology is researched (research, `set_technology`, ...) | the country | | `researched_technology = <technology>` |
| `on_battle_started` | a land battle starts | each country in it | the other side's first country | `battle_province` |
| `on_battle_won` / `on_battle_lost` | a land battle ends | each country of that side | the other side's first country | `battle_province` |
| `on_division_trained` | a trained division is deployed | the country | | |
| `on_division_destroyed` | a division is destroyed in battle | the country | | |
| `on_naval_battle_won` / `on_naval_battle_lost` | a naval battle ends with a result | each country of that side | the other side's first country | |
| `on_ship_sunk` | a ship is sunk | the ship's country | the country that sank it | |
| `on_decision_taken` | a decision is taken (player or AI; also missions and targeted decisions) | the country | | `taken_decision = <decision>` |
| `on_province_captured` | a province's controller changes (occupation, liberation) | the new controller | the old controller | `captured_province` |
| `on_focus_completed` | a national focus completes (daily progress, `complete_national_focus`; a joint focus per member) | the country | | `completed_focus = <focus id>` |

- **Like vanilla's on_actions:** `events`, `random_events` and `effect` as usual; fired when the
  thing happens, only while a game runs (nothing from the game's setup or while a save loads).
  Where it happens inside one of the game's update passes that a mod's effect could disturb (a
  country's construction pass, its research update, the hourly update), the on_action runs when
  that pass ends, still in the same hour. A technology from `set_technology` in a decision fires at
  once.
- **Data commands** (only inside the matching on_action; elsewhere false / 0):
  `constructed_building = infrastructure` and `researched_technology = basic_train` are triggers;
  `taken_decision = my_decision` and `completed_focus = GER_rhineland` too; `constructed_province`, `battle_province` and
  `captured_province` are values, also usable as game variables:
  `set_temp_variable = { p = battle_province }`.
- **Naval battles:** the countries come from the side's admirals, or from its fleets when it has
  none. A battle the game ends without a result (a side withdrew, equal score) fires neither.
  Vanilla's `on_navy_leader_won_combat` / `on_navy_leader_lost_combat` fire at the same moment,
  per admiral (ROOT = the admiral); these add the country scope, the enemy as FROM and fleets
  without an admiral. Likewise vanilla's `on_army_leader_won_combat` / `..._lost_combat` per general.
- **Not counted:** `instant_build` constructions (nothing finishes in the queue), air battles,
  divisions deleted, merged or disbanded by the player.
- **A name the game takes later:** if a future game version fires one of these on_actions itself,
  the loader leaves it to the game (logged at start), so nothing fires twice.
- **Multiplayer:** recorded from the game's own updates and fired in a fixed order, so every
  machine fires the same on_actions (not tested in multiplayer).

**Checks and messages** (`loader.log`): `Engine events: construction yes (...)` (the resolved
layout), `engine_on_actions: defined by scripts: on_construction_finished, ...` at the first game,
`... unavailable on this build` per event whose engine functions were not found.

**Test mod** (`common/on_actions/hoi4_loader_test_engine_on_actions.txt`): every on_action writes
a line to `game.log` (`hoi4_loader_test ev ...`) for the player and Italy, and for Ethiopia in
battles (the Italian-Ethiopian war runs from the start); naval battles and ships sunk for every
country, focuses for every country. The decision "Events: France declares war on Italy" starts an
AI-only naval war; "Events: complete Germany's first economy focus" (Germany only) completes a
focus through `complete_national_focus`.

## Map connections (`map_adjacency`)

Close and open map connections at runtime: a border between two provinces, as the impassable
mountains of `map/adjacencies.csv` (the Alps, the Himalayas), and whole states, as the impassable
states of `history/states` (the Sahara). Vanilla reads both only from the map files and has no
effect to change them.

```
# a border between two neighbouring provinces (both directions)
set_province_adjacency = { province = 6521 neighbour = 375 passable = no }   # closed
set_province_adjacency = { province = 3641 neighbour = 658 passable = yes }  # open (also a csv impassable one)
reset_province_adjacency = { province = 6521 neighbour = 375 }               # back to the map's

# a state (state = N, or in a state scope)
set_state_impassable = { state = 514 impassable = no }
64 = { set_state_impassable = { impassable = yes } }
reset_state_impassable = { state = 514 }                                     # back to history/states'

# triggers (guard the loader's one, see "Native script commands")
hoi4_loader_feature_map_adjacency = yes
province_adjacency_passable = { province = 6521 neighbour = 375 }
impassable = yes                                                             # vanilla's state trigger, follows the changes
```

- **A closed border** works like the csv's `impassable`: no land route across it (the move order
  is refused: "There is no available land route to this province"; paths go around), no attack
  across it. Opening a border the map made impassable makes it a plain border. The two provinces
  must be neighbours on the map (`loader.log` says so otherwise; nothing changes).
- **An impassable state** works like vanilla's: troops may not enter (the province tooltip says
  "Impassable: Troops may not enter"). Divisions already inside stay and may leave, as in vanilla.
- **What follows at once:** the game reads both live, so movement, attacks, supply, the AI and
  the vanilla `impassable` trigger follow inside the effect.
- **The map's lines:** the red impassable border lines follow at once (next frame, also while
  paused): along a closed border, around a state made impassable; they go away when a border or
  state opens. The game draws them with its own rules: a border gets them if it is closed or if
  exactly one side is in an impassable state (between two impassable states there are none, as in
  vanilla). The terrain itself does not change (no mountains along a closed border).
- **Resistance:** vanilla starts resistance through the scripted trigger `should_initiate_resistance`
  (`common/scripted_triggers/00_resistance_initiate_triggers.txt`, which begins with
  `impassable = no`). After every state change the loader lets the game check that trigger again
  for the state, so an occupied state that opens gets its resistance (as if it had been passable
  when it was taken), one that closes loses it. Mods that change the trigger keep their rules.
- **Tooltips:** "The border between provinces 6521 and 375 becomes impassable.", "... becomes
  passable.", "... is restored.", "Brandenburg becomes impassable.", "... becomes passable.", "...
  gets its original passability back.", "The border between provinces 6521 and 375 is passable".
  Translatable: `HOI4_LOADER_CLOSE_BORDER`, `HOI4_LOADER_OPEN_BORDER`, `HOI4_LOADER_RESET_BORDER`,
  `HOI4_LOADER_STATE_IMPASSABLE`, `HOI4_LOADER_STATE_PASSABLE`, `HOI4_LOADER_STATE_IMPASSABLE_RESET`.

**Storage: global flags**, `hoi4_adj_<low>_<high>_<0|1>` per changed border (the lower province id
first; 1 = passable) and `hoi4_imp_<state>_<0|1>` per changed state (1 = impassable); the effects
set and clear them, only while something differs from the map. Loading a save applies its flags
(the most recently set one per border or state). Without the loader, or with the feature off, the
flags do nothing and the map's borders and states stay: saves stay vanilla.

**Multiplayer:** this changes the game itself (movement, attacks), so **every player needs the
loader and the mods**. The change runs inside the effect, at the same tick on every machine, and a
loaded save rebuilds it from the flags. Not tested in multiplayer yet.

**Timing:** as `province_terrain`: after loading a save, the flags are applied when the game is
entered, after `on_startup`.

**Checks and messages** (`loader.log`):
- At start: `Map adjacency: neighbours +0x70 (count +0x7c, stride 0x30, id +0x8, type +0x10,
  impassable 4), state flag +0x30/+0x15c` (the resolved layout).
- Each game: `map_adjacency: save loaded: 5 border(s) and 0 state(s) changed by saved flags`. If
  the check that every state has its own flag fails, the feature switches itself off for the session.
- Each change: `set_province_adjacency: the border 6521-375 is closed`, `set_state_impassable:
  state 64 is impassable`. Errors: provinces that are no neighbours, a state that does not exist.

**Test mod** (`common/decisions/hoi4_loader_test_adjacency_decisions.txt`, any country): "close
Berlin's borders" (all five), "open the central Alps 3641-658", "Brandenburg impassable", "North
Africa passable", "reset all", "status (see game.log)" and "invalid uses (see loader.log)".

## Attention areas (`attention_area`)

> **Experimental.** The script syntax, the shader interface (function signatures, variables,
> helpers) and the built-in shaders' look may still change in later versions. Parts are tested in
> game (outlines, stripes, mod fill and line shaders); `shader_variables` and alpha in shaders are
> not yet. Don't build a released mod on it yet.

**The game's map shaders are only touched for mods that ask for it.** The loader patches
`border.shader` and `standardfuncsgfx.fxh` only when an enabled mod ships something in
`gfx/FX/hoi4_loader_patterns/`:
- its own shaders (`line/*.hlsl`, `fill/*.hlsl`, see **Your own shaders** below), or
- if it uses only the built-in shaders, the marker file
  `gfx/FX/hoi4_loader_patterns/patch_map_shaders.txt` (any content, even empty).

Every other player keeps the game's own shaders and gets no shader recompile. Without the patch,
`add_attention_area` still works, but areas show as plain outlines and stripes in their colour.

Mark any set of provinces on the map and move the camera there. Every look is a shader: an area
has a **line** shader for its outline and a **fill** shader for its provinces, chosen by name.
The loader ships a few, and mods add their own. Display only: nothing in the game state changes,
and nothing is saved.

```
add_attention_area = {
    id = chi_coast          # the area's name; adding it again replaces it
    line = solid            # the outline's shader (neither line nor fill given: line = solid)
    fill = band             # the provinces' shader (leave out for no fill)
    color = cyan            # yellow (default) white black red green blue cyan magenta orange purple grey pink
    # red = 0 green = 1 blue = 1               # or the colour as numbers from 0 to 1 (override color)
    # alpha = 0.6                              # 0 to 1 (default 1), passed to the shaders; the built-ins fade with it
    # shader_variables = { speed = 8 }         # values for variables the shaders declare (see below)
    area = { owner = CHI coastal = yes }
    area = { state = 124 }  # several area blocks add up
}
remove_attention_area = chi_coast      # or: remove_attention_area = all
focus_attention_area = { id = chi_coast }              # zoom to fit
focus_attention_area = { id = chi_coast zoom = 600 }   # a chosen camera height (larger = farther out)
has_attention_area = chi_coast                         # trigger
```

**Selecting provinces** (each `area = { }` block):
- `province = <id>`, `state = <id>`, `strategic_region = <id>`: any number of each, added up.
  Without any of them the block starts from every land province (every province in a state).
  `state = this` is the state in scope, e.g. inside `random_owned_state = { ... }` (outside a
  state scope it selects nothing).
- `owner = <country>` (the state's owner), `controller = <country>` (the province's controller),
  `coastal = yes/no`: keep the provinces that match all of them.
- `random_provinces = <n>`: of the provinces the block selects, keep n picked at random
  (`area = { owner = THIS random_provinces = 12 }`: twelve scattered provinces of the scope
  country). The picks are the same on every machine of a multiplayer game, but a player who joins
  a running game may see other picks.
- The selection is made when the effect runs, from the game state then. To follow later changes
  (a front line), run the effect again (for example from `on_daily`/`on_weekly`): the area is
  replaced.

**Built-in shaders.**

| line | | fill | |
|---|---|---|---|
| `solid` | the area's colour | `stripes` | the game's diagonal occupation stripes |
| `pulse` | solid, breathing | `solid` | a translucent wash |
| `dashed` | dashes marching along the line | `band` | a band inside the area's edge |
| | | `glow` | a wider, softer band that breathes |

One outline goes around the whole area, not around each province. Lines are the game's thin
province group outline (the one construction mode draws around build targets), so they show in
every map mode; up to 31 colours at a time, and where two areas share an edge the earlier area's
line shows. Fills go through the map's stripe texture, also in every map mode; a filled province
shows the area's fill instead of the game's own stripes (occupation, supply) while marked.

**Your own shaders.** A mod adds shaders as small HLSL files, or replaces a built-in with a file of
the same name. The loader adds them to the game's shaders as the game reads them at startup, so no
mod replaces a game shader file and shaders from several mods work side by side.

```
<your mod>/gfx/FX/hoi4_loader_patterns/line/<name>.hlsl
    float4 HL_Line_<name>( float4 vColor, float3 vAreaColor, float2 vUV, float3 vPos )
        // vColor: the game's border colour there (its alpha fades with zoom); vAreaColor: the area's
        // colour (its alpha: the global HL_LineAlpha, 0..1); vUV.x across the line (0..1), vUV.y along it (border texture units, see
        // BORDER_TILE); vPos: world position. Returns colour and alpha.
<your mod>/gfx/FX/hoi4_loader_patterns/fill/<name>.hlsl
    float3 HL_Fill_<name>( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask )
        // vColor: the map colour there; vUV: map position, 0..1 over the whole map (v grows
        // southwards); vMask.rgb: the area's colour, vMask.a its alpha (64 steps); Mask: for HL_EdgeDistance( Mask, vUV, max ),
        // map pixels to the area's edge (up to max). Returns the new map colour.
```

- The name is the file name: letters, digits and `_`. Use it in script: `line = <name>`,
  `fill = <name>`. Prefix your helper functions and constants with something of your own.
- **Variables.** A shader can declare up to 4 variables on a line of its own:
  `// hoi4_loader_variables: twist 1 12 3.8, speed 0 12 4, radius 0.1 0.45 0.3` (name, min, max,
  default; the default is optional and is the min when left out). In the shader each is a float of
  that name. Script sets them per area: `shader_variables = { twist = 6 speed = 8 }`; the block
  accepts every name any loaded shader declares (plus `color`), values are clamped to the range.
  Variables named `red`, `green`, `blue`, `alpha` default to the area's colour, so a shader can
  keep the colour and add one more value. A shader that declares none gets the colour and alpha as
  before. Precision: fills 64 steps across min..max; lines the first three exactly (any value), the
  fourth in about a million steps. The variables replace the colour channels, so a line shader with
  variables gets no `vAreaColor` colour, and a fill shader's `vMask` holds the variables normalised.
  Names: lowercase letters, digits and `_`, not a shader word (`min`, `max`, `float`, ...).
- **What a shader may use:** HLSL itself; `sampler2D`, `tex2D`, `tex2Dlod`, `tex2Dlod0`,
  `tex2Dbias`, `tex2Dgrad` (the game's DX11 macros); `vGlobalTime` (seconds, for animation),
  `MAP_SIZE_X`, `MAP_SIZE_Y`, `vec2`/`vec3`/`vec4`, `mod`, `fmod_loop`, `cam_distance`,
  `CalculateOccupationMask` (the game's stripe pattern); fills also `HL_EdgeDistance`; lines also
  `BORDER_TILE` and `HL_LineAlpha`. Nothing else of the game's shaders: other names differ between
  the shaders the code ends up in.
- **Compile check.** Before the loader patches the game's shaders, it compiles every mod shader
  against exactly that interface (the system's DirectX compiler, `d3dcompiler_47.dll`). A shader that
  fails is logged with the compiler's error (`shader_patterns: ... failed the compile check`) and
  left out: areas using it draw `solid` (line) or `stripes` (fill) instead, and a failing
  replacement of a built-in gives the built-in back. So a broken mod shader can't break the map.
  Without a compiler, every mod shader is left out (built-ins only). The check can't see a name
  clash with the game's own shader code: prefix your helpers.
- `border.shader` includes `standardfuncsgfx.fxh`, so the border's pixel shader holds the fill
  shaders as well as the line shaders: helper names must be unique across both kinds (the compile
  check catches a clash and leaves the later shader out).
- A line colours inside the game's border strip; it cannot make the strip wider. Wide effects
  along the edge (a glow, a scorched zone) belong to the fill, with `HL_EdgeDistance`.
- The files must not contain `[[` or `]]` (they would end the game's code block); such files are
  left out with a log line. Up to 32 line and 32 fill shaders, built-ins included; ids follow the
  name order, so every player with the same mods agrees.
- The loader finds shaders in the mods enabled in the launcher (`dlc_load.json`). The startup log
  lists them (`shader_patterns: fill pattern 1 = ...`). An unknown name falls back to `solid`
  (line) or `stripes` (fill), with a log line.
- Check a shader before shipping it: `loader.log` has the compile check's result for each one,
  and the loader's test tool can splice it into the game's cached shaders for `fxc` (`DEVELOPING.md`).
- The first start after adding or changing a shader is slower: the game recompiles its map shaders.
- Examples: the test mod's (`mod/hoi4_loader_test/gfx/FX/hoi4_loader_patterns/`) `matrix_rain`, `inferno` and `fire_edge` (fills),
  `marching_ants`, `fire_line` and `dna_helix` (lines; `dna_helix` uses `vUV` as along/across coordinates for a turning double helix). `fire_edge` with `fire_line` on top is a fire line: the fill
  scorches and lights the land along the edge with `HL_EdgeDistance`, the line is the burning core.

**The camera.** `focus_attention_area` moves only the camera of the player whose country is the
scope (as vanilla `goto_state`), so it is safe in multiplayer. It centres the area and sets the
camera height to fit it; the game's height limits apply. When the area is scattered (its centre
is far from all of its provinces, like Gotland plus Hainan) the camera stays where it is.

**Not saved.** Areas belong to the session: they are gone after loading a save or starting another
game. Add them again from `on_startup` and from `on_game_loaded` (feature `game_loaded`). In
multiplayer every machine runs the same effects, so every player sees the same areas.

**Don't let `has_attention_area` drive game logic in multiplayer.** A player who joins a running
game (hot-join) has no areas: they were never added on that machine. So the trigger can be false
there while it is true for everyone else, and anything that changes the game state on it (an
effect, an `available` or `allowed` check, AI weights) would run differently on that machine.
Use it for display only (`visible` of decisions or GUI), and keep game logic on your own flags
or variables, which are saved and synced.

**Guard** native commands with `hoi4_loader_feature_attention_area = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_attention_area.txt`). Without the loader the
effects are dropped (nothing is marked) and `has_attention_area` is dropped too, so keep it next
to the guard.

Examples: the test mod's "Attention Areas" decisions
(`mod/hoi4_loader_test/common/decisions/hoi4_loader_test_attention_decisions.txt`): China's coast,
Sweden's controlled coast, Gotland plus two provinces, each built-in fill, matrix rain (a state, all
of China, a random state, a random country), inferno, a fire line and a DNA helix border (both with
`shader_variables`), clear all.

**Hovering a railway queue entry** (with `attention_area` on as well) outlines the line's provinces
on the map with the game's thin province outline in white (a colour slot the loader appends to the
map renderer's colour table; no vanilla colour changes), for building, upgrading and dismantle
entries alike. It is drawn on this
machine only, from the UI; nothing in the game state changes. It goes away a moment after the
pointer leaves the entry. A right-click on the entry moves the camera to show the whole line (a line
too long to fit is centred at the highest zoom) instead of the game's centring on its start.

## Globe view (`globe`)

The map as a planet: zoom out far enough and the flat map folds into a sphere in front of a
background of the mod's choice; zoom back in and it is the game's flat map again. The point the camera
looks at stays on top, facing you, so panning turns the planet (east and west all the way round,
north and south up to the poles) and zooming toward the cursor works as usual. The planet is built
from the map as it is: the map's width is the equator, its north and south edges are the poles
(stretched there, as on any flat world map wrapped round a ball).

**When it is a planet:** above `globe_height`, wherever the camera is; never below `flat_height`.
While flat, the camera stops where the view reaches the map's north or south edge (as vanilla's
stops at its edge), so the frame beyond it is never seen; only a view taller than the map (or past
a narrower planet's east or west edge) folds it earlier. It folds in over `transition` seconds and stays a planet until you zoom in below
85% of the height it became one at, so it does not flicker at the threshold. In between, only the
short fold shows a partly curved map.

**A mod turns it on** with a file in `common/hoi4_loader_globe/` (any name; several files and
blocks: later keys replace earlier ones):

```
globe = {
	default = yes          # a game starts as a globe (no: flat until set_globe_view = yes)
	flat_height = 400      # never a planet below this camera height
	globe_height = 2500    # always a planet above it (vanilla's highest is 3000)
	transition = 0.35      # seconds the map takes to fold in or out (0: at once)
	north = 90             # latitude of the map's north edge
	south = -90            # latitude of the south edge (e.g. 82 / -60: the map ends there and
	                       # polar seas fill the rest of the planet)
	background = "gfx/my_mod/space.png"   # optional: drawn behind the planet (PNG, JPEG, BMP)
	polar_cap_north = 85   # optional: ice from this latitude to the north pole (left out: only sea)
	polar_cap_south = -68  # optional: ice from this latitude to the south pole
	                       # (polar_cap = 85 sets both: 85 and -85)
	polar_cap_color = { 0.72 0.77 0.82 }   # optional: the ice's colour (red green blue, 0..1)
	polar_sea_color = { 0.14 0.19 0.27 }   # optional: the polar seas' colour
	overview_height = 2500        # optional: from here all planets are shown (see "Planets")
	overview_full_height = 3000   # the whole overview fits the view here (vanilla's highest camera;
	                              # NFrontend.CAMERA_MAX_HEIGHT can raise it, see camera_range)
	name_font = "gfx/fonts/hoi_mapfont4"   # optional: the planets' names (the game's map font)
	planet = { ... }              # optional, up to 16 (see "Planets"); none: the whole map is one
	space = { x = 0 y = 4608 width = 5376 height = 2048 }   # optional: the space map (see "Space")
	space_height = 2600           # where a planet's globe hands over to the space map
}
```

Without such a file in an enabled mod the loader leaves the map shaders alone and the map stays flat
(`loader.log`: "no enabled mod has a common/hoi4_loader_globe file"). The `background` path is looked
up as the game would: the last enabled mod that has the file, else the game folder. Without it the
game's own sky (clouds) stays behind the planet. The image is laid over the screen behind the
planet and drifts slowly as the planet turns; any size up to 8192 pixels, a dark starfield works well.

```
set_globe_view = yes   # country scope: that country's players see the globe; no: the flat map
is_globe_view = yes    # country scope: true if that country's view is the globe

# guard (see "Native script commands")
hoi4_loader_feature_globe = yes
```

- **Who sees it:** the view follows the local player's country: its `set_globe_view`, else the mod
  file's `default`. Each player of a multiplayer game sees their own country's choice.
- **Saved:** `set_globe_view` sets a global flag, `hoi4_globe_<TAG>_1` (globe) or `hoi4_globe_<TAG>_0`
  (flat), and clears the other one, so a decision can turn a game into a globe for good. Loading a
  save reads the flags (the later one if both are there). Without the loader they are unused flags.
- **Display only:** nothing in the game state changes besides the flag; every machine sets the same
  flag in the same effect, so multiplayer stays in sync whether or not other players have the loader.
- **Tooltip:** "The map is shown as a globe." / "The map is shown flat." Translatable:
  `HOI4_LOADER_SET_GLOBE_VIEW_ON`, `HOI4_LOADER_SET_GLOBE_VIEW_OFF`.

**What curves:** everything the game draws on the map in 3D: terrain, borders, rivers, trees, state
and country names, arrows, units, buildings, particles, and the shaders of mods that replace these
files (the loader patches whichever copy is loaded, as for attention areas).
- Names, arrows, routes and particles (drawn without a depth test) are dropped beyond the planet's
  horizon, so nothing shows through it.
- The sea: the game's water surface is a coarse grid that would sink under the curved seabed, so on
  the planet it is not drawn; the seabed shows the sea in the colour map's sea tint, as dark as the
  game's water. Map modes, sea zones and borders on the sea stay.
- Things beyond the map's edges (the frame with the logo, the filler water) are not drawn.
- **Polar seas and ice:** with `north` / `south` short of the poles the map covers only that band and
  is never covered; the rest of the planet round each pole is open sea (`polar_sea_color`), with ice
  from `polar_cap_north` / `polar_cap_south` to the pole (soft, gently wavy edge; `polar_cap_color`).
  They are drawn by the loader in the sky's shader (no game geometry there), so they hold nothing: a
  click there selects nothing. The colours are drawn as given (not lit by the sun), darkened to about
  what the sun makes of the terrain; the defaults match vanilla's sea. With `north = 90` and
  `south = -90` there are no polar seas (the map's top and bottom rows are stretched round the
  poles).
- **2D icons** (city names, victory points, ports, unit counters, combat icons, ...) are placed by the
  game for the flat map, so while it is a planet they are hidden: during their update the game's
  cameras report a very great height, and each icon hides by its own vanilla cutoff
  (`NGraphics ..._CUTOFF`). They come back with the flat map.

**Picking:** hovering, clicking a province (the state view) and selecting find what is under the
cursor on the planet. A click or hover in space, past the planet's rim, or on the polar seas and
ice finds nothing.

**Moving the camera** works as on the flat map: dragging with the middle mouse button, edge panning
and zooming toward the cursor use the game's own (flat) camera movement, which turns the planet
smoothly; over the wrap line too. Zoom toward the cursor aims at the flat map point under it, so on
the planet it lands near, not exactly on, the place under the cursor.

**Planets** (NOTES.md Part T). A map can hold several worlds, each a rectangle of the map (for
example several copies of the world stacked north to south, with lake provinces between them, so no
division or ship can cross: `tools/make_planets_map.py` builds such a test map, and `large_map` lets the
engine load a map that large). Each `planet` block names one:

```
planet = {
	name = PLANET_EARTH_B          # localisation key: its name in the overview
	x = 0  y = 2304  width = 5632  height = 2048   # map pixels, y counted from the map's bottom
	north = 82  south = -60        # optional: its own latitudes (else the globe block's), and
	polar_cap_north = 85           # polar_cap / polar_cap_north / polar_cap_south likewise
	overview = { x = 0.7 y = 0 size = 1 }   # its place and diameter in the overview (else in a row)
	image = "gfx/my_mod/earth_b.png"        # optional: shown instead of its map in the overview
}
```

- **Flat:** the camera stays on the planet it is on (its look-at inside the planet's rectangle; a
  planet narrower than the map wraps east-west within itself). A planet's edge looks like vanilla's
  map edge.
- **Globe:** the planet the camera is on folds into its own sphere, as above; the others are not drawn.
- **Overview** (from `overview_height`): every planet at its `overview` place, as a disc (the planet
  seen from afar, live) or its `image`; its name, localised and in capitals, curved across it as the
  game writes country names. The game's own country and state names are hidden there. Zooming out
  further shrinks the layout until all of it fits at `overview_full_height`.
- **Switching:** zoom in (the wheel) over a planet in the overview: it becomes the planet the camera is
  on, shown as it was in the overview (it does not turn), down to its globe and its flat map. Zooming
  in over empty space pulls toward the closest planet, a little more with each step. While another
  planet is on screen the camera holds still (dragging would turn the planet under the others); once
  the others are out of sight, dragging, edge panning and zooming toward the cursor work as on the
  globe. Hovering and clicking find provinces on every planet shown.
- Without `planet` blocks the whole map is one planet (everything as above, nothing else changes).
- The images go in one texture of 512 x 512 cells (any size is scaled; transparency is kept). The
  names are laid out by the loader from the planets' `name` keys in the game's map font (`name_font`, a
  BMFont `.fnt` with an uncompressed 32-bit `.dds`, the copy the game would load: a mod's first), upper
  case, in the font's own colours as the game's country names are; Georgia if the font cannot be read.
- **Room for the overview:** vanilla's camera stops at 3000. A mod that raises
  `NDefines.NFrontend.CAMERA_MAX_HEIGHT` (e.g. to 6000) gets a longer overview; `camera_range` moves the
  far plane with it.

**Space** (NOTES.md Part U). A mod can make a rectangle of the map **the space map**: sea provinces
in their own strategic regions (space zones), with a hole for each planet (`orbit = { x y radius }` in
the planet's block: the hole's centre and the radius of the planet's disc there). The disc covers
everything within its radius from any angle, so whatever lies in the hole (provinces that are only
there for the game, such as spaceport docks) is out of sight when the radius reaches the hole's
corners. **A planet's size in space** is its `radius` (the camera's change of height between its
globe and space follows it, as does its name); its hole should be as big. The planets test
(`tools/make_planets_map.py`, `--planet-sizes 5,3`: each hole's side in cells) builds one: a grid of
space provinces, each hole ringed by hidden ports (their spaceports' naval bases, see the generator) under a disc reaching
its corners, spaceship hulls and units, and a production tab of their own (`production_tabs`: the
space hulls out of the naval tab, a button at x = 265 in its copy of the production view).
- **Jumps:** when the game moves the camera to something on another planet or on the space map (a
  fleet, an air wing, a province: double-clicking it, an event's "go to"), the camera goes there at
  once, flat on that planet or over the space map (kept on the current planet, it would glide to its
  edge and stay). Onto a planet's disc in space (its docks lie under it) it shows the planet in space,
  at the height zooming out of its globe arrives at. Log: `globe: the camera sent to <planet> (x, z)` /
  `to the space map (x, z, height h)`.
- **Planet -> space:** zoomed out past `space_height` over a planet's globe, the camera moves over the
  planet's orbit in the space map, at the height where the planet's disc there looks exactly as the
  globe did. From there it is an ordinary flat camera over a sea: the game draws the space zones,
  their borders, the fleet counters and the naval map mode, and missions are given per zone as at sea.
  The loader draws every planet with an orbit as its globe in its hole (centred on the map's level, so
  from any angle it covers its whole hole; turned as it was last looked at, its name on it), and the
  background image over the space map's ground, glowing as the sky beside it does. Fleet counters show
  over space as over any sea (at the game's own zoom cutoff); so does the naval map mode (the zones'
  borders, missions, patrolled and dominated zones), the game's water drawn over space with only its
  map mode layers. Over space the game
  draws only the planets' terrain for their discs, and only while a disc is in view: their icons,
  cities, trees, shadows and railways are left out (drawn at full detail when zoomed in, they would
  cost most of the frame rate).
- **Space -> planet:** zooming in with the cursor on a planet's disc below the matching height goes
  back to that planet's globe, then its flat map. Only zooming in does: moving over the disc low down
  (to look at the ships by it) stays in space.
- With `space` the Part T overview is not used. Hovering and clicking a disc find that planet's
  provinces; the space map is picked by the game as any map.

**Planets at runtime** (NOTES.md U31). A planet can appear, disappear and change its look during the
game, by global flags (saved with the game, the same on every machine; script sets them with
`set_global_flag`):

```
planet = {
    ...
    shown_by = my_station_started     # hidden until this global flag is set
    hidden_by = my_planet_destroyed   # hidden while this global flag is set
    stages = {                        # its look by a global flag's value
        flag = my_station_stage       # set_global_flag = { flag = my_station_stage value = 1 }
        1 = { image = "gfx/my_mod/station_frame.png" enter = no }   # drawn as the image, closed
        2 = "gfx/my_mod/station.png"  # drawn as the image (enter defaults to yes)
        3 = { }                       # drawn as its map, as without a stage
    }
}
```

- **Hidden:** not drawn anywhere (globe, overview, space map: its orbit is plain space there, with
  the space sea's map mode colours; what lies at it, such as its docks and their names, is not
  drawn), no name; the camera can't go there (jumps, zooming in, the
  overview skip it); a camera on it when it hides goes to the space map (else to an open planet). Its
  provinces, states and units still exist: what happens to them (owner, buildings, units) is the mod's
  script.
- **A stage** (the flag's value matches): its image (PNG, JPEG or BMP, square, transparent around it)
  replaces the planet over the space map (on its sphere, facing the camera) and in the overview;
  `enter = no` keeps the camera off it (it is shown, its name too). A value with no stage, or the flag
  not set: the planet as usual.
- Checked a few times a second. `loader.log`: `globe: <planet> at runtime: shown by ..., hidden by
  ..., N stage(s) by ...` at start, `globe: <planet> hidden` / `shown, stage 1 (its image), closed`
  when it changes.

**Limits:**
- DirectX 11 only (the Windows default). With the DX9 or OpenGL renderer the map stays flat
  (`loader.log` names no device).
- Lighting is the flat map's (the sun comes from the same side everywhere); day and night still
  follow the longitude.
- 3D models stand upright as on the flat map; they are only drawn close up, where the map is flat.
- Edge panning and dragging at planet heights turn the planet quickly (the game moves the camera
  by flat map distances).

**Checks and messages** (`loader.log`):
- At start: `Globe: map ... cameras +0x10/+0x230/+0x450 ...` (the resolved layout), `globe: on
  (default globe, flat below height 400, a globe from 2500, the flat view kept on the planet, ...)`, `globe: Direct3D 11 device ..., constant buffer in slot b13`, `globe: background ...
  (1024x1024) in slot t20`, and one line per map shader patched (also `standardfuncsgfx.fxh`,
  `sky.shader`, `pdxwater.shader`).
- Problems in the settings files: `globe: <mod>/<file> line 3: unknown key 'wobble'`; a background
  no mod has: `globe: the background ... is in no enabled mod nor the game folder`.
- In a game: `globe: 2 planet(s) on the 5632 x 4352 map: PLANET_EARTH_A (0,0 5632x2048), ...`,
  `globe: 2 planet name(s) drawn`, `globe: first globe frame (camera height ..., background on)`.

**Test mod** (`common/hoi4_loader_globe/hoi4_loader_test_globe.txt`: default globe, 400 / 2500,
0.35 s, the map from 82 N to 60 S with polar seas and ice from 85 N and 68 S, background
`gfx/hoi4_loader_test/space.png`, which is not in the
repository: put any image there; decisions in `common/decisions/hoi4_loader_test_globe_decisions.txt`): "Globe: flat map",
"Globe: back to the globe", "Globe: status (see game.log)".

## Camera range (`camera_range`)

A mod may raise how far the camera zooms out (`NDefines.NFrontend.CAMERA_MAX_HEIGHT`, vanilla 3000),
but the map camera's far plane is fixed at 4000 in the game, so from about 3000 up the far side of
the map is cut off. With the loader the far plane follows the define (vanilla's ratio: 4/3 of the
highest camera; 6000 gives 8000). Nothing to turn on; at vanilla's height nothing changes. `loader.log`:
`camera_range: CAMERA_MAX_HEIGHT 6000: the map camera's far plane 8000 instead of 4000` (in the first
game frame).

## Map distances from a table (`map_distance`)

The game measures distances on the map (each province's nearest building of a country, supply's hubs,
and a few other places) with a square root of its own, in fixed point, that takes about 40 ns each.
Whenever a province changes hands the game rebuilds a country's table of the nearest of its buildings
for every province, on the main thread: on a big map at war that is tens of millions of distances a
day, and the whole game waits for them. With the loader they come from a table: the same
numbers, bit for bit (every possible input checked against the game's code), about 3 ns each once the
table is filled (8 MiB, filled as distances are asked for). Nothing to turn on; it applies to every map,
vanilla's too, and changes nothing the game computes, so players with and without the loader stay in
sync in multiplayer. It pays where supply asks many distances: on a 6-copy test map at war (about 20
million a day) 25% less real time per in-game day; on vanilla and on 5 copies in peace (well under a
million a day) no measurable change. `loader.log`: `map_distance: map distances from a table (...)`;
`map_distance = 0` under `[features]` turns it off. `[diagnostics] game_speed = 1` logs the real time
per 10 in-game days (and the distances asked for), to compare.

## Nearest buildings updated, not rebuilt (`nearest_buildings`)

Every country keeps a table with each province's nearest province of its own that has one of a few
buildings (the game's code; supply and the AI read it). When a province with such a building changes
hands, the game rebuilds both countries' tables in full: every province against every one of the
country's buildings, on the main thread. On a big map at war that is millions of distances per
rebuild, and the whole game waits for them. With the loader the table is updated from what changed:
the provinces whose nearest building stayed are compared with the gained or moved buildings only,
and the rest are measured as the game does. The result is the game's own table, entry for entry,
ties too (the first building in the game's list order wins), so players with and without the loader
stay in sync in multiplayer. Nothing to turn on; it applies to every map. On the 6-copy test map at
war 18% less real time per in-game day (with `map_distance`); on vanilla no measurable change (the
tables are rarely rebuilt there). `loader.log`: `nearest_buildings: nearest-building tables updated
from what changed (...)`; `nearest_buildings = 0` under `[features]` turns it off. With
`[diagnostics] game_speed = 1` the game speed line counts the updates; `nearest_check = 1` beside it
also runs the game's full rebuild every time and logs any difference (for testing a new game version;
it costs the time saved).

## AI theatre queries in parallel (`theatre_queries`)

Once an hour the game hands the AI of every country to its job workers. Its theatre update asks, for each
naval base of a country and its allies, which province of a region is nearest to it; on a big map these
are hundreds of questions per country, answered one after another by one worker while the rest of the
game waits for it. With the loader they are answered ahead, in batches, by up to 8 helper threads of the
loader's own, and the game's loop takes the answers in its own order and makes its own decisions with
them. The answers are the game's (checked in game: 10.8 million answers on the 6-copy test map, none
different), so players with and without the loader stay in sync in multiplayer. Nothing to turn on; it
applies to every map. On the 6-copy test map about 3.5% less real time per calm in-game day; at war no
measurable change. `loader.log`: `theatre_queries: the AI theatres' base queries answered from batches on
N helper threads (...)`; `theatre_queries = 0` under `[features]` turns it off. With `[diagnostics]
game_speed = 1` the game speed line counts the queries; `theatre_check = 1` beside it also asks every
query the game's way and logs any difference (for testing a new game version; it costs the time saved).

## AI state resources looked up once (`ai_state_resources`)

When the AI weighs an area (its theatre update, and nine other places) it adds up each state's
resources. For every resource type the game looked up the state's record in its controller's list, one
entry at a time, and two factors of that record, the same three answers each time. With the loader they
are looked up once per sum and reused for the other resource types; nothing is kept between sums or
shared between threads, so the answers are the game's (checked in game: 36.6 million, none different) and
players with and without the loader stay in sync in multiplayer. Nothing to turn on; it applies to every
map, and helps most where countries own many states. On the 6-copy test map about 9% less real time per
calm in-game day and 5% to 14% less at war. `loader.log`: `ai_state_resources: a state's record and
factors computed once per resource sum (...)`; `ai_state_resources = 0` under `[features]` turns it off.
With `[diagnostics] game_speed = 1` the game speed line counts the sums and lookups;
`ai_resources_check = 1` beside it also computes every remembered answer the game's way and logs any
difference (for testing a new game version; it costs the time saved).

## Several hours per frame (`ticks_per_frame`)

At the top speed the game advances one in-game hour per frame and draws a whole frame between hours. On a
big map that frame is a third of the time. A player can let the loader run several hours per frame
instead, in `loader_config.ini`:

```
[ticks_per_frame]
budget_ms = 100   ; run further hours while less than 100 ms have passed since the frame's first
max_ticks = 24    ; at most this many hours per frame
```

It applies only at the top speed, in single player (a game with one player), and stops at once when the
game is paused. The hours are the game's own, in the game's order; only frames between them are left out,
and the game still draws frames inside long hours (about 20 a second). Off by default (`budget_ms = 0`);
there is nothing for a mod to do. On the 6-copy test map with 100 ms: about 19% less real time per calm
in-game day and 11% less at war. `loader.log`: `ticks_per_frame: at the top speed, in single player, hours
run one after the other for up to N ms (...)`; with `[diagnostics] game_speed = 1` the game speed line
counts hours and frames. A prototype: events that pause the game may let a few more hours pass first.

## Supply updated weekly for inactive countries (`supply_inactive`)

Every in-game hour the game recomputes the supply of every country that owns a state: it resets the
country's supply record, rebuilds its supply graph and runs its supply flow search, then merges the
records into the provinces. On a big map most of that work is for countries nobody looks at. A mod can
mark such a country with the country flag `hoi4_loader_supply_inactive`:

```
set_country_flag = hoi4_loader_supply_inactive   # its supply recomputed once a week
clr_country_flag = hoi4_loader_supply_inactive   # every hour again, from the next hour
```

A marked country's record is recomputed in full once a week (at an hour of its own, spread over the
week and the day); in the other hours the game keeps merging the record of its last full update, so its
armies keep the supply they had then, not none. It is also recomputed in full at the first hour after
the game is loaded or started, when its number of owned states changes, and at the next hour after the
flag is cleared. The decision depends only on game state (the flag, the date, the country's position in
the game's country list, its state count), so in multiplayer every machine with the loader and the mod
decides the same; players without the loader would not, so a multiplayer game needs it on every
machine. Without the flag nothing changes.

Left out with the record are the country's units' hourly supply step: their convoy demand (they keep
the convoys of the last full update) and their entry in the supply area they stand in. So a marked
country's division standing on an active country's ground would not be entered in that country's supply
area until the weekly update: mark a country only while none of its divisions stand on active ground.

Which countries to mark is the mod's choice. Supply that is a week old is fine where no player looks
and nothing moves much (a calm planet, a far continent); clear the flag before players arrive or a war
starts there. The planets test map (`tools/make_planets_map.py`) marks every country that owns no state and has no division on
an active planet, re-checked once a day: a planet is active if a human country, a country in a faction
with one, a subject or overlord of one, or a country at war with one owns a state there, or if a human's
division, an ally's or an enemy's stands there (`divisions_count`). A planet's spaceport docks count as
the planet; other states without a planet (the Death Star's) count as active.

`loader.log`: `supply_inactive: countries with the flag hoi4_loader_supply_inactive get their supply
updated weekly (...)`, and a line when a country is marked or the mark is cleared (`supply_inactive: TAG
marked inactive ...` / `... active again ...`, the first 200 of a session). With `[diagnostics]
game_speed = 1` the game speed line counts the country-hours updated in full and kept.
With `game_speed` the line also gives the time spent in supply's hourly update. `supply_inactive = 0`
under `[features]` turns it off.

What it gains depends on which countries are marked. The game searches every country's supply in
parallel and the hour waits for the largest search, so leaving small countries out frees worker time but
shortens the hour only when the largest countries are among them, or when there are more countries than
cores. Measured on the 6-copy planets map (one country per planet; NOTES.md V20.4): every planet inactive
(observe), supply's hourly update 60% faster and a 10-day window 12.7% faster; a human on one planet (four
of six marked), supply 6-8% faster and no measurable change in game speed, calm or at war.

## Ship domains (`ship_domains`)

A mod can have navies that never mix: ships in space beside the navy at sea, river boats beside it,
an airship fleet. Each **domain** names its ship archetypes and the continents its naval bases are on;
every other ship and base belongs to no domain (the ordinary navy).

```
# common/hoi4_loader_ship_domains/*.txt
space = {
    archetypes = { space_hull_light space_hull_cruiser space_hull_heavy }   # ship archetypes
    continents = { space }               # map/continent.txt: the states its naval bases are in
    terrains = { space_deep space_asteroids }   # its waters: sea provinces of these terrains (optional)
    open_air_bases = yes                 # optional: its air bases also take planes of no domain
}
```

- **Built ships** (production lines, ships delivered as equipment, `create_ship`) go to a naval base,
  task force or fleet of their own domain. A line's deployment target is used if it fits; otherwise
  the ships go to the best base of their domain the country may use (the game's own rule: the
  highest level, the first on a tie). A domain's base is usable by the country that controls its
  province (the game's own rule, "in the capital's area", never passes for a base on another world;
  allies' bases of a domain are not used). With no base of their domain the ships go into the
  stockpile.
- **Refused** (the command can't be executed, as any command the game refuses): moving ships into a
  task force of another domain (also detach and merge), putting task forces of two domains into one
  fleet (also the fleet window's reorganisation, a new fleet from selected task forces and ships, and
  a new fleet in a theater: right-click on a theater's fleet list, "New Theater"), merging task forces
  of two domains, a fleet's home base in another domain, and a naval
  line's deployment target in another domain (a fleet or a naval base). A theater or "Auto" stays
  allowed: the delivery picks a base.
- **The "Deploy target" list** of a naval line shows only fleets and naval bases of the line's domain,
  and for a domain also its bases the country controls (UI only; choosing one works).
- **Home bases:** a fleet of a domain keeps a base of its domain. Where the game picks a base itself
  (the nearest base of an automated fleet, a task force put into another fleet, the reserve fleet's
  moves), a base of another domain becomes the best base of the fleet's own.
- **Planes:** a domain's `archetypes` may list plane archetypes too (e.g. `space_fighter_airframe`).
  A plane of a domain may only use air bases of its domain, every other plane only bases of none: a
  carrier's base is its ship's domain, a land air base its state's (by the continents). With
  `open_air_bases = yes` a domain's air bases (its carriers, its land bases) also take planes of no
  domain, so the ordinary planes fly everywhere (its own planes, if it lists any, still only from its
  bases). Moving a
  wing there and deploying new wings from the stockpile there are refused, as the game refuses any
  it doesn't allow; a base's "Create new Air Wing" list and its quick-deploy buttons leave out plane
  types of another domain (a wing type's domain: of the domain archetype its `need` holds). A hidden
  entry keeps its row (an empty row where it was). **Any ship can be a carrier** without the loader:
  a module with `add_equipment_type = carrier` and `carrier_size` (the game's carrier test reads the
  design's types), e.g. a hangar on a cruiser's custom slot; planes for it need `carrier_capable =
  yes` and a wing type (`common/units`) that needs their airframe, as vanilla's `cv_fighter`.
- **A map mode of its own:** `map_mode = { button = <name> glow = <name> naval_look = <name> }` in a
  domain's block. The mod adds a `buttonType` of that name (and optionally a `containerWindowType`, the
  glow, shown while the mode is on) to its copy of `interface/mapmodes_interface.gui`, inside
  `MapmodesInterface_Ingame`. Its tooltip is the naval button's with the keys read as `KEY_<domain>`
  where the mod defines them (`MAPMODE_STRATEGIC_NAVY_<domain>`, `..._DESCRIPTION_<domain>`,
  `MAP_MODE_CLICK_INFO_<domain>`, `SHORTCUT_<domain>`). `naval_look` (optional): a `buttonType` in each
  layout window of the bar (`3_button_mapmode`, `4_button_mapmode`) over the naval button, its
  unselected look (`GFX_mapmode_buttons_deselected_big`, `frame = 3`), shown while the mode is on
  instead of the naval button's selected look; clicking it leaves the mode for the naval one. Turning
  the mode on (or off) also opens the first theater of the mode when the one shown is not. The Navy
  Overview lists the mode's task forces (the domain's in its mode, else the navy's), built when it opens.
  The button turns the domain's map mode on: the game's naval map mode for the domain, the camera to
  the space map (the current planet's orbit) when there is one. While it is on the naval outliner
  lists only the domain's theaters (the naval mode otherwise only the theaters of no domain), and the
  planets' seas are greyed on the globe and over space. A second click, a click on any button of the
  map mode bar or another map mode turns it off. Log: `<domain>: map mode button <name> bound`,
  `the <domain> map mode on` / `off`.
- **Admirals of its own:** `leader_flag = <character flag>` in a domain's block. Admirals whose
  character has that flag (hidden; `set_character_flag`, `clr_character_flag`, `has_character_flag`)
  are the domain's: its fleets take only them, every other fleet only admirals without a domain's flag.
  Otherwise they are ordinary admirals (skills, traits, every effect and trigger). Every path that
  sets a fleet's admiral is checked (the player, the AI, the game), and the fleet commander picker
  lists only the fleet's domain's admirals. A ship's captain promoted to admiral becomes the admiral
  of the ship's domain (by its hull's archetype; a ship of no domain: a plain admiral). Log: `an
  admiral on a fleet of another domain refused`, `a captain promoted from a ship of domain N is its
  admiral`.
- **`on_domain_admiral`:** an on_action fired right after the loader makes an admiral a domain's (a
  promoted captain): ROOT = the admiral (unit leader scope), no FROM. The game rolls a new admiral's
  personality before that, from every trait it is `allowed`; a mod whose domain has traits of its own
  (`allowed = { has_character_flag = <the domain's flag> }`, vanilla's navy traits with the opposite)
  swaps it here, e.g. `remove_unit_leader_trait` the navy's, `add_unit_leader_trait` one of its own.
  The trait tree shows a leader only the traits it is allowed, so a domain's tree can share the
  navy's rows.
- **Officer Corps rosters of its own:** `officer_corps = { admirals = <button> captains = <button> }`
  names two buttons the mod adds to `countryofficercorpview.gui` (e.g. copies of Navy Command's
  `commander_roster_navy` and `commander_roster_ship` in a section of its own, other names). A click on
  one is a click on Navy Command's button (the game's own admiral and captain windows) for the
  domain: the admiral window lists only the domain's admirals (its `leader_flag`), the captain window
  only its ships; Navy Command's buttons then list only admirals and ships of no such domain. A click
  for the other list while the window is open switches its list. A domain without these buttons stays
  in Navy Command's lists. The captains' citation badge counts for Navy Command's button only. Log:
  `Officer Corps rosters: navy buttons found/found, N domain button(s)`; a missing button is logged
  and its domain stays in Navy Command's lists.
- **Theaters:** a naval theater holds fleets of one domain, and so does its reserve. A fleet without
  a theater goes to the first theater of its domain (one is made, as the game makes the first, when
  there is none: "<country> Theater 2"); each day a fleet in a theater of another domain moves to one
  of its own (from a save, or where the game puts new ships into a theater itself). Moving a fleet or
  task forces into a theater, or into its reserve, of another domain is refused. The player may make
  theaters as before ("New Theater").
- **Domains of things:** a ship's by its hull's archetype, a task force's by its ships, a fleet's by
  its task forces (an empty one by its home base), a naval base's by its state's continent.
- Archetypes are archetypes (`is_archetype = yes`): listing an equipment type takes its archetype
  (logged). An archetype can be in one domain only. At most 15 domains.
- Same name in several files or mods: the lists add up.
- **Its waters' text:** the map's tooltips of a sea zone whose provinces have one of the domain's
  `terrains` (its strategic region's tooltip zoomed in, the zone's dominance tooltip zoomed out, and
  the sea zone window's tooltips: its terrain picture, its dominance bar, and its static tooltips
  from `interface/naval_strategic_region_view.gui` such as the bar's marker,
  `NAVAL_CONTROL_RATIO_MARKER_TOOLTIP`) read every localisation key `K` as `K_<domain>` when the
  mod defines that key, e.g.
  `MINIMUM_SEAZONE_DOMINANCE_NEEDED_space`, `NAVAL_DOMINANCE_CONTESTED_space`,
  `NAVAL_DOMINANCE_CURRENT_VALUE_space`, `NAVAL_DOMINANCE_BASE_space`, `SEAZONE_MINIMUM_DOMINANCE_space`,
  `CONVOY_DOMINANCE_COST_REDUCTION_EXPLANATION_space` (same `$...$` placeholders as the game's). Keys
  the mod does not define stay the game's; seas of no domain are untouched. The zone's terrain name
  (the tooltip's first line) is the terrain's own localisation. A zone counts by its first province,
  so keep a zone of one terrain kind.

**Space terrains are plain mod data.** A sea terrain is a category in `common/terrain` with
`naval_terrain = yes` and `is_water = yes`; its effects are per unit type (`space_destroyer = { units
= { movement = -0.3 } }`, as vanilla's `water_deep_ocean` does for destroyers) and general
(`navy_visibility`, `positioning`, `minimum_seazone_dominance`); a strategic region picks one with
`naval_terrain = space_asteroids`, and its provinces' terrain in `map/definition.csv` names the same.
Its localisation key is its name (`space_asteroids: "Asteroid Belt"`). No loader feature is needed;
the planets test (`tools/make_planets_map.py`) makes "Deep Space" and an "Asteroid Belt" column
between each two planets (spaceships 30% slower, -10% attack and defence, harder to see).
With `--space-map <folder>` it takes a space map of the mod's own instead (its provinces, zones,
terrains and the planets' pockets, NOTES.md V4). Keep each strategic region's provinces connected: the
game stops at a region in pieces ("MAP_ERROR: Strategic region ... is fractioned!", a map loading error
message), lake-only regions excepted.

**Mod advice:** a country can only use a domain's ships where it has a base of that domain, so make
building them depend on one (e.g. `is_buildable` / a technology or decision that needs the base).
Ships of the domain that find no base go into the stockpile.

`loader.log`: `ship_domains: 1 domain(s) from common/hoi4_loader_ship_domains`, per game `space: 3
archetype(s), 1 continent(s), 2 terrain(s)`, `1142 province(s) in the domains' waters, 100 zone
object(s)`, `32 province(s) in states on the domains' continents`; each key first read for a
domain's waters (`space's waters: NAVAL_DOMINANCE_BASE read as NAVAL_DOMINANCE_BASE_space`); every delivery
moved elsewhere (`PLA: 1 space ship(s) delivered at province 26872 (a base of their domain) instead of
9498`) and every refused command (`a naval line's deployment target refused: it would put two ship
domains together`), at most 40 lines per game. Without definitions nothing is hooked.

**Multiplayer:** the delivery runs in the game's own update on every machine with the same inputs;
the refused commands are refused by every machine (the same check on the same state). The domains
come from the mods, which multiplayer requires to match. **Saves:** nothing of the loader's is saved.

**Reserve fleets** stay a pool, as the game uses them: new ships of any domain land in a theater's
reserve fleet, and "assign all task forces to the reserve fleet" is allowed, so one reserve fleet can
hold task forces of two domains. Nothing can form a fleet or task force out of them together.

**Not yet:** the AI's own fleet organisation is not checked; allies' bases of a domain are not used.

## Ship speed by terrain and module (`terrain_speed`)

A terrain's own `units = { movement = ... }` for ships shows in its tooltip but does not change how
fast a fleet travels. With the loader a mod can set ships' travel speed in a terrain, by the modules
of each ship's design:

```
# common/hoi4_loader_terrain_speed/*.txt
space_hyperlane = {                     # a terrain (common/terrain)
    naval_speed = -0.75                 # every ship in a province of it: speed x (1 - 0.75)
    modules = {                         # instead, a ship whose design has one of these
        space_hyper_engine_light = 2.0  # a module or a module category: speed x 3
        light_ship_engine = 0.2
    }
}
```

- **A ship's speed** in a province of the terrain is its own speed times (1 + the value): the highest
  value of its design's listed modules (by name or category), else `naval_speed` (default 0). At
  least 1% of its speed.
- **A fleet** moves at its slowest ship's speed, as in the game: one ship without the module slows
  the whole task force there. The game's own speed modifiers (doctrines, organisation, fuel, the
  region's) still apply on top.
- The terrain is the province the task force is in. Land units: not affected (their terrains'
  `movement_cost` already works).
- Same terrain in several files or mods: the module lists add up, the last `naval_speed` wins.
- The ship stays its unit type: the module only changes its speed.
- **New hulls in the Ship Designer** need no loader feature: the designer draws a hull by the window
  `equipment_designer_<archetype>` (vanilla's in `interface/equipmentdesigner/ships/`). A copy of
  vanilla's layout under the new archetype's name (the slot names match when the hull copies
  vanilla's slots) makes it designable like vanilla's; a new module needs a `GFX_SMI_<module>` icon.

`loader.log`: `terrain_speed: 1 terrain(s) from common/hoi4_loader_terrain_speed`, per game
`terrain_speed: space_hyperlane: naval_speed -0.75, 3 module(s)`; an unknown terrain is logged and
skipped. **Multiplayer:** computed from the game state on every machine in integer steps, so every
machine moves the fleet alike. **Saves:** nothing of the loader's is saved. **Not yet:** the
pathfinder still goes by distance (fleets don't prefer a fast lane on their own), and the arrival
time the UI shows has not been compared.

## Spirit slots in a section of their own (`spirit_views`)

The Officer Corps shows a spirit slot (an idea category of `type = army_spirit`, `navy_spirit` or
`air_spirit`) in that type's view: `army_spirits_view`, `navy_spirits_view`, `air_spirits_view`. A
mod adding a section of its own (say a space command) can't show slots there in vanilla. With the
loader it names the slots and the view:

```
# common/hoi4_loader_spirit_views/*.txt
space = {                        # the view: space_spirits_view
    slots = { space_command_spirit space_academy_spirit space_fleet_spirit }
}
```

- **The slots stay the game's:** idea categories as vanilla's (`common/idea_tags`, a spirit type,
  `cost`, `slot`), their ideas, the templates `<slot>_entry` and `<slot>_window_item_grid` (copies of
  vanilla's in `countryofficercorpview.gui`). The game's picker, costs (the type's experience),
  swapping, tooltips and the AI work for them as for vanilla's; only where the slot is shown changes.
- **The view** is a container named `<view>_spirits_view` anywhere in `countryofficercorpview.gui`
  (also inside a mod's own section), with a gridbox `spirit_grid` (copy vanilla's
  `navy_spirits_view`), room for its slots (`max_slots`).
- A slot listed twice: the last view wins. A view the window doesn't have: logged, its slots stay in
  their type's view.

`loader.log`: `spirit_views: slot space_command_spirit in space_spirits_view` per slot; `spirit_views:
no space_spirits_view in the Officer Corps ...` if the view is missing. **Multiplayer:** only the view
an entry is drawn in changes; picking is the game's own command. **Saves:** nothing of the loader's is
saved.

## Large maps (`large_map`)

Vanilla's engine has fixed room for a map of about vanilla's size: a map with more pixels than about
5632 x 2327 crashes while the game starts. With the loader such a map works; nothing to turn on, the
loader reads the size of the map the game will load (`map/provinces.bmp`, or the name in
`map/default.map`, from the last enabled mod that has it, else the game) before the game starts:

- **The map scratch buffer** (where the engine builds its map textures, 4 bytes per map pixel) is
  allocated with the map's size instead of 50 MB.
- **Texture files** over 16 MB load (vanilla refuses them: "Failed to load texture larger than
  MAX_TEXTURE_SIZE"; a larger map's heightmap, `world_normal.bmp` and colour map are bigger).
- **Terrain blocks:** the terrain is drawn in blocks of 256 x 256 pixels, at most 256 of them; a larger
  map gets larger blocks (512, 1024, ...), so that the count stays within 256.

A map of vanilla's size is left alone (`loader.log`: `large_map: map 5632 x 2048 fits ...`). Otherwise
`loader.log` shows the sizes it set, e.g. `large_map: map 5632 x 4352 (...): the engine's map scratch
buffer is 94 MB instead of 50 MB`, `terrain blocks of 512 pixels (11 x 8 = 88 blocks ...)`, `texture
files up to 95 MB load`. Map sizes stay multiples of 256 as in vanilla. Tested on 1.20 with 5632 x 4352
(two copies of the world, 26,848 provinces, `tools/make_planets_map.py`). Without the loader such a map
crashes the game.

## More than 65,535 provinces (`province_limit`, work in progress)

Vanilla's engine keeps the province of every map pixel in 16 bits: a map with more than 65,535
provinces fails to load ("Failed to load the map"; error.log `prov N has no continent`). With the
loader the province index map is 32-bit: nothing to turn on, the loader counts the rows and ids of the
map's `definition.csv` (the name in `map/default.map`, from the last enabled mod that has it, else the
game) before the game starts, and a map within 65,535 provinces is left alone (`loader.log`:
`province_limit: ... fit the engine's 16-bit index map; it stays as it is`). The index map then takes 4 bytes
per map pixel instead of 2 (a 5632 x 14336 map: 323 MB instead of 161 MB).

The map's borders are 32-bit on every map, also below 65,535 provinces (up to 2,097,151 border
records; vanilla's 16-bit borders drew a map with more than 65,535 border records wrong, e.g. sea
borders missing). The game's per-thread scratch buffer is sized for the buildings loader, which takes
(provinces + states) x building types bytes from it at once: the loader counts the map's provinces,
`history/states` and the entries of `common/buildings` (buildings and spawn points) and adds a quarter
and 1 MiB (`loader.log`: `province_limit: the scratch buffer is ... MiB per thread`, or `stays 4 MiB`).
If an allocation still takes the buffer past 90%, `loader.log` says `province_limit: WARNING: a scratch
allocation ...`; past its end it is an `ERROR` and the game will likely crash: please report it.

Supply is 32-bit too: the connection search, the connection records and the flow search keep province
ids as ints, so hubs above 65,535 are connected.

Land unit paths are 32-bit too: the land pathfinder and its caches keep province ids as ints, so armies
move to, from and through provinces above 65,535 and fight there. The AI's search around a province and
the railway gun AI's search keep 24-bit province ids (a map cannot have more provinces: provinces.bmp
colours are 24-bit).

**A stale fix-up file.** When definition.csv has errors, the game writes
`map/definition.csv.fixed.csv` and `map/definition.csv.cache` to the user folder (Documents\Paradox
Interactive\Hearts of Iron IV) and loads the fixed copy on later runs while definition.csv is
unchanged. A run **without** province_limit on a map above 65,535 provinces (the loader missing, or its
patches not applied) writes one with the ids wrapped at 65,536: the next run's map would fail to load.
While province_limit is active, the loader hides such a copy (one row more than definition.csv, the last
one "unknown") from the game; the file stays on disk (`loader.log`: `province_limit: ... is the game's
16-bit fix-up of definition.csv ...; hidden from the game`). Any other fixed copy stays visible. When
the patches cannot be applied (another game version), `loader.log` says `province_limit: NOT ACTIVE`
and warns that the game will now write that file; without the loader, delete both files.

**Testing the NOT ACTIVE path.** Set the environment variable `HOI4_LOADER_TEST_MISSING_SIGNATURE`
to a signature or site name from `src/signatures.h` / the site tables (e.g. `land_path_140e9dde6`) before
starting hoi4.exe: that one signature counts as not found (`loader.log`: `TEST: ...` lines), so
province_limit leaves everything out and logs `NOT ACTIVE` and its warning, as it would on another game
version. For tests only: the map above 65,535 provinces then fails to load, and the game may write the
stale fix-up above (hidden again on the next normal run).

Naval distances work with up to 65,534 **sea nodes** (sea provinces and coastal land provinces; vanilla
has 5,495), on every map (vanilla's engine: 32,767, above which fleets and invasions find no route from
or to the later nodes). The game keeps a distance for every pair of nodes, reachable or not: N(N+1)
bytes in memory and in `naval_dist.cache` in the user folder (vanilla 30 MB; 6 copies of the planets
test 1.26 GB, 85% of it unreachable pairs between planets; 10 full copies would be about 3.3 GB). Fewer
sea provinces (grouped seas, `--lite` copies) shrink it with the square.

Tested: 5 and 6 copies of the planets test (68,410 and 83,210 provinces, 35,518 sea nodes), a game, war,
civil war, fleets in the galaxy band, save and load, half a year of AI play (NOTES.md V15). Not tested:
maps taller than 15,616 pixels, more than 6 copies. A map this big needs a lot of memory (6 copies: about
15 GB in game) and takes about 100 s to load. Province ids in definition.csv must still be the row
numbers (as vanilla requires).

## Map generator (`tools/mapgen_ui.py`, `tools/make_random_map.py`)

Not a loader feature: a tool that writes one new random world as a map mod (provinces, terrain,
heights, rivers, lakes, states, countries with flags, names and fleets, strategic regions, weather,
supply, railways, straits, textures). It reads the game's files and never changes them. Python 3 with
Pillow (`python -E`, because Pillow sits in the user site-packages).

```
python -E tools/mapgen_ui.py
```

opens a page in the browser (served on 127.0.0.1 only): every setting below with its help, an estimate
that updates as you change them (map size, provinces, sea nodes, map buffer, which loader features the
map needs, name clashes), Generate with progress and Cancel, the validation result and pictures of the
result (countries, terrain and rivers, provinces). Settings can be saved, loaded from a file, or loaded
from a generated mod's folder. The same from the command line:

```
python -E tools/make_random_map.py --set mod_name="My world" --set provinces=15000 --set seed=7
python -E tools/make_random_map.py --settings my_world.json --set countries=30
python -E tools/make_random_map.py --estimate --set provinces=90000
python -E tools/make_random_map.py --validate "<a mod folder, or the game folder>"
```

A run writes the mod folder (default `<Documents>/Paradox Interactive/Hearts of Iron IV/mod/<name>`), the
`.mod` file next to it, and `mapgen_settings.json` in the folder: the same settings and seed give the
same map, and each stage (geography, provinces, politics, names, ...) draws from its own random stream,
so changing the number of countries leaves the land alone. A folder is only overwritten if it holds a
`mapgen_settings.json` (an earlier generated map). The mod's `name=` must differ from every other mod's:
with two equal names HoI4 loads no mod at all, and the generator refuses such a name. Generated maps are
game-derived data: share the settings file, not the mod.

### Settings

| Setting | Default | Range | What it does |
|---|---|---|---|
| `azgaar` | "" | a path | Empty: a generated world. Else a full JSON export of Azgaar's Fantasy Map Generator (below). |
| `seed` | 1 | 0 to 2147483647 | Same seed and settings, same map. Each stage has its own random stream. |
| `provinces` | 15000 | 100 to 400000 | Target number of provinces (land, sea and lakes). Vanilla: 13,413. |
| `land_share` | 0.35 | 0.02 to 0.95 | Share of the map that is land. Vanilla: about 0.35. |
| `width` | 0 | 0 to 32768 | 0: derived from provinces and aspect. Else a multiple of 256 (vanilla 5632). |
| `height` | 0 | 0 to 16384 | 0: derived. Else a multiple of 256 (vanilla 2048). Width and height: both or neither. |
| `aspect` | 2.75 | 1.0 to 6.0 | Width / height when the size is derived. Vanilla: 2.75. |
| `land_province_px` | 400 | 40 to 5000 | Average land province in pixels when the size is derived. Vanilla: about 400. |
| `sea_province_px` | 2400 | 200 to 40000 | Average sea province in pixels. Vanilla: about 2,400. Fewer, larger sea provinces mean fewer sea nodes. |
| `size_variation` | 0.35 | 0.0 to 1.0 | 0: provinces about the same size; 1: strongly varied. |
| `border_roughness` | 0.5 | 0.0 to 1.0 | How far borders bend away from a regular grid. |
| `continents` | 4 | 1 to 30 | Main landmasses. The first seven use vanilla's continent keys. |
| `continent_size_variation` | 0.5 | 0.0 to 1.5 | 0: continents of similar size. |
| `islands` | 0.3 | 0.0 to 1.0 | How broken up coasts are, and how many islands. |
| `lakes` | 0.2 | 0.0 to 1.0 | At 1 about one lake per 40 land provinces (plus small enclosed seas). |
| `lake_seas` | 3.0 | 0.0 to 1000.0 | Lakes of at least this many sea provinces' area become seas (ships, ports, sea regions of their own); 0: all stay lakes. |
| `rivers` | 0.5 | 0.0 to 1.0 | River density; 0: no rivers. |
| `straits` | 1.0 | 0.0 to 3.0 | Straits join landmasses up to this many x 2.5 land province widths apart; 0: none. |
| `edits` | none | | Hand edits by map position, kept when the map is generated again (province ids change): new states from an area, straits left out. Not on the page; see below. |
| `scenario` | none | | Hand-written politics by name (factions, opinions, national spirits, state modifiers, cores, claims), written again with every generation. Not on the page; see below. |
| `impassable` | 0.0 | 0.0 to 1.0 | Share of borders between mountain provinces made impassable (never cutting land apart). |
| `polar_ocean` | true | true / false | Water along the top and bottom edges. |
| `seam_ocean` | true | true / false | Water at the east-west edge, where the map wraps. |
| `terrain` | plains 30, forest 23, hills 13, mountain 12, desert 8, jungle 5, marsh 2, urban 3 | 0 to 100 each | Shares of land; they are normalised. |
| `countries` | 12 | 1 to 400 | Number of countries. |
| `country_size_variation` | 0.5 | 0.0 to 1.5 | 0: countries of similar size. |
| `provinces_per_state` | 9 | 1 to 60 | Vanilla: 9.4. |
| `states_per_region` | 5 | 1 to 40 | Land strategic regions. Vanilla: about 4.4. |
| `sea_provinces_per_region` | 50 | 2 to 400 | Vanilla: about 50. |
| `resources` | 0.35 | 0.0 to 2.0 | Strategic resources as a share of vanilla's amount per land province; fewer states get them too. 1: vanilla. |
| `start_date` | 1936.1.1.12 | 1800 to 1948 | The bookmark's date, as in history files (1936.1.1.12). Another date also moves the game's own `START_DATE` (`common/defines/mapgen_defines.lua`): the game starts no earlier than that. Technologies stay those of 1936. |
| `mod_name` | "" |  | Shown in the launcher. Must differ from every other mod's name (HoI4 loads none if two match). |
| `out` | "" |  | Where to write the mod; its .mod file goes next to it. Empty: <mod folder>/<name>. |
| `game` | the Steam folder |  | Hearts of Iron IV's folder (read only). |

The map's size comes from `provinces`, `land_share`, the province sizes and `aspect`, rounded to
multiples of 256; give `width` and `height` to fix it, and the province sizes follow. When the rounding
alone would take a map to or past the game's 50 MiB map buffer, the largest size near the aspect that
stays below it is taken (the provinces get a little smaller), so such a map needs no loader. A map of
exactly 50 MiB (5120 x 2560) crashes the game at start with a division by zero.

### What a map needs from the loader

| Map | Without the loader | With it |
|---|---|---|
| width x height x 4 bytes over 50 MiB (e.g. 7168 x 2048) | stops while loading | `large_map` |
| more than about 21,000 provinces | borders break (65,535 border records) | `province_limit` |
| more than 32,767 sea nodes | fleets find no route to the later nodes | `province_limit` |
| more than 65,535 provinces | does not load | `province_limit` |
| more than 65,534 sea nodes | refused by the generator | |

Sea nodes are sea provinces plus coastal land provinces (vanilla: 3,133 + 2,362 = 5,495); the naval
distance table takes N(N+1) bytes. Larger sea provinces (`sea_province_px`) keep it down. The estimate
lists the features a map needs. Wider maps than vanilla's are fine: 7168 x 1792 (under the 50 MiB
buffer) loads and plays without the loader. The loader currently supports game 1.20.1; on 1.20.2.1 its
engine tier is off until the port (branch `port/1.20.2.1`) is merged, so maps that need it wait for that.

### What is in a generated map, and what is not

- Countries with generated tags, names, flags, colours, an ideology, Hungary's 1936 technologies, an
  infantry template and divisions, and (with a port) a destroyer fleet: with Man the Guns a created
  `ship_hull_light_1` variant, without it `destroyer_1`. No focus trees, events or characters of their
  own; a bookmark with the seven largest.
- Vanilla's countries exist without land (so they never appear). Vanilla's scripts stay as they are:
  focus trees, events, decisions and AI strategies that name vanilla's states or countries write errors
  to `error.log` but do not crash the game (NOTES.md Part W4). A file is overridden only where vanilla
  crashes on a new map: `tutorial/tutorial.txt` is rewritten onto the map's states (vanilla's state 550
  crashes the start otherwise).
- Continents use vanilla's keys (`europe`, `north_america`, ...; more than seven get keys of their own)
  with the generated names, so vanilla's portrait files keep parsing. Country leaders are not generated
  yet (the selection screen shows none).
- Terrain from relief and climate: mountain ranges are long crests (ridged noise) in belts that cover
  part of the land, with hills on their flanks and on uplands; temperature falls with latitude and
  height; winds carry moisture inland along each row (from the east in the tropics and polar band,
  from the west between them) and lose it with distance and where the land rises, so interiors and
  the lee of ranges are dry. Deserts go where it is warm and dry, jungle where it is hot and wet,
  marsh on low wet ground, forest where it is wet enough. The `terrain` shares are met exactly.
- Province borders curved: each coarse cell goes to the nearest seed in straight line, measured in a
  space bent by noise (`border_roughness`), so borders have no long straight or diagonal runs.
- Rivers that meander: their courses follow the downhill flow on a lattice; each is drawn as a smoothed
  curve bent to and fro, in vanilla's pixel rules (a source marker, a join marker where a tributary
  meets its river, no other contact between rivers), wider downstream.
- Relief like vanilla's: the heightmap gets detail by terrain (rolling on plains, ridged in hills and
  mountains), about vanilla's local variation, and the normal map follows it.
- Trees: forests and jungles thick with gaps and mixed kinds, a few clumps on plains, hills and marshes.
- Lakes, straits (`adjacencies.csv`, type `sea`) and impassable mountain borders.
- The frame with the game's logo above the map's top edge: `ambient_object.txt` is vanilla's with the
  frame moved to the map's height (vanilla places it for 2048 rows, so on a taller map it covered the
  northern land), without vanilla's ambient water objects.
- Pixel corners: two provinces that touch only at a pixel corner are joined along a side (HoI4 counts a
  corner as contact; a land province that touches the sea only at a corner crashes the game at the start).
- Resources (steel, coal, chromium, tungsten, aluminium, oil, rubber): `resources` times vanilla's
  amounts per land province, in that share of vanilla's share of states: ores in hills and mountains,
  oil in deserts, marshes and plains, rubber in jungles, gathered in a few clusters per resource.

### Hand edits that survive a new generation

Province ids change whenever a map is generated again, so hand edits are kept by map position in the
setting `edits` (in the mod's `mapgen_settings.json`; the page keeps it when a mod's settings are loaded):

```json
"edits": {
  "states": [{"size": [5632, 2304], "spacing": 4, "points": [[1660, 996], [1664, 996]]}],
  "no_straits": [{"size": [5632, 2304], "a": [2838, 831], "b": [2841, 872], "radius": 80}]
}
```

- `states`: a new state of the land provinces in an area, given by points `spacing` px apart over it
  (on a map of `size`; another size is scaled). A province is in it when it holds at least half the
  points its area would hold. The provinces leave their states (an emptied state goes); the new state
  belongs to the country most of them did.
- `no_straits`: no strait between a province within `radius` px of `a` and one within `radius` px of `b`.

### Politics by name: the scenario

The setting `scenario` (also kept by the page) adds politics to the generated history. Countries are
named by their name, full name or tag; states by their name or the name of a victory point in them, so
the scenario still applies after a new generation. A name that matches nothing stops the generation
with the closest names.

```json
"scenario": {
  "factions": [{"name": "Treaty of the West Duchies", "members": ["Duchy of Dotenland", "Duchy of Ulrichland"]}],
  "opinions": [{"name": "Humiliation of 1908", "value": -60, "from": ["Terra Tilosa"], "to": ["Heria"]},
               {"name": "Competing for the Kastron Crown", "value": -45, "from": ["Bandaganda"],
                "to": ["Hesiodia"], "mutual": true}],
  "spirits": [{"name": "Split Monarchy", "desc": "...", "picture": "generic_disjointed_gov",
               "countries": ["Bandaganda", "Hesiodia"],
               "modifiers": {"stability_factor": -0.1, "political_power_factor": -0.35}}],
  "state_modifiers": [{"name": "Suppressed Amilian Minority", "icon": "GFX_modifiers_generic_resistance",
                       "states": ["Saltus Vulpium"], "modifiers": {"resistance_target": 0.15}}],
  "cores": [{"states": ["Saltus Vulpium"], "remove": ["Grand Duchy of Heria"], "add": []}],
  "claims": [{"states": ["Saltus Vulpium"], "countries": ["Terra Tilosa"]}],
  "buildings": [{"at": "Sainte-Jeanne", "buildings": {"coastal_bunker": 3}}],
  "names": [{"country": "Heria", "name": "Aeria", "long": "Grand Duchy of Aeria", "adjective": "Aerian"}]
}
```

| Part | Written as |
|---|---|
| `factions` | a faction template of its own (`common/factions/templates/mapgen_scenario.txt`); the first member creates it, the others join (`add_to_faction`) |
| `opinions` | an opinion modifier (`common/opinion_modifiers`); `from` countries get it towards `to` countries, both ways with `mutual` |
| `spirits` | a national spirit (`common/ideas`, `picture` without `GFX_idea_`), given in the countries' history. Optional: `rules` (`{"can_not_declare_war": true}`), `no_guarantees: true` (the country can't guarantee others while it has the spirit), `ends_when` (a game trigger that removes the spirit) |
| `state_modifiers` | a dynamic modifier (`common/dynamic_modifiers`) added in the states' history. `gone_under`: countries that end it by owning the state |
| `cores`, `claims` | cores removed or added, claims added, in the states' history; a removed core is also removed at the start (`on_startup`), since the game gives the owner a core on a state nobody has one on. The owner then holds it as a colony state (2% of its manpower, fewer resources and factories). |
| `buildings` | province buildings (forts, naval bases) set to a level at the victory point `at`, in its state's history |
| `names` | countries renamed: `name`, and optionally `long` (the full name) and `adjective`. The tag stays, and the other parts may use the old or the new name. With `state` instead of `country`, a state gets the new `name`; its towns keep theirs. |
| `struggles` | a decision screen for a `country` where 2 to 6 armed `groups` fight each other. A group has an `ideology`, a `start` danger (0 to 100) and a `spirit` (`name`, `picture`, `desc`, `modifiers` at full strength, `from`: the danger it appears at). The player chooses a group and acts on it for political power, stability, manpower or guns; every action has a cooldown. Arresting the leaders takes a group out for good, while its party has less than 10% support. Favors start missions, and random events and riots come while it lasts. When one group is Dangerous (80) and all others Subdued (20), the national spirit named in `spirit` ends, and the winner's own spirit gives way to its `reward`, a lasting one. With `civil_war`, a dangerous group with enough party support demands the government; refusing starts a civil war that all other parties with enough support join, each as a country with the name and color in its `rebels`. The full format is at the top of `tools/mapgen/struggle.py`. |
| `reparations` | a debt of a `country` to 2 to 6 others (`to`), on a decision screen of its own. A national spirit has `modifiers` at full strength while all is owed, and shrinks with the debt. A `payment` has a `cost` in political power, takes `percent` off one country's debt and has `modifiers` for `days`. While at war with a country, the debt to it can be dropped. Script can lower the cost of a payment and read what is owed. The full format is at the top of `tools/mapgen/reparations.py`. |
| `popularities` | the party `support` a `country` starts with, in percent by ideology; adds up to 100 |
| `no_flips` | countries that can't use the game's own decisions to change the government or hold down its parties (civil war, referendum, raids, bans, press censorship). They don't get the game's events that do so either. The mod gets copies of the game's `00_decision_categories.txt`, `political_decisions.txt` and `PoliticalEvents.txt` for it |
| `armies` | the divisions a `country` starts with, instead of the generated ones: `templates` (battalions, support, priority, picture, lock, a cap on how many) and `divisions` that stand in the capital or along the border with a country or a state, at full strength or with a part of their equipment and manpower (a number, or a range such as `[0.7, 0.8]` for a different value per division). The format is at the top of `tools/mapgen/army.py` |
| `foreign_aid` | a decision for a `country` to ask others with the same `ideology` for help, during a civil war or always. They send divisions of a `template`, guns and manpower, or nothing, depending on their opinion. The format is at the top of `tools/mapgen/foreign_aid.py` |
| `releasables` | countries that don't exist at the start but have cores on their `states` (the owner keeps its own), so they can be released: by an effect (`release`), the game's release menu or a peace treaty. Name, colour, flag, party support, a name per ideology and people's names; other parts can use them by name. The format is at the top of `tools/mapgen/releasable.py` |
| `cosmetic_tags` | names, colours and flags that script can give a country with `set_cosmetic_tag`: `tag`, `name`, `long`, `adjective`, `color`, `flag` (three colours) and `flag_style` (h3, v3, h2, cross, disc) |
| `files` | script written by hand (focus trees, events, decisions, ...) that every new generation keeps: `{"events/my_events.txt": ["line", ...]}`. `[[state:Name]]` and `[[tag:Name]]` become the id and the tag, so the script survives a map whose ids moved. A path the generator writes itself is refused |

Names get the key `mapgen_` plus the name in lower case (localisation in `mapgen_scenario_l_english.yml`).

### Importing a map from Azgaar's Fantasy Map Generator

Set `azgaar` (in the page: Source, at the top) to a map made at azgaar.github.io and saved with
Export > JSON, **Full**. The import keeps Azgaar's world and still cuts its own HoI4 provinces at the
`provinces` count, because Azgaar's cells are too coarse (a 1878 x 921 map has about 4,000 land cells):

| From Azgaar | In HoI4 |
|---|---|
| cell polygons, lakes | land, sea and lakes. Azgaar's cells lie on a jittered square grid, so lines along their edges are staircases of right angles; they are smoothed: shores at the scale of a cell (the land blurred and cut, with fractal noise; a disc round each cell's centre and a line to each neighbour on the same side stay, so single cells, one-cell channels and isthmuses keep), borders between Azgaar's provinces by a mode filter over a cell, every edge's corners over 0.6 of a cell; then three bends, each finer. Ocean added at the sides, since HoI4 joins the map's east and west edges, and 2% of the height at the top and bottom. Big lakes become seas (`lake_seas`). |
| heights | the heightmap, smoothed; hills from 400 m, mountains from 1,100 m (edges varied); scaled so the mean heights per terrain are vanilla's |
| biomes | terrain, with ragged edges (each spot takes the biome of a point moved by noise): wetland marsh, deserts desert, tropical forests jungle, other forests forest, grassland, savanna and tundra plains, glacier mountain |
| rivers | carved into the heights, so the river drawer follows them |
| states | countries: name, full name ("Grand Duchy of ..."), colour, flag colours from the coat of arms |
| provinces | one or more HoI4 states each (split by `provinces_per_state`; each island or exclave on its own); no HoI4 province crosses an Azgaar province border. The part with the province's town keeps its name; the others take their largest town's name or one from the culture's name list. Unowned land joins its neighbours. |
| burgs (towns) | a victory point each (value from population, capitals at least 15) with the town's name; capitals; cities and the larger towns drawn urban, by population, in irregular shapes; ports with a naval base; factories by urban population (within the state category's slots); state categories |
| population, development | manpower (vanilla-like totals shared by population), infrastructure |
| deposits (goods) | resources: oil and tar oil, iron steel, coal coal, clay aluminium, tin tungsten, copper and silver chromium; the rest filled as for a generated map |
| roads, trails | railways (level 2 and 1); every state then joined to its country's network |
| forms of government | ideologies: republic democratic, monarchy and union non-aligned, theocracy and anarchy ideologies of their own |
| landmasses, waters | continents and sea regions with Azgaar's names; the bookmark has the map's name |

Not used: markers (dungeons, taverns, ...), religions, cultures beyond names, markets, military,
alliances and wars. The settings an import does not use (land share, aspect, continents, islands, lakes,
the edges, terrain mix, countries) are greyed out in the page.

Anarchy and theocracy are written as ideology groups of their own (`common/ideologies`, each with two
leader types; vanilla already has an `anarchism` leader type under non-aligned, so the groups are named
`anarchy` and `theocracy`), with icons (anarchy uses vanilla's anarchism picture, theocracy a picture
drawn from vanilla's non-aligned badge) and localisation; only when a country has one.

### Validator

`--validate` checks a generated mod (with the game's files for what the mod does not have) or the game's
own map, and runs after every generation: province colours and ids, the bitmaps' sizes and the DDS
headers, coastal flags and corner contacts, rivers in vanilla's pixel rules, states and strategic regions
(every province in exactly one, ids without gaps), the ports in `buildings.txt`, unit stacks,
adjacencies, supply nodes and railways, the tutorial's states, the continents, and the sea nodes.
Errors are what crashes the game or stops it loading; warnings are inconsistencies vanilla has too
(vanilla: 0 errors, 4 warnings).

### Times

| Map | Provinces | Size | Generation (validation included) | Needs |
|---|---|---|---|---|
| spike | 4,022 | 7168 x 1792 | 24 s | nothing |
| default | 15,097 | 5632 x 2304 | 100 s | nothing (49.5 MiB buffer) |
| Azgaar import (1878 x 921, 5,663 cells) | 13,913 | 5632 x 2304 | 60 s | nothing (49.5 MiB buffer) |
| 30k | 30,129 | 8448 x 3072 | 57 s | `large_map`, `province_limit` |
| 90k | 89,981 | 14592 x 5376 | 199 s (validation 63 s of it) | `large_map`, `province_limit` |

One core of a desktop PC; most of the time goes to growing the provinces, drawing the rivers and the
validation.
