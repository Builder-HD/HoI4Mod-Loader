"""Province neighbours read from the full-size bitmap (border pixels only, found at C speed)."""
import re

NONZERO = re.compile(rb"[^\x00]")


def scan(img, ids, progress=None):
    """Neighbouring provinces in an RGB image (ids: RGB bytes -> province id).

    Returns {(a, b): [shared edge pixels, (x, y) of a pixel of a, (x, y) of a pixel of b]} with a < b,
    and the set of pairs that only meet across the east-west seam (x = 0 and x = width - 1)."""
    w, h = img.size
    data = img.tobytes()
    stride = w * 3
    pairs = {}

    def add(ca, cb, xa, ya, xb, yb):
        a, b = ids[ca], ids[cb]
        if a > b:
            a, b, xa, ya, xb, yb = b, a, xb, yb, xa, ya
        e = pairs.get((a, b))
        if e is None:
            pairs[(a, b)] = [1, (xa, ya), (xb, yb)]
        else:
            e[0] += 1

    prev = None
    for y in range(h):
        row = data[y * stride:(y + 1) * stride]
        x_or = (int.from_bytes(row[:-3], "big") ^ int.from_bytes(row[3:], "big")).to_bytes(stride - 3, "big")
        last = -1
        for m in NONZERO.finditer(x_or):
            p = m.start() // 3
            if p != last:
                last = p
                add(row[3 * p:3 * p + 3], row[3 * p + 3:3 * p + 6], p, y, p + 1, y)
        if prev is not None:
            x_or = (int.from_bytes(prev, "big") ^ int.from_bytes(row, "big")).to_bytes(stride, "big")
            last = -1
            for m in NONZERO.finditer(x_or):
                p = m.start() // 3
                if p != last:
                    last = p
                    add(prev[3 * p:3 * p + 3], row[3 * p:3 * p + 3], p, y - 1, p, y)
        prev = row
        if progress and y % 512 == 0:
            progress("neighbours: row %d of %d" % (y, h))
    seam = set()
    for y in range(h):
        row = data[y * stride:(y + 1) * stride]
        ca, cb = row[:3], row[-3:]
        if ca != cb:
            a, b = ids[ca], ids[cb]
            key = (min(a, b), max(a, b))
            if key not in pairs:
                seam.add(key)
                pairs[key] = [0, (0, y) if a < b else (w - 1, y), (w - 1, y) if a < b else (0, y)]
            pairs[key][0] += 1
    return pairs, seam


def _diffs(a, b):
    """Pixel positions where two equally long RGB byte strings differ."""
    x_or = (int.from_bytes(a, "big") ^ int.from_bytes(b, "big")).to_bytes(len(a), "big")
    out, last = set(), -1
    for m in NONZERO.finditer(x_or):
        p = m.start() // 3
        if p != last:
            last = p
            out.add(p)
    return out


def corner_blocks(img):
    """The 2x2 blocks [[a, b], [c, e]] whose four sides all differ (contacts at a corner only), as
    [(x, y, a, b, c, e)] with (x, y) the top left pixel and the colours as RGB bytes (the seam included)."""
    w, h = img.size
    stride = w * 3
    data = img.tobytes()
    out = []
    for y in range(h - 1):
        top = data[y * stride:(y + 1) * stride]
        bot = data[(y + 1) * stride:(y + 2) * stride]
        top2, bot2 = top + top[:3], bot + bot[:3]
        vert = _diffs(top, bot)
        cand = _diffs(top2[:-3], top2[3:]) & _diffs(bot2[:-3], bot2[3:]) & vert & {(p - 1) % w for p in vert}
        for p in sorted(cand):
            q = (p + 1) % w
            out.append((p, y, top[3 * p:3 * p + 3], top[3 * q:3 * q + 3], bot[3 * p:3 * p + 3], bot[3 * q:3 * q + 3]))
    return out


def fix_corners(img, ids, kind, counts, progress=None):
    """Removes contacts at a pixel corner only: 2x2 blocks [[a, b], [c, e]] whose four sides all differ.

    HoI4 counts a corner as contact (a land province touching the sea only at a corner is coastal to
    the game, which then finds no port sea province for it and crashes when a game starts; NOTES.md
    Part W). One pixel of the block takes the province of a side neighbour in the block, preferring one
    of the same kind (land / sea / lake, kind: province id -> kind) and never taking a province's last
    pixels (counts: pixels per province id, updated). Repeats until no such block is left (the seam
    included). Returns the changed pixels as [(x, y, province id)]."""
    w, h = img.size
    stride = w * 3
    data = bytearray(img.tobytes())
    changed = []
    tries = {}   # block -> times fixed: a block that comes back takes its next option (two fixes can undo each other)
    for _ in range(40):
        fixed = 0
        for y in range(h - 1):
            top = bytes(data[y * stride:(y + 1) * stride])
            bot = bytes(data[(y + 1) * stride:(y + 2) * stride])
            top2, bot2 = top + top[:3], bot + bot[:3]  # the seam: x = w - 1 beside x = 0
            vert = _diffs(top, bot)
            cand = _diffs(top2[:-3], top2[3:]) & _diffs(bot2[:-3], bot2[3:]) & vert & {(p - 1) % w for p in vert}
            for p in sorted(cand):
                q = (p + 1) % w
                at = {"a": (p, y), "b": (q, y), "c": (p, y + 1), "e": (q, y + 1)}
                col = {k: bytes(data[(yy * w + xx) * 3:(yy * w + xx) * 3 + 3]) for k, (xx, yy) in at.items()}
                if col["a"] == col["b"] or col["a"] == col["c"] or col["e"] == col["b"] or col["e"] == col["c"]:
                    continue  # an earlier fix in this row pass already joined it
                options = []
                for k, srcs in (("c", "ae"), ("b", "ae"), ("a", "bc"), ("e", "bc")):
                    old = ids[col[k]]
                    if counts[old] <= 4:
                        continue
                    for s in srcs:
                        new = ids[col[s]]
                        options.append(((kind[new] == kind[old], counts[old]), k, s))
                if not options:
                    continue
                options.sort(key=lambda o: o[0], reverse=True)
                n_tried = tries.get((p, y), 0)
                tries[(p, y)] = n_tried + 1
                _, k, s = options[n_tried % len(options)]
                xx, yy = at[k]
                o = (yy * w + xx) * 3
                counts[ids[col[k]]] -= 1
                counts[ids[col[s]]] += 1
                data[o:o + 3] = col[s]
                changed.append((xx, yy, ids[col[s]]))
                fixed += 1
        if progress:
            progress("corner contacts: %d fixed" % fixed)
        if not fixed:
            break
    else:
        raise RuntimeError("corner contacts left after 40 passes")
    img.frombytes(bytes(data))
    return changed


def neighbours(pairs, n):
    near = [set() for _ in range(n + 1)]
    for a, b in pairs:
        near[a].add(b)
        near[b].add(a)
    return near


def pixel_counts(img, colours):
    """Pixels per province id (colours: id -> (r, g, b))."""
    back = {c: i for i, c in enumerate(colours) if c is not None}
    counts = [0] * len(colours)
    unknown = 0
    for n, c in img.getcolors(1 << 24):
        i = back.get(c)
        if i is None:
            unknown += n
        else:
            counts[i] = n
    return counts, unknown
