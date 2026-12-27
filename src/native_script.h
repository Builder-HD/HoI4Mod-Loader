// Native script API: lets loader features add their own script effects and triggers.
//
//   register_native_effect({ name, help, form, params, scopes, execute, tooltip }, feature)
//   register_native_trigger({ name, help, form, params, scopes, evaluate, tooltip }, feature)
//
// Call from the feature's init (DllMain). Commands are added to the engine once the lexer is
// ready (lifecycle feature), before any script is parsed; later calls are refused. A name the
// game already has is refused too. See DEVELOPING.md "Writing a native effect or trigger" for the rules
// (determinism, trigger performance, guard triggers).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

// ===========================================================================================
// Public API for plugins
// ===========================================================================================
// Key: one identifier-like word (loc keys, names). Country: a tag (GER) or THIS/ROOT/FROM/PREV,
// resolved per evaluation. Choice: one of ParamSpec::choices ("any|own|enemy"), Args::i = index.
// Token: a key interned as an engine token at parse time (Args::i = token, Args::key = text), for
// names the evaluate callback looks up without allocating (equipment names). Text: free text,
// quoted in script if it has spaces (army names); 1-255 bytes, no braces or control characters;
// Args::key = the text.
// Int with choices: a number, or one of the words in ParamSpec::choices ("all"). A word reads as
// Args::i = kIntWord0 + its index; IntWordIndex tells them apart (-1 for a number).
// Number: a decimal such as 0.8 or -2.5 (|x| <= 1000000), kept in thousandths: Args::i = 800,
// Args::num = 0.8.
// Variables: every Int and Number, in every form (value, block, repeated, inside a Block), may also be
// written as a game variable (`province = my_target`, `days = ROOT.my_days`), and every Country as
// `var:<variable>` (as vanilla's `tag = var:x`). The core reads it per use in the scope the command
// runs in, so callbacks just see the value through Args; it can be anything (0 if unset), so check
// ranges when the callback runs. An Int is cut to a whole number, as vanilla does.
// Block: a nested `key = { <sub keys> }` with its own schema (ParamSpec::block). Its keys are read
// by the game's own clause reader, so errors carry file and line. Args::count / Args::block read it.
enum class ParamType { Int, Bool, Key, Country, Choice, Token, Text, Number, Block };
enum : int { kIntWord0 = INT32_MIN };
inline int IntWordIndex(int v) { return v >= kIntWord0 && v < kIntWord0 + 64 ? v - kIntWord0 : -1; }
enum class CommandKind { Effect, Trigger };
enum class Form { Value, Block };          // name = <value>   |   name = { key = value ... }

// Where an omitted parameter comes from (evaluated per use). If the scope does not provide it,
// effects do nothing and triggers are false (so NOT = { ... } around them is true); logged once.
enum class ScopeDefault : uint8_t {
    None,
    StrategicRegion,  // the strategic region scope's id
    State,            // the state scope's id
    Country,          // the country scope's tag
    RootCountry,      // ROOT if it is a country, else the current country scope
};

// Engine scope bits (see NOTES.md C1, scope table). 0 = any scope.
namespace ScopeMask {
enum : uint32_t {
    Any = 0,
    State = 0x2,
    Country = 0x4,
    Character = 0x8,
    Combatant = 0x10,
    Ace = 0x20,
    StrategicRegion = 0x40,
    Operation = 0x80,
    Unit = 0x100,
    IndustrialOrg = 0x200,
    PurchaseContract = 0x400,
    RaidInstance = 0x800,
    SpecialProject = 0x1000,
    Faction = 0x2000,
};
}

struct ParamSpec {
    const char* name;  // [a-z0-9_]+
    ParamType type;
    bool required;     // must be written in script (false when fromScope is set)
    ScopeDefault fromScope = ScopeDefault::None;
    const char* choices = nullptr;  // Choice: "a|b|c". Country: "any" also accepts `any`. Int: words.
    // Declared but not supported yet: writing it is a parse error ("not supported yet"), so the
    // name stays reserved for a later version instead of reading as a typo.
    bool reserved = false;
    // Int, Token or Block only: the key may be written several times; every value is kept, in script
    // order (Args::count / Args::at (Int values, Token tokens) / Args::block). Without it a second
    // value replaces the first. Args::key of a repeated Token is the last text written.
    bool repeat = false;
    // Block: the keys allowed inside (any types but Block; no scope defaults). Must outlive the
    // registration call (copied then).
    const std::vector<ParamSpec>* block = nullptr;
};

// Country parameter values below 1 are scope keywords, resolved per evaluation; kCountryAny
// (only where the parameter's choices are "any") stays as it is.
enum : int { kCountryThis = -1, kCountryRoot = -2, kCountryFrom = -3, kCountryPrev = -4, kCountryAny = -5 };

struct ParsedCommand;

struct ArgValue {
    bool present = false;
    int i = 0;
    bool b = false;
    const char* s = "";  // Key text (owned by the parsed command), "" if absent
    bool fromScope = false;  // filled in from the scope (ParamSpec::fromScope), not written in script
    const std::vector<int>* ints = nullptr;                // repeat Int: every value written
    const std::vector<ParsedCommand*>* blocks = nullptr;  // Block: every block written
    // Written as a variable: the engine's holder for it (CScopedVariable), and what it holds. A
    // command's own arguments are read before its callback runs (value is then null, i the result);
    // those of a repeated Int or inside a Block when the callback asks for them.
    void* value = nullptr;
    ParamType type = ParamType::Int;                  // Int, Number or Country
    const std::vector<void*>* values = nullptr;       // repeat Int: a holder per value, null = a number
};
class Scope;

// Typed arguments in schema order. Plain reads: safe in trigger evaluate (no allocation).
class Args {
public:
    // `scope`: the engine scope variables are read in.
    Args(const ArgValue* v, size_t n, const void* scope = nullptr) : v_(v), n_(n), scope_(scope) {}
    size_t size() const { return n_; }
    bool has(size_t i) const { return i < n_ && v_[i].present; }
    int i(size_t i) const { return i >= n_ ? 0 : v_[i].value ? variable(v_[i].value, v_[i].type) : v_[i].i; }
    bool b(size_t i) const { return i < n_ && v_[i].b; }
    const char* key(size_t i) const { return i < n_ ? v_[i].s : ""; }
    double num(size_t i) const { return this->i(i) / 1000.0; }  // Number
    // True when the value came from the scope, e.g. a region inside a strategic region block.
    // Tooltips use it to leave out what the scope's header already names.
    bool fromScope(size_t i) const { return i < n_ && v_[i].fromScope; }
    // Repeated Int / Block: how many values were written (0 if absent); a single Int counts 1.
    size_t count(size_t i) const {
        if (!has(i)) return 0;
        if (v_[i].ints) return v_[i].ints->size();
        if (v_[i].blocks) return v_[i].blocks->size();
        return 1;
    }
    int at(size_t i, size_t k) const {
        if (i >= n_ || !v_[i].ints || k >= v_[i].ints->size()) return k == 0 ? this->i(i) : 0;
        void* holder = v_[i].values && k < v_[i].values->size() ? (*v_[i].values)[k] : nullptr;
        return holder ? variable(holder, v_[i].type) : (*v_[i].ints)[k];
    }
    // The k-th block's own arguments, in its schema's order. Country values inside a block are as
    // written (a tag, or a scope keyword code): resolve them with native_country().
    Args block(size_t i, size_t k) const;

private:
    int variable(void* holder, ParamType type) const;  // its value in scope_, as Args::i stores it
    const ArgValue* v_;
    size_t n_;
    const void* scope_;
};

// Read-only view of the engine's current script scope (CEventScope). Invalid views read as 0.
class Scope {
public:
    explicit Scope(const void* engineScope) : p_((const uint8_t*)engineScope) {}
    bool valid() const { return p_ != nullptr; }
    uint32_t types() const;          // ScopeMask bits present in this scope
    int stateId() const;             // 0 if not a state scope
    int countryTag() const;          // engine tag index, 0 if not a country scope
    int strategicRegionId() const;   // 0 if not a strategic region scope
    Scope root() const;              // ROOT / FROM / PREV; invalid if unset
    Scope from() const;
    Scope prev() const;
    const void* raw() const { return p_; }

private:
    Scope link(size_t offset) const;
    const uint8_t* p_;
};

// A Country value as stored (tag, or THIS/ROOT/FROM/PREV code) resolved in a scope: the tag, or
// 0 if the keyword names no country there. kCountryAny stays as it is.
int native_country(int code, const Scope& s);

// Tooltip text builder (UTF-8). Allocation is fine here: tooltips run in UI code only.
class TooltipText {
public:
    TooltipText& add(const char* s) { text_ += s ? s : ""; return *this; }
    TooltipText& add(int v) { text_ += std::to_string(v); return *this; }
    const std::string& text() const { return text_; }
    // Numeric subjects: the scope lacks what the value is about (e.g. no area under an
    // iterator's header), so the line shows no current value.
    void markScopeMissing() { scopeMissing_ = true; }
    bool scopeMissing() const { return scopeMissing_; }
    // Effect blocks: leave out the children's lines, e.g. when the block will not run them.
    void hideChildren() { hideChildren_ = true; }
    bool childrenHidden() const { return hideChildren_; }

private:
    std::string text_;
    bool scopeMissing_ = false;
    bool hideChildren_ = false;
};

// A tooltip text a mod may translate: its localisation key and the English text used when no
// loaded localisation defines the key. Placeholders use the game's syntax: $NAME$, $NAME|Y$.
struct LocText {
    const char* key;
    const char* english;
};
struct LocArg {
    const char* name;   // placeholder name without $
    std::string value;  // text put in its place
};
// `text` with its placeholders filled in: the game's localisation of text.key if one exists
// (formatted by the game), else text.english. UI code only (tooltips): it allocates.
std::string native_localize(const LocText& text, const std::vector<LocArg>& args = {});
// The localisation of a plain key (e.g. a name key written in script), or the key itself.
std::string native_localize_key(const char* key);

struct NativeEffect {
    const char* name;
    const char* help;
    Form form;
    std::vector<ParamSpec> params;
    uint32_t scopes;  // ScopeMask bits, 0 = any
    void (*execute)(const Args&, const Scope&);
    void (*tooltip)(const Args&, const Scope&, TooltipText&);  // optional; none = no tooltip line
    std::vector<LocText> texts = {};  // the tooltip texts it uses (listed in the docs)
};

struct NativeTrigger {
    const char* name;
    const char* help;
    Form form;
    std::vector<ParamSpec> params;
    uint32_t scopes;
    // Hot path: called by AI and UI, possibly on several threads at once. No locks, no
    // allocation, no logging, game state only.
    bool (*evaluate)(const Args&, const Scope&);
    // Optional; none = generic line "<name>: <param>=<value> ...". A parameter whose scope
    // default the scope lacks (e.g. no region under an iterator's header) is absent (Args::has).
    void (*tooltip)(const Args&, const Scope&, bool negated, TooltipText&);
};

// Numeric data trigger, compared like vanilla numeric triggers (NOTES.md E1):
//   Count: whole numbers; `>`, `<`, and `=` meaning equal.
//   Ratio: fixed point 0..1 (100000 = 1.0); `<` means below, `>` and `=` both mean above (vanilla).
// Forms: `name > 0.6` when every parameter can come from scope (or there are none), and
// `name = { <params> <compareKey> > 0.6 }`. The right side may be a number or a variable.
// Commands whose parameters all come from scope and whose scopes include Country or State are
// also registered as game variables of the same name (set_variable = { x = name }).
enum class NumericKind { Count, Ratio };
struct NativeNumericTrigger {
    const char* name;
    const char* help;
    NumericKind kind;
    std::vector<ParamSpec> params;  // may be empty (value form only)
    uint32_t scopes;
    const char* compareKey;  // block form key holding the comparison: "count" / "value"
    // Hot path, same rules as NativeTrigger::evaluate. Count: the count; Ratio: 0..100000.
    // Return false if the value does not exist (unknown region etc.): the trigger is false.
    bool (*value)(const Args&, const Scope&, int64_t* out);
    // Optional; the subject of the tooltip line, e.g. "Air superiority over Bay of Biscay (42)".
    // A parameter whose scope default the scope lacks is absent (Args::has): leave it out, e.g.
    // "Air superiority of FRA" under an iterator's header. The line then shows no current value.
    void (*subject)(const Args&, const Scope&, TooltipText&);
};

// Returns false (and logs why) if the definition is invalid, the window is closed, or the name
// is already registered by the loader. Game-name conflicts are detected at engine registration.
bool register_native_effect(const NativeEffect& def, const char* feature);
bool register_native_trigger(const NativeTrigger& def, const char* feature);
bool register_native_numeric_trigger(const NativeNumericTrigger& def, const char* feature);

// --- Scope blocks and iterators (NOTES.md F5) -------------------------------------------------
// The scope a block runs its children in: one ScopeMask bit (only StrategicRegion is supported,
// id = the region id).
struct ScopeTarget {
    uint32_t type = 0;
    int id = 0;
};

// Scope block: `name = { <params> <children> }`. The block's other keys are triggers (or
// effects), vanilla or native, run in the scope `target` picks per use; when the script is parsed
// they are checked against `childScope`. A trigger is true if all children are true there (false
// without a target, so true under NOT); an effect runs them there (nothing without a target).
// Tooltip: the target's name and ":", then the children indented and evaluated in the target.
struct NativeScopeBlock {
    const char* name;
    const char* help;
    CommandKind kind;
    std::vector<ParamSpec> params;  // the block's own keys (optional ones); may be empty
    uint32_t scopes;                // where the block may be used, 0 = any
    uint32_t childScope;            // ScopeMask bit the children run in (StrategicRegion)
    // Hot path, same rules as NativeTrigger::evaluate. False: no target in this scope.
    bool (*target)(const Args&, const Scope&, ScopeTarget* out);
};

// Iterator over every object of one scope type, in id order, cloned from the game's state
// iterators (block keys and tooltips as there):
//   Any (trigger):   any_x = { count = <int> tooltip = <key> <triggers> }                as any_state
//   Every (effect):  every_x = { limit = { <triggers> } random_select_amount = <int>
//                      display_individual_scopes = yes tooltip = <key> <effects> }      as every_state
//   Random (effect): random_x = { limit = { <triggers> } tooltip = <key> <effects> }    as random_state;
//                      prioritize (state ids) is a parse error
enum class IteratorKind { Any, Every, Random };
struct NativeIterator {
    const char* name;
    const char* help;
    IteratorKind kind;
    uint32_t elements;       // ScopeMask bit of the objects iterated (StrategicRegion)
    const char* headerKey;   // Any: tooltip header localisation key (a mod may define it) ...
    const char* headerText;  // ... and the text shown when it is not localised
};

bool register_native_scope_block(const NativeScopeBlock& def, const char* feature);
bool register_native_iterator(const NativeIterator& def, const char* feature);

// --- Effect blocks ----------------------------------------------------------------------------
// `name = { <params> <children> }`: an effect whose children, only the effects named in
// `children`, run in the current scope when the execute callback calls children.run(), so the
// plugin can act before and after them. Any other key is a parse error (engine error with file
// and line) and makes that use do nothing. Tooltip: the callback's line, then the children's
// lines one level deeper, unless the callback calls TooltipText::hideChildren().
class EffectChildren {
public:
    using RunFn = bool (*)(void* self, const void* scope);
    EffectChildren(RunFn fn, void* self, const void* scope) : fn_(fn), self_(self), scope_(scope) {}
    // Runs the children in the current scope. False if they crashed (logged once).
    bool run() const { return fn_ && fn_(self_, scope_); }

private:
    RunFn fn_;
    void* self_;
    const void* scope_;
};

struct NativeEffectBlock {
    const char* name;
    const char* help;
    std::vector<ParamSpec> params;      // the block's own keys; may be empty
    uint32_t scopes;                    // ScopeMask bits, 0 = any
    std::vector<const char*> children;  // the effects allowed inside (must exist in the game); see anyChildren
    void (*execute)(const Args&, const Scope&, const EffectChildren&);
    void (*tooltip)(const Args&, const Scope&, TooltipText&);  // optional: the block's own line
    std::vector<LocText> texts = {};
    bool anyChildren = false;  // every effect that fits the scope is allowed inside; `children` stays empty
};

bool register_native_effect_block(const NativeEffectBlock& def, const char* feature);

// True once engine registration ran and every native command of `feature` was registered
// (true for features without native commands). Drives hoi4_loader_feature_<name>.
bool NativeFeatureComplete(const char* feature);
// True once NativeScriptFinalize ran (the registration window is closed).
bool NativeScriptFinalized();

// Documents an on_action that the loader fires (section "On actions" of loader_script_docs.md).
// On_action keys are dynamic in the engine, so the on_action itself needs no registration.
// Call from the feature's init, before engine registration writes the docs.
void document_on_action(const char* name, const char* feature, const char* help);

// ===========================================================================================
// Internal: core <-> engine binding (native_script.cpp / native_script_engine.cpp)
// ===========================================================================================
enum class CommandStatus { Pending, Registered, Refused };

struct Command {
    CommandKind kind;
    std::string feature;
    std::string name;
    std::string help;
    Form form;
    std::vector<ParamSpec> params;
    std::vector<std::string> paramNames;  // owns ParamSpec::name storage
    uint32_t scopes;
    void (*execute)(const Args&, const Scope&) = nullptr;
    void (*effectTooltip)(const Args&, const Scope&, TooltipText&) = nullptr;
    bool (*evaluate)(const Args&, const Scope&) = nullptr;
    void (*triggerTooltip)(const Args&, const Scope&, bool, TooltipText&) = nullptr;
    // Numeric triggers (kind == Trigger).
    bool numeric = false;
    NumericKind numericKind = NumericKind::Count;
    std::string compareKey;
    bool (*value)(const Args&, const Scope&, int64_t*) = nullptr;
    void (*subject)(const Args&, const Scope&, TooltipText&) = nullptr;
    std::vector<std::string> choiceStorage;  // owns ParamSpec::choices
    // Scope blocks and iterators (bound by native_scope_engine.cpp).
    bool scopeBlock = false;
    uint32_t childScope = 0;
    bool (*target)(const Args&, const Scope&, ScopeTarget*) = nullptr;
    bool iterator = false;
    IteratorKind iteratorKind = IteratorKind::Any;
    std::string headerKey, headerText;
    std::string keysDoc;  // iterators: the block keys the engine's template reads (set when bound)
    // Effect blocks.
    bool effectBlock = false;
    bool anyChildren = false;  // effect block: any effect inside
    std::vector<std::string> childNames;
    std::vector<int> childTokens;  // engine tokens of childNames (set at engine registration)
    void (*blockExecute)(const Args&, const Scope&, const EffectChildren&) = nullptr;
    std::vector<LocText> texts;  // translatable tooltip texts (docs)
    // Block parameters: the sub-schema of params[i] as its own command (null for other types).
    // Not registered with the engine; the binding gives it a parse-only object (engineEntry).
    std::vector<Command*> blocks;
    void* engineEntry = nullptr;

    CommandStatus status = CommandStatus::Pending;
    std::string reason;               // why refused
    int token = 0;                    // engine token of `name`
    std::vector<int> paramTokens;     // engine tokens of the parameter names
    int compareToken = 0;             // engine token of compareKey
    bool variable = false;            // also registered as a game variable
    volatile long failureLogged = 0;  // one log line per command for runtime failures
    volatile long invalidLogged = 0;
    volatile long scopeLogged = 0;    // a scope default was unavailable (logged once)
    // Timing diagnostics (NativeSetTiming): evaluations and QueryPerformanceCounter ticks.
    volatile long long evalCount = 0;
    volatile long long evalTicks = 0;

    bool ValueFormAllowed() const;    // every parameter optional or from scope
};

// Arguments parsed for one script occurrence of a command. Allocated at parse time, never freed
// (the engine may keep or copy its objects; bounded by script size).
struct ParsedCommand {
    const Command* cmd;
    std::vector<ArgValue> args;
    std::vector<std::string> storage;  // Key text
    // Repeated Int values and Block children per parameter (sized once, so the inner vectors
    // never move: ArgValue::ints / ::blocks point at them).
    std::vector<std::vector<int>> lists;
    std::vector<std::vector<ParsedCommand*>> children;
    std::vector<std::vector<void*>> holders;  // repeated Int with variables: ArgValue::values
    bool parseError = false;
    // Numeric triggers: which form was written; block form needs its compare key.
    bool valueForm = false;
    bool comparePresent = false;
};

// What the core needs from the engine; the smoke test provides a fake.
class NativeBackend {
public:
    virtual ~NativeBackend() = default;
    virtual int Intern(const char* s) = 0;                       // 0 on failure
    virtual bool EngineHas(CommandKind kind, int token) = 0;     // vanilla (or any) registration
    virtual bool Bind(Command& cmd, std::string* reason) = 0;    // add to the engine
    virtual int CountryTag(const char* text) { (void)text; return 0; }  // "GER" -> tag, 0 if unknown
    // The game's localisation of key with $NAME$ arguments; false if it has no entry.
    virtual bool Localize(const char* key, const std::vector<LocArg>& args, std::string* out) {
        (void)key, (void)args, (void)out;
        return false;
    }
    // A variable's holder evaluated in an engine scope (fixed point, 100000 = 1).
    virtual bool EvalValue(void* holder, const void* engineScope, int64_t* out) {
        (void)holder, (void)engineScope, (void)out;
        return false;
    }
    // The country a variable's value names: its tag, 0 if it is none.
    virtual int CountryFromValue(int64_t value) { (void)value; return 0; }
};

// Engine registration for all pending commands; closes the window; writes the docs file
// (docsPath may be empty to skip). Returns the number registered.
int NativeScriptFinalize(NativeBackend& backend, const std::wstring& docsPath);
std::string NativeScriptDocs();          // the docs file content
const std::vector<Command*>& NativeCommands();

// Parse-time helpers (binding): find the parameter for a key token; set it from value text.
int NativeParamIndex(const Command& cmd, int keyToken);
ParsedCommand* NativeNewParsed(const Command& cmd);
// Converts text by the parameter's type. Returns false and fills *error on a type error.
bool NativeSetArg(ParsedCommand& pc, size_t index, const char* text, std::string* error);
// Is `text` a variable for this parameter (see "Variables" above)? Then the binding reads it with the
// game's own reader and hands the holder to NativeSetVariable instead of calling NativeSetArg.
bool NativeIsVariable(const ParamSpec& spec, const char* text);
void NativeSetVariable(ParsedCommand& pc, size_t index, void* holder, const char* text);
// Block parameters: adds a parsed (and validated) child block. False and *error if index is not a
// Block parameter, the child is invalid, or a non-repeat block was already written.
bool NativeAddBlock(ParsedCommand& pc, size_t index, ParsedCommand* child, std::string* error);
// All required parameters present and no parse error. Logs the first problem per command.
bool NativeValidate(ParsedCommand& pc);

// Runtime helpers (binding): run callbacks under SEH; log once per command on failure.
void NativeExecute(const ParsedCommand* pc, const void* engineScope);
// Effect blocks: the execute callback with the block's children.
void NativeExecuteBlock(const ParsedCommand* pc, const void* engineScope, const EffectChildren& children);
// Effect blocks: is `token` one of the effects allowed inside?
bool NativeIsChild(const Command& cmd, int token);
bool NativeEvaluate(const ParsedCommand* pc, const void* engineScope);
// Tooltip text (UTF-8, no trailing newline). Triggers without a tooltip callback get the
// generic line; effects without one get "". `childrenHidden` (optional): an effect block's
// callback asked to leave out its children's lines.
std::string NativeTooltip(const ParsedCommand* pc, const void* engineScope, bool negated, bool* childrenHidden = nullptr);

// Scope blocks: the target for this use. False if a scope default is missing, the callback finds
// none or crashed (logged once).
bool NativeScopeTarget(const ParsedCommand* pc, const void* engineScope, ScopeTarget* out);

// Numeric triggers. Value: false if a scope default is missing, the callback says the value does
// not exist, or it crashed (all logged once).
bool NativeNumericValue(const ParsedCommand* pc, const void* engineScope, int64_t* out);
enum class CompareOp { Greater, Less, Equal };
// The engine's comparison semantics (see NativeNumericTrigger).
bool NativeCompare(NumericKind kind, CompareOp op, int64_t value, int64_t rhs);
// "Air superiority over Bay of Biscay (42) above 60% (currently 64%)". rhsKnown = false when the
// right side could not be evaluated (shown as "?").
std::string NativeNumericTooltip(const ParsedCommand* pc, const void* engineScope, bool negated, CompareOp op, int64_t rhs,
                                 bool rhsKnown);
// Fixed point (100000 = 1) as text: Ratio -> "64%", Count -> "3".
std::string NativeFormatNumber(NumericKind kind, int64_t v);

// Timing diagnostics for numeric triggers, scope blocks and iterators (loader_config.ini
// [diagnostics] trigger_timing = 1). NativeTimingAdd records one evaluation of `ticks`
// QueryPerformanceCounter ticks.
void NativeSetTiming(bool on);
bool NativeTimingEnabled();
void NativeTimingAdd(const Command& c, long long ticks);

// Test hook: forget everything (smoke test only).
void NativeScriptResetForTests();

// native_script_engine.cpp: the real backend. Called once from the lexer-ready callback.
void NativeScriptRegisterWithEngine();
