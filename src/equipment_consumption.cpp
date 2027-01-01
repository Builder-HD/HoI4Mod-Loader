// equipment_consumption without engine access (see equipment_consumption.h, NOTES.md Part Y).
#include "equipment_consumption.h"

#include <intrin.h>

#include "script_tree.h"

namespace Econs {

using ScriptTree::Label;
using ScriptTree::Node;

bool ShareOf(const std::string& text, int64_t* out) {
    size_t i = 0;
    int64_t whole = 0, part = 0;
    int digits = 0, decimals = 0;
    for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; ++i, ++digits) {
        whole = whole * 10 + (text[i] - '0');
        if (whole > 1) return false;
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
    if (v > kOne) return false;
    *out = v;
    return true;
}

void ParseFile(const std::string& text, const std::string& fileName, std::vector<Rule>* out, std::vector<Problem>* problems) {
    std::vector<Node> top;
    std::string error;
    int errorLine = 0;
    bool syntaxOk = ScriptTree::Parse(text, &top, &error, &errorLine);
    for (const Node& e : top) {
        if (e.key.empty() || !e.block) {
            problems->push_back({fileName, e.line, "expected <equipment archetype> = { attacking = ... defending = ... }, found " + Label(e)});
            continue;
        }
        Rule r;
        r.equipment = e.key;
        r.file = fileName;
        r.line = e.line;
        bool ok = true;
        for (const Node& c : e.children) {
            int64_t* target = c.key == "attacking" ? &r.attacking : c.key == "defending" ? &r.defending : nullptr;
            if (!target) {
                problems->push_back({fileName, c.line, e.key + ": unknown key " + Label(c) + " (expected attacking or defending)"});
                ok = false;
            } else if (c.block || !ShareOf(c.value, target)) {
                problems->push_back({fileName, c.line, e.key + ": " + c.key + " must be a number from 0 to 1 with at most five decimals"});
                ok = false;
            }
        }
        if (ok && r.attacking == 0 && r.defending == 0) {
            problems->push_back({fileName, e.line, e.key + ": neither attacking nor defending is above 0"});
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
    // amount < carried and use < carried: the 128-bit quotient fits.
    int64_t high = 0, rest = 0;
    int64_t low = _mul128(amount, use, &high);
    return _div128(high, low, carried, &rest);
}

}  // namespace Econs
