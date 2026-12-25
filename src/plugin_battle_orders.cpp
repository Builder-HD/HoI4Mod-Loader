// battle_orders: script reads the provinces of a country's battle orders (NOTES.md M20).
//
//   every_order_province = { country = JAP order = paradrop <effects> }
//
// runs its effects once per province of each order, in the current scope. Script has no province scope,
// so the province is a number: order_province and the values below are game variables (and numeric
// triggers) that hold the current one while the effects run, and 0 elsewhere.
//
// Orders are game state and are read without fog of war. What the player may be shown of them is up to
// the mod (attention_area's enemy_plan is the one that knows what the player has seen).
#include <windows.h>

#include <string>
#include <vector>

#include "area_select.h"
#include "engine.h"
#include "lifecycle.h"
#include "loader.h"
#include "native_script.h"

namespace {

const char* const kFeature = "battle_orders";
const char* const kOrders = "any|naval_invasion|paradrop|front_line|offensive_line|spearhead|fallback_line";  // any, then PlanKind
const char* const kOrderNames[] = {"battle", "naval invasion", "paradrop", "front line", "offensive line", "spearhead", "fallback line"};
const LocText kHeader = {"HOI4_LOADER_EVERY_ORDER_PROVINCE", "Every province of the $ORDER$ orders of $COUNTRY$:"};

struct Current {
    const Engine::BattleOrder* order;
    int number;    // of the order, from 1
    int position;  // of the province in it, from 1
    int state;
};
const Current* g_current = nullptr;  // main thread, while an every_order_province runs its effects

// Parameters: 0 order, 1 country.
void Execute(const Args& a, const Scope&, const EffectChildren& children) {
    if (!IsMainThread()) return;
    int kind = a.i(0) - 1;
    // Read first: the effects may change the orders.
    std::vector<Engine::BattleOrder> orders = Engine::BattleOrders(a.i(1));
    std::vector<int> stateOf = orders.empty() ? std::vector<int>() : AreaSelect::ProvinceStates();
    const Current* outer = g_current;  // one block may stand in another
    int number = 0;
    bool ok = true;
    for (const Engine::BattleOrder& o : orders) {
        if (kind >= 0 && (int)o.kind != kind) continue;
        ++number;
        for (size_t i = 0; ok && i < o.provinces.size(); ++i) {
            int id = o.provinces[i];
            Current now{&o, number, (int)i + 1, id < (int)stateOf.size() ? stateOf[id] : 0};
            g_current = &now;
            ok = children.run();
            g_current = outer;
        }
        if (!ok) return;
    }
}

void Tooltip(const Args& a, const Scope&, TooltipText& out) {
    int k = a.i(0);
    out.add(native_localize(kHeader, {{"ORDER", kOrderNames[k >= 0 && k < 7 ? k : 0]}, {"COUNTRY", Engine::CountryTagName(a.i(1))}}).c_str());
}

const Current* Now() { return IsMainThread() ? g_current : nullptr; }

bool Province(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->order->provinces[(size_t)c->position - 1] : 0;
    return true;
}
bool State(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->state : 0;
    return true;
}
bool Number(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->number : 0;
    return true;
}
bool Position(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->position : 0;
    return true;
}
bool Length(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? (int64_t)c->order->provinces.size() : 0;
    return true;
}
bool Source(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->order->source : 0;
    return true;
}
bool Divisions(const Args&, const Scope&, int64_t* out) {
    const Current* c = Now();
    *out = c ? c->order->divisions : 0;
    return true;
}
bool Type(const Args& a, const Scope&) {
    const Current* c = Now();
    return c && (a.i(0) == 0 || (int)c->order->kind == a.i(0) - 1);
}

}  // namespace

bool BattleOrdersInit() {
    if (!Engine::HaveBattleOrders() || !Engine::HaveScopeBlocks() || !Engine::HaveNumeric() || !AreaSelect::Available()) {
        Log("%s: required engine functions missing (orders %d, effect blocks %d, numeric triggers %d, provinces %d)", kFeature,
            Engine::HaveBattleOrders(), Engine::HaveScopeBlocks(), Engine::HaveNumeric(), AreaSelect::Available());
        return false;
    }
    ParamSpec order{"order", ParamType::Choice, true};
    order.choices = kOrders;
    bool ok = register_native_effect_block(
        {"every_order_province",
         "Runs the effects inside once per province of the battle orders of `country` (default: the country scope), in "
         "the current scope: the target of each naval invasion or paradrop, the provinces of each line. While they run, "
         "order_province and the other order_ values hold the current province and its order. `order` picks the kind. "
         "Reads the real orders, without fog of war.",
         {order, {"country", ParamType::Country, false, ScopeDefault::Country}},
         ScopeMask::Country | ScopeMask::State,
         {},
         &Execute,
         &Tooltip,
         {kHeader},
         true},
        kFeature);
    const struct {
        const char* name;
        const char* help;
        bool (*value)(const Args&, const Scope&, int64_t*);
    } kValues[] = {
        {"order_province", "In every_order_province: the current province. 0 elsewhere. Also a game variable.", &Province},
        {"order_state", "In every_order_province: the state of the current province (0: none). 0 elsewhere. Also a game variable.", &State},
        {"order_number", "In every_order_province: which order the province belongs to, from 1. 0 elsewhere. Also a game variable.", &Number},
        {"order_position", "In every_order_province: the province's place in its order, from 1. 0 elsewhere. Also a game variable.", &Position},
        {"order_length", "In every_order_province: how many provinces the order has. 0 elsewhere. Also a game variable.", &Length},
        {"order_source_province",
         "In every_order_province: the province a naval invasion or paradrop starts from (0 for lines). 0 elsewhere. Also a "
         "game variable.",
         &Source},
        {"order_divisions", "In every_order_province: how many divisions the order has. 0 elsewhere. Also a game variable.", &Divisions},
    };
    for (const auto& v : kValues)
        ok = register_native_numeric_trigger({v.name, v.help, NumericKind::Count, {}, ScopeMask::Country | ScopeMask::State, "value", v.value, nullptr},
                                             kFeature) && ok;
    ParamSpec type{"type", ParamType::Choice, true};
    type.choices = kOrders;
    ok = register_native_trigger({"order_type", "In every_order_province: true if the current order is of this kind. False elsewhere.",
                                  Form::Value, {type}, ScopeMask::Any, &Type, nullptr},
                                 kFeature) && ok;
    return ok;
}