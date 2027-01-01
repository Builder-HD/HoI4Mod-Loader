// Unit test for src/equipment_consumption.cpp (equipment_consumption, NOTES.md Part Y): the definition
// parser, merging and one hour's arithmetic.
#include <cstdio>
#include <string>
#include <vector>

#include "../src/equipment_consumption.h"

static int g_checks = 0, g_failed = 0;
static void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("  FAIL %s\n", what);
    }
}

using namespace Econs;

static bool HasProblem(const std::vector<Problem>& problems, const char* part) {
    for (const Problem& p : problems)
        if (p.message.find(part) != std::string::npos) return true;
    return false;
}

int main() {
    int64_t v = -1;
    Check(ShareOf("0.03", &v) && v == 3000, "0.03");
    Check(ShareOf("1", &v) && v == kOne, "1");
    Check(ShareOf("1.0", &v) && v == kOne, "1.0");
    Check(ShareOf("0.00001", &v) && v == 1, "0.00001");
    Check(ShareOf(".5", &v) && v == 50000, ".5");
    for (const char* bad : {"", ".", "-0.1", "1.1", "2", "0.000001", "0.1x", "a", "1e-3", "99999999999999999999"})
        Check(!ShareOf(bad, &v), bad);

    std::vector<Rule> rules;
    std::vector<Problem> problems;
    ParseFile("# shells\nshells = {\n  attacking = 0.03\n  defending = 0.02\n}\nfuel_cans = { attacking = 1 }\n", "a.txt", &rules, &problems);
    Check(problems.empty(), "no problems in a good file");
    Check(rules.size() == 2 && rules[0].equipment == "shells" && rules[0].attacking == 3000 && rules[0].defending == 2000 && rules[0].line == 2,
          "first rule");
    Check(rules.size() == 2 && rules[1].attacking == kOne && rules[1].defending == 0, "second rule");

    std::vector<Rule> bad;
    ParseFile("a = { attacking = 2 }\nb = { training = 0.1 }\nc = { }\nd = 0.1\ne = { attacking = { 1 } }\nok = { defending = 0.5 }\nf = {", "b.txt",
              &bad, &problems);
    Check(bad.size() == 1 && bad[0].equipment == "ok", "broken entries are left out, the good one counts");
    Check(HasProblem(problems, "a: attacking must be"), "range");
    Check(HasProblem(problems, "b: unknown key training"), "unknown key");
    Check(HasProblem(problems, "c: none of"), "nothing to do");
    Check(HasProblem(problems, "found d"), "not a block");
    Check(HasProblem(problems, "e: attacking must be"), "block instead of a number");

    problems.clear();
    std::vector<Rule> all, second;
    Merge(&all, rules, &problems);
    Check(all.size() == 2 && problems.empty(), "merge into nothing");
    ParseFile("shells = { attacking = 0.5 }", "c.txt", &second, &problems);
    Merge(&all, second, &problems);
    Check(all.size() == 2 && all[0].attacking == 50000 && all[0].defending == 0 && HasProblem(problems, "replaces the entry in a.txt"), "the later file wins");

    // 3% of a full load of 100 is 3, whatever is carried.
    Check(HourlyUse(3000, 100 * kOne, 100 * kOne) == 3 * kOne, "full load");
    Check(HourlyUse(3000, 100 * kOne, 50 * kOne) == 3 * kOne, "half a load loses as much");
    Check(HourlyUse(3000, 100 * kOne, 2 * kOne) == 2 * kOne, "never below 0");
    Check(HourlyUse(3000, 100 * kOne, 0) == 0 && HourlyUse(3000, 0, 5 * kOne) == 0 && HourlyUse(0, 100 * kOne, 5 * kOne) == 0, "nothing to take");
    Check(HourlyUse(3000, 100 * kOne, -kOne) == 0 && DesignUse(-kOne, kOne, kOne) == 0, "negative amounts are left alone");
    // One design gives all of it, exactly (12 crates at 1%: 0.12).
    Check(DesignUse(1176000, HourlyUse(1000, 12 * kOne, 1176000), 1176000) == 12000, "one design, exact");
    // Two designs: each gives its part, and everything once the load runs out.
    int64_t use = HourlyUse(10000, 100 * kOne, 80 * kOne);
    Check(DesignUse(60 * kOne, use, 80 * kOne) == 750000 && DesignUse(20 * kOne, use, 80 * kOne) == 250000, "split over two designs");
    Check(DesignUse(3 * kOne, 4 * kOne, 4 * kOne) == 3 * kOne && DesignUse(kOne, 4 * kOne, 4 * kOne) == kOne, "both emptied");
    // A very large load: no overflow.
    int64_t big = 50000000 * kOne;
    Check(HourlyUse(50000, big, big) == big / 2 && DesignUse(big / 5, big / 2, big) == big / 10, "50 million units");
    // Emptying a load takes exactly 34 hours at 3%.
    int64_t left = 1000 * kOne;
    int hours = 0;
    while (left > 0 && hours < 100) left -= DesignUse(left, HourlyUse(3000, 1000 * kOne, left), left), ++hours;
    Check(left == 0 && hours == 34, "34 hours");

    // By design: weapon, module, empty.
    for (const char* good : {"-0.7", "0.7", "-1", "1", "-0.00001"}) Check(FactorOf(good, &v), good);
    Check(FactorOf("-0.7", &v) && v == -70000, "-0.7 is exact");
    for (const char* wrong : {"", "-", "--1", "-1.1", "1.1", "-0.000001"}) Check(!FactorOf(wrong, &v), wrong);
    rules.clear();
    problems.clear();
    ParseFile("he = {\n attacking = 0.01\n weapon = artillery_equipment\n module = { shell_he shell_mixed }\n empty = { soft_attack = -0.7 defense = 0.1 }\n}\n"
              "a = { attacking = 0.1 empty = { soft_attack = -0.5 } }\nb = { attacking = 0.1 module = x empty = { soft_attack = -2 } }\n"
              "c = { attacking = 0.1 module = { } }\nd = { attacking = 0.1 module = { x = y } }\ne = { attacking = 0.1 module = x empty = -0.5 }\n",
              "d.txt", &rules, &problems);
    Check(rules.size() == 1 && rules[0].byDesign() && rules[0].weapons == std::vector<std::string>{"artillery_equipment"} &&
              rules[0].modules == std::vector<std::string>({"shell_he", "shell_mixed"}),
          "weapon and module lists");
    Check(rules.size() == 1 && rules[0].empty.size() == 2 && rules[0].empty[0].stat == "soft_attack" && rules[0].empty[0].atEmpty == -70000 &&
              rules[0].empty[1].atEmpty == 10000,
          "empty");
    Check(HasProblem(problems, "a: empty needs weapon or module"), "empty without a user");
    Check(HasProblem(problems, "b: empty: soft_attack must be"), "empty out of range");
    Check(HasProblem(problems, "c: module takes"), "an empty list");
    Check(HasProblem(problems, "d: module takes"), "not a list");
    Check(HasProblem(problems, "e: empty takes a block"), "empty is no block");
    Check(LoadOfGuns(36 * kOne, 36 * kOne, 36 * kOne) == 36 * kOne, "all guns use it");
    Check(LoadOfGuns(36 * kOne, 9 * kOne, 36 * kOne) == 9 * kOne, "a quarter of the guns");
    Check(LoadOfGuns(36 * kOne, 50 * kOne, 36 * kOne) == 36 * kOne, "more guns than wanted");
    Check(LoadOfGuns(36 * kOne, 0, 36 * kOne) == 0 && LoadOfGuns(0, 5, 5) == 0, "no guns, no load");
    Check(LoadOfGuns(90000000000000, 1, 3) == 30000000000000, "large amounts don't overflow");
    Check(FillOf(0, 36 * kOne) == 0 && FillOf(18 * kOne, 36 * kOne) == 50000 && FillOf(40 * kOne, 36 * kOne) == kOne, "fill");
    Check(FillOf(0, 0) == kOne, "a template that wants none is never empty");
    Check(Weakened(1000000, -70000, 0) == 300000, "nothing left");
    Check(Weakened(1000000, -70000, 50000) == 650000, "half left");
    Check(Weakened(1000000, -70000, kOne) == 1000000 && Weakened(1000000, -kOne, 0) == 0, "full, and all lost");
    Check(Weakened(-1000000, -70000, 0) == -300000 && Weakened(1000000, 50000, 0) == 1500000, "negative shares and gains");

    // Ships and planes: from the stockpile.
    Check(AmountOf("0.002", &v) && v == 200 && AmountOf("1000", &v) && v == 1000 * kOne && AmountOf("12.5", &v) && v == 1250000, "amounts");
    for (const char* wrong : {"", "-1", "1000.1", "1001", "99999999999999999999", "0.000001", "x"}) Check(!AmountOf(wrong, &v), wrong);
    rules.clear();
    problems.clear();
    ParseFile("torpedoes = { per_ship = 0.25 module = ship_torpedo }\nbombs = { per_plane = 0.002 mission = { cas strategic_bomber } }\n"
              "both = { attacking = 0.1 per_ship = 2 per_plane = 3 }\na = { per_ship = 1 mission = cas }\nb = { per_plane = 1 mission = dance }\n"
              "c = { per_ship = 1 module = x empty = { defense = -0.5 } }\nd = { per_plane = 1001 }\ne = { per_ship = 0 }\nf = { per_ship = { 1 } }\n",
              "n.txt", &rules, &problems);
    Check(rules.size() == 3 && rules[0].perShip == 25000 && !rules[0].onLand() && rules[0].modules.size() == 1, "per ship");
    Check(rules.size() == 3 && rules[1].perPlane == 200 && rules[1].missions == 0xA && rules[1].missionMask() == 0xA, "per plane and mission");
    Check(rules.size() == 3 && rules[2].onLand() && rules[2].perShip == 2 * kOne && rules[2].perPlane == 3 * kOne, "all three in one entry");
    Check(rules.size() == 3 && !(rules[2].missionMask() & 1u << 11) && (rules[2].missionMask() & 1u << 16), "training is free unless named");
    Check(HasProblem(problems, "a: mission needs per_plane") && HasProblem(problems, "b: unknown mission dance"), "missions checked");
    Check(HasProblem(problems, "c: empty is for divisions"), "empty needs divisions");
    Check(HasProblem(problems, "d: per_plane must be") && HasProblem(problems, "e: none of") && HasProblem(problems, "f: per_ship must be"), "wrong amounts");
    Check(kMissionCount == 17 && std::string(kMissions[11]) == "training", "mission order");
    Check(StockUse(200, 500, 1, 500 * kOne, 500 * kOne) == kOne, "500 planes at 0.002");
    Check(StockUse(200, 500, 2, 125 * kOne, 500 * kOne) == kOne / 2, "a quarter of the wing, two racks");
    Check(StockUse(25000, 1, 1, kOne, kOne) == 25000 && StockUse(25000, 1, 0, kOne, kOne) == 0 && StockUse(25000, 1, 1, 0, 0) == 0, "one ship");
    Check(StockUse(1000 * kOne, 1000000, 1000, kMaxStock, kMaxStock) == kMaxStock, "capped, no overflow");
    Check(AddStock(kMaxStock, 5) == kMaxStock && AddStock(3, 4) == 7, "sums are capped");

    // Planes that use it only in battle.
    rules.clear();
    problems.clear();
    ParseFile("ammo = { per_plane = 0.01 when = battle mission = { air_superiority interception } }\nbombs = { per_plane = 0.02 when = battle }\n"
              "parts = { per_plane = 0.001 when = always mission = training }\nplain = { per_plane = 1 }\na = { per_plane = 1 when = battle mission = { cas training } }\n"
              "b = { per_plane = 1 when = sometimes }\nc = { per_ship = 1 when = battle }\nd = { per_plane = 1 when = { battle } }\n"
              "e = { attacking = 0.1 when = always }\n",
              "w.txt", &rules, &problems);
    Check(rules.size() == 4 && rules[0].battle && rules[0].missionMask() == 5 && rules[0].missionMask() == kFightMissions, "fighters in battle");
    Check(rules.size() == 4 && rules[1].battle && rules[1].missionMask() == (kFightMissions | kAttackMissions), "battle without mission: all that fight or attack");
    Check(rules.size() == 4 && !rules[2].battle && rules[2].missionMask() == 1u << 11 && !rules[3].battle, "always is the default");
    Check(!(kFightMissions & kAttackMissions) && (kAttackMissions & 1u << 1) && (kAttackMissions & 1u << 3) && !(kAttackMissions & 1u << 11), "mission kinds");
    Check(HasProblem(problems, "a: when = battle: one of these missions never"), "training has no battle");
    Check(HasProblem(problems, "b: when must be") && HasProblem(problems, "d: when must be"), "always or battle only");
    Check(HasProblem(problems, "c: when needs per_plane") && HasProblem(problems, "e: when needs per_plane"), "when is for planes");
    Check(Shooting(100, 5, 3 * kOne) == 15 && Shooting(100, 50, 3 * kOne) == 100 && Shooting(100, 1, kOne / 2) == 0, "three shoot at each enemy");
    Check(Shooting(100, 0, 3 * kOne) == 0 && Shooting(0, 5, 3 * kOne) == 0 && Shooting(100, 5, 0) == 0, "nobody to shoot at");
    Check(Shooting(2000000000, INT64_MAX, INT64_MAX) == 1000000000, "no overflow");

    std::printf("equipment_consumption_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
