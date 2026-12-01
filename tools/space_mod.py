"""The space mod's own content for make_planets_map (NOTES.md U28): a Space Command section in the
Officer Corps (below Navy Command), purple, with the owner's logo, and a space doctrine folder its
button opens. Kept apart from the planet-making parts so it can be left out or removed. Needs Pillow
(the textures are recoloured from vanilla's).

Everything here is vanilla data: the Officer Corps .gui (the mod's copy), sprites, a doctrine folder
(common/doctrines/folders) and localisation. The .gui's own rule links a container named
`<folder>_doctrine_button` to the doctrine folder `<folder>`."""
import colorsys
import os
import re
import struct

try:
    from PIL import Image
except ImportError:  # the caller reports it
    Image = None

HERE = os.path.dirname(os.path.abspath(__file__))
LOGO = os.path.join(HERE, "assets", "space_ships_logo.png")
SECTION_STEP = 205  # the Officer Corps' sections are 205 apart (navy 209, air 414, special forces 619)


class SpaceModError(Exception):
    pass


def dds_rgba(img):
    """An uncompressed 32-bit DDS (A8R8G8B8) of a Pillow RGBA image."""
    img = img.convert("RGBA")
    w, h = img.size
    pf = struct.pack("<II4sIIIII", 32, 0x41, b"\0\0\0\0", 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    header = struct.pack("<IIIIIII", 124, 0x100F, h, w, w * 4, 0, 0) + b"\0" * 44 + pf + struct.pack("<IIIII", 0x1000, 0, 0, 0, 0)
    r, g, b, a = img.split()
    return b"DDS " + header + Image.merge("RGBA", (b, g, r, a)).tobytes()


def purple(img, hue=0.78, min_sat=0.22, sat_scale=1.15):
    """Vanilla's navy art recoloured purple: every pixel's hue set to `hue`, its saturation kept (at
    least `min_sat` where there is colour to show, so the grey marble turns faintly purple)."""
    img = img.convert("RGBA")
    px = img.load()
    w, h = img.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if not a:
                continue
            hh, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, b / 255.0)
            s = min(1.0, max(s * sat_scale, min_sat if v > 0.08 else s))
            r2, g2, b2 = colorsys.hsv_to_rgb(hue, s, v)
            px[x, y] = (int(r2 * 255 + 0.5), int(g2 * 255 + 0.5), int(b2 * 255 + 0.5), a)
    return img


def block_at(text, name):
    """(start, end) of the `xxxType = { ... }` block whose name is `name` (end past its brace)."""
    m = re.search(r'name\s*=\s*"?%s"?\s*(#[^\n]*)?\n' % re.escape(name), text)
    if not m:
        raise SpaceModError("no element %s" % name)
    start = text.rfind("{", 0, m.start())
    start = text.rfind("\n", 0, start) + 1
    depth, i = 0, text.index("{", start)
    while True:
        c = text[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return start, i + 1
        i += 1


def shift_y(block, dy):
    """The block's own position (its first `position = { x = .. y = .. }`) moved down by dy."""
    m = re.search(r"position\s*=\s*\{\s*x\s*=\s*(-?\d+%?)\s*y\s*=\s*(-?\d+)\s*\}", block)
    if not m:
        raise SpaceModError("a block without a position")
    return block[:m.start()] + "position = { x = %s y = %d }" % (m.group(1), int(m.group(2)) + dy) + block[m.end():]


def drop(block, name):
    s, e = block_at(block, name)
    return block[:s] + block[e:].lstrip("\n")


def space_section(navy, step):
    """The Space Command section from Navy Command's: its own names and sprites, no chief and no
    rosters yet (the space commander comes later), the doctrine button linked to the space folder."""
    sec = navy
    # The modifiers grid is the game's (filled for the vanilla sections only): our stats row replaces it.
    for name in ("navy_chief", "commander_roster_navy", "commander_roster_ship", "commander_roster_ship_badge",
                 "modifiers_grid"):
        sec = drop(sec, name)
    for a, b in (('"navy_header"', '"space_header"'), ("GFX_navy_tiled_marble_bg", "GFX_space_tiled_marble_bg"),
                 ("GFX_officer_corp_bg_banner_navy", "GFX_officer_corp_bg_banner_space"),
                 ('"icon_navy"', '"icon_space"'), ("GFX_officer_corp_chief_naval_icon", "GFX_officer_corp_chief_space_icon"),
                 ("OFFICER_CORP_NAVY_DOCTRINE", "OFFICER_CORP_SPACE_DOCTRINE"),
                 ('"naval_doctrine_button"', '"space_doctrine_button"'),
                 ("GFX_doctrines_officer_corps_button_naval", "GFX_doctrines_officer_corps_button_space"),
                 ("GFX_naval_doctrine_medium", "GFX_space_doctrine_medium")):
        if a not in sec:
            raise SpaceModError("Navy Command has no %s" % a)
        sec = sec.replace(a, b)
    # The logo (60 x 60) where the navy's icon (119 x 66) is: centred on it.
    s, e = block_at(sec, "icon_space")
    icon = re.sub(r"position\s*=\s*\{[^}]*\}", "position = { x=26 y=-4 }", sec[s:e], count=1)
    sec = sec[:s] + icon + sec[e:]
    # Taller by the spirits row, as the game makes vanilla's sections.
    sec = re.sub(r"size\s*=\s*\{\s*width\s*=\s*98%\s*height\s*=\s*200\s*\}",
                 "size = { width = 98%% height = %d }" % (200 + step - SECTION_STEP), sec, count=1)
    return re.sub(r"position\s*=\s*\{[^}]*\}", "position = { x = 0 y = %d }" % step, sec, count=1)


def spirit_row(text):
    """The height the game adds to each section for its spirits row (`spirit_row_offset`)."""
    m = re.search(r'name\s*=\s*"spirit_row_offset"\s*position\s*=\s*\{\s*x\s*=\s*-?\d+\s*y\s*=\s*(-?\d+)', text)
    if not m:
        raise SpaceModError("no spirit_row_offset")
    return int(m.group(1))


def officer_corps_gui(text):
    """The Officer Corps with Space Command below Navy Command, the sections below it (air, special
    forces) and the air spirits moved down a section (the column scrolls).

    The game places the vanilla sections itself (a spirit row's height, `spirit_row_offset`, added per
    section with the spirits DLC, and `no_taog_offset` without TAOG), so Space Command is a child of
    Navy Command and moves with it, one section and one spirit row below it (an empty spirit row's gap
    without the DLC)."""
    step = SECTION_STEP + spirit_row(text)
    ns, ne = block_at(text, "navy_header")
    navy = text[ns:ne]
    close = navy.rstrip().rfind("}")
    navy = navy[:close] + "\n" + space_section(navy, step) + "\n\t\t" + navy[close:]
    navy = re.sub(r'(name\s*=\s*"navy_header"[^\n]*\n)', r'\1\t\t\tclipping = no # Space Command below it\n', navy, count=1)
    text = text[:ns] + navy + text[ne:]
    # The spirit picker (a scripted GUI in the Officer Corps window) opens beside it, as vanilla's.
    text = re.sub(r'(name\s*=\s*"countryofficercorpview"[^\n]*\n)', r'\1\t\tclipping = no\n', text, count=1)
    for name in ("air_header", "special_forces_header", "air_spirits_view"):
        s, e = block_at(text, name)
        text = text[:s] + shift_y(text[s:e], step) + text[e:]
    return text  # the column (officer_core_view) scrolls in vanilla already


SPRITES = (  # name, vanilla texture, our texture, kind (sprite, cornered tile, frames)
    ("GFX_space_tiled_marble_bg", "gfx/interface/officer_corp/officer_corp_bg_navy.dds", "officer_corp_bg_space.dds", "cornered"),
    ("GFX_officer_corp_bg_banner_space", "gfx/interface/officer_corp/officer_corp_bg_banner_navy.dds", "officer_corp_bg_banner_space.dds", "sprite"),
    ("GFX_doctrines_officer_corps_button_space", "gfx/interface/officer_corp/doctrines_officer_corps_button_naval.dds",
     "doctrines_officer_corps_button_space.dds", "sprite"),
    ("GFX_space_doctrine_medium", "gfx/interface/officer_corp/naval_doctrine.dds", "space_doctrine.dds", "sprite"),
    ("GFX_space_doctrine_folder_icon", "gfx/interface/techtree/icons/naval_doctrine_folder_icon.dds", "space_doctrine_folder_icon.dds", "sprite"),
    ("GFX_spacedoctrine_tab_large", "gfx/interface/techtree/techtree_navaldoctrine_tab_large.dds", "techtree_spacedoctrine_tab_large.dds", "frames2"),
)


def write_space_officer_corps(out, game, loc, write_text, write_bytes, read_text):
    """Writes the Officer Corps .gui, its sprites and the space doctrine folder into the mod `out`."""
    if Image is None:
        raise SpaceModError("the Space Command needs Pillow (pip install pillow)")
    gfx_dir = "gfx/interface/hoi4_loader_space"
    lines = ["spriteTypes = {"]
    for name, src, dst, kind in SPRITES:
        img = purple(Image.open(os.path.join(game, src)))
        write_bytes(os.path.join(out, gfx_dir, dst), dds_rgba(img))
        path = "%s/%s" % (gfx_dir, dst)
        if kind == "cornered":
            w, h = img.size
            lines.append('\tcorneredTileSpriteType = {\n\t\tname = "%s"\n\t\tsize = { x=%d y=%d }\n\t\ttextureFile = "%s"\n'
                         '\t\tborderSize = { x=6 y=6 }\n\t\ttilingCenter = yes\n\t\teffectFile = "gfx/FX/buttonstate_nodowneffect.lua"\n\t}'
                         % (name, w - 11, h, path))
        else:
            frames = "\t\tnoOfFrames = 2\n" if kind == "frames2" else ""
            lines.append('\tspriteType = {\n\t\tname = "%s"\n\t\ttextureFile = "%s"\n%s\t}' % (name, path, frames))
    logo = Image.open(LOGO)
    write_bytes(os.path.join(out, gfx_dir, "officer_corp_chief_space_icon.dds"), dds_rgba(logo))
    lines.append('\tspriteType = {\n\t\tname = "GFX_officer_corp_chief_space_icon"\n\t\ttextureFile = "%s/officer_corp_chief_space_icon.dds"\n\t}' % gfx_dir)
    lines.append("}")
    write_text(os.path.join(out, "interface", "hoi4_loader_space_officer_corps.gfx"), "\n".join(lines) + "\n")

    gui = read_text(os.path.join(game, "interface", "countryofficercorpview.gui"))
    write_text(os.path.join(out, "interface", "countryofficercorpview.gui"), officer_corps_gui(gui))
    row = spirit_row(gui)

    write_text(os.path.join(out, "common", "doctrines", "folders", "hoi4_loader_space_doctrine_folder.txt"),
               "# The space doctrine (the Officer Corps' Space Command button opens it).\n"
               "space = {\n\tallowed = {\n\t\talways = yes\n\t}\n\tname = \"space_doctrine_folder\"\n\tledger = navy\n"
               "\tledger_gfx = GFX_space_doctrine_folder_icon\n\ttab_gfx = GFX_spacedoctrine_tab_large\n\tcolor_frame = 2\n"
               "\tsound = ui_doctrine_tab_naval\n}\n")
    loc.extend([
        ' OFFICER_CORP_SPACE_DOCTRINE:0 "Space Command"',
        ' space_doctrine_folder:0 "Space Doctrine"',
    ])
    write_space_stats(out, game, loc, write_text, write_bytes, row)
    write_space_spirits(out, game, loc, write_text, write_bytes)


# The Space Command's stats row: stats of every spaceship. Each is a modifier of its own
# (common/modifier_definitions) that the spirits and doctrines add next to the real effect on the space
# hulls (equipment_bonus / category_space_ships), so the row shows the country's total. The icons are
# placeholders (vanilla's, purple) until the owner's: each stat has its own sprite and texture.
# key, name, vanilla icon for the placeholder, good when (positive | negative)
STATS = (
    ("space_ship_speed_factor", "Space Ship Speed", "MODIFIER_ARMY_SPEED_FACTOR", "positive"),
    ("space_ship_attack_factor", "Space Ship Attack", "MODIFIER_SPECIAL_FORCES_ATTACK_FACTOR", "positive"),
    ("space_ship_hull_factor", "Space Ship Hull Strength", "MODIFIER_SPECIAL_FORCES_DEFENCE_FACTOR", "positive"),
    ("space_ship_armor_factor", "Space Ship Armor", "MODIFIER_STRATEGIC_BOMBER_DEFENCE_FACTOR", "positive"),
    ("space_ship_range_factor", "Space Ship Range", "MODIFIER_NAVAL_INVASION_PREP_DAYS", "positive"),
    ("space_ship_reliability_factor", "Space Ship Reliability", "MODIFIER_EXPERIENCE_LOSS_FACTOR", "positive"),
    ("space_ship_detection_factor", "Space Ship Detection", "MODIFIER_NAVAL_STRIKE_TARGETTING", "positive"),
    ("space_ship_fuel_use_factor", "Space Ship Fuel Use", "MODIFIER_NAVAL_SUPPLY_CONSUMPTION_FACTOR", "negative"),
)
STAT_SLOT = (71, 33)  # vanilla's officer corps modifiers grid: 7 a row, its entry (modifier_entry) drawn in it
STATS_PER_ROW = 7


def write_space_stats(out, game, loc, write_text, write_bytes, row):
    gfx_dir = "gfx/interface/hoi4_loader_space/stats"
    sprites, entries, defs = ["spriteTypes = {"], [], []
    rows = (len(STATS) + STATS_PER_ROW - 1) // STATS_PER_ROW
    for i, (key, name, icon, good) in enumerate(STATS):
        img = purple(Image.open(os.path.join(game, "gfx", "interface", "modifiers", icon + ".dds")))
        write_bytes(os.path.join(out, gfx_dir, key + ".dds"), dds_rgba(img))
        sprites.append('\tspriteType = {\n\t\tname = "GFX_%s"\n\t\ttextureFile = "%s/%s.dds"\n\t}' % (key, gfx_dir, key))
        x, y = (i % STATS_PER_ROW) * STAT_SLOT[0], (i // STATS_PER_ROW) * STAT_SLOT[1]
        entries.append(
            '\t\tcontainerWindowType = {\n\t\t\tname = "%(key)s_entry"\n\t\t\tposition = { x = %(x)d y = %(y)d }\n'
            '\t\t\tsize = { width = %(w)d height = %(h)d }\n\t\t\tclipping = no\n'
            '\t\t\tbuttonType = {\n\t\t\t\tname = "%(key)s_bg"\n\t\t\t\tposition = { x = 0 y = 1 }\n'
            '\t\t\t\tspriteType = "GFX_modifier_bg"\n\t\t\t\tpdx_tooltip = "%(key)s_stat_tt"\n\t\t\t}\n'
            '\t\t\ticonType = {\n\t\t\t\tname = "%(key)s_icon"\n\t\t\t\tposition = { x = 5 y = 5 }\n'
            '\t\t\t\tspriteType = "GFX_%(key)s"\n\t\t\t\talwaystransparent = yes\n\t\t\t}\n'
            '\t\t\tinstantTextboxType = {\n\t\t\t\tname = "%(key)s_value"\n\t\t\t\tposition = { x = 30 y = 9 }\n'
            '\t\t\t\tfont = "hoi_16mbs"\n\t\t\t\tmaxWidth = 39\n\t\t\t\tmaxHeight = 23\n\t\t\t\tformat = right\n'
            '\t\t\t\ttext = "%(key)s_stat_value"\n\t\t\t\talwaystransparent = yes\n\t\t\t}\n\t\t}'
            % dict(key=key, x=x, y=y, w=STAT_SLOT[0], h=STAT_SLOT[1]))
        defs.append("%s = {\n\tcolor_type = %s\n\tvalue_type = percentage\n\tprecision = 0\n\tcategory = naval\n}"
                    % (key, "good" if good == "positive" else "bad"))
        sign = "+%0" if good == "positive" else "-%0"
        loc.extend([
            ' %s:0 "%s"' % (key, name),
            ' %s_stat_value:0 "[?modifier@%s|%s]"' % (key, key, sign),
            ' %s_stat_tt:0 "§Y%s§!: [?modifier@%s|%s]\\nApplies to every spaceship (from the Space Command\'s spirits and the space doctrine)."'
            % (key, name, key, sign),
        ])
    sprites.append("}")
    write_text(os.path.join(out, "interface", "hoi4_loader_space_stats.gfx"), "\n".join(sprites) + "\n")
    # The row sits where vanilla's grid is in a section (x 7, y -68 from the bottom of the 200 high section,
    # rows going down from there), below the spirits row as the game moves vanilla's.
    write_text(os.path.join(out, "interface", "hoi4_loader_space_stats.gui"),
               "guiTypes = {\n\tcontainerWindowType = {\n\t\tname = \"space_stats_row\"\n"
               "\t\tposition = { x = 7 y = %d }\n\t\tsize = { width = %d height = %d }\n\t\tclipping = no\n\n%s\n\t}\n}\n"
               % (200 - 68 + row, STATS_PER_ROW * STAT_SLOT[0], rows * STAT_SLOT[1], "\n".join(entries)))
    write_text(os.path.join(out, "common", "modifier_definitions", "hoi4_loader_space_modifiers.txt"),
               "# The Space Command's stats (shown in its row; the spirits and doctrines add them).\n"
               + "\n\n".join(defs) + "\n")
    # The row reads the modifiers by name (a dynamic token): synchronised, as the game asks (no OOS).
    write_text(os.path.join(out, "common", "synchronized_dynamic_tokens", "hoi4_loader_space_tokens.txt"),
               "\n".join(key for key, _, _, _ in STATS) + "\n")
    write_text(os.path.join(out, "common", "scripted_guis", "hoi4_loader_space_stats.txt"),
               "scripted_gui = {\n\tspace_officer_corps_stats = {\n\t\tcontext_type = player_context\n"
               "\t\twindow_name = \"space_stats_row\"\n\t\tparent_window_name = \"space_header\"\n"
               "\t\tvisible = {\n\t\t\talways = yes\n\t\t}\n\t}\n}\n")


# The Space Command's spirits: three slots, one perk each, picked for command power as vanilla's are.
# The game shows a spirit slot only for its three types (army, navy, air), so the slots and the picker
# are scripted GUIs like vanilla's (its sprites and layout), the perks hidden ideas: their modifiers
# (the stats row) and equipment bonuses (the space hulls) apply as any idea's. Each perk has its own
# sprite and texture (a purple vanilla spirit icon until the owner's).
STAT_EFFECTS = {  # a stat's real effect: the space hulls' equipment stats it changes
    "speed": ("naval_speed",),
    "attack": ("lg_attack", "hg_attack", "torpedo_attack"),
    "hull": ("max_strength",),
    "armor": ("armor_value",),
    "range": ("naval_range",),
    "reliability": ("reliability",),
    "detection": ("surface_detection",),
    "fuel_use": ("fuel_consumption",),
}
SPACE_HULLS = ("space_hull_light", "space_hull_cruiser", "space_hull_heavy")
# slot, name, command power cost, its emblem (a frame of vanilla's officer_corp_spirit_icon_strip), perks:
# (perk, name, vanilla icon for the placeholder, {stat: value})
SPIRIT_SLOTS = (
    ("space_command_spirit", "Space Command", 50, 4, (
        ("deep_space_patrols", "Deep Space Patrols", "spirit_idea_aggressive_reconnaissance", {"speed": 0.10, "range": 0.15}),
        ("fleet_in_orbit", "Fleet in Orbit", "spirit_idea_fleet_in_being", {"hull": 0.10, "armor": 0.05}),
        ("decisive_engagement", "Decisive Engagement", "spirit_idea_big_gun_club", {"attack": 0.10, "fuel_use": 0.10}),
        ("silent_running", "Silent Running", "spirit_idea_signals_training", {"detection": 0.15, "fuel_use": -0.10}),
    )),
    ("space_academy_spirit", "Space Academy", 20, 1, (
        ("orbital_gunnery", "Orbital Gunnery", "spirit_idea_naval_wargames", {"attack": 0.05, "detection": 0.05}),
        ("reactor_engineering", "Reactor Engineering", "spirit_idea_naval_refit_yards", {"reliability": 0.10, "fuel_use": -0.05}),
        ("zero_g_drills", "Zero-G Drills", "spirit_idea_navy_academy_scholarships", {"hull": 0.05, "reliability": 0.05}),
        ("navigator_corps", "Navigator Corps", "spirit_idea_navy_best_of_the_best", {"range": 0.10, "speed": 0.05}),
    )),
    ("space_fleet_spirit", "Space Fleet", 35, 13, (
        ("line_of_battle", "Line of Battle", "spirit_idea_naval_reform", {"attack": 0.05, "armor": 0.10}),
        ("hyperlane_raiders", "Hyperlane Raiders", "spirit_idea_convoy_warfare", {"speed": 0.10, "hull": -0.05}),
        ("picket_screens", "Picket Screens", "spirit_idea_more_defense", {"detection": 0.10, "armor": 0.05}),
        ("long_haul_logistics", "Long Haul Logistics", "spirit_idea_navy_political_officers", {"fuel_use": -0.10, "range": 0.10}),
    )),
)
SLOT_VAR = "space_spirit_slot"  # the slot whose picker is open (1..3, 0 none)
SLOT_X, SLOT_Y, SLOT_STEP = 101, 168, 185  # the plaques' centres (unscaled, scale 0.9), where vanilla's are


def stat_key(stat):
    return "space_ship_%s_factor" % stat


def stat_good(stat, value):
    return (value < 0) if stat == "fuel_use" else (value > 0)


def perk_effects(effects, short=False):
    """The perk's effect lines (the stats row's names, or without "Space Ship" on a picker card; green
    when good)."""
    names = {key: name for key, name, _, _ in STATS}
    return "\\n".join("%s: §%s%+d%%§!" % (names[stat_key(s)].replace("Space Ship ", "") if short else names[stat_key(s)],
                                         "G" if stat_good(s, v) else "R", round(v * 100))
                      for s, v in effects.items())


def defined_text(name, cases, default):
    """A scripted localisation: the first case (trigger, loc key) whose trigger holds, else `default`."""
    return "defined_text = {\n\tname = %s\n%s\n\ttext = {\n\t\tlocalization_key = %s\n\t}\n}" % (
        name, "\n".join("\ttext = {\n\t\ttrigger = { %s }\n\t\tlocalization_key = %s\n\t}" % c for c in cases), default)


def slot_open(n):
    return "check_variable = { %s = %d }" % (SLOT_VAR, n)


def write_space_spirits(out, game, loc, write_text, write_bytes):
    gfx_dir = "gfx/interface/hoi4_loader_space/spirits"
    sprites, ideas, sloc, row = ["spriteTypes = {"], [], [], []
    row_effects, row_triggers, win_effects, win_triggers = [], [], [], []
    cards = max(len(s[4]) for s in SPIRIT_SLOTS)
    for n, (slot, slot_name, cost, emblem, perks) in enumerate(SPIRIT_SLOTS, 1):
        cx = SLOT_X + (n - 1) * SLOT_STEP
        ids = ["space_spirit_" + p for p, _, _, _ in perks]
        has_any = "OR = { %s }" % " ".join("has_idea = %s" % i for i in ids)
        # The slot in the section: the plaque (opens the picker; vanilla's pressed plaque while it is
        # open), the emblem while empty, the perk's icon.
        for button, sprite in (("button", "GFX_officer_corp_spirit_bg_enabled"), ("button_open", "GFX_officer_corp_spirit_bg_clicked")):
            row.append('\t\tbuttonType = {\n\t\t\tname = "%s_%s"\n\t\t\tposition = { x = %d y = %d }\n'
                       '\t\t\tspriteType = "%s"\n\t\t\tcenterposition = yes\n\t\t\tpdx_tooltip = "%s_slot_tt"\n\t\t}'
                       % (slot, button, cx, SLOT_Y, sprite, slot))
        row.append(
            '\t\ticonType = {\n\t\t\tname = "%(s)s_emblem"\n\t\t\tposition = { x = %(ex)d y = %(ey)d }\n'
            '\t\t\tspriteType = "GFX_officer_corp_spirit_icon_strip"\n\t\t\tframe = %(f)d\n\t\t\tscale = 0.8\n'
            '\t\t\tcenterposition = yes\n\t\t\talwaystransparent = yes\n\t\t}\n'
            '\t\ticonType = {\n\t\t\tname = "%(s)s_icon"\n\t\t\tposition = { x = %(x)d y = %(iy)d }\n'
            '\t\t\tspriteType = "GFX_idea_%(first)s"\n\t\t\tcenterposition = yes\n\t\t\talwaystransparent = yes\n\t\t}'
            % dict(s=slot, x=cx, ex=cx + 2, ey=SLOT_Y - 10, f=emblem, iy=SLOT_Y + 2, first=ids[0]))
        # Clicking it opens its picker (another slot's picker closes: one picker at a time), again closes it.
        row_effects.append("\t\t\t%s_button_click = {\n\t\t\t\tset_variable = { %s = %d }\n"
                           "\t\t\t\tset_variable = { space_spirit_emblem = %d }\n\t\t\t}\n"
                           "\t\t\t%s_button_open_click = {\n\t\t\t\tset_variable = { %s = 0 }\n\t\t\t}"
                           % (slot, SLOT_VAR, n, emblem, slot, SLOT_VAR))
        row_triggers.append("\t\t\t%s_button_visible = {\n\t\t\t\tNOT = { %s }\n\t\t\t}\n"
                            "\t\t\t%s_button_open_visible = {\n\t\t\t\t%s\n\t\t\t}\n"
                            "\t\t\t%s_emblem_visible = {\n\t\t\t\tNOT = { %s }\n\t\t\t}\n\t\t\t%s_icon_visible = {\n\t\t\t\t%s\n\t\t\t}"
                            % (slot, slot_open(n), slot, slot_open(n), slot, has_any, slot, has_any))
        sloc.append(defined_text(slot + "_icon", [("has_idea = %s" % i, i + "_gfx") for i in ids], ids[0] + "_gfx"))
        sloc.append(defined_text(slot + "_slot_tooltip", [("has_idea = %s" % i, i + "_slot_tt") for i in ids], slot + "_slot_empty_tt"))
        loc.extend([
            ' %s_slot_tt:0 "[%s_slot_tooltip]"' % (slot, slot),
            ' %s_slot_empty_tt:0 "§YSpirit of the %s§!\\nNo spirit chosen.\\n\\nClick to pick one (£command_power §Y%d§!)."' % (slot, slot_name, cost),
            ' %s_window_title:0 "Spirit of the %s"' % (slot, slot_name),
            ' %s_window_sub:0 "Select §YSpirit of the %s§!"' % (slot, slot_name),
            ' %s_cost:0 "£command_power %d"' % (slot, cost),
            ' %s_cost_short:0 "£command_power §R%d§!"' % (slot, cost),
        ])
        for perk, perk_name, icon, eff in perks:
            idea = "space_spirit_" + perk
            img = purple(Image.open(os.path.join(game, "gfx", "interface", "officer_corp", "spirits", icon + ".dds")))
            write_bytes(os.path.join(out, gfx_dir, perk + ".dds"), dds_rgba(img))
            sprites.append('\tspriteType = {\n\t\tname = "GFX_idea_%s"\n\t\ttextureFile = "%s/%s.dds"\n\t}' % (idea, gfx_dir, perk))
            bonus = "\n".join("\t\t\t\t%s = {\n%s\n\t\t\t\t}" % (h, "\n".join(
                "\t\t\t\t\t%s = %s" % (e, v) for s, v in eff.items() for e in STAT_EFFECTS[s])) for h in SPACE_HULLS)
            ideas.append("\t\t%s = {\n\t\t\tpicture = %s\n\t\t\tmodifier = {\n%s\n\t\t\t}\n\t\t\tequipment_bonus = {\n%s\n\t\t\t}\n\t\t}"
                         % (idea, idea, "\n".join("\t\t\t\t%s = %s" % (stat_key(s), v) for s, v in eff.items()), bonus))
            fx = perk_effects(eff)
            head = "§Y%s§!\\n%s\\n\\n" % (perk_name, fx)
            loc.extend([
                ' %s:0 "%s"' % (idea, perk_name),
                ' %s_gfx:0 "GFX_idea_%s"' % (idea, idea),
                ' %s_slot_tt:0 "§YSpirit of the %s: %s§!\\n%s\\n\\nClick to change it (£command_power §Y%d§!)."'
                % (idea, slot_name, perk_name, fx, cost),
                ' %s_pick_tt:0 "%sCosts £command_power §Y%d§!; replaces the current Spirit of the %s."' % (idea, head, cost, slot_name),
                ' %s_pick_short_tt:0 "%sCosts £command_power §R%d§!: §Rnot enough command power§!."' % (idea, head, cost),
                ' %s_current_tt:0 "%s§GThe current Spirit of the %s.§!"' % (idea, head, slot_name),
            ])
    # The picker: vanilla's spirit_window (where it opens, its banner, emblem, title and subtitle, the framed
    # list, cards of 231 x 74 two a row with the name and the cost; the effects in the tooltip). A child of
    # the Officer Corps window, so it closes with it. Its cards follow the open slot (scripted localisation,
    # properties): a visibility trigger does not hide a container, only buttons, icons and texts.
    slots = list(enumerate(SPIRIT_SLOTS, 1))
    for key in ("window_title", "window_sub"):
        sloc.append(defined_text("space_spirit_" + key, [(slot_open(n), s[0] + "_" + key) for n, s in slots], "space_spirit_none"))
    # The cost, red while the country cannot pay it.
    sloc.append(defined_text("space_spirit_cost", [("%s command_power > %s" % (slot_open(n), s[2] - 0.01), s[0] + "_cost")
                                                    for n, s in slots] + [(slot_open(n), s[0] + "_cost_short") for n, s in slots],
                             "space_spirit_none"))
    window = []
    for j in range(cards):
        card = "space_spirit_card_%d" % j
        x, y = 7 + (j % 2) * 231, 117 + (j // 2) * 74
        at = [(n, s, "space_spirit_" + s[4][j][0]) for n, s in slots if j < len(s[4])]
        for part, suffix in (("name", ""), ("gfx", "_gfx")):
            sloc.append(defined_text("%s_%s" % (card, part), [(slot_open(n), i + suffix) for n, s, i in at], "space_spirit_none"))
        sloc.append(defined_text(card + "_tooltip",
                                 [("%s has_idea = %s" % (slot_open(n), i), i + "_current_tt") for n, s, i in at]
                                 + [("%s command_power > %s" % (slot_open(n), s[2] - 0.01), i + "_pick_tt") for n, s, i in at]
                                 + [(slot_open(n), i + "_pick_short_tt") for n, s, i in at], "space_spirit_none"))
        # The card's background: vanilla's strip, frame 1, and frame 2 (lit edges) for the current spirit.
        for button, frame in (("pick", 1), ("chosen", 2)):
            window.append('\t\tbuttonType = {\n\t\t\tname = "%s_%s"\n\t\t\tposition = { x = %d y = %d }\n'
                          '\t\t\tspriteType = "GFX_spirit_entry_bg_strip"\n\t\t\tframe = %d\n\t\t\tpdx_tooltip = "%s_tt"\n\t\t}'
                          % (card, button, x, y, frame, card))
        window.append(
            '\t\ticonType = {\n\t\t\tname = "%(c)s_picture"\n\t\t\tposition = { x = %(px)d y = %(py)d }\n'
            '\t\t\tspriteType = "GFX_idea_space_spirit_%(first)s"\n\t\t\tcenterposition = yes\n\t\t\talwaystransparent = yes\n\t\t}\n'
            '\t\tinstantTextboxType = {\n\t\t\tname = "%(c)s_name"\n\t\t\tposition = { x = %(tx)d y = %(ny)d }\n'
            '\t\t\tfont = "hoi_18mbs"\n\t\t\ttext = "%(c)s_name_text"\n\t\t\tfixedsize = yes\n\t\t\tmaxWidth = 120\n'
            '\t\t\tmaxHeight = 40\n\t\t\tformat = left\n\t\t\talwaystransparent = yes\n\t\t}\n'
            '\t\tinstantTextboxType = {\n\t\t\tname = "%(c)s_cost"\n\t\t\tposition = { x = %(cx)d y = %(cy)d }\n'
            '\t\t\tfont = "hoi_16mbs"\n\t\t\ttext = "space_spirit_cost_text"\n\t\t\tmaxWidth = 142\n\t\t\tmaxHeight = 10\n'
            '\t\t\tformat = right\n\t\t\talwaystransparent = yes\n\t\t}'
            % dict(c=card, first=SPIRIT_SLOTS[0][4][0][0], px=x + 42, py=y + 38, tx=x + 76, ny=y + 10, cx=x + 80, cy=y + 47))
        loc.extend([' %s_name_text:0 "[%s_name]"' % (card, card), ' %s_tt:0 "[%s_tooltip]"' % (card, card)])
        # Picking: pay, drop the slot's other perk, take this one, close the picker.
        branches = []
        for n, s, idea in at:
            others = " ".join("if = { limit = { has_idea = %s } remove_ideas = %s }" % (o, o)
                              for o in ("space_spirit_" + p[0] for p in s[4]) if o != idea)
            branches.append("\t\t\t\tif = {\n\t\t\t\t\tlimit = { %s NOT = { has_idea = %s } command_power > %s }\n"
                            "\t\t\t\t\tadd_command_power = -%d\n\t\t\t\t\t%s\n\t\t\t\t\tadd_ideas = %s\n"
                            "\t\t\t\t\tset_variable = { %s = 0 }\n\t\t\t\t}"
                            % (slot_open(n), idea, s[2] - 0.01, s[2], others, idea, SLOT_VAR))
        win_effects.append("\t\t\t%s_pick_click = {\n%s\n\t\t\t}" % (card, "\n".join(branches)))
        chosen = "OR = { %s }" % " ".join("AND = { %s has_idea = %s }" % (slot_open(n), i) for n, s, i in at)
        opened = "OR = { %s }" % " ".join(slot_open(n) for n, s, i in at)
        win_triggers.append(
            "\t\t\t%(c)s_pick_click_enabled = {\n\t\t\t\tOR = { %(ok)s }\n\t\t\t}\n"
            "\t\t\t%(c)s_pick_visible = {\n\t\t\t\t%(open)s\n\t\t\t\tNOT = { %(ch)s }\n\t\t\t}\n"
            "\t\t\t%(c)s_chosen_visible = {\n\t\t\t\t%(ch)s\n\t\t\t}\n"
            "\t\t\t%(c)s_picture_visible = {\n\t\t\t\t%(open)s\n\t\t\t}\n"
            "\t\t\t%(c)s_cost_visible = {\n\t\t\t\t%(open)s\n\t\t\t\tNOT = { %(ch)s }\n\t\t\t}"
            % dict(c=card, ch=chosen, open=opened,
                   ok=" ".join("AND = { %s NOT = { has_idea = %s } command_power > %s }" % (slot_open(n), i, s[2] - 0.01)
                               for n, s, i in at)))
    loc.extend([' space_spirit_none:0 ""',
                ' space_spirit_window_title_text:0 "[space_spirit_window_title]"',
                ' space_spirit_window_sub_text:0 "[space_spirit_window_sub]"',
                ' space_spirit_cost_text:0 "[space_spirit_cost]"'])
    sprites.append("}")
    write_text(os.path.join(out, "interface", "hoi4_loader_space_spirits.gfx"), "\n".join(sprites) + "\n")
    write_text(os.path.join(out, "common", "ideas", "hoi4_loader_space_spirits.txt"),
               "# The Space Command's spirits (picked in its slots, scripted GUIs): hidden ideas.\n"
               "ideas = {\n\thidden_ideas = {\n%s\n\t}\n}\n" % "\n\n".join(ideas))
    write_text(os.path.join(out, "common", "scripted_localisation", "hoi4_loader_space_spirits.txt"), "\n\n".join(sloc) + "\n")
    list_h = (cards + 1) // 2 * 74 + 9 + 12  # vanilla's list: cards from 9 below its top, a 12 margin under them
    write_text(os.path.join(out, "interface", "hoi4_loader_space_spirits.gui"),
               "guiTypes = {\n\tcontainerWindowType = {\n\t\tname = \"space_spirits_row\"\n\t\tposition = { x = 0 y = 0 }\n"
               "\t\tsize = { width = 600 height = 260 }\n\t\tscale = 0.9\n\t\tclipping = no\n\n%s\n\t}\n\n"
               # Where vanilla's spirit_window opens (screen 545, 83), in the Officer Corps window (-6, 78).
               "\tcontainerWindowType = {\n\t\tname = \"space_spirit_window\"\n\t\tposition = { x = 551 y = 5 }\n"
               "\t\tsize = { width = 500 height = %d }\n\t\tmoveable = yes\n\t\tshow_sound = open_sub_window\n"
               "\t\tbackground = {\n\t\t\tname = \"Background\"\n\t\t\tquadTextureSprite = \"GFX_tiled_plain_bg\"\n\t\t}\n"
               "\t\tbuttonType = {\n\t\t\tname = \"space_spirit_window_banner\"\n\t\t\tposition = { x = -265 y = 50 }\n"
               "\t\t\tsize = { x = 508 y = 66 }\n\t\t\tquadTextureSprite = \"GFX_spirit_banner_decoration_navy\"\n"
               "\t\t\tformat = center\n\t\t\torientation = \"center_up\"\n\t\t\talwaystransparent = yes\n\t\t}\n"
               "\t\ticonType = {\n\t\t\tname = \"space_spirit_window_emblem\"\n\t\t\tposition = { x = -49 y = 32 }\n"
               "\t\t\tspriteType = \"GFX_officer_corp_spirit_icon_strip\"\n\t\t\tscale = 0.75\n"
               "\t\t\torientation = \"center_up\"\n\t\t\talwaystransparent = yes\n\t\t}\n"
               "\t\tinstantTextboxType = {\n\t\t\tname = \"space_spirit_window_title\"\n\t\t\tposition = { x = -308 y = 2 }\n"
               "\t\t\tfont = \"hoi_24header\"\n\t\t\ttext = \"space_spirit_window_title_text\"\n\t\t\tmaxWidth = 600\n"
               "\t\t\tformat = center\n\t\t\torientation = \"center_up\"\n\t\t\talwaystransparent = yes\n\t\t}\n"
               "\t\tinstantTextboxType = {\n\t\t\tname = \"space_spirit_window_sub\"\n\t\t\tposition = { x = -308 y = 24 }\n"
               "\t\t\tfont = \"hoi_18b\"\n\t\t\ttext = \"space_spirit_window_sub_text\"\n\t\t\tmaxWidth = 600\n"
               "\t\t\tformat = center\n\t\t\torientation = \"center_up\"\n\t\t\talwaystransparent = yes\n\t\t}\n"
               "\t\tcontainerWindowType = {\n\t\t\tname = \"space_spirit_window_list\"\n\t\t\tposition = { x = 0 y = 108 }\n"
               "\t\t\tsize = { width = 100%% height = %d }\n"
               "\t\t\tbackground = {\n\t\t\t\tname = \"Background\"\n\t\t\t\tquadTextureSprite = \"GFX_tiled_window2_1b_border\"\n\t\t\t}\n"
               "\t\t\tbackground = {\n\t\t\t\tname = \"Background\"\n\t\t\t\tquadTextureSprite = \"GFX_tiled_generic_overlay_bg1_small\"\n"
               "\t\t\t\tposition = { x = -1 y = 0 }\n\t\t\t}\n\t\t}\n"
               "\t\tbuttonType = {\n\t\t\tname = \"space_spirit_window_close\"\n\t\t\tposition = { x = -42 y = 5 }\n"
               "\t\t\tquadTextureSprite = \"GFX_closebutton\"\n\t\t\tbuttonFont = \"Main_14_black\"\n\t\t\tshortcut = \"ESCAPE\"\n"
               "\t\t\tOrientation = \"UPPER_RIGHT\"\n\t\t\tclicksound = click_close\n\t\t\tpdx_tooltip = \"CLOSE\"\n\t\t}\n\n%s\n\t}\n}\n"
               % ("\n".join(row), 108 + list_h + 10, list_h, "\n".join(window)))
    write_text(os.path.join(out, "common", "scripted_guis", "hoi4_loader_space_spirits.txt"),
               "scripted_gui = {\n"
               "\tspace_officer_corps_spirits = {\n\t\tcontext_type = player_context\n\t\twindow_name = \"space_spirits_row\"\n"
               "\t\tparent_window_name = \"space_header\"\n\t\tvisible = {\n\t\t\talways = yes\n\t\t}\n"
               "\t\teffects = {\n%s\n\t\t}\n\t\ttriggers = {\n%s\n\t\t}\n\t\tproperties = {\n%s\n\t\t}\n\t}\n\n"
               "\tspace_officer_corps_spirit_window = {\n\t\tcontext_type = player_context\n\t\twindow_name = \"space_spirit_window\"\n"
               "\t\tparent_window_name = \"countryofficercorpview\"\n"
               "\t\tvisible = {\n\t\t\tcheck_variable = { %s > 0 }\n\t\t}\n"
               "\t\teffects = {\n\t\t\tspace_spirit_window_close_click = {\n\t\t\t\tset_variable = { %s = 0 }\n\t\t\t}\n%s\n\t\t}\n"
               "\t\ttriggers = {\n%s\n\t\t}\n\t\tproperties = {\n%s\n\t\t}\n\t}\n}\n"
               % ("\n".join(row_effects), "\n".join(row_triggers),
                  "\n".join("\t\t\t%s_icon = {\n\t\t\t\timage = \"[%s_icon]\"\n\t\t\t}" % (s[0], s[0]) for s in SPIRIT_SLOTS),
                  SLOT_VAR, SLOT_VAR, "\n".join(win_effects), "\n".join(win_triggers),
                  "\t\t\tspace_spirit_window_emblem = {\n\t\t\t\tframe = space_spirit_emblem\n\t\t\t}\n"
                  + "\n".join("\t\t\tspace_spirit_card_%d_picture = {\n\t\t\t\timage = \"[space_spirit_card_%d_gfx]\"\n\t\t\t}" % (j, j)
                              for j in range(cards))))
