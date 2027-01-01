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
| `send_home` | engine (needs `lifecycle`) | `hoi4_loader_plugin_send_home` | `send_home`, `send_divisions_home`: divisions travel home the way the game brings volunteers home, see below |
| `division_pathing` | engine (needs `lifecycle`) | `hoi4_loader_plugin_division_pathing` | `has_path_home`, `has_land_path`, `needs_naval_transport`, `travel_time`, `in_friendly_territory`: a division's route and travel time by the game's own pathfinder, see below |
| `railways` | engine (needs `lifecycle`) | `hoi4_loader_plugin_railways` | `downgrade_railway`: lower or remove a railway; `has_railway_between` trigger, see below |
| `railway_queue` | engine (needs `railways`) | `hoi4_loader_plugin_railway_queue` | `queue_railway_dismantle`: dismantling as a construction queue entry; Alt+Shift dismantling on the railway map only once a mod sets `hoi4_loader_railway_dismantling`, see below |
| `time_control` | engine (needs `lifecycle`) | `hoi4_loader_plugin_time_control` | `force_game_speed`, `release_game_speed`, `hide_date_display`, `hide_time_controls`, `has_forced_game_speed`: lock the game speed (and the pause) for a while, hide the top bar's date; single player, see below |
| `province_building_removal` | engine (needs `lifecycle`) | `hoi4_loader_plugin_province_building_removal` | a removal cross on the state view's province buildings (supply hub, naval base, bunkers), only once a mod sets `hoi4_loader_province_building_dismantling`; no script commands, see below |
| `equipment_conversion` | engine (needs `lifecycle`) | `hoi4_loader_plugin_equipment_conversion` | tools a mod switches on with global flags: "Convert from Stockpile" from every earlier generation, a cost factor, "same role only"; off until a mod sets them, see below |
| `air_scenarios` | engine | `hoi4_loader_plugin_air_scenarios` | new air scenarios (the 3D air animations on the map) for chosen missions, planes and countries, defined in `common/hoi4_loader_air_scenarios/`; no script commands, see below |
| `equipment_designers` | engine | `hoi4_loader_plugin_equipment_designers` | designer windows for equipment the game gives none (e.g. `type = infantry`, `air_transport`, `convoy`): the tank, plane or ship designer window with the mod's title, slots, stats, experience and hidden elements, defined in `common/hoi4_loader_equipment_designers/`; no script commands, see below |
| `production_tabs` | engine | `hoi4_loader_plugin_production_tabs` | which archetypes the production screen's "add production line" tabs list (`add` / `remove` per tab), and new tabs with the mod's own buttons, defined in `common/hoi4_loader_production_tabs/`; no script commands, see below |
| `production_line_pause` | engine (needs `lifecycle`) | `hoi4_loader_plugin_production_line_pause` | tools a mod switches on with global flags: production lines set to 0 factories, and how fast a paused line's efficiency decays; off until a mod sets them, see below |
| `province_terrain` | engine (needs `lifecycle`) | `hoi4_loader_plugin_province_terrain` | `set_province_terrain`, `reset_province_terrain`, `province_has_terrain`, `state_has_terrain`: change provinces' terrain category at runtime (movement, combat, supply, attrition; not the map's look), saved, see below |
| `engine_on_actions` | engine (needs `lifecycle`) | `hoi4_loader_plugin_engine_on_actions` | on_actions vanilla never fires: `on_construction_finished`, `on_technology_researched`, `on_battle_started`, `on_battle_won`, `on_battle_lost`, `on_division_trained`, `on_division_destroyed`, `on_naval_battle_won`, `on_naval_battle_lost`, `on_ship_sunk`, `on_decision_taken`, `on_province_captured`, `on_focus_completed`, and the data commands `constructed_building`, `researched_technology`, `taken_decision`, `completed_focus`, `constructed_province`, `battle_province`, `captured_province`, see below |
| `continuous_research` | engine (needs `lifecycle`) | `hoi4_loader_plugin_continuous_research` | technologies a mod lists that start over in their research slot each time they complete, see "Continuous research" |
| `equipment_consumption` | engine (needs `lifecycle`) | `hoi4_loader_plugin_equipment_consumption` | divisions, ships and planes use up equipment a mod lists, such as ammunition; single stats can fall when it runs out, see "Equipment consumption" |
| `map_adjacency` | engine (needs `lifecycle`) | `hoi4_loader_plugin_map_adjacency` | `set_province_adjacency`, `reset_province_adjacency`, `province_adjacency_passable`, `set_state_impassable`, `reset_state_impassable`: close and open borders between provinces and whole states at runtime (as `map/adjacencies.csv`'s and `history/states`' impassable), saved, see below |
| `attention_area` | engine (needs `lifecycle`) | `hoi4_loader_plugin_attention_area` | `add_attention_area`, `remove_attention_area`, `focus_attention_area`, `set_attention_area_quality`, `has_attention_area`: mark any set of provinces on the map (a line and a fill shader each, built-in or a mod's own) and move the camera to it; display only, not saved, see below |
| `battle_orders` | engine (needs `lifecycle`) | `hoi4_loader_plugin_battle_orders` | `every_order_province` and the values `order_province`, `order_state`, `order_number`, `order_position`, `order_length`, `order_source_province`, `order_divisions`, `order_type`: read which provinces a country's battle orders aim at, see below |
| `naval_reinforcements` | engine (needs `lifecycle`) | `hoi4_loader_plugin_naval_reinforcements` | which ships of a task force that reaches a running naval battle enter it: a mod's own condition per ship, a limit, an order; see "Ships entering a naval battle" |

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
| `send_home`, `send_divisions_home` | `scripted_triggers/hoi4_loader_feature_send_home.txt` |
| `has_path_home`, `has_land_path`, `needs_naval_transport`, `travel_time`, `in_friendly_territory` | `scripted_triggers/hoi4_loader_feature_division_pathing.txt` |
| `downgrade_railway`, `has_railway_between` | `scripted_triggers/hoi4_loader_feature_railways.txt` |
| `queue_railway_dismantle` | `scripted_triggers/hoi4_loader_feature_railway_queue.txt` |
| `force_game_speed`, `release_game_speed`, `hide_date_display`, `hide_time_controls`, `has_forced_game_speed` | `scripted_triggers/hoi4_loader_feature_time_control.txt` |
| a check that `province_building_removal` is on (it has no script commands) | `scripted_triggers/hoi4_loader_feature_province_building_removal.txt` |
| `equipment_conversion` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_equipment_conversion.txt` |
| `air_scenarios` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_air_scenarios.txt` |
| `equipment_designers` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_equipment_designers.txt` |
| `production_tabs` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_production_tabs.txt` |
| `production_line_pause` (no commands; for guards only) | `scripted_triggers/hoi4_loader_feature_production_line_pause.txt` |
| `set_province_terrain`, `reset_province_terrain`, `province_has_terrain`, `state_has_terrain` | `scripted_triggers/hoi4_loader_feature_province_terrain.txt` |
| the engine on_actions, `constructed_building`, `researched_technology`, `taken_decision`, `completed_focus`, `constructed_province`, `battle_province`, `captured_province` | `scripted_triggers/hoi4_loader_feature_engine_on_actions.txt` |
| continuous research (`common/hoi4_loader_continuous_research`) | `scripted_triggers/hoi4_loader_feature_continuous_research.txt` |
| equipment consumption (`common/hoi4_loader_equipment_consumption`) | `scripted_triggers/hoi4_loader_feature_equipment_consumption.txt` |
| `set_province_adjacency`, `reset_province_adjacency`, `province_adjacency_passable`, `set_state_impassable`, `reset_state_impassable` | `scripted_triggers/hoi4_loader_feature_map_adjacency.txt` |
| `add_attention_area`, `remove_attention_area`, `focus_attention_area`, `set_attention_area_quality`, `has_attention_area` | `scripted_triggers/hoi4_loader_feature_attention_area.txt` |
| `every_order_province`, `order_province`, `order_state`, `order_number`, `order_position`, `order_length`, `order_source_province`, `order_divisions`, `order_type` | `scripted_triggers/hoi4_loader_feature_battle_orders.txt` |
| `reinforcing_ship_strength`, `reinforcing_ship_organisation`, `reinforcing_ship_type`, `reinforcing_side_fighting_ships`, `reinforcing_enemy_fighting_ships`, `common/hoi4_loader_naval_reinforcements` | `scripted_triggers/hoi4_loader_feature_naval_reinforcements.txt` |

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

**Variables instead of numbers.** Every number a loader effect or trigger takes (a province, a
state, a strategic region, days, levels, `alpha`, ...) may also be a variable, and every country
may be `var:<variable>`, as in vanilla's `tag = var:x`:

```
set_variable = { my_target = 6521 }
downgrade_railway = { start_province = my_target target_province = global.my_hub levels = all }
set_province_terrain = { province = my_list^0 province = my_list^1 terrain = marsh }
divisions_count = { state = var:my_state owner = var:my_enemy count > 5 }
add_attention_area = { id = my_mark alpha = my_alpha area = { province = my_target } }
```

- **What works:** country, state and `global.` variables, temporary variables, array elements
  (`my_list^0`), scoped ones (`ROOT.my_target`, `FRA.my_target`) and the game's own variables.
- **When:** the variable is read each time the effect or trigger runs, in the scope it is used in.
  Inside a division or strategic region scope write `ROOT.my_target` or `global.my_target`.
- **Whole numbers:** a fraction is cut off, as vanilla does (6521.9 is 6521).
- **States and countries** may be stored as scopes (`set_variable = { my_state = THIS }`,
  `set_variable = { my_enemy = GER }`) or come from the game's arrays (`owned_states^0`). A state may
  also be its plain id (64). A country can't be a plain number.
- **Not set, or no such province, state or region:** same as writing a wrong number: the effect
  does nothing (most say why in `loader.log`), the trigger is false. A variable that was never set
  is 0. The same goes for `var:` naming no country.
- **Typing errors:** a word where a number belongs is now read as a variable, so `levels = al` is
  not an error but 0. A misspelled country (without `var:`) still is one.
- **Not variables:** `yes`/`no`, names (`terrain`, `leader`, `equipment`, `id`), choices (`color`)
  and dates.
- Loader versions up to 0.7.3-beta take a variable only for `days` of `send_home` and
  `send_divisions_home`; elsewhere it is an error there and that use does nothing.

## Versions and compatibility

There are two version numbers:

| Number | Where | Changes when |
|---|---|---|
| **Release** (`0.7.3-beta`) | zip name, `CHANGELOG.md`, first line of `loader.log` | every published build |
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
thread at the start of a frame, not inside the effect (see [DEVELOPING.md](DEVELOPING.md), "Threads and hooks"). The
trigger tells what the map shows, so in the same effect block it still answers for the old name:

| Asked | after `set_strategic_region_name` | after `reset_strategic_region_name` |
|---|---|---|
| in the same effect block | no (yes if it already had a custom name) | yes |
| from the next frame | yes | no |

- **Use the trigger for display,** e.g. scripted localisation or showing a text.
- **In effects, ask for the flag instead.** It changes at once, and it also tells which name was set
  (see "Storage" below for how it is named):

  ```
  set_strategic_region_name = { region = 42 name = MY_LOC_KEY }
  if = {
      limit = { has_global_flag = hoi4_srn_42_MY_LOC_KEY }   # true already here
      # ...
  }
  ```

  The flag is saved with the game and stays when the loader is missing. Add
  `hoi4_loader_feature_region_names = yes` if the name must really be on the map.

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
affects the checksum. `strategic_region_has_custom_name` is not game state: it follows each
machine's own frames, so for a moment after a rename players can get different answers. Don't let it
decide anything that changes the game (effects, AI, `available` of something with effects); that
could desync. Use the flag there. This follows from how it works and has not been tried in
multiplayer.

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

## Sending divisions home (`send_home`)

Vanilla `teleport_armies` moves units home **at once**. These two effects send land divisions home
**the way the game brings volunteers home** (`recall_volunteers_from`): they leave the map, travel
for some days and then arrive in their own country. The main use is troops left in another
country after a peace.

```
send_divisions_home = {                  # country scope: this country's divisions ...
    from = POL                           # ... standing in territory POL controls (required)
    days = 20                            # optional: travel days (default 14, see below)
    province = 6521                      # optional: arrival province, or
    state = 64                           #   arrival state
}

every_country_division = {               # division scope: one division at a time
    limit = { ... }
    send_home = { days = 20 }            # days, province and state as above, all optional
}

send_home = { days = ROOT.my_days }      # days from a variable (both effects)
send_home = { travel_time = yes }        # away for its travel time home (division_pathing)
```

- **Scope:** `send_divisions_home` in a country scope; `send_home` in a division scope (inside
  `every_country_division`, `random_country_division`, `every_state_division`, ...). Anywhere else
  the effect does nothing.
- **What happens:** the game's own volunteer return runs for these divisions:
  - they leave the map, their army and the country's division list. While they travel they can't
    be seen, ordered, attacked or supplied;
  - after `days` they appear in their country: at `province`, or at the province of `state`
    nearest to where they leave, if their country controls it then; otherwise at the port the
    game picks (a port of the country, nearest to the country they leave);
  - the game keeps 95% of their equipment on the way (`VOLUNTEERS_RETURN_EQUIPMENT`) and shows its
    "volunteers returned" message.
- **Armies:**
  - `send_divisions_home` makes one travelling group per army, as for volunteers. The army comes
    back under its old name, and its general leads it again if they lead nothing else by then.
  - `send_home` sends one division at a time, so it **arrives without an army** (otherwise every
    division would come back as an army of its own). To bring armies back whole, use
    `send_divisions_home`.
- **`days`:** default the game's `NDiplomacy.VOLUNTEERS_TRANSFER_SPEED` (14 in vanilla). 0 or 1
  means the next day. A variable ("Variables instead of numbers") is read in the effect's scope, which
  for `send_home` is the division: use `ROOT.my_days`, `global.my_days` or similar. A fraction is
  cut to whole days, as vanilla does.
- **`travel_time = yes`** (`send_home` only): the division is away for its travel time home, as
  `travel_time` of `division_pathing` computes it (whole days, rounded up). With no route home,
  or without `division_pathing`, `days` applies.
- **Arrival:** checked again by the game on arrival. If the country lost the province by then, the
  game picks another. If the country no longer exists, the divisions are lost (vanilla behaviour).

**When a division stays.** `loader.log` says why (a reason that repeats for every division of an
`every_country_division` is logged once and then counted), and `send_home`'s tooltip shows a red
line such as "Cannot travel home: it is in battle."

| Case | Reason |
|---|---|
| Already in territory its own country controls | "it already stands in territory its country controls" |
| At sea (in transport) or already travelling | "it is at sea or already travelling" |
| In battle | "it is in battle" (stricter than the game's recall) |
| Its army is in a border war | "its army <name> is in a border war" |
| A volunteer | "it is a volunteer": use `recall_volunteers_from`, which also does the volunteer bookkeeping |
| A unit the game's transfer does not take | "the game's transfer does not take this division" |
| Not a land division | "this is not a land division" |

`send_divisions_home` only looks at divisions standing in territory `from` controls, and skips the
ones in that table. Nothing happens if `from` is the country itself, or if the game finds no
arrival port (the country, or `from`, has no capital).

**Tooltip.**
- "Travels home to **Germany**: out of reach for **14** days, then arrives without an army."
- "**12** division(s) of **Germany** in territory controlled by **Poland** travel home: out of
  reach for **14** days, then they arrive with their armies." Then the number that stays, if any.
- A `province` or `state` the country does not control is named, with "the game picks the arrival
  port".
- The texts can be translated: `HOI4_LOADER_SEND_HOME`, `_AT`, `_ANY`, `_REFUSED`,
  `_PLACE_IGNORED`, `_PROVINCE`, `HOI4_LOADER_SEND_DIVISIONS_HOME`, `_AT`, `_NONE`, `_STAY`, `_SELF`,
  and the reason keys (`loader_script_docs.md` lists them).

**Multiplayer:** an ordinary effect that runs the game's own volunteer return on every machine in
the same order; no random numbers. **Not tested in multiplayer yet.**

**Saves:** a travelling group is the game's own volunteer transfer, saved by the game with its
divisions, days and arrival province. Nothing of the loader is saved: a save made while they
travel and loaded without the loader still brings them home.

**Not tested in game yet** (the offline checks pass on 1.20 and 1.19.5). See NOTES.md Part V.

**Without the loader:** both are unknown effects. The game logs them once when parsing and skips
them; the other effects in the same block still run. Guard with
`hoi4_loader_feature_send_home = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_send_home.txt`), and use vanilla
`teleport_armies` as the fallback if the troops must come home anyway.

## Division routes and travel time (`division_pathing`)

Vanilla script can't ask where a division can go. These triggers ask the game's own pathfinder,
the search a move order runs, so a mod can tell stranded divisions (for `send_home`) from ones
that can walk.

```
every_country_division = {               # division scope
    limit = {
        in_friendly_territory = no       # not in its own or an ally's territory (cheap: first)
        has_path_home = no               # no land route home: it needs a ship, or has no route
    }
    send_home = { }
}

in_friendly_territory = yes              # stands where its country or an ally is in control

has_land_path = 6521                     # a land route to province 6521 exists
needs_naval_transport = home             # home only with naval transport (or `= 6521`)
travel_time < 10                         # days home, as a move order would go (land, else sea)
travel_time = { province = 6521 naval = no days < 10 }   # days to 6521, land routes only
```

- **Scope:** a division scope (inside `every_country_division`, `any_country_division`, ...).
- **Home:** the division's country's capital province; if the country doesn't control it, the first
  province of its capital state it controls. A division standing in territory its own country
  controls is home already (a land route, 0 days). **Allies' territory does not count yet:** a
  German division in Italian Libya is "not home", and needs a ship to reach Germany. To leave
  divisions alone in an ally's territory, add `in_friendly_territory = no` before it.
- **`in_friendly_territory`:** the province the division stands in is controlled by its country or
  an ally, by the game's own friendly test (the one naval control uses): the same faction, or a
  subject or overlord either way. No route search. False at sea or when it can't tell.
- **Route:** the game's own search, as a move order: a land route first, else one with naval
  transport. It follows the game's rules for military access, war, impassable borders and straits.
- **`travel_time`:** days, from the arrival time the unit tooltip shows (whole hours, rounded up),
  so `travel_time < 10` is "arrives within 10 days if ordered now". It uses the division's current
  speed (terrain, organisation, fuel, modifiers). Compared like the counts (`<`, `>`, `=` equal);
  the right side can be a variable. `naval = no` counts land routes only.
- **False when it can't tell**, so true under `NOT`: not a land division, at sea or in transport,
  no capital, an unknown province; and for `travel_time`, no route at all (or no land route with
  `naval = no`). `has_path_home = no` is true when the game finds no land route, sea route or not.
- **Tooltip:** "Has no land route home (Berlin (6521)) (currently only by sea)", "Travel time to
  home (Berlin (6521)) in days below 10 (currently 7.21)".

**Cost.** `has_path_home`, `has_land_path`, `needs_naval_transport` and `travel_time` run the
game's route search (A*) on **every evaluation**, nothing is cached: one search, two when the land
search fails and the sea one runs. That is microseconds up to about a millisecond for a long route;
a different continent without a ship is rejected without searching. **Not measured in game yet.**
`in_friendly_territory` does no search (one controller and one relation check), so:

- **Don't evaluate the route triggers every day for every division.** Run them from a weekly or
  monthly on_action, a decision or an event, not from a daily pulse or a `visible` that is
  re-checked all the time.
- **Filter first, cheapest first:** the game evaluates an AND block in order and stops at the first
  false, so put `in_friendly_territory = no` (and the division's owner, ...) before them, and the
  route triggers last:

```
every_country_division = {     # in the country's scope, e.g. a weekly on_action
    limit = {
        in_friendly_territory = no     # no search: most divisions stop here
        has_path_home = no             # one route search, only for the rest
    }
    send_home = { travel_time = yes }
}
```

`[diagnostics] trigger_timing = 1` reports `travel_time`'s time per day.

**Multiplayer:** the same search the move orders and the AI run on every machine, with no cache and
nothing written, so it gives the same answer everywhere. **Not tested in multiplayer yet.**

**Not tested in game yet** (the offline checks pass on 1.20 and 1.19.5). See NOTES.md Part W.

**Without the loader:** unknown triggers, logged once when parsing; the game treats an unknown
trigger as false. Guard with `hoi4_loader_feature_division_pathing = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_division_pathing.txt`).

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

**The state view stays vanilla until a mod opts in.** The cross shows only while the global flag
`hoi4_loader_province_building_dismantling` is set; without it there is no cross and the state view
is exactly the game's. The separate mod **Province Building Dismantle** (its own repository) does
nothing but set it.

- **Set it** at `on_startup` (global flags are saved with the game). To reach saves started
  without the mod as well, set it at `on_game_loaded` too: the cross is single player only, as
  that on_action is. Setting it on a loader without this switch is harmless (older loaders show
  the cross anyway).
- **When a change counts:** at game entry (a new game after `on_startup`, a loaded save), and in
  single player also mid-game: the loader reads it every 30 frames, so `on_game_loaded`, a decision
  or the console counts within a second.
- `hoi4_loader_feature_province_building_removal` says whether the feature works, not whether the
  flag is set; check `has_global_flag` for that.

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

## Pausing production lines (`production_line_pause`)

No script commands: two global flags, both opt-in. Without them the production view and
efficiency stay vanilla.

```
# The factory "-" button of a production line goes down to 0 instead of stopping at 1.
set_global_flag = hoi4_loader_production_line_pause

# Every factory slot of a paused military line loses 0.25 efficiency points per day.
set_global_flag = { flag = hoi4_loader_paused_line_efficiency_loss value = 25 }
```

- **Pausing:** with `hoi4_loader_production_line_pause` set, a line can be set to 0 factories with
  "-" (Shift/Ctrl steps too). It stays in the list and produces nothing; "+" gives it factories
  again. Vanilla already keeps lines with no factories (a line added while none are free), and its
  own factories command accepts 0, so only the button's minimum changes. Clicking the factory bar
  still sets at least the first segment, as in vanilla.
- **Decay:** vanilla takes `EFFICIENCY_LOSS_PER_UNUSED_DAY` (1 point) per day from every factory
  slot a line does not use, so a paused line loses that on all its slots. With
  `hoi4_loader_paused_line_efficiency_loss` set, a paused military line (0 factories requested)
  loses the flag's `value` in hundredths of a point instead: `100` is vanilla's 1 point, `25` a
  quarter, `0` none, `500` five. Lines with factories are never changed (their unused slots keep the
  define). Naval lines have no efficiency. The flag works on its own too, for lines that are at 0
  some other way.
- **Shown efficiency:** the game shows a line's efficiency as the mean of its used slots, which is
  0% for a line with no factories although every slot keeps its value. While the pause flag is
  set, a paused line shows its first slot's efficiency instead (what it resumes at with one
  factory), so the decay is visible. The AI's line evaluation reads the same value.
- **Console:** the game has no console command for flags, but `event` fires any event. The
  separate mod Production Line Pause has `event hoi4_loader_production_line_pause.1`, a choice of
  rates; a mod can do the same with its own event that sets the flags.
- **When the flags are read:** at game entry, and in single player again every 30 frames (a
  decision, the console or `on_game_loaded` counts within a second). In multiplayer only at game
  entry, because the decay changes game state in the daily tick and every machine must use the same
  rate from the same day: set them at `on_startup` (from game rules, for example) and leave them.
  Every player needs the loader for the decay; the 0-factory button only affects the clicking
  player's own lines and works for everyone.
- **Fail-safe:** if the decay hook faults, the feature logs it and switches itself off: the
  minimum goes back to 1, paused lines lose the define again, and
  `hoi4_loader_feature_production_line_pause` turns false.
- **Saves:** nothing of the loader's own is saved. A line at 0 factories is a state vanilla has
  too, so saves load without the loader (the line stays at 0 until "+" is clicked).
- **Log:** `production_line_pause: lines can be set to 0 factories (a mod set ...)`, `paused lines
  lose 0.25 efficiency points per day (...)`, or `neither ... nor ... set; production stays vanilla`.
- **Test mod:** sets both at `on_startup` (0.25 points) and has decisions to switch them (category
  "HOI4 Loader: Production Line Pause").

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

## Continuous research (`continuous_research`)

A technology that never finishes: each time it completes it gives what the mod says and starts over
in the same research slot. This is a Hearts of Iron III mechanic reworked for Hearts of Iron IV.

```
# common/hoi4_loader_continuous_research/my_research.txt
technologies = { my_improve_armor_speed }
cost_variable = { my_improve_armor_speed = my_armor_cost }   # optional: a rising cost
reset_on_stop = { my_improve_armor_speed }                   # optional: stopping loses the cycle's progress
wide_box = { my_improve_armor_speed }                        # optional: the wide box with its name
```

The technology itself is an ordinary one in `common/technologies`; nothing about it is fixed by the
loader:

```
my_improve_armor_speed = {
    research_cost = 1                  # the length of a cycle
    folder = { name = industry_folder position = { x = 0 y = 0 } }
    allow = {                          # once false, the game takes it out of the slot: the cap
        hoi4_loader_feature_continuous_research = yes
        NOT = { check_variable = { my_speed_level > 9 } }
    }
    on_research_complete = {           # what a cycle gives
        add_to_variable = { my_speed_level = 1 }
        add_equipment_bonus = {
            name = my_speed_bonus
            bonus = { armor = { maximum_speed = 0.05 instant = yes } }
        }
        country_event = { id = my_events.1 }   # optional: a popup of your own
    }
    ai_will_do = { factor = 0 }
}
```

- **Wide box:** the research tree shows a technology without equipment as a small square. Listed in
  `wide_box`, it gets the wide box with its name that equipment has, where the folder has one
  (`techtree_<folder>_item` in `countrytechtreeview.gui`).
- **Stopping:** by default, taking the technology out of its slot keeps the current cycle's
  progress, as in vanilla. Listed in `reset_on_stop`, that progress is thrown away. Completed cycles,
  and the cost they raised, stay either way.
- **Rising cost:** `cost_variable` names a country variable that multiplies the technology's cost
  (`research_cost` x variable; unset or 0 counts as 1, limits 0.01 to 1000). Change it as you like,
  usually in `on_research_complete`: `set_variable` for your own steps (1, then 1.2, then 1.8), or
  `multiply_variable` / `add_to_variable` for a steady rise (set it to 1 first). It works by slowing
  the research: the days left show the raised cost, the base cost in tooltips stays `research_cost`.
- **Give the bonus in `on_research_complete`.** The technology's level goes back to 0 right after,
  so its own modifiers and equipment stats do not stay, and `has_tech` is false again. What it
  unlocks (`enable_equipments` and the like) is not taken back: do not list any.
- **Popup:** the game's "research finished" window opens each cycle, as for any technology; no
  script is needed for it. A `country_event` adds one with your own text.
- **Like any technology** it needs a place in the tech tree: a gridbox
  `<technology>_tree` in `interface/countrytechtreeview.gui`.
- **Stopping:** the player picks another technology in the slot, or `allow` becomes false.
- **AI:** an AI that starts one never picks something else in that slot. Keep `ai_will_do` at 0
  unless that is wanted, or cap it with `allow`.
- **Other ways to complete it** (`set_technology`, the research console commands) do not start it
  over: it stays researched.
- **`on_technology_researched`** (`engine_on_actions`) fires for every cycle.
- **Without the loader** keep it out of reach, as the `allow` above does with the guard stub.
- **If one of the hooks faults** the feature switches off for the session: the guard turns false, and
  a listed technology completes once and stays researched, as in vanilla. `loader.log` says so.
- **Multiplayer:** not tested. Every machine needs the same loader and the same definition files.

**Example mod** (`mod/continuous_research_example`): "Improve Speed" (Armor folder; rising cost, wide
box) and "Improve Industry Capacity" (Industry folder; `reset_on_stop`). Install it with `python -I tools/make_research_example.py "<game folder>" "<mod folder>"`, which adds the
gridboxes to a copy of the game's tech tree GUI.

## Equipment consumption (`equipment_consumption`)

Divisions, ships and planes use up equipment while they fight: ammunition, or anything else a mod wants
to run out. What the equipment is and who carries it is the mod's ordinary script.

```
# common/hoi4_loader_equipment_consumption/my_ammo.txt
my_anti_air_shells = {       # an equipment archetype
    attacking = 0.02         # share of a full load per hour of fighting, 0 to 1
    defending = 0.01
}
my_he_shells = {
    attacking = 0.005
    defending = 0.003
    weapon = { artillery_equipment }    # only these use it ...
    module = { my_he }                  # ... if their design has one of these modules
    empty = { soft_attack = -0.7 }      # without shells they lose 70% of their soft attack
}
my_torpedoes = {
    per_ship = 0.05                     # from the stockpile, per hour in a naval battle
    module = { ship_torpedo }           # for each launcher fitted
}
my_bombs = {
    per_plane = 0.02                    # from the stockpile, per plane
    mission = { cas strategic_bomber }
    when = battle                       # only when they attack; always = every hour in the air
}
```

| Key | Meaning |
|---|---|
| `attacking`, `defending` | divisions: share of a full load per hour, 0 to 1 |
| `per_ship` | units per hour for each ship in a naval battle, 0 to 1000 |
| `per_plane` | units for each plane, 0 to 1000: per hour on a mission, or per fight or attack with `when = battle` |
| `when` | with `per_plane`: `always` (every hour in the air, the default) or `battle` |
| `mission` | with `per_plane`: only these missions. Without it all but `training` |
| `weapon` | one name or a list of equipment archetypes (or models): only these use it |
| `module` | one name or a list of modules or module categories: only designs with one of them use it |
| `empty` | divisions, with `weapon` or `module`: stats these designs lose (or gain) with nothing left, -1 to 1 |

Numbers take up to five decimals. A key left out counts as 0. If two files list the same equipment, the
later one counts (file name order; `loader.log` says so). Mistakes are reported in `loader.log`.

Missions: `air_superiority`, `cas`, `interception`, `strategic_bomber`, `naval_bomber`, `drop_nuke`,
`paradrop`, `naval_kamikaze`, `port_strike`, `attack_logistics`, `air_supply`, `training`,
`naval_mines_planting`, `naval_mines_sweeping`, `recon`, `naval_patrol`, `barrage_mission`.

### Divisions

- **Full load:** what the division's template needs of it in total (`need` of its battalions). The
  use is a share of that, whatever the division still has, and stops at 0. So 0.02 lasts 50 hours.
- **Who uses it:** divisions in the front line of a land battle or border war, once per game hour.
  Reserves use nothing, and neither do divisions that carry none. In several battles at once a division
  still uses one hour's share, the higher of the two if it attacks and defends.
- **`weapon` and `module`:** only the matching guns count. If half of a division's guns have the HE
  module, a full load of HE is half of what the template asks for, and only those guns lose soft attack.
- **`empty`:** the full effect at 0, half of it at half a load. Stat names as in `add_stats`
  (`soft_attack`, `hard_attack`, `ap_attack`, `defense`, `breakthrough`, `air_attack`, ...). Only the share
  the matching guns add changes. The division's stats follow within a day.
- **The division asks for every kind its battalions list,** also for shells its guns don't use. Unused
  kinds are delivered once and then never used up.

```
# common/units/equipment: one unit is a crate, not a shell. Costs below 0.1 show as 0.1.
my_he_shells = {
    is_archetype = yes
    is_buildable = no
    type = { infantry motorized support }   # needs a type a production tab lists, or nobody can build it
    ...
}
my_he_shells_1 = { archetype = my_he_shells active = yes ... }   # picture: GFX_my_he_shells_1_medium

# common/units: the battalion carries it
need = { artillery_equipment = 24 my_he_shells = 24 }
```

- **The simple way, without designs:** leave out `weapon`, `module` and `empty`, and list the equipment as
  `essential` in the battalion. That is the game's own penalty: at half the shells the battalion fights
  as if half equipped, including its defense.
- **Refill** is ordinary reinforcement: from the stockpile, in supply, within about two days.
- **Starting load:** with `active = yes` divisions begin full.
- **Shell slots for towed guns** come from "Equipment designers" (`equipment_designers`). Three things
  the game needs: `module_slots = inherit` in each model *after* `archetype` and `parent`;
  `default_modules` in each model (they are not inherited); and the modules unlocked by the
  technology that unlocks the gun, or earlier, because the first design is made right then.

### Ships and planes

- **They carry nothing.** What they use comes straight out of their country's stockpile, at most what
  is there, once per game hour.
- **Ships** count while their task force is in a naval battle. Convoys and carried troops don't count.
- **Planes, `when = always`:** every hour their wing is in the air on a mission, whether or not anything
  happens. Good for spare parts.
- **Planes, `when = battle`:** only when they do something. Patrolling an empty zone costs nothing.
  - `air_superiority` and `interception`: in a fight with other planes. If few enemies are spotted, only the
    planes that can shoot count (`COMBAT_MULTIPLANE_CAP`, 3 for each enemy).
  - `cas`: when they attack in a land battle in their air zone. `strategic_bomber`: when they bomb a
    building. `naval_bomber`, `port_strike`, `naval_kamikaze`, `attack_logistics`, `barrage_mission`: when they
    attack a target.
  - The other missions never fight or attack and can't be listed with it.
  - The number counts per plane and fight or attack, not per hour. The game handles each air zone once
    every 8 hours, so that is at most three times a day.
- **Carrier planes** are not tested.
- **With `module`** the number counts once per matching module: a ship with two launchers uses twice as
  much. Ships and planes only have modules with the DLCs that add their designers.
- **Running out** is the mod's script: `has_equipment = { my_bombs < 1 }` in a dynamic modifier's `enable`,
  with for example `air_cas_efficiency`, `air_strategic_bomber_bombing_factor`, `air_attack_factor`,
  `naval_strike_attack_factor`, `navy_capital_ship_attack_factor`, `navy_screen_attack_factor` or
  `navy_submarine_attack_factor`. The game checks it once a day.

### Good to know

- **The AI** builds what it needs for its divisions, slowly, and nothing for ships and planes. Give
  countries a starting stock (`add_equipment_to_stockpile`) and an AI strategy
  (`equipment_production_min_factories_archetype`) while their stock is low.
- **Without the loader** the equipment is simply never used up.
- **If something faults** the feature switches off for the session and `loader.log` says so.
- **Multiplayer:** not tested. Every machine needs the same loader and the same definition files.
- **Saves:** nothing is added to them.

**Example mod** (`mod/equipment_consumption_example`): an artillery designer with HE, AT and smoke shells,
anti-air shells, naval shells, torpedoes, bombs and aircraft ammunition, with penalties, starting stock
and AI. Install it with `python -I tools/make_consumption_example.py "<game folder>" "<mod folder>"`, which
adds the shells to copies of the game's battalion, artillery and technology files.

## Ships entering a naval battle (`naval_reinforcements`)

When a task force reaches a battle that is already going on, the game adds all its ships at once. With this
the mod decides ship by ship: some enter, the others wait, and they all stay in their task force.

```
# common/hoi4_loader_naval_reinforcements/my_mod.txt     (every key is optional)
can_enter = my_ship_can_enter          # a scripted trigger, scope: the ship's country
max_fighting_ships = 20                # ships fighting per side; or the name of a country variable
priority = { carrier capital screen submarine support }   # who enters first
waiting_ships_give_aa = no             # default: yes, as in vanilla
```

```
# common/scripted_triggers/my_triggers.txt
my_ship_can_enter = {
    reinforcing_ship_strength > 0.5
    OR = {
        reinforcing_ship_type = capital
        reinforcing_side_fighting_ships < 10
    }
}
```

`can_enter` can use any trigger of the ship's country, and these for the ship itself:

| Trigger | Value |
|---|---|
| `reinforcing_ship_strength` | its strength, 0 to 1 |
| `reinforcing_ship_organisation` | its organisation, 0 to 1 |
| `reinforcing_ship_type` | `carrier`, `capital`, `screen`, `submarine` or `support` |
| `reinforcing_side_fighting_ships` | ships fighting on its side, those let in before it this hour included |
| `reinforcing_enemy_fighting_ships` | ships fighting on the other side |

Outside `can_enter` they are false (as game variables 0).

- **When:** once a ship has arrived, every hour until it may enter. It needs a free slot, if there is a
  limit, and a true condition, if there is one. A ship that fails its condition doesn't hold up the next one.
- **While it waits** it can't shoot or be shot at and doesn't count for screening and positioning. The
  battle window shows it as arriving in 1 hour. If its side retreats, it leaves as well.
- **AA:** in vanilla ships on their way already add their anti-air to the side's shared AA.
  `waiting_ships_give_aa = no` leaves it out until they enter.
- **The limit** is for the whole side, allies included. Retreating ships count until they are gone, convoys
  don't count. A variable is read from the arriving ship's country; unset or below 1 means no limit. Lowering
  it throws nobody out.
- **Order:** by `priority`, then the game's own order. Types left out come last.
- **The start of a battle is not limited.** Ships the game puts straight into the fight in the first two hours
  are not asked; those it lets arrive later are. If a battle ends while ships wait and a new one begins, they are in it from the start.
- **A condition that never comes true keeps the ship out for the whole battle.**
- Convoy raids and air strikes on ships are left alone.
- Each key counts once. If two files set it, the first one counts (file name order; `loader.log` says so).
- The penalty for joining late is worked out by the game for the whole task force, waiting ships included.
- Without the loader, ships enter as in vanilla, also in a saved game with waiting ships.
- Made so that every machine in multiplayer decides the same; not tested.

**Example mod** (`mod/naval_reinforcements_example`): ten ships per side, carriers and capital ships first,
damaged ships stay out. Install it with `python -I tools/make_naval_example.py "<mod folder>"`.

**Guard** with `hoi4_loader_feature_naval_reinforcements = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_naval_reinforcements.txt`).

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
set_attention_area_quality = high                      # smooth fill borders; or: normal (the default)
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
  replaced. `enemy_plan` is the exception.

**Enemy battle plans** (in an `area = { }` block). Keeps the provinces in states that a battle plan of
a country the player is at war with aims at, and follows the plans: add the area once and it grows
and shrinks by itself.

```
add_attention_area = {
    id = my_invasion_warning
    line = pulse
    color = red
    area = { enemy_plan = naval_invasion controller = THIS coastal = yes }
}
```

- `enemy_plan = <kind>`: one kind per block (several blocks add up).

| Kind | The states it selects |
|---|---|
| `naval_invasion`, `paradrop` | where the troops are to land |
| `offensive_line`, `spearhead` | where the advance is to end |
| `front_line`, `fallback_line` | where the line stands, as a rule the enemy's own land |
| `any` | all of these; with `controller = THIS` in practice the attacks on your land |

- `paradrop` is the drop zone, not the airfield the troops start from. They wait there out of view, so
  without good intel (or `enemy_plan_unseen`) a paradrop is rarely known before it happens.
- `enemy_plan_country = <country>`: only this enemy's plans.
- Only plans **the player knows of**: a division assigned to the plan has been in view (fog of war and
  intel). Once known, a plan stays known until it is dropped or a save is loaded. A naval invasion
  follows the game's own alert: known once such a division is in view aboard its ships, or lands; not
  while it waits in port.
  `enemy_plan_unseen = yes` adds the plans the player does not know of. The mod decides when that is
  fair, e.g. while the player holds an operation token of `enemy_plan_country`.
- `owner` and `controller` are checked anew as land changes hands (not together with
  `random_provinces`, which picks once).
- It works on whole states, as the game's invasion alert does: every selected province of the state is
  marked, not only the plan's target. `enemy_plan_exact = yes` marks only the plan's own provinces: the
  landing or drop province, the provinces of a line. Area defense orders are not covered.
- It is updated about every second of real time, also while paused.
- Each player sees the plans of their own enemies, by what they know themselves, also in multiplayer.
  So script cannot ask for it: there is no trigger, and `has_attention_area` is true while the area
  exists, with or without provinces. To read the orders themselves see "Battle orders in script".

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
- Fills run in both qualities (see **High quality** below) without any change.
- Examples: the test mod's (`mod/hoi4_loader_test/gfx/FX/hoi4_loader_patterns/`) `matrix_rain`, `inferno` and `fire_edge` (fills),
  `marching_ants`, `fire_line` and `dna_helix` (lines; `dna_helix` uses `vUV` as along/across coordinates for a turning double helix). `fire_edge` with `fire_line` on top is a fire line: the fill
  scorches and lights the land along the edge with `HL_EdgeDistance`, the line is the burning core.

**The camera.** `focus_attention_area` moves only the camera of the player whose country is the
scope (as vanilla `goto_state`), so it is safe in multiplayer. It centres the area and sets the
camera height to fit it; the game's height limits apply. When the area is scattered (its centre
is far from all of its provinces, like Gotland plus Hainan) the camera stays where it is.

**High quality.** Fills are drawn on a texture of half the map's size, so up close their borders
show small steps, and `HL_EdgeDistance` can leave small cracks. `set_attention_area_quality = high`
draws smooth, rounded borders and exact distances instead; the finest details (a tiny island, a
narrow strait) fade or close. It costs more graphics time, so the default is `normal`: offer it to
your players as a choice, in a decision, an event option or a button of your own GUI.
- Country scope. It changes only the machine of the player whose country is the scope, so in
  multiplayer everyone chooses for themselves, and no game state depends on it.
- It holds for all areas, those marked now and later ones, and shows at once.
- Not saved, like the areas: every session starts with `normal`. Keep the choice in a country flag and
  set it again where you add your areas again, `on_startup` and `on_game_loaded`:

```
every_country = {
    limit = { is_ai = no has_country_flag = my_high_quality }
    set_attention_area_quality = high
}
```

- Your own fill shaders need no change. Lines are not affected, nor is anything without the map shader
  patch (see above).

**Not saved.** Areas belong to the session: they are gone after loading a save or starting another
game. Add them again from `on_startup` and from `on_game_loaded` (feature `game_loaded`). In
multiplayer every machine runs the same effects, so every player sees the same areas (except what
`enemy_plan` selects, which is each player's own).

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
(`mod/hoi4_loader_test/common/decisions/hoi4_loader_test_attention_decisions.txt`): the high quality switch, China's coast,
Sweden's controlled coast, Gotland plus two provinces, each built-in fill, matrix rain (a state, all
of China, a random state, a random country), inferno, a fire line and a DNA helix border (both with
`shader_variables`), clear all.

## Battle orders in script (`battle_orders`)

`every_order_province` runs the effects inside once per province of a country's battle orders, in the
scope it stands in (a country or a state):

```
if = {
    limit = { hoi4_loader_feature_battle_orders = yes }
    clear_array = jap_drop_zones
    every_order_province = {
        country = JAP            # default: the country in scope
        order = paradrop
        add_to_array = { jap_drop_zones = order_province }
        # any other effects
    }
}
```

`order` is one of these, or `any`:

| Order | Its provinces | `order_source_province` |
|---|---|---|
| `naval_invasion` | where the troops are to land | where they embark |
| `paradrop` | the drop zone | the airfield's province |
| `front_line`, `fallback_line` | the line's provinces, in the order the game keeps them (a drawn line: from one end to the other) | 0 |
| `offensive_line`, `spearhead` | the line the advance is to end at | 0 |

While the effects run, these hold the current province and its order; elsewhere they are 0 (false):

| Name | Value |
|---|---|
| `order_province` | the province's id |
| `order_state` | its state (0: none) |
| `order_number` | which order, from 1; it changes when the next order begins |
| `order_position`, `order_length` | the province's place in its order from 1, and how many the order has |
| `order_source_province` | see above |
| `order_divisions` | divisions assigned to the order |
| `order_type = <kind>` | trigger: is the order of this kind (useful with `order = any`) |

All but `order_type` are game variables and numeric triggers: `set_variable = { x = order_province }`,
`order_length > 3`, `order_province = { value > 0 }`.

- **It reads the real orders, without fog of war or intel.** Whether a player may be told is up to the
  mod. To show an enemy's plans as far as the player knows them, use `enemy_plan` (above).
- It is a snapshot: orders change all the time, so run it again (`on_daily`, a decision). A paradrop
  or invasion without a target yet is not listed. Area defense orders are not covered.
- A front line's provinces are as a rule the enemy's own land, along the front.
- A province is a number, not a scope. Effects of the loader that take a province want it written out,
  they do not read a variable.
- Only armies of the country itself in its own theatres are read, not divisions lent to another country.
- The orders are part of the game state, so it is meant to be the same on every machine; not yet tested
  in multiplayer.

**Guard** with `hoi4_loader_feature_battle_orders = yes` (stub:
`stubs/common/scripted_triggers/hoi4_loader_feature_battle_orders.txt`).

**Hovering a railway queue entry** (with `attention_area` on as well) outlines the line's provinces
on the map with the game's thin province outline in white (a colour slot the loader appends to the
map renderer's colour table; no vanilla colour changes), for building, upgrading and dismantle
entries alike. It is drawn on this
machine only, from the UI; nothing in the game state changes. It goes away a moment after the
pointer leaves the entry. A right-click on the entry moves the camera to show the whole line (a line
too long to fit is centred at the highest zoom) instead of the game's centring on its start.
