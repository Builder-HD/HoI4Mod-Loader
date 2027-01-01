// equipment_consumption (NOTES.md Part Y): the parts without engine access, so they can be unit
// tested (tests/equipment_consumption_test.cpp): the definition files' parser, how definitions merge
// and the arithmetic of one hour's use.
#pragma once

#include <stdint.h>

#include <string>
#include <vector>

namespace Econs {

const int64_t kOne = 100000;  // the game's fixed point: 1.0
const int64_t kMaxStock = 90000000000000;  // more than any stockpile holds: sums stop here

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
    // From the country's stockpile: units per hour for each ship in a naval battle and each plane flying.
    // With `battle`, perPlane counts per air fight or attack instead, for the planes in it.
    int64_t perShip = 0, perPlane = 0;
    bool battle = false;
    uint32_t missions = 0;  // bits of kMissions that count for perPlane; 0 = all but training
    std::string file;
    int line = 0;

    bool byDesign() const { return !weapons.empty() || !modules.empty(); }
    bool onLand() const { return attacking > 0 || defending > 0; }
    uint32_t missionMask() const;
};

// The air missions by their script names, in the order of the game's mission bits.
extern const char* const kMissions[];
extern const int kMissionCount;
// The missions that fight other planes, and those that attack something on the ground or at sea.
const uint32_t kFightMissions = 1u << 0 | 1u << 2;
const uint32_t kAttackMissions = 1u << 1 | 1u << 3 | 1u << 4 | 1u << 7 | 1u << 8 | 1u << 9 | 1u << 16;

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

// "0.25" as fixed point, exactly (at most five decimals). False if it is no number in [0, 1000].
bool AmountOf(const std::string& text, int64_t* out);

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

// What `count` ships or planes ask of the stockpile in an hour: rate x count x uses x amount / total,
// for a design that is `amount` of the `total` and uses the equipment `uses` times.
int64_t StockUse(int64_t rate, int count, int uses, int64_t amount, int64_t total);
int64_t AddStock(int64_t a, int64_t b);  // a + b, at most kMaxStock
// How many of a wing's `planes` get to shoot at `enemies` when `perEnemy` (fixed point) can at each.
int Shooting(int planes, int64_t enemies, int64_t perEnemy);

}  // namespace Econs
