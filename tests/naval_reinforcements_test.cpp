// Unit test for src/naval_reinforcements.cpp (naval_reinforcements, NOTES.md Part AA): the definition
// parser and who enters a battle.
#include <cstdio>
#include <string>
#include <vector>

#include "../src/naval_reinforcements.h"

static int g_checks = 0, g_failed = 0;
static void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("  FAIL %s\n", what);
    }
}

using namespace Navr;

static bool HasProblem(const std::vector<Problem>& problems, const char* part) {
    for (const Problem& p : problems)
        if (p.message.find(part) != std::string::npos) return true;
    return false;
}

static std::vector<Arrival> Ships(const std::vector<int>& types) {
    std::vector<Arrival> out;
    for (int t : types) {
        Arrival a;
        a.type = t;
        out.push_back(a);
    }
    return out;
}

static std::string Who(const std::vector<Arrival>& a) {
    std::string s;
    for (const Arrival& x : a) s += x.enters ? 'x' : '-';
    return s;
}

static void Parser() {
    {
        Rules r;
        std::vector<Problem> p;
        ParseFile("", "a.txt", &r, &p);
        Check(p.empty() && !r.any() && !r.decides() && r.waitingAa, "an empty file changes nothing");
    }
    {
        Rules r;
        std::vector<Problem> p;
        ParseFile("can_enter = my_trigger # why\nmax_fighting_ships = 20\npriority = { carrier Capital support }\nwaiting_ships_give_aa = no\n", "a.txt",
                  &r, &p);
        Check(p.empty(), "every key reads without a problem");
        Check(r.canEnter == "my_trigger" && r.maxShips == 20 && r.maxVariable.empty() && !r.waitingAa, "every key has its value");
        Check(r.priority == std::vector<int>({kCarrier, kCapital, kSupport}), "priority in order, any case");
        Check(r.decides() && r.any() && r.maxAt.line == 2, "the rules decide, and know their line");
        ParseFile("max_fighting_ships = 5\ncan_enter = other\n", "b.txt", &r, &p);
        Check(r.maxShips == 20 && r.canEnter == "my_trigger" && p.size() == 2 && HasProblem(p, "already set in a.txt line 2"),
              "a later file does not change a key that is set");
    }
    {
        Rules r;
        std::vector<Problem> p;
        ParseFile("max_fighting_ships = my_slots", "a.txt", &r, &p);
        Check(p.empty() && r.maxVariable == "my_slots" && r.maxShips == 0 && r.decides(), "the limit as a variable");
    }
    for (const char* bad : {"max_fighting_ships = 0", "max_fighting_ships = -3", "max_fighting_ships = 2.5", "max_fighting_ships = { 3 }",
                            "max_fighting_ships = 99999999"}) {
        Rules r;
        std::vector<Problem> p;
        ParseFile(bad, "a.txt", &r, &p);
        Check(p.size() == 1 && !r.any(), bad);
    }
    {
        Rules r;
        std::vector<Problem> p;
        ParseFile("can_enter = { always = yes }\npriority = { frigate screen screen }\nwaiting_ships_give_aa = maybe\nmax_ships = 3\n", "a.txt", &r, &p);
        Check(r.canEnter.empty() && HasProblem(p, "scripted trigger"), "can_enter takes a name, not a block");
        Check(r.priority == std::vector<int>({kScreen}) && HasProblem(p, "unknown ship type frigate") && HasProblem(p, "listed twice"),
              "unknown and repeated types are left out");
        Check(r.waitingAa && HasProblem(p, "yes or no"), "a wrong yes/no stays vanilla");
        Check(HasProblem(p, "unknown key max_ships"), "an unknown key is reported");
    }
    {
        std::string choices;
        for (int i = 0; i < kShipTypes; ++i) choices += (i ? "|" : "") + std::string(ShipTypeName(i));
        Check(choices == kShipTypeChoices, "the trigger's choices are the types in order");
        Check(ShipTypeIndex("frigate") == -1 && std::string(ShipTypeName(-1)) == "?", "unknown types");
    }
}

static void Deciding() {
    auto none = [](size_t) { return 0; };
    auto yes = [](size_t, int) { return true; };
    auto limit = [](int n) { return [n](size_t) { return n; }; };
    {  // the issue: A fights, B and C arrive
        auto a = Ships({kScreen, kScreen});
        Check(Decide(&a, {}, 1, limit(2), yes) == 1 && Who(a) == "x-", "one free slot: the first enters, the second waits");
        Check(Decide(&a, {}, 1, limit(3), yes) == 2 && Who(a) == "xx", "two free slots: both enter");
        Check(Decide(&a, {}, 2, limit(2), yes) == 0 && Who(a) == "--", "no free slot: both wait");
        Check(Decide(&a, {}, 5, limit(2), yes) == 0, "more fighting than the limit: nobody enters");
        Check(Decide(&a, {}, 500, none, yes) == 2, "no limit: everybody enters");
    }
    {
        auto a = Ships({kScreen, kCapital, -1, kCarrier, kCapital});
        Decide(&a, {kCarrier, kCapital}, 0, limit(2), yes);
        Check(Who(a) == "-x-x-", "by priority, then the game's order");
        Decide(&a, {kCarrier, kCapital}, 0, limit(4), yes);
        Check(Who(a) == "xx-xx", "types without a place come last, in the game's order");
    }
    {
        auto a = Ships({kCapital, kScreen, kScreen});
        Decide(&a, {}, 0, limit(1), [](size_t i, int) { return i != 0; });
        Check(Who(a) == "-x-", "a ship that fails its condition does not hold up the next");
        std::vector<int> seen;
        Decide(&a, {}, 3, none, [&](size_t, int fighting) {
            seen.push_back(fighting);
            return true;
        });
        Check(seen == std::vector<int>({3, 4, 5}), "the condition sees the ships let in before");
        int asked = 0;
        Decide(&a, {}, 1, limit(1), [&](size_t, int) { return ++asked > 0; });
        Check(asked == 0, "no free slot: the condition is not asked");
    }
    {  // two countries on a side with different limits
        auto a = Ships({kScreen, kScreen});
        Decide(&a, {}, 4, [](size_t i) { return i == 0 ? 3 : 10; }, yes);
        Check(Who(a) == "-x", "each ship has its own country's limit");
    }
}

int main() {
    Parser();
    Deciding();
    std::printf("naval_reinforcements_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
