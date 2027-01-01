// naval_reinforcements without engine access (see naval_reinforcements.h, NOTES.md Part AA).
#include "naval_reinforcements.h"

#include <algorithm>

#include "script_tree.h"

namespace Navr {

using ScriptTree::EqualsNoCase;
using ScriptTree::Node;

namespace {

const char* const kNames[kShipTypes] = {"carrier", "capital", "screen", "submarine", "support"};
const long kMaxShips = 100000;

// A name script can use for a variable or a scripted trigger.
bool IsName(const std::string& s) {
    if (s.empty() || s.size() > 100 || (s[0] >= '0' && s[0] <= '9')) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.')) return false;
    return true;
}

bool LooksLikeNumber(const std::string& s) { return !s.empty() && ((s[0] >= '0' && s[0] <= '9') || s[0] == '-' || s[0] == '+'); }

}  // namespace

const char* const kShipTypeChoices = "carrier|capital|screen|submarine|support";  // in the order of ShipType

const char* ShipTypeName(int type) { return type >= 0 && type < kShipTypes ? kNames[type] : "?"; }

int ShipTypeIndex(const std::string& name) {
    for (int i = 0; i < kShipTypes; ++i)
        if (EqualsNoCase(name, kNames[i])) return i;
    return -1;
}

void ParseFile(const std::string& text, const std::string& fileName, Rules* rules, std::vector<Problem>* problems) {
    auto problem = [&](int line, const std::string& message) { problems->push_back({fileName, line, message}); };
    std::vector<Node> top;
    std::string error;
    int errorLine = 0;
    bool syntaxOk = ScriptTree::Parse(text, &top, &error, &errorLine);
    // True if the key is still free; else the later one is reported.
    auto isFree = [&](const Node& n, const Place& at) {
        if (!at.set()) return true;
        problem(n.line, n.key + " is already set in " + at.file + " line " + std::to_string(at.line) + "; this one is ignored");
        return false;
    };
    for (const Node& n : top) {
        const Place here{fileName, n.line};
        if (EqualsNoCase(n.key, "can_enter")) {
            if (!isFree(n, rules->canEnterAt)) continue;
            if (n.block || !IsName(n.value)) {
                problem(n.line, "can_enter takes the name of a scripted trigger: can_enter = my_ship_can_enter (write the trigger in "
                                "common/scripted_triggers)");
                continue;
            }
            rules->canEnter = n.value;
            rules->canEnterAt = here;
        } else if (EqualsNoCase(n.key, "max_fighting_ships")) {
            if (!isFree(n, rules->maxAt)) continue;
            long number = 0;
            if (!n.block && LooksLikeNumber(n.value) && ScriptTree::IntOf(n, 1, kMaxShips, &number)) {
                rules->maxShips = (int)number;
            } else if (!n.block && IsName(n.value)) {
                rules->maxVariable = n.value;
            } else {
                problem(n.line, "max_fighting_ships takes a whole number from 1 to " + std::to_string(kMaxShips) + " or the name of a country variable");
                continue;
            }
            rules->maxAt = here;
        } else if (EqualsNoCase(n.key, "priority")) {
            if (!isFree(n, rules->priorityAt)) continue;
            std::vector<std::string> names;
            std::string why;
            if (!ScriptTree::ListOf(n, &names, &why)) {
                problem(n.line, "priority: " + why);
                continue;
            }
            std::vector<int> order;
            for (const std::string& name : names) {
                int type = ShipTypeIndex(name);
                if (type < 0)
                    problem(n.line, "priority: unknown ship type " + name + " (carrier, capital, screen, submarine or support); left out");
                else if (std::find(order.begin(), order.end(), type) != order.end())
                    problem(n.line, "priority: " + name + " is listed twice; the first place counts");
                else
                    order.push_back(type);
            }
            if (order.empty()) continue;
            rules->priority = order;
            rules->priorityAt = here;
        } else if (EqualsNoCase(n.key, "waiting_ships_give_aa")) {
            if (!isFree(n, rules->waitingAaAt)) continue;
            bool value = true;
            if (!ScriptTree::BoolOf(n, &value)) {
                problem(n.line, "waiting_ships_give_aa takes yes or no");
                continue;
            }
            rules->waitingAa = value;
            rules->waitingAaAt = here;
        } else {
            problem(n.line, "unknown key " + ScriptTree::Label(n) +
                                " (expected can_enter, max_fighting_ships, priority or waiting_ships_give_aa)");
        }
    }
    if (!syntaxOk) problem(errorLine, error);
}

int Decide(std::vector<Arrival>* arrivals, const std::vector<int>& priority, int fighting, const std::function<int(size_t)>& limitOf,
           const std::function<bool(size_t, int)>& allowed) {
    auto rank = [&](int type) { return std::find(priority.begin(), priority.end(), type) - priority.begin(); };
    std::vector<size_t> order(arrivals->size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    // Stable: ships of the same rank keep the game's own order, which is the same on every machine.
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rank((*arrivals)[a].type) < rank((*arrivals)[b].type); });
    int entered = 0;
    for (size_t i : order) {
        int limit = limitOf(i);
        bool enters = (limit <= 0 || fighting < limit) && allowed(i, fighting);
        (*arrivals)[i].enters = enters;
        if (!enters) continue;
        ++entered;
        ++fighting;
    }
    return entered;
}

}  // namespace Navr
