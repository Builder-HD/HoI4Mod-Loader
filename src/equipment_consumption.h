// equipment_consumption (NOTES.md Part Y): the parts without engine access, so they can be unit
// tested (tests/equipment_consumption_test.cpp): the definition files' parser, how definitions merge
// and the arithmetic of one hour's use.
#pragma once

#include <stdint.h>

#include <string>
#include <vector>

namespace Econs {

const int64_t kOne = 100000;  // the game's fixed point: 1.0

struct Rule {
    std::string equipment;             // an equipment archetype
    int64_t attacking = 0, defending = 0;  // share of a full load per hour of combat, 0..kOne
    std::string file;
    int line = 0;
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

// "0.03" as fixed point, exactly (at most five decimals). False if it is no number in [0, 1].
bool ShareOf(const std::string& text, int64_t* out);

// What one hour takes from a division: rate x full load, at most everything. `full` is what its
// template needs, `carried` what it has of the equipment.
int64_t HourlyUse(int64_t rate, int64_t full, int64_t carried);
// The part of that `use` one design gives, of which it has `amount`: amount / carried, rounded down.
int64_t DesignUse(int64_t amount, int64_t use, int64_t carried);

}  // namespace Econs
