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
    return re.sub(r"position\s*=\s*\{[^}]*\}", "position = { x = 0 y = %d }" % step, sec, count=1)


def officer_corps_gui(text):
    """The Officer Corps with Space Command below Navy Command, the sections below it (air, special
    forces) and the air spirits moved down a section (the column scrolls).

    The game places the vanilla sections itself (a spirit row's height, `spirit_row_offset`, added per
    section with the spirits DLC, and `no_taog_offset` without TAOG), so Space Command is a child of
    Navy Command and moves with it, one section and one spirit row below it (an empty spirit row's gap
    without the DLC)."""
    m = re.search(r'name\s*=\s*"spirit_row_offset"\s*position\s*=\s*\{\s*x\s*=\s*-?\d+\s*y\s*=\s*(-?\d+)', text)
    if not m:
        raise SpaceModError("no spirit_row_offset")
    step = SECTION_STEP + int(m.group(1))
    ns, ne = block_at(text, "navy_header")
    navy = text[ns:ne]
    close = navy.rstrip().rfind("}")
    navy = navy[:close] + "\n" + space_section(navy, step) + "\n\t\t" + navy[close:]
    navy = re.sub(r'(name\s*=\s*"navy_header"[^\n]*\n)', r'\1\t\t\tclipping = no # Space Command below it\n', navy, count=1)
    text = text[:ns] + navy + text[ne:]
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

    src = os.path.join(game, "interface", "countryofficercorpview.gui")
    write_text(os.path.join(out, "interface", "countryofficercorpview.gui"), officer_corps_gui(read_text(src)))

    write_text(os.path.join(out, "common", "doctrines", "folders", "hoi4_loader_space_doctrine_folder.txt"),
               "# The space doctrine (the Officer Corps' Space Command button opens it).\n"
               "space = {\n\tallowed = {\n\t\talways = yes\n\t}\n\tname = \"space_doctrine_folder\"\n\tledger = navy\n"
               "\tledger_gfx = GFX_space_doctrine_folder_icon\n\ttab_gfx = GFX_spacedoctrine_tab_large\n\tcolor_frame = 2\n"
               "\tsound = ui_doctrine_tab_naval\n}\n")
    loc.extend([
        ' OFFICER_CORP_SPACE_DOCTRINE:0 "Space Command"',
        ' space_doctrine_folder:0 "Space Doctrine"',
    ])
    write_space_stats(out, game, loc, write_text, write_bytes)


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


def write_space_stats(out, game, loc, write_text, write_bytes):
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
    # rows going down from there).
    write_text(os.path.join(out, "interface", "hoi4_loader_space_stats.gui"),
               "guiTypes = {\n\tcontainerWindowType = {\n\t\tname = \"space_stats_row\"\n"
               "\t\tposition = { x = 7 y = %d }\n\t\tsize = { width = %d height = %d }\n\t\tclipping = no\n\n%s\n\t}\n}\n"
               % (200 - 68, STATS_PER_ROW * STAT_SLOT[0], rows * STAT_SLOT[1], "\n".join(entries)))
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
