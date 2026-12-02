"""The space mod's Fleet Admiral traits (NOTES.md U30): a trait tree, terrain traits and personalities of
their own for the space domain's admirals (the character flag LEADER_FLAG), vanilla's navy traits for
the navy's admirals only. All vanilla data (common/unit_leader); each trait names its own sprite
(GFX_trait_<key>, a purple vanilla icon until the owner's).

A promoted captain's admiral gets its personality from the navy's before the loader marks it a Fleet
Admiral; the loader's ship_domains on_action `on_domain_admiral` (ROOT = the admiral) then swaps it for a
space one (common/on_actions here)."""
import os
import re

LEADER_FLAG = "space_admiral"
GFX_DIR = "gfx/interface/hoi4_loader_space/traits"

# The tree's roots: earned in combat as vanilla's navy roots (column 0).
# key, name, gui_row, gain_xp (combat scope; None: from spotting), its tooltip, modifiers, vanilla icon,
# description
ROOTS = (
    ("space_line_of_battle", "Line of Battle", 0, "OR = { capital_ship > 0.0 opponent = { capital_ship > 0.0 } }",
     "Commanding or fighting capital starships", {"navy_capital_ship_defence_factor": 0.1}, "ironside",
     "Holds the line with the heaviest hulls the fleet can field."),
    ("space_screen_commander", "Screen Commander", 3, "screen_ship > 0.5", "More than half of the fleet are escorts",
     {"screening_efficiency": 0.2}, "fleet_protector", "Corvettes and frigates first: the capital ships come home."),
    ("space_carrier_commander", "Carrier Group Commander", 5,
     "OR = { has_carrier_airwings_on_mission = yes has_carrier_airwings_in_own_combat = yes }",
     "Starfighters from the fleet's carriers in action", {"navy_carrier_air_targetting_factor": 0.1, "sortie_efficiency": 0.1},
     "air_controller", "Fights with squadrons, not broadsides."),
    ("space_hit_and_fade", "Hit-and-Fade Raider", 7, "is_attacker = yes", "Attacking the enemy fleet",
     {"naval_retreat_chance": 0.2, "naval_retreat_speed": 0.15}, "blockade_runner", "Strike, jump out, strike again."),
    ("space_holotable_tactician", "Holotable Tactician", 9, "is_winning = yes", "Having the advantage in combat",
     {"positioning": 0.25}, "superior_tactician", "Reads the battle on the holotable before it starts."),
    ("space_long_range_sensors", "Long-Range Sensors", 11, None, "Spotting enemy fleets", {"spotting_chance": 0.1},
     "spotter", "Sees the enemy jump in before the enemy sees anything."),
    ("space_damage_control", "Damage Control Drills", 12, "is_defender = yes", "Defending against an attack",
     {"critical_receive_chance": -0.15}, "seawolf", "Every crew drills for the hull breach until it is routine."),
)
# Assignable traits under them: key, name, row, column, parents (any), all parents, exclusive with,
# modifiers, vanilla icon, description
TREE = (
    ("space_turbolaser_gunnery", "Turbolaser Gunnery", 0, 1, ("space_line_of_battle",), (), "space_deflector_discipline",
     {"naval_heavy_gun_hit_chance_factor": 0.1, "naval_light_gun_hit_chance_factor": 0.1}, "big_guns_expert",
     "Batteries that find their mark at any range."),
    ("space_full_broadside", "Full Broadside", 0, 2, ("space_turbolaser_gunnery",), (), None,
     {"naval_damage_factor": 0.1, "naval_defense_factor": -0.05}, "marksman", "Every battery fires at once."),
    ("space_deflector_discipline", "Deflector Discipline", 1, 1, ("space_line_of_battle",), (), "space_turbolaser_gunnery",
     {"naval_defense_factor": 0.1}, "safety_first", "Shields up, and kept up."),
    ("space_divert_power_to_shields", "Divert Power to Shields!", 1, 2, ("space_deflector_discipline",), (), None,
     {"navy_capital_ship_defence_factor": 0.15, "naval_speed_factor": -0.05}, "crisis_magician",
     "All power to the deflectors, the engines can wait."),
    ("space_star_destroyer_wedge", "Star Destroyer Wedge", 2, 1, ("space_line_of_battle",), (), None,
     {"navy_capital_ship_attack_factor": 0.15}, "lancer", "Capital ships in a wedge, every gun bearing forward."),
    ("space_corvette_wolfpack", "Corvette Wolfpack", 3, 1, ("space_screen_commander",), (), None,
     {"navy_screen_attack_factor": 0.15}, "lone_wolf", "Small, fast and many."),
    ("space_point_defense_master", "Point-Defense Master", 4, 1, ("space_screen_commander",), (), None,
     {"navy_anti_air_attack_factor": 0.2}, "fly_swatter", "Starfighters die before they reach the hull."),
    ("space_picket_line", "Picket Line", 4, 2, ("space_point_defense_master",), (), None,
     {"spotting_chance": 0.1, "screening_efficiency": 0.1}, "search_pattern_expert", "Escorts spread wide, eyes open."),
    ("space_hangar_bay_chief", "Hangar Bay Chief", 5, 1, ("space_carrier_commander",), (), None,
     {"sortie_efficiency": 0.15}, "flight_deck_manager", "Launch, recover, rearm, launch."),
    ("space_starfighter_screen", "Starfighter Screen", 5, 2, ("space_hangar_bay_chief",), (), "space_bomber_run",
     {"fighter_sortie_efficiency": 0.2, "navy_carrier_air_agility_factor": 0.1}, "fighter_director",
     "Interceptors keep the enemy's starfighters off the fleet."),
    ("space_bomber_run", "Bomber Run", 6, 2, ("space_hangar_bay_chief",), (), "space_starfighter_screen",
     {"navy_carrier_air_attack_factor": 0.15}, "torpedo_expert", "Bombers straight at the capital ships."),
    ("space_hyperspace_ambush", "Hyperspace Ambush", 7, 1, ("space_hit_and_fade",), (), "space_running_dark",
     {"ships_at_battle_start": 0.15, "positioning": 0.05}, "smoke_screen_expert", "Drops out of hyperspace on top of the enemy."),
    ("space_running_dark", "Running Dark", 8, 1, ("space_hit_and_fade",), (), "space_hyperspace_ambush",
     {"navy_visibility": -0.15}, "concealment_expert", "Engines cold, sensors passive: invisible until it fires."),
    ("space_hammerhead_maneuver", "Hammerhead Maneuver", 7, 2, (), ("space_hyperspace_ambush", "space_corvette_wolfpack"), None,
     {"naval_critical_score_chance_factor": 0.15, "naval_damage_factor": 0.05}, "hunter_killer",
     "A corvette at full throttle into the enemy's flank."),
    ("space_microjump_maneuvers", "Microjump Maneuvers", 9, 1, ("space_holotable_tactician",), (), "space_tractor_beam_lock",
     {"naval_retreat_speed": 0.2, "positioning": 0.1}, "loading_drill_master", "Short jumps inside the battle itself."),
    ("space_tractor_beam_lock", "Tractor Beam Lock", 10, 1, ("space_holotable_tactician",), (), "space_microjump_maneuvers",
     {"naval_enemy_retreat_chance": -0.25}, "silent_hunter", "No enemy ship leaves once the beams have it."),
    ("space_master_of_the_holotable", "Master of the Holotable", 9, 2, ("space_microjump_maneuvers", "space_tractor_beam_lock"), (),
     None, {"positioning": 0.15, "naval_coordination": 0.1}, "superior_tactician", "The road to Grand Admiral."),
    ("space_probe_droid_network", "Probe Droid Network", 11, 1, ("space_long_range_sensors",), (), None,
     {"spotting_chance": 0.2, "naval_detection": 0.1}, "spotter", "Probe droids on every world of interest."),
)
# Terrain traits (earned fighting in the space terrains): key, name, terrain, gui_row, vanilla icon, description
TERRAIN = (
    ("space_deep_space_navigator", "Deep Space Navigator", "space_deep", 0, "blue_water_expert", "At home between the stars."),
    ("space_asteroid_field_ace", "Asteroid Field Ace", "space_asteroids", 1, "green_water_expert", "Never tell them the odds."),
    ("space_hyperlane_runner", "Hyperlane Runner", "space_hyperlane", 2, "arctic_water_expert", "Knows every lane and where it bends."),
)
# Personalities (one per Fleet Admiral): key, name, weight, modifiers, xp factors, vanilla icon, description
PERSONALITIES = (
    ("space_by_the_book", "By the Book", 10, {"navy_org": 5, "naval_retreat_chance": -0.1}, {"space_line_of_battle": 0.5},
     "navy_career_officer", "An academy graduate: regulations first."),
    ("space_reckless", "Reckless", 10, {"naval_damage_factor": 0.1, "naval_defense_factor": -0.1}, {"space_hit_and_fade": 0.5},
     "bold", "Flies straight into it, and usually gets away with it."),
    ("space_overcautious", "Overcautious", 10, {"naval_retreat_chance": 0.25, "naval_defense_factor": 0.05, "naval_damage_factor": -0.05},
     {}, "craven", "Would rather jump away than lose a ship."),
    ("space_drops_out_too_close", "Drops Out Too Close", 10, {"naval_speed_factor": 0.1, "naval_enemy_retreat_chance": 0.2}, {},
     "cuts_corners", "Arrives early, and the enemy sees him coming."),
    ("space_code_of_honour", "Code of Honour", 10, {"navy_org": 5, "naval_damage_factor": -0.05}, {"space_holotable_tactician": 0.5},
     "gentlemanly", "Fights fair, even when the enemy doesn't."),
    ("space_rules_through_fear", "Rules Through Fear", 10,
     {"naval_damage_factor": 0.1, "naval_retreat_chance": -0.25, "experience_gain_factor": -0.15}, {}, "old_guard_navy",
     "The crews fear him more than the enemy."),
    ("space_calm_under_fire", "Calm Under Fire", 10, {"critical_receive_chance": -0.1, "positioning": 0.05}, {"space_damage_control": 0.5},
     "chief_engineer", "Never raises his voice, not even with the hull breached."),
    ("space_former_fighter_jockey", "Former Fighter Jockey", 10, {"navy_carrier_air_attack_factor": 0.1, "fighter_sortie_efficiency": 0.1},
     {"space_carrier_commander": 1.0}, "aviation_enthusiast", "Flew starfighters before commanding carriers."),
)


def num(v):
    return ("%d" % v) if isinstance(v, int) else ("%g" % v)


def block(name, lines, indent=1):
    t = "\t" * indent
    return "%s%s = {\n%s\n%s}" % (t, name, "\n".join("%s\t%s" % (t, l) for l in lines), t)


def mods(d):
    return ["modifier = {"] + ["\t%s = %s" % (k, num(v)) for k, v in d.items()] + ["}"]


def navy_only(text):
    """Vanilla's 00_traits.txt with its navy traits allowed only to admirals without the space flag."""
    out, pos, n = [], 0, 0
    for m in re.finditer(r"\n\t([a-z_0-9]+) = \{(.*?)\n\t\}", text, re.S):
        body = m.group(2)
        if not re.search(r"\n\t\ttype = navy\b", body):
            continue
        cond = "NOT = { has_character_flag = %s }" % LEADER_FLAG
        if re.search(r"\n\t\tallowed = \{", body):
            new = re.sub(r"(\n\t\tallowed = \{)", r"\1\n\t\t\t" + cond, body, count=1)
        else:
            new = re.sub(r"(\n\t\ttype = navy\b[^\n]*)", r"\1\n\t\tallowed = { " + cond + " }", body, count=1)
        out.append(text[pos:m.start(2)] + new)
        pos, n = m.end(2), n + 1
    out.append(text[pos:])
    return "".join(out), n


def write_space_admiral_traits(out, game, loc, write_text, write_bytes, read_text, recolour):
    """Writes the traits, their sprites and localisation, and vanilla's traits restricted to the navy.
    `recolour(src path) -> dds bytes`."""
    vanilla = read_text(os.path.join(game, "common", "unit_leader", "00_traits.txt"))
    patched, n = navy_only(vanilla)
    if n < 40:
        raise ValueError("vanilla's 00_traits.txt has only %d navy traits" % n)
    write_text(os.path.join(out, "common", "unit_leader", "00_traits.txt"), patched)

    allowed = "allowed = { has_character_flag = %s }" % LEADER_FLAG
    traits, icons = [], {}
    for key, name, row, gain, tip, m, icon, desc in ROOTS:
        lines = ["type = navy", allowed]
        if gain is None:
            lines += ["gain_xp = { always = no }", "gain_xp_on_spotting = 10"]
        else:
            lines += ["gain_xp = { %s }" % gain]
        lines += ["custom_gain_xp_trigger_tooltip = %s_trigger_tt" % key, "cost = 500"] + mods(m)
        lines += ["ai_will_do = { factor = 1 }", "gui_row = %d" % row, "gui_column = 0"]
        traits.append(block(key, lines))
        loc.append(' %s_trigger_tt:0 "%s"' % (key, tip))
        icons[key] = icon
        loc.extend([' %s:0 "%s"' % (key, name), ' %s_desc:0 "§L%s§!"' % (key, desc)])
    for key, name, row, col, anyp, allp, excl, m, icon, desc in TREE:
        lines = ["type = navy", "trait_type = assignable_trait", allowed]
        if anyp:
            lines.append("any_parent = { %s }" % " ".join(anyp))
        if allp:
            lines.append("all_parents = { %s }" % " ".join(allp))
        if excl:
            lines.append("mutually_exclusive = %s" % excl)
        lines += mods(m) + ["ai_will_do = { factor = 1 }", "gui_row = %d" % row, "gui_column = %d" % col]
        traits.append(block(key, lines))
        icons[key] = icon
        loc.extend([' %s:0 "%s"' % (key, name), ' %s_desc:0 "§L%s§!"' % (key, desc)])
    for key, name, terrain, row, icon, desc in TERRAIN:
        lines = ["type = navy", "trait_type = basic_terrain_trait", allowed, "gain_xp = { is_fighting_in_terrain = %s }" % terrain,
                 "cost = 1000", "modifier = {", "\t%s = { attack = 0.1 movement = 0.1 defence = 0.1 }" % terrain, "}",
                 "ai_will_do = { factor = 0 }", "gui_row = %d" % row]
        traits.append(block(key, lines))
        icons[key] = icon
        loc.extend([' %s:0 "%s"' % (key, name), ' %s_desc:0 "§L%s§!"' % (key, desc)])
    for key, name, weight, m, xp, icon, desc in PERSONALITIES:
        lines = ["type = navy", "trait_type = personality_trait", allowed] + mods(m)
        if xp:
            lines += ["trait_xp_factor = {"] + ["\t%s = %s" % (k, num(v)) for k, v in xp.items()] + ["}"]
        lines += ["new_commander_weight = { factor = %d }" % weight, "ai_will_do = { factor = 1 }"]
        traits.append(block(key, lines))
        icons[key] = icon
        loc.extend([' %s:0 "%s"' % (key, name), ' %s_desc:0 "§L%s§!"' % (key, desc)])
    write_text(os.path.join(out, "common", "unit_leader", "hoi4_loader_space_admiral_traits.txt"),
               "# The Fleet Admirals' traits (the space mod): only admirals with the %s flag.\nleader_traits = {\n%s\n}\n"
               % (LEADER_FLAG, "\n\n".join(traits)))

    # Sprites: each trait its own (a purple copy of a vanilla trait's icon).
    textures = vanilla_trait_textures(game, read_text)
    sprites = ["spriteTypes = {"]
    for key, icon in icons.items():
        src = textures.get(icon)
        if not src:
            raise ValueError("no vanilla icon for trait %s" % icon)
        write_bytes(os.path.join(out, GFX_DIR, key + ".dds"), recolour(os.path.join(game, src)))
        sprites.append('\tspriteType = {\n\t\tname = "GFX_trait_%s"\n\t\ttextureFile = "%s/%s.dds"\n\t}' % (key, GFX_DIR, key))
    sprites.append("}")
    write_text(os.path.join(out, "interface", "hoi4_loader_space_admiral_traits.gfx"), "\n".join(sprites) + "\n")

    # A promoted captain's navy personality swapped for a space one (the loader's on_domain_admiral).
    navy = [m.group(1) for m in re.finditer(r"\n\t([a-z_0-9]+) = \{(.*?)\n\t\}", vanilla, re.S)
            if re.search(r"\n\t\ttype = navy\b", m.group(2)) and re.search(r"trait_type = personality_trait", m.group(2))]
    if len(navy) < 10:
        raise ValueError("vanilla's 00_traits.txt has only %d navy personalities" % len(navy))
    swap = "\n".join("\t\t\t\tif = { limit = { has_trait = %s } remove_unit_leader_trait = %s }" % (t, t) for t in navy)
    pick = "\n".join("\t\t\t\t\t%d = { add_unit_leader_trait = %s }" % (w, k) for k, _, w, _, _, _, _ in PERSONALITIES)
    write_text(os.path.join(out, "common", "on_actions", "hoi4_loader_space_admirals.txt"),
               "# A captain promoted from a starship becomes a Fleet Admiral (the loader's ship_domains on_action):\n"
               "# its navy personality is swapped for a space one.\non_actions = {\n\ton_domain_admiral = {\n\t\teffect = {\n"
               "\t\t\tif = {\n\t\t\t\tlimit = { has_character_flag = %s }\n%s\n\t\t\t\trandom_list = {\n%s\n\t\t\t\t}\n\t\t\t}\n"
               "\t\t}\n\t}\n}\n" % (LEADER_FLAG, swap, pick))


def vanilla_trait_textures(game, read_text):
    """GFX_trait_<name> -> its texture, from vanilla's interface/*.gfx."""
    found = {}
    folder = os.path.join(game, "interface")
    for f in sorted(os.listdir(folder)):
        if f.endswith(".gfx"):
            for m in re.finditer(r'name\s*=\s*"GFX_trait_([a-z_]+)"\s*\n\s*texture[Ff]ile\s*=\s*"([^"]+)"', read_text(os.path.join(folder, f))):
                found[m.group(1)] = m.group(2).replace("//", "/")
    return found
