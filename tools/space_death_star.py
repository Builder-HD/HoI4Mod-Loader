"""The space mod's Death Star construction (NOTES.md U31): the Project Stardust focus branch, its three
special projects, the construction decisions and the final focus that hands the station over. Vanilla
data only; the station itself (its planet, states and stages) is the generator's (make_planets_map.py)
and the loader's globe (shown_by / stages by global flags).

Heavy: long focuses, a construction modifier that eats civilian factories and political power while it
runs, three special projects at once, decisions that cost political power and manpower. Rewarding: the
station's states, a lasting modifier shaped by the choices, Imperial Guard divisions and fighter wings
spawned on it, its turbolasers and hangars."""
import os

STAGE_FLAG = "hl_death_star_stage"
PROJECT_FLAG = "hl_death_star_project"
# The Superlaser as vanilla's hardest project (the thermonuclear bomb: insane, long), the other two as the
# nuclear reactor (large, long).
PROJECTS = (  # id, name, icon, complexity, time, resources, description
    ("hl_ds_superlaser", "Superlaser", "GFX_sp_nuclear_bomb", "insane", "long", "steel = 20 chromium = 10 tungsten = 10",
     "Eight tributary beams of kyber crystal focused into one: a weapon that can destroy a planet."),
    ("hl_ds_hypermatter_reactor", "Hypermatter Reactor", "GFX_sp_nuclear_reactor", "large", "long", "steel = 15 aluminium = 10",
     "The station's heart: a hypermatter annihilation reactor, powering the superlaser, the shields and the hyperdrive."),
    ("hl_ds_hyperdrive", "Station Hyperdrive", "GFX_sp_air_jet_engine", "large", "long", "steel = 15 chromium = 8",
     "A hyperdrive large enough to move a moon-sized battle station between systems."),
)
GENERIC_REWARDS = ("sp_nuclear_scientist_xp_generic_reward", "sp_nuclear_minor_progress_generic_reward",
                   "sp_nuclear_generic_industry_tech_reward", "sp_nuclear_generic_electronics_tech_reward")


def block(lines, indent):
    return "\n".join("\t" * indent + l if l else "" for l in lines)


def focus(fid, icon, x, y, cost, reward, prereq=(), exclusive=None, available=None):
    out = ["focus = {", "\tid = %s" % fid, "\ticon = %s" % icon, "\tx = %d" % x, "\ty = %d" % y, "\tcost = %d" % cost]
    if prereq:
        out.append("\tprerequisite = { %s }" % " ".join("focus = %s" % p for p in prereq))
    if exclusive:
        out.append("\tmutually_exclusive = { focus = %s }" % exclusive)
    if available:
        out += ["\tavailable = {"] + ["\t\t" + l for l in available] + ["\t}"]
    out += ["\tsearch_filters = { FOCUS_FILTER_INDUSTRY }", "\tai_will_do = { factor = 1 }", "\tcompletion_reward = {"]
    out += ["\t\t" + l for l in reward] + ["\t}", "}"]
    return block(out, 1)


def tooltip_and(key, lines):
    """A custom tooltip with the effect hidden."""
    return ["custom_effect_tooltip = %s" % key, "hidden_effect = {"] + ["\t" + l for l in lines] + ["}"]


def write_death_star(out, loc, write_text, info):
    """info: tags (the countries that may build it), ds_tag, ds_states [(state id, name, provinces)],
    dock_states [state id], vp (the Superlaser Command province), capitals {tag: (state, province)}."""
    tags, vp = info["tags"], info["vp"]
    ds_state_ids = [s for s, _, _ in info["ds_states"]]
    array_state = info["ds_states"][-1][0]  # the Superlaser Array: its hangars and garrison
    builder = "has_country_flag = hl_ds_builder"

    # --- The construction's and the finished station's modifiers (values from the choices' variables).
    write_text(os.path.join(out, "common", "dynamic_modifiers", "hl_death_star_modifiers.txt"),
               "hl_ds_construction = {\n\ticon = GFX_modifiers_generic_supply\n\tcivilian_factory_use = hl_ds_civ_use\n"
               "\tpolitical_power_gain = hl_ds_pp\n\tspecial_project_speed_factor = hl_ds_sp_speed\n\tstability_factor = hl_ds_stability\n}\n\n"
               "hl_ds_operational = {\n\ticon = GFX_modifiers_generic_supply\n\tstability_factor = 0.10\n\twar_support_factor = 0.15\n"
               "\tpolitical_power_gain = 0.5\n\tcommand_power_gain_mult = 0.25\n\texperience_gain_navy_factor = 0.25\n"
               "\tnavy_capital_ship_attack_factor = hl_ds_firepower\n\tnavy_capital_ship_defence_factor = hl_ds_defence\n"
               "\tsortie_efficiency = hl_ds_sortie\n\tnaval_invasion_capacity = hl_ds_invasion\n}\n")
    loc.extend([' hl_ds_construction:0 "Project Stardust"',
                ' hl_ds_operational:0 "The Ultimate Weapon"'])

    # --- Scientist portraits for the placeholder country: the game picks them by the capital's continent,
    # and the station is on none of Earth's.
    def faces(sex, n):
        return "\t\t%s = {\n%s\t\t}\n" % (sex, "".join('\t\t\t"GFX_portrait_generic_europe_%s_%02d"\n' % (sex, i) for i in range(1, n + 1)))
    write_text(os.path.join(out, "portraits", "hl_death_star_portraits.txt"),
               "%s = {\n\tscientist = {\n%s%s\t}\n}\n" % (info["ds_tag"], faces("female", 5), faces("male", 12)))

    # --- The special projects.
    projects = []
    for pid, name, icon, cx, tm, res, desc in PROJECTS:
        projects.append("%s = {\n\tspecialization = specialization_nuclear\n\ticon = %s\n\tcomplexity = sp_complexity.%s\n"
                        "\tprototype_time = sp_time.prototype.%s\n\tallowed = { }\n\tavailable = {\n\t\tFROM = { %s }\n\t}\n"
                        "\tresource_cost = {\n\t\tresources = { %s }\n\t}\n\tproject_output = {\n\t\tcountry_effects = {\n"
                        "\t\t\tset_country_flag = %s_done\n\t\t}\n\t}\n\tgeneric_prototype_rewards = {\n%s\n\t}\n\tai_will_do = { base = 1 }\n}\n"
                        % (pid, icon, cx, tm, builder, res, pid, "\n".join("\t\t" + r for r in GENERIC_REWARDS)))
        loc.extend([' %s:0 "%s"' % (pid, name), ' %s_desc:0 "%s"' % (pid, desc)])
    write_text(os.path.join(out, "common", "special_projects", "projects", "hl_death_star_projects.txt"), "\n".join(projects))

    # --- The focus branch.
    # A physics facility for the projects, if the country has none: in a core state of its without a
    # facility (as vanilla's foci do it).
    none = "nuclear_facility < 1 air_facility < 1 land_facility < 1 naval_facility < 1"
    facility = ["if = { limit = { NOT = { any_owned_state = { nuclear_facility > 0 } } }",
                "	random_core_state = {", "		limit = { is_fully_controlled_by = ROOT %s }" % none,
                "		prioritize = { %s }" % " ".join(str(int(info["capitals"][t][0])) for t in tags),
                "		add_building_construction = { type = nuclear_facility level = 1 instant_build = yes "
                "province = { all_provinces = yes first = yes } }", "	}", "}"]
    done = ["is_special_project_completed = sp:%s" % p[0] for p in PROJECTS]
    ds_states = "OR = { has_state_flag = hl_death_star has_state_flag = hl_death_star_dock }"
    guard = [
        ('hl_ds_royal_guard', 'Royal Guard', 'royal guard', ["infantry = { x = 0 y = 0 }", "infantry = { x = 0 y = 1 }", "infantry = { x = 1 y = 0 }",
                                                         "infantry = { x = 1 y = 1 }"], 1),
        ('hl_ds_storm', 'Stormtrooper Legion', 'stormtrooper legion', ["infantry = { x = %d y = %d }" % (x, y) for x in range(3) for y in range(3)], 3),
        ('hl_ds_troopers', 'Death Star Troopers', 'Death Star trooper', ["infantry = { x = %d y = %d }" % (x, y) for x in range(2) for y in range(3)]
         + ["artillery_brigade = { x = 2 y = 0 }"], 2),
    ]
    finish = ["every_state = {", "\tlimit = { %s }" % ds_states, "\tROOT = { transfer_state = PREV }", "}",
              "set_global_flag = { flag = %s value = 2 }" % STAGE_FLAG, "set_country_flag = hl_ds_operational",
              "remove_dynamic_modifier = { modifier = hl_ds_construction }", "add_dynamic_modifier = { modifier = hl_ds_operational }",
              "if = { limit = { has_completed_focus = hl_ds_turbolaser_emplacements } every_state = { limit = { has_state_flag = hl_death_star } "
              "set_building_level = { type = anti_air_building level = 5 instant_build = yes } } }",
              "if = { limit = { has_completed_focus = hl_ds_hangar_complexes } %d = { set_building_level = { type = air_base level = 10 instant_build = yes } } }"
              % array_state]
    for var, name, _, regs, most in guard:
        finish += ["division_template = {", "\tname = \"%s\"" % name, "\tregiments = {"] + ["\t\t" + r for r in regs] + ["\t}", "}"]
        # create_unit is a state effect: in the Superlaser Array, at Superlaser Command.
        for k in range(1, most + 1):
            finish.append("if = { limit = { check_variable = { %s > %d } } %d = { create_unit = { division = \"name = \\\"%s %d\\\" "
                          "division_template = \\\"%s\\\" start_experience_factor = 0.8\" owner = ROOT prioritize_location = %d } } }"
                          % (var, k - 1, array_state, name, k, name, vp))
    for k in range(1, 8):
        finish.append("if = { limit = { check_variable = { hl_ds_fighters > %d } } add_equipment_to_stockpile = { type = cv_small_plane_airframe_1 "
                      "amount = 50 variant_name = \"Carrier Fighter\" producer = ROOT } }" % (k - 1))
    focuses = [
        focus("hl_ds_project_stardust", "GFX_goal_generic_secret_weapon", 4, 0, 10,
              ["custom_effect_tooltip = hl_ds_project_stardust_tt", "hidden_effect = {", "set_global_flag = %s" % PROJECT_FLAG,
               "set_global_flag = { flag = %s value = 1 }" % STAGE_FLAG, "set_country_flag = hl_ds_builder",
               "set_variable = { hl_ds_civ_use = 10 }", "set_variable = { hl_ds_pp = -0.25 }", "set_variable = { hl_ds_sp_speed = 0 }",
               "set_variable = { hl_ds_stability = 0 }", "set_variable = { hl_ds_firepower = 0.10 }", "set_variable = { hl_ds_defence = 0.10 }",
               "set_variable = { hl_ds_sortie = 0 }", "set_variable = { hl_ds_invasion = 0 }", "add_dynamic_modifier = { modifier = hl_ds_construction }"]
              + facility + ["}"],
              available=["custom_trigger_tooltip = { tooltip = hl_ds_one_death_star_tt NOT = { has_global_flag = %s } }" % PROJECT_FLAG]),
        focus("hl_ds_prefabricated_sections", "GFX_goal_generic_construct_civ_factory", 3, 1, 10,
              tooltip_and("hl_ds_prefabricated_sections_tt", ["add_to_variable = { hl_ds_sp_speed = 0.15 }", "add_to_variable = { hl_ds_defence = -0.05 }"]),
              ("hl_ds_project_stardust",), "hl_ds_precision_assembly"),
        focus("hl_ds_precision_assembly", "GFX_goal_generic_production", 5, 1, 10,
              tooltip_and("hl_ds_precision_assembly_tt", ["add_to_variable = { hl_ds_civ_use = 5 }", "add_to_variable = { hl_ds_defence = 0.10 }"]),
              ("hl_ds_project_stardust",), "hl_ds_prefabricated_sections"),
        focus("hl_ds_kyber_shipments", "GFX_goal_generic_scientific_exchange", 3, 2, 10,
              ["if = { limit = { is_special_project_being_researched = sp:hl_ds_superlaser } sp:hl_ds_superlaser = { add_project_progress_ratio = 0.15 } }"]
              + tooltip_and("hl_ds_kyber_shipments_tt", ["add_to_variable = { hl_ds_firepower = 0.10 }"]),
              ("hl_ds_prefabricated_sections", "hl_ds_precision_assembly"), "hl_ds_layered_deflectors"),
        focus("hl_ds_layered_deflectors", "GFX_focus_generic_air_defense", 5, 2, 10,
              tooltip_and("hl_ds_layered_deflectors_tt", ["add_to_variable = { hl_ds_defence = 0.15 }"]),
              ("hl_ds_prefabricated_sections", "hl_ds_precision_assembly"), "hl_ds_kyber_shipments"),
        focus("hl_ds_turbolaser_emplacements", "GFX_goal_generic_fortify_city", 4, 3, 10,
              tooltip_and("hl_ds_turbolaser_emplacements_tt", ["add_to_variable = { hl_ds_defence = 0.05 }", "add_to_variable = { hl_ds_civ_use = 2 }"]),
              ("hl_ds_kyber_shipments", "hl_ds_layered_deflectors")),
        focus("hl_ds_conscripted_labour", "GFX_goal_generic_occupy_states_ongoing_war", 3, 4, 10,
              tooltip_and("hl_ds_conscripted_labour_tt", ["add_to_variable = { hl_ds_civ_use = -5 }", "add_to_variable = { hl_ds_stability = -0.10 }",
                                                          "add_to_variable = { hl_ds_sp_speed = 0.10 }"]),
              ("hl_ds_turbolaser_emplacements",), "hl_ds_engineering_corps"),
        focus("hl_ds_engineering_corps", "GFX_focus_generic_industry_3", 5, 4, 10,
              tooltip_and("hl_ds_engineering_corps_tt", ["add_to_variable = { hl_ds_civ_use = 5 }", "add_to_variable = { hl_ds_sp_speed = 0.15 }",
                                                         "add_to_variable = { hl_ds_firepower = 0.05 }", "add_to_variable = { hl_ds_defence = 0.05 }"]),
              ("hl_ds_turbolaser_emplacements",), "hl_ds_conscripted_labour"),
        focus("hl_ds_hangar_complexes", "GFX_goal_generic_air_fighter", 4, 5, 10,
              ["custom_effect_tooltip = hl_ds_hangar_complexes_tt"], ("hl_ds_conscripted_labour", "hl_ds_engineering_corps")),
        focus("hl_ds_hyperdrive_integration", "GFX_goal_generic_construct_naval_dockyard", 4, 6, 10,
              ["custom_effect_tooltip = hl_ds_hyperdrive_integration_tt", "set_country_flag = hl_ds_mobile"], ("hl_ds_hangar_complexes",),
              available=["is_special_project_completed = sp:hl_ds_hyperdrive"]),
        focus("hl_ds_fully_operational", "GFX_goal_generic_navy_battleship", 4, 7, 20,
              ["custom_effect_tooltip = hl_ds_fully_operational_tt", "hidden_effect = {"] + ["\t" + l for l in finish] + ["}"],
              ("hl_ds_hyperdrive_integration",), available=done),
    ]
    write_text(os.path.join(out, "common", "national_focus", "hl_space_focus.txt"),
               "focus_tree = {\n\tid = hl_space_focus\n\tcountry = {\n\t\tfactor = 0\n\t\tmodifier = {\n\t\t\tadd = 10\n\t\t\tOR = { %s }\n\t\t}\n\t}\n"
               "\tdefault = no\n\tcontinuous_focus_position = { x = 50 y = 1100 }\n\tinitial_show_position = { focus = hl_ds_project_stardust }\n\n%s\n}\n"
               % (" ".join("tag = %s" % t for t in tags), "\n\n".join(focuses)))
    fl = {
        "hl_ds_project_stardust": ("Project Stardust", "The battle station that will end all resistance. Its frame rises in orbit, out of reach until it is finished.",
                                   "The §YDeath Star§!'s frame appears in its orbit (it can't be entered until it is §YFully Operational§!).\\n"
                                   "Its three special projects and the construction decisions open; a §Yphysics facility§! (in the capital if it can) if it has none.\\n"
                                   "§YProject Stardust§! while it is built: civilian factories §R+10§!, political power §R-0.25§! a day."),
        "hl_ds_prefabricated_sections": ("Prefabricated Sections", "Sections built in the yards and fitted in orbit: faster, if less solid.",
                                         "Special project speed §G+15%§! while it is built; the finished station's defence §R-5%§!."),
        "hl_ds_precision_assembly": ("Precision Assembly", "Every plate fitted and tested where it goes: slow, and built to last.",
                                     "Civilian factories used §R+5§! while it is built; the finished station's defence §G+10%§!."),
        "hl_ds_kyber_shipments": ("Kyber Crystal Shipments", "Kyber crystals for the superlaser, by the shipload.",
                                  "The finished station's firepower §G+10%§!."),
        "hl_ds_layered_deflectors": ("Layered Deflectors", "Shield generators in layers: no single hit brings them down.",
                                     "The finished station's defence §G+15%§!."),
        "hl_ds_turbolaser_emplacements": ("Turbolaser Emplacements", "Fifteen thousand turbolaser batteries along its surface.",
                                          "Civilian factories used §R+2§! while it is built; the finished station: anti-air level §G5§! in every sector, defence §G+5%§!."),
        "hl_ds_conscripted_labour": ("Conscripted Labour", "Prisoners and conscripts in the yards: cheap, fast and hated.",
                                     "While it is built: civilian factories used §G-5§!, special project speed §G+10%§!, stability §R-10%§!."),
        "hl_ds_engineering_corps": ("Imperial Engineering Corps", "The best engineers of the fleet, and their price.",
                                    "While it is built: civilian factories used §R+5§!, special project speed §G+15%§!. The finished station's firepower and defence §G+5%§!."),
        "hl_ds_hangar_complexes": ("Hangar Complexes", "Hangar bays for starfighter wings by the thousand.",
                                   "The §Yhangar decisions§! open; the finished station's §YSuperlaser Array§!: air base level §G10§!."),
        "hl_ds_hyperdrive_integration": ("Hyperdrive Integration", "The station hyperdrive installed: it can leave its orbit.",
                                         "The finished station can move between systems (later)."),
        "hl_ds_fully_operational": ("Fully Operational", "The station is complete. The construction decisions end.",
                                    "The §YDeath Star§! is finished: its sectors and hangars become ours and it can be entered.\\n"
                                    "§YProject Stardust§! ends; §YThe Ultimate Weapon§!: stability §G+10%§!, war support §G+15%§!, political power §G+0.5§!, "
                                    "command power gain §G+25%§!, navy experience gain §G+25%§!, capital ship attack and defence by the choices made.\\n"
                                    "The Imperial Guard raised during the construction and the fighter wings ordered arrive on it."),
    }
    for fid, (name, desc, tt) in fl.items():
        loc.extend([' %s:0 "%s"' % (fid, name), ' %s_desc:0 "%s"' % (fid, desc), ' %s_tt:0 "%s"' % (fid, tt)])

    # --- The construction decisions (from Project Stardust; locked once Fully Operational).
    open_ = ["has_country_flag = hl_ds_builder", "NOT = { has_country_flag = hl_ds_operational }"]
    hangars = ["has_completed_focus = hl_ds_hangar_complexes"]

    def decision(did, icon, cost, available, effect, name, desc, days_remove=0, modifier=None, repeat=0, visible=()):
        d = ["%s = {" % did, "\ticon = %s" % icon, "\tcost = %d" % cost, "\tvisible = { %s }" % " ".join(open_ + list(visible)),
             "\tavailable = { %s }" % " ".join(available), "\tfire_only_once = %s" % ("no" if repeat else "yes")]
        if repeat:
            d.append("\tdays_re_enable = %d" % repeat)
        if days_remove:
            d.append("\tdays_remove = %d" % days_remove)
        if modifier:
            d.append("\tmodifier = { %s }" % modifier)
        d += ["\tcomplete_effect = {"] + ["\t\t" + l for l in effect] + ["\t}", "\tai_will_do = { factor = 1 }", "}"]
        loc.extend([' %s:0 "%s"' % (did, name), ' %s_desc:0 "%s"' % (did, desc)])
        return block(d, 1)

    decisions = [
        decision("hl_ds_expedite", "generic_factory", 50, [], [], "Expedite Construction",
                 "More yards on the station, for a while: faster, and more expensive.", 90,
                 "civilian_factory_use = 5 special_project_speed_factor = 0.20", 30),
        decision("hl_ds_requisition", "generic_industry", 25, ["is_special_project_being_researched = sp:hl_ds_hypermatter_reactor"],
                 ["sp:hl_ds_hypermatter_reactor = { add_project_progress_ratio = 0.10 }"], "Requisition Materials",
                 "The reactor before everything else: the building programme waits.", 60, "production_speed_buildings_factor = -0.20", 60),
        decision("hl_ds_jedha", "generic_research", 75, ["is_special_project_being_researched = sp:hl_ds_superlaser"],
                 ["sp:hl_ds_superlaser = { add_project_progress_ratio = 0.15 }", "add_stability = -0.05"], "Jedha Kyber Mining",
                 "The holy city's kyber crystals, taken for the superlaser."),
        decision("hl_ds_crackdown", "generic_police_action", 50, [], ["set_country_flag = hl_ds_secured"], "Security Crackdown",
                 "Spies and saboteurs hunted on the station and in the yards.", 180, "stability_factor = -0.05 war_support_factor = 0.05"),
        decision("hl_ds_royal_guard", "generic_military", 75, ["has_manpower > 5000"],
                 ["add_manpower = -5000", "add_to_variable = { hl_ds_royal_guard = 1 }", "custom_effect_tooltip = hl_ds_guard_tt"],
                 "Royal Guard Detachment", "The Emperor's own guard, posted to the station's command decks."),
        decision("hl_ds_stormtroopers", "generic_military", 50, ["has_manpower > 20000", "check_variable = { hl_ds_storm < 3 }"],
                 ["add_manpower = -20000", "add_to_variable = { hl_ds_storm = 1 }", "custom_effect_tooltip = hl_ds_guard_tt"],
                 "Stormtrooper Legion", "A legion of stormtroopers for the station's garrison (up to three).", repeat=30),
        decision("hl_ds_troopers", "generic_military", 50, ["has_manpower > 15000", "check_variable = { hl_ds_troopers < 2 }"],
                 ["add_manpower = -15000", "add_to_variable = { hl_ds_troopers = 1 }", "custom_effect_tooltip = hl_ds_guard_tt"],
                 "Death Star Troopers", "The station's own troopers, trained for its corridors and its guns (up to two).", repeat=30),
        decision("hl_ds_tie_fighters", "generic_air", 40, ["check_variable = { hl_ds_fighters < 5 }"],
                 ["add_to_variable = { hl_ds_fighters = 1 }", "custom_effect_tooltip = hl_ds_fighters_tt"], "TIE Fighter Wings",
                 "Fifty TIE fighters for the hangars (up to five orders).", repeat=30, visible=hangars),
        decision("hl_ds_tie_interceptors", "generic_air", 50, [],
                 ["add_to_variable = { hl_ds_fighters = 1 }", "add_to_variable = { hl_ds_sortie = 0.10 }", "custom_effect_tooltip = hl_ds_interceptors_tt"],
                 "TIE Interceptor Squadrons", "Faster fighters, launched faster.", visible=hangars),
        decision("hl_ds_tie_bombers", "generic_air", 50, [],
                 ["add_to_variable = { hl_ds_fighters = 1 }", "add_to_variable = { hl_ds_firepower = 0.05 }", "custom_effect_tooltip = hl_ds_bombers_tt"],
                 "TIE Bomber Squadrons", "Bombers for the station's escorts to follow in.", visible=hangars),
        decision("hl_ds_lambda", "generic_air", 40, [], ["add_to_variable = { hl_ds_invasion = 2 }", "custom_effect_tooltip = hl_ds_lambda_tt"],
                 "Lambda Shuttle Fleet", "Shuttles to land the station's troops wherever it goes.", visible=hangars),
        decision("hl_ds_launch_tubes", "generic_air", 60, [], ["add_to_variable = { hl_ds_sortie = 0.15 }", "custom_effect_tooltip = hl_ds_launch_tubes_tt"],
                 "Launch Tubes", "Magnetic launch tubes: a whole wing in the void in seconds.", visible=hangars),
    ]
    # Test decisions (the planets test's "Space tests"): the projects done, the branch's next focus done.
    order = ["hl_ds_project_stardust", "hl_ds_precision_assembly", "hl_ds_kyber_shipments", "hl_ds_turbolaser_emplacements",
             "hl_ds_engineering_corps", "hl_ds_hangar_complexes", "hl_ds_hyperdrive_integration", "hl_ds_fully_operational"]
    nxt = []
    for n, f in enumerate(order):
        nxt.append("%s = { limit = { NOT = { has_completed_focus = %s } } complete_national_focus = %s }" % ("if" if n == 0 else "else_if", f, f))
    info["tests"].extend([
        ("hl_test_ds_projects", " ".join("complete_special_project = sp:%s" % p[0] for p in PROJECTS),
         "Test: the Death Star's projects done", "Completes the Superlaser, the Hypermatter Reactor and the Station Hyperdrive."),
        ("hl_test_ds_focus", " ".join(nxt), "Test: the next Death Star focus",
         "Completes the next focus of the Project Stardust branch (Precision Assembly, Kyber Crystal Shipments, Engineering Corps)."),
    ])
    write_text(os.path.join(out, "common", "decisions", "categories", "hl_death_star_categories.txt"),
               "hl_ds_decisions = {\n\ticon = generic_industry\n\tallowed = { always = yes }\n\tvisible = { %s }\n}\n" % " ".join(open_))
    write_text(os.path.join(out, "common", "decisions", "hl_death_star_decisions.txt"),
               "hl_ds_decisions = {\n%s\n}\n" % "\n\n".join(decisions))
    loc.extend([
        ' hl_ds_decisions:0 "Project Stardust"',
        ' hl_ds_decisions_desc:0 "The Death Star\'s construction. Everything decided here ends when it is §YFully Operational§!."',
        ' hl_ds_one_death_star_tt:0 "No one has begun a Death Star yet"',
        ' hl_ds_guard_tt:0 "A division of the §YImperial Guard§! arrives on the Death Star when it is §YFully Operational§!."',
        ' hl_ds_fighters_tt:0 "§G50§! fighters arrive when it is §YFully Operational§!."',
        ' hl_ds_interceptors_tt:0 "§G50§! fighters arrive when it is §YFully Operational§!; sortie efficiency §G+10%§! then."',
        ' hl_ds_bombers_tt:0 "§G50§! fighters arrive when it is §YFully Operational§!; capital ship attack §G+5%§! then."',
        ' hl_ds_lambda_tt:0 "Naval invasion capacity §G+2§! once it is §YFully Operational§!."',
        ' hl_ds_launch_tubes_tt:0 "Sortie efficiency §G+15%§! once it is §YFully Operational§!."',
    ])
