"""Made-up names from syllables, in a few sound "cultures" (one per country)."""

CULTURES = [
    {"on": "b br d dr g gr k kr l m n r s st t tr v z".split(), "v": "a e i o u a e".split(),
     "end": "ia ia land ar en or is um a".split()},
    {"on": "h k l m n p r s t v y".split(), "v": "a i o u e ai ei ou".split(),
     "end": "a o an en ia u i".split()},
    {"on": "b c d f g l m n p r s t v".split(), "v": "a e i o u ia io".split(),
     "end": "ia ana ino esa ora ica".split()},
    {"on": "dh gh kh j q sh z b d f h k m n r s t".split(), "v": "a i u a aa".split(),
     "end": "ar ad an istan ia iyya".split()},
    {"on": "b d g k l m n p r s t v z sk sv kr gr".split(), "v": "a e i o u y".split(),
     "end": "ov ava ia ny ensk ograd".split()},
    {"on": "b d f g h k l m n r s t w th".split(), "v": "a e i o u ea ow".split(),
     "end": "ton ford by holm wick land mere".split()},
]

RESERVED_TAGS = {"AND", "NOT", "ALL", "ANY", "CON", "PRN", "AUX", "NUL", "OOB", "REB", "TAG", "NEW", "SEA",
                 "COM", "LPT", "YES", "NO_"}


class Namer:
    def __init__(self, rng):
        self.rng = rng
        self.used = set()

    def word(self, culture, syll=None, ending=True):
        c = CULTURES[culture % len(CULTURES)]
        r = self.rng
        for k in range(400):
            n = syll or r.choice((1, 2, 2, 3))
            if syll and k >= 200:                       # the short words are used up: one syllable more
                n = syll + 1
            w = ""
            for i in range(n):
                w += r.choice(c["on"]) + r.choice(c["v"])
            if ending:
                w += r.choice(c["end"])
            w = w[0].upper() + w[1:]
            if 4 <= len(w) <= 14 and w not in self.used:
                self.used.add(w)
                return w
        w = w + str(len(self.used))
        self.used.add(w)
        return w


def make_tags(names, taken):
    """A three-letter tag per name: letters of the name where free, else Z + two letters/digits."""
    out = []
    used = set(taken) | RESERVED_TAGS
    for name in names:
        letters = [ch for ch in name.upper() if "A" <= ch <= "Z"]
        cand = []
        if len(letters) >= 3:
            cand.append("".join(letters[:3]))
            for i in range(2, len(letters)):
                cand.append(letters[0] + letters[1] + letters[i])
            for i in range(1, len(letters)):
                for j in range(i + 1, len(letters)):
                    cand.append(letters[0] + letters[i] + letters[j])
        tag = next((t for t in cand if t not in used and not (t[0] == "D" and t[1:].isdigit())), None)
        if tag is None:
            for a in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789":
                for b in "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789":
                    t = "Z" + a + b
                    if t not in used:
                        tag = t
                        break
                if tag:
                    break
        used.add(tag)
        out.append(tag)
    return out
