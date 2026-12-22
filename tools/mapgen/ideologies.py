"""Ideologies beyond vanilla's four: anarchy and theocracy (an imported map's forms of government).

Written only when a country has one: common/ideologies (the groups, each with two leader types), the icons
(interface/*.gfx: anarchy uses vanilla's anarchism picture; theocracy a picture drawn here from vanilla's
non-aligned badge) and localisation. Vanilla has an 'anarchism' leader type under non-aligned, so the
groups are named anarchy and theocracy."""
import os

from PIL import Image, ImageDraw

from . import dds

EXTRA = {
    "anarchy": {
        "name": "Anarchy", "noun": "Anarchy", "regime": "Stateless Communes",
        "desc": "No state above the people: communes, councils and free associations run their own affairs.",
        "types": {"council_anarchism": "Council Anarchism", "anarcho_collectivism": "Anarcho-Collectivism"},
        "colour": (40, 40, 40), "faction": "Free Communes",
        "icon": "gfx/interface/ideologies/anarchism.dds",
        "rules": "can_force_government = yes\n\t\t\tcan_puppet = no\n\t\t\tcan_send_volunteers = yes",
        "ai": "ai_neutral = yes",
    },
    "theocracy": {
        "name": "Theocracy", "noun": "Theocracy", "regime": "Clerical Regime",
        "desc": "The faith rules: priests and their councils hold the power of the state.",
        "types": {"clerical_rule": "Clerical Rule", "divine_mandate": "Divine Mandate"},
        "colour": (150, 110, 30), "faction": "Holy League",
        "icon": "gfx/interface/ideologies/mapgen_theocracy_group.dds",
        "rules": "can_force_government = yes\n\t\t\tcan_puppet = yes\n\t\t\tcan_send_volunteers = yes",
        "ai": "ai_neutral = yes",
    },
}


def theocracy_icon(game):
    """Vanilla's non-aligned badge with a golden sun on purple in place of its scales."""
    im = Image.open(os.path.join(game, "gfx", "interface", "ideologies", "neutrality_group.dds")).convert("RGBA")
    w, h = im.size
    d = ImageDraw.Draw(im)
    cx, cy = w / 2.0, h / 2.0 + 1
    rx, ry = w * 0.25, h * 0.29
    d.ellipse((cx - rx - 1, cy - ry - 1, cx + rx + 1, cy + ry + 1), fill=(150, 115, 45, 255))
    d.ellipse((cx - rx, cy - ry, cx + rx, cy + ry), fill=(70, 30, 95, 255))
    import math
    r0, r1 = w * 0.07, w * 0.19
    for k in range(12):
        a = k * math.pi / 6
        d.line((cx + math.cos(a) * r0, cy + math.sin(a) * r0, cx + math.cos(a) * r1, cy + math.sin(a) * r1),
               fill=(235, 195, 80, 255), width=2)
    d.ellipse((cx - r0 - 1, cy - r0 - 1, cx + r0 + 1, cy + r0 + 1), fill=(250, 215, 100, 255))
    return im


def write(out, game, used, write_text, write_bytes):
    """The files for the extra ideologies in `used`. Returns localisation lines (without the header)."""
    used = [i for i in EXTRA if i in used]
    if not used:
        return []
    groups, sprites, loc = [], [], []
    for i in used:
        e = EXTRA[i]
        types = "".join("\t\t\t%s = {\n\t\t\t}\n" % t for t in e["types"])
        groups.append(
            "\t%s = {\n\t\ttypes = {\n%s\t\t}\n\t\tdynamic_faction_names = {\n\t\t\t\"FACTION_NAME_%s_1\"\n\t\t}\n"
            "\t\tcolor = { %d %d %d }\n\t\twar_impact_on_world_tension = 0.5\n\t\tfaction_impact_on_world_tension = 0.3\n"
            "\t\trules = {\n\t\t\t%s\n\t\t}\n\t\tmodifiers = {\n\t\t\tgenerate_wargoal_tension = 0.5\n"
            "\t\t\tjoin_faction_tension = 0.5\n\t\t\tguarantee_tension = 0.4\n\t\t}\n\t\tfaction_modifiers = {\n\t\t}\n"
            "\t\t%s\n\t\tai_ideology_wanted_units_factor = 1.1\n\t}\n"
            % (i, types, i.upper(), e["colour"][0], e["colour"][1], e["colour"][2], e["rules"], e["ai"]))
        sprites.append("\tspriteType = {\n\t\tname = \"GFX_ideology_%s_group\"\n\t\ttexturefile = \"%s\"\n\t}\n"
                       % (i, e["icon"]))
        loc += [' %s_drift:0 "Daily %s Support"' % (i, e["name"]), ' %s_drift_tt:0 " $%s_drift$: $RIGHT|+=2$"' % (i, i)]
        loc += [' %s:0 "%s"' % (i, e["name"]), ' %s_noun:0 "%s"' % (i, e["noun"]),
                ' %s_desc:0 "%s"' % (i, e["regime"]), ' FACTION_NAME_%s_1:0 "%s"' % (i.upper(), e["faction"])]
        for t, name in e["types"].items():
            loc += [' %s:0 "%s"' % (t, name), ' %s_desc:0 "%s"' % (t, e["desc"])]
    write_text(os.path.join(out, "common", "ideologies", "mapgen_ideologies.txt"),
               "ideologies = {\n%s}\n" % "".join(groups))
    write_text(os.path.join(out, "interface", "mapgen_ideologies.gfx"), "spriteTypes = {\n%s}\n" % "".join(sprites))
    if "theocracy" in used:
        path = os.path.join(out, "gfx", "interface", "ideologies", "mapgen_theocracy_group.dds")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        dds.write(path, theocracy_icon(game), "BGRA")
    return loc
