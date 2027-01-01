// naval_reinforcements (NOTES.md Part AA): the parts without engine access, so they can be unit
// tested (tests/naval_reinforcements_test.cpp): the definition files' parser and who enters a battle.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace Navr {

// The groups the game's battle code sorts ships into, as script names them.
enum ShipType { kCarrier = 0, kCapital, kScreen, kSubmarine, kSupport, kShipTypes };
const char* ShipTypeName(int type);             // "carrier", ...; "?" for anything else
int ShipTypeIndex(const std::string& name);     // -1 for any other name
extern const char* const kShipTypeChoices;      // "carrier|capital|..." (a trigger parameter's choices)

// A key that was set, and where (for messages).
struct Place {
    std::string file;
    int line = 0;
    bool set() const { return line > 0; }
};

struct Rules {
    std::string canEnter;       // a scripted trigger; empty = no condition
    int maxShips = 0;           // ships fighting per side; 0 = no limit (or see maxVariable)
    std::string maxVariable;    // a country variable with the limit
    std::vector<int> priority;  // ShipType, who enters first; empty = the game's order
    bool waitingAa = true;      // do ships that have not entered add to the side's shared AA?
    Place canEnterAt, maxAt, priorityAt, waitingAaAt;

    bool decides() const { return !canEnter.empty() || maxShips > 0 || !maxVariable.empty(); }
    bool any() const { return decides() || !waitingAa; }
};

struct Problem {
    std::string file;
    int line = 0;
    std::string message;
};

// Parses one definition file into *rules. A key an earlier file (or line) has set stays as it is and
// the later one is reported; so is every mistake, and that key is then left out.
void ParseFile(const std::string& text, const std::string& fileName, Rules* rules, std::vector<Problem>* problems);

// A ship whose way to the battle is over.
struct Arrival {
    int type = -1;  // ShipType, -1 unknown
    bool enters = false;
};

// Decides who enters. `fighting`: ships of the side in the fight now. limitOf(i): the limit for
// arrival i, 0 = none. allowed(i, fighting): its condition, asked only if there is a free slot;
// `fighting` includes the ships let in before it. Returns how many enter.
int Decide(std::vector<Arrival>* arrivals, const std::vector<int>& priority, int fighting, const std::function<int(size_t)>& limitOf,
           const std::function<bool(size_t, int)>& allowed);

}  // namespace Navr
