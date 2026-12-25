// Area selection (NOTES.md M4, M14): the `area = { ... }` block a native command declares to pick
// provinces, and the selection itself. attention_area uses it to mark provinces; a general area
// selector feature (an iterator over selected provinces) is meant to share it.
//
//   area = { province = <id> state = <id>|this strategic_region = <id>   (any number of each, added
//                                                                        up; none: every land province)
//            owner = <country> controller = <country> coastal = yes/no    (filters, all must match)
//            random_provinces = <n> }                                     (keep n of them at random)
//
// A block parameter made with BlockParam(..., display = true) has three more keys:
//
//            enemy_plan = <kind> | any          (states an enemy battle plan of this kind aims at, that
//                                                the local player knows of; follows the game, see Follow)
//            enemy_plan_country = <country>     (only this enemy's plans)
//            enemy_plan_unseen = yes            (also the plans the player does not know of)
//            enemy_plan_exact = yes             (only the plan's own provinces, not their whole states)
//
// The answer differs between the machines of a multiplayer game, so only commands that just show
// something may offer them.
//
// Several area blocks add up. Selection reads game state only, in province id order, and the random
// picks come from a counter of Select calls (every machine runs the same effects in the same order),
// not from the clock: the same on every machine of a multiplayer game (safe in effects).
#pragma once
#include <stddef.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "native_script.h"

namespace AreaSelect {

// The keys of one area block, in their Args order (without the display-only ones).
const std::vector<ParamSpec>& Keys();
// The block parameter itself (repeatable): put it into a command's parameter list. display: the
// command only shows something on this machine, so the display-only keys are offered too.
ParamSpec BlockParam(const char* name = "area", bool required = true, bool display = false);

// A block with enemy_plan: what its other keys selected when the effect ran, and which plans count.
// The provinces of it that are selected follow the plans, and who owns and controls them: Followed().
struct Follow {
    std::vector<std::pair<int, int>> provinces;  // province id, state id
    int kind = -1;                               // PlanTarget::kind, -1: any
    int country = 0;                             // 0: any
    bool unseen = false;                         // also plans the player does not know of
    bool exact = false;                          // the plan's provinces, not their whole states
    int owner = 0, controller = 0;               // checked anew each time; 0: any
};
// An enemy plan, the states it aims at and its own provinces in them (both ascending).
struct PlanTarget {
    int kind = 0;
    int country = 0;
    bool seen = false;
    std::vector<int> states;
    std::vector<int> provinces;
    bool operator==(const PlanTarget& o) const {
        return kind == o.kind && country == o.country && seen == o.seen && states == o.states && provinces == o.provinces;
    }
};
// `fixed` (ascending) and the followed provinces whose state one of the plans that count aims at (exact:
// that are a province of the plan themselves) and for which holds(follow, province, state) is true: ascending ids, no duplicates.
template <class Holds>
std::vector<int> Followed(const std::vector<int>& fixed, const std::vector<Follow>& follow, const std::vector<PlanTarget>& plans, Holds holds) {
    std::vector<int> out = fixed;
    for (const Follow& f : follow) {
        std::vector<int> ids;  // states, or provinces for an exact block
        for (const PlanTarget& t : plans)
            if ((f.kind < 0 || f.kind == t.kind) && (!f.country || f.country == t.country) && (t.seen || f.unseen)) {
                const std::vector<int>& from = f.exact ? t.provinces : t.states;
                ids.insert(ids.end(), from.begin(), from.end());
            }
        std::sort(ids.begin(), ids.end());
        for (const auto& p : f.provinces)
            if (std::binary_search(ids.begin(), ids.end(), f.exact ? p.first : p.second) && holds(f, p.first, p.second)) out.push_back(p.first);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}
// Do this state's owner and the province's controller now match the block's owner and controller?
bool Holds(const Follow& f, int province, int state);
// Province id -> state id (0: not in a state). Main thread: walks every state.
std::vector<int> ProvinceStates();
// The engine data selection needs (province data, state and region province lists, countries).
bool Available();
// The provinces every block of parameter `index` selects together, ascending ids, no duplicates.
// Main thread (effects): it walks every state and province once. Each call advances the random
// counter, also when no block uses random_provinces. Blocks with enemy_plan go to
// *follow instead (a command that passes none gets nothing from them).
std::vector<int> Select(const Args& args, size_t index, const Scope& scope, std::vector<Follow>* follow = nullptr);
// A new game session: the random counter starts again (call when a game is entered).
void ResetSession();

}  // namespace AreaSelect
