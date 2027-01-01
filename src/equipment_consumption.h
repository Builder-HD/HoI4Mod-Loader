// equipment_consumption (NOTES.md Part Y): the parts without engine access, so they can be unit
// tested (tests/equipment_consumption_test.cpp): the definition files' parser, how definitions merge
// and the arithmetic of one hour's use.
#pragma once

#include <stdint.h>

#include <string>
#include <vector>

namespace Econs {

const int64_t kOne = 100000;  // the game's fixed point: 1.0

// What one stat of a matching design changes by when a division has none of the equipment left.
struct EmptyStat {
    std::string stat;     // script name, as in add_stats
    int64_t atEmpty = 0;  // -kOne..kOne
    int id = -1;          // the game's stat id, filled in before the engine sees the rule
};

struct Rule {
    std::string equipment;                 // an equipment archetype
    int64_t attacking = 0, defending = 0;  // share of a full load per hour of combat, 0..kOne
    std::vector<std::string> weapons;      // archetypes that use it; empty = not limited
    std::vector<std::string> modules;      // modules or module categories that use it; empty = not limited
    std::vector<int> moduleTokens;         // the same as tokens, filled in before the engine sees the rule
    std::vector<EmptyStat> empty;
    std::string file;
    int line = 0;

    bool byDesign() const { return !weapons.empty() || !modules.empty(); }
};

struct Problem {
    std::string file;
    int line = 0;
    std::string message;
};

// Reads one file's rules. Broken entries are reported and left out; the others still count.
void ParseFile(const std::string& text, const std::string& fileName, std::vector<Rule>* out, std::vector<Problem>* problems);
// Adds a file's rules to the earlier ones. A later rule for the same equipment replaces the earlier.
void Merge(std::vector<Rule>* all, const std::vector<Rule>& rules, std::vector<Problem>* problems);

// "-0.7" as fixed point, exactly (at most five decimals). False if it is no number in [-1, 1].
bool FactorOf(const std::string& text, int64_t* out);
// "0.03" as fixed point, exactly (at most five decimals). False if it is no number in [0, 1].
bool ShareOf(const std::string& text, int64_t* out);

// What one hour takes from a division: rate x full load, at most everything. `full` is what its
// template needs, `carried` what it has of the equipment.
int64_t HourlyUse(int64_t rate, int64_t full, int64_t carried);
// The part of that `use` one design gives, of which it has `amount`: amount / carried, rounded down.
int64_t DesignUse(int64_t amount, int64_t use, int64_t carried);

// The full load that counts when only some guns use the equipment: full x using / needed, at most full.
// `using` is how many matching guns the division has, `needed` how many its template wants.
int64_t LoadOfGuns(int64_t full, int64_t usingGuns, int64_t neededGuns);
// How full: carried / full, 0..kOne. kOne if the template wants none.
int64_t FillOf(int64_t carried, int64_t full);
// What a stat's share from one design becomes: share x (1 + atEmpty x (1 - fill)).
int64_t Weakened(int64_t share, int64_t atEmpty, int64_t fill);

}  // namespace Econs
