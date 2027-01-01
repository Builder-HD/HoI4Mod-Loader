// equipment_consumption without engine access (see equipment_consumption.h, NOTES.md Part Y).
#include "equipment_consumption.h"

#include <intrin.h>

#include "script_tree.h"

namespace Econs {

using ScriptTree::Label;
using ScriptTree::Node;

const char* const kMissions[] = {"air_superiority", "cas", "interception", "strategic_bomber", "naval_bomber", "drop_nuke",
                                 "paradrop", "naval_kamikaze", "port_strike", "attack_logistics", "air_supply", "training",
                                 "naval_mines_planting", "naval_mines_sweeping", "recon", "naval_patrol", "barrage_mission"};
const int kMissionCount = (int)(sizeof kMissions / sizeof *kMissions);
static const uint32_t kTraining = 1u << 11;

uint32_t Rule::missionMask() const {
    uint32_t mask = missions ? missions : ~kTraining;
    return battle ? mask & (kFightMissions | kAttackMissions) : mask;
}

// A number in [0, most], with at most five decimals.
static bool NumberOf(const std::string& text, int64_t most, int64_t* out) {
    size_t i = 0;
    int64_t whole = 0, part = 0;
    int digits = 0, decimals = 0;
    for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i, ++digits) {
        whole = whole * 10 + (text[i] - '0');
        if (whole > most) return false;
    }
    if (i < text.size() && text[i] == '.') {
        for (++i; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i, ++digits, ++decimals) {
            if (decimals == 5) return false;
            part = part * 10 + (text[i] - '0');
        }
    }
    if (i != text.size() || digits == 0) return false;
    for (; decimals < 5; ++decimals) part *= 10;
    int64_t v = whole * kOne + part;
    if (v > most * kOne) return false;
    *out = v;
    return true;
}

bool ShareOf(const std::string& text, int64_t* out) { return NumberOf(text, 1, out); }
bool AmountOf(const std::string& text, int64_t* out) { return NumberOf(text, 1000, out); }

bool FactorOf(const std::string& text, int64_t* out) {
    bool negative = !text.empty() && text[0] == '-';
    if (!ShareOf(negative ? text.substr(1) : text, out)) return false;
    if (negative) *out = -*out;
    return true;
}

namespace {

// empty = { soft_attack = -0.7 }: false with *why if anything in it is wrong.
bool ReadEmpty(const Node& n, std::vector<EmptyStat>* out, std::string* why) {
    if (!n.block || n.children.empty()) {
        *why = "empty takes a block: empty = { soft_attack = -0.7 }";
        return false;
    }
    for (const Node& c : n.children) {
        EmptyStat s;
        s.stat = c.key;
        if (c.key.empty() || c.block || !FactorOf(c.value, &s.atEmpty)) {
            *why = "empty: " + Label(c) + " must be a number from -1 to 1 with at most five decimals";
            return false;
        }
        out->push_back(s);
    }
    return true;
}

bool ReadMissions(const Node& n, uint32_t* mask, std::string* why) {
    std::vector<std::string> names;
    if (!ScriptTree::ListOf(n, &names, why) || names.empty()) {
        *why = "mission takes one name or a list";
        return false;
    }
    for (const std::string& name : names) {
        int bit = 0;
        while (bit < kMissionCount && name != kMissions[bit]) ++bit;
        if (bit == kMissionCount) {
            *why = "unknown mission " + name;
            return false;
        }
        *mask |= 1u << bit;
    }
    return true;
}

}  // namespace

void ParseFile(const std::string& text, const std::string& fileName, std::vector<Rule>* out, std::vector<Problem>* problems) {
    std::vector<Node> top;
    std::string error;
    int errorLine = 0;
    bool syntaxOk = ScriptTree::Parse(text, &top, &error, &errorLine);
    for (const Node& e : top) {
        if (e.key.empty() || !e.block) {
            problems->push_back({fileName, e.line, "expected <equipment archetype> = { attacking = ... }, found " + Label(e)});
            continue;
        }
        Rule r;
        r.equipment = e.key;
        r.file = fileName;
        r.line = e.line;
        bool ok = true, hasWhen = false;
        for (const Node& c : e.children) {
            int64_t* target = c.key == "attacking" ? &r.attacking : c.key == "defending" ? &r.defending : nullptr;
            std::vector<std::string>* words = c.key == "weapon" ? &r.weapons : c.key == "module" ? &r.modules : nullptr;
            std::string why;
            if (words) {
                if (!ScriptTree::ListOf(c, words, &why) || words->empty()) {
                    problems->push_back({fileName, c.line, e.key + ": " + c.key + " takes one name or a list" + (why.empty() ? "" : ": " + why)});
                    ok = false;
                }
            } else if (c.key == "empty") {
                if (!ReadEmpty(c, &r.empty, &why)) {
                    problems->push_back({fileName, c.line, e.key + ": " + why});
                    ok = false;
                }
            } else if (c.key == "mission") {
                if (!ReadMissions(c, &r.missions, &why)) {
                    problems->push_back({fileName, c.line, e.key + ": " + why});
                    ok = false;
                }
            } else if (c.key == "when") {
                if (c.block || (c.value != "battle" && c.value != "always")) {
                    problems->push_back({fileName, c.line, e.key + ": when must be always or battle"});
                    ok = false;
                }
                r.battle = c.value == "battle";
                hasWhen = true;
            } else if (c.key == "per_ship" || c.key == "per_plane") {
                if (c.block || !AmountOf(c.value, c.key == "per_ship" ? &r.perShip : &r.perPlane)) {
                    problems->push_back({fileName, c.line, e.key + ": " + c.key + " must be a number from 0 to 1000 with at most five decimals"});
                    ok = false;
                }
            } else if (!target) {
                problems->push_back({fileName, c.line, e.key + ": unknown key " + Label(c) +
                                                           " (expected attacking, defending, per_ship, per_plane, mission, when, weapon, module or empty)"});
                ok = false;
            } else if (c.block || !ShareOf(c.value, target)) {
                problems->push_back({fileName, c.line, e.key + ": " + c.key + " must be a number from 0 to 1 with at most five decimals"});
                ok = false;
            }
        }
        const char* wrong = nullptr;
        if (!r.onLand() && !r.perShip && !r.perPlane)
            wrong = "none of attacking, defending, per_ship and per_plane is above 0";
        else if (!r.empty.empty() && (!r.onLand() || !r.byDesign()))
            wrong = r.onLand() ? "empty needs weapon or module, to say whose stats fall" : "empty is for divisions: it needs attacking or defending";
        else if (r.missions && !r.perPlane)
            wrong = "mission needs per_plane";
        else if (hasWhen && !r.perPlane)
            wrong = "when needs per_plane (divisions and ships only use equipment in battle anyway)";
        else if (r.battle && r.missions & ~(kFightMissions | kAttackMissions))
            wrong = "when = battle: one of these missions never fights or attacks";
        if (ok && wrong) {
            problems->push_back({fileName, e.line, e.key + ": " + wrong});
            ok = false;
        }
        if (ok)
            out->push_back(r);
        else
            problems->push_back({fileName, e.line, e.key + ": skipped"});
    }
    if (!syntaxOk) problems->push_back({fileName, errorLine, error});
}

void Merge(std::vector<Rule>* all, const std::vector<Rule>& rules, std::vector<Problem>* problems) {
    for (const Rule& r : rules) {
        bool replaced = false;
        for (Rule& old : *all) {
            if (old.equipment != r.equipment) continue;
            problems->push_back({r.file, r.line, r.equipment + ": replaces the entry in " + old.file + " line " + std::to_string(old.line)});
            old = r;
            replaced = true;
            break;
        }
        if (!replaced) all->push_back(r);
    }
}

// a x b / c rounded down, for a, b >= 0 and c > 0 with a result that fits in 64 bits.
static int64_t MulDiv(int64_t a, int64_t b, int64_t c) {
    int64_t high = 0, rest = 0;
    int64_t low = _mul128(a, b, &high);
    return _div128(high, low, c, &rest);
}

int64_t HourlyUse(int64_t rate, int64_t full, int64_t carried) {
    // The engine caps amounts at 9.2e13; a template's need is far below this, so nothing overflows.
    if (rate <= 0 || full <= 0 || carried <= 0 || full > INT64_MAX / kOne) return 0;
    int64_t use = full * rate / kOne;
    return use < carried ? use : carried;
}

int64_t DesignUse(int64_t amount, int64_t use, int64_t carried) {
    if (amount <= 0 || use <= 0 || carried <= 0) return 0;
    if (amount >= carried) return use < amount ? use : amount;
    if (use >= carried) return amount;
    return MulDiv(amount, use, carried);
}

int64_t LoadOfGuns(int64_t full, int64_t usingGuns, int64_t neededGuns) {
    if (full <= 0 || usingGuns <= 0) return 0;
    if (neededGuns <= 0 || usingGuns >= neededGuns) return full;
    return MulDiv(full, usingGuns, neededGuns);
}

int64_t StockUse(int64_t rate, int count, int uses, int64_t amount, int64_t total) {
    // rate <= 1e8; counts are capped far above what a game has, so the product stays below 9.2e18.
    if (rate <= 0 || count <= 0 || uses <= 0 || amount <= 0 || total <= 0) return 0;
    if (count > 1000000) count = 1000000;
    if (uses > 1000) uses = 1000;
    if (amount > total) amount = total;
    return AddStock(MulDiv(rate * count * uses, amount, total), 0);
}

int64_t AddStock(int64_t a, int64_t b) {
    if (a > kMaxStock) a = kMaxStock;
    return b > kMaxStock - a ? kMaxStock : a + b;
}

int Shooting(int planes, int64_t enemies, int64_t perEnemy) {
    if (planes <= 0 || enemies <= 0 || perEnemy <= 0) return 0;
    if (enemies > 1000000) enemies = 1000000;
    if (perEnemy > 1000 * kOne) perEnemy = 1000 * kOne;
    int64_t most = enemies * perEnemy / kOne;
    return most < planes ? (int)most : planes;
}

int64_t FillOf(int64_t carried, int64_t full) {
    if (full <= 0 || carried >= full) return kOne;
    return carried <= 0 ? 0 : MulDiv(kOne, carried, full);
}

int64_t Weakened(int64_t share, int64_t atEmpty, int64_t fill) {
    int64_t factor = kOne + atEmpty * (kOne - fill) / kOne;
    bool negative = share < 0;
    int64_t v = MulDiv(negative ? -share : share, factor, kOne);
    return negative ? -v : v;
}

}  // namespace Econs
