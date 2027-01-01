// Byte signatures and string anchors for engine-tier features.
//
// SIG(name, "hex ?? hex ..."): must match exactly once in hoi4.exe's .text. ?? = wildcard (rel32
//   call targets, RIP displacements, stack/struct offsets read at runtime).
// ANCHOR(name, "text"): a NUL-terminated string in .rdata referenced by exactly one
//   `lea r, [rip+x]` in .text; the referencing code is the anchor.
//
// tools/check_signatures.py reads every SIG/ANCHOR line and checks it against hoi4.exe copies.
// Keep one per line with the pattern as a single string literal. Offsets noted below are from
// the start of the match. Addresses are 1.19.3 for orientation only.
#pragma once

// sigreport.cpp defines these three macros itself before including this file, to list every
// entry for the read-only scan of unlisted builds.
#ifndef SIG
#define SIG(name, pattern) static const char name[] = pattern;
#endif
#ifndef ANCHOR
#define ANCHOR(name, text) static const char name[] = text;
#endif

// --- PhysFS (engine_probe) -----------------------------------------------------------------
// doOpen(): UTF-8 path -> CreateFileW. Function start. (0x142513a20)
SIG(kSigPhysfsDoOpen, "40 55 41 56 41 57 48 83 EC 40 48 8D 6C 24 40 48 89 5D 20 45 8B F0 48 89 75 28 44 8B FA 48 89 7D 30 48 8B D9 48 85 C9 0F 84")
// __PHYSFS_platformOpenRead(): the call to doOpen is the E8 at +15. (0x142514720)
SIG(kSigPhysfsOpenRead, "48 83 EC 28 BA 00 00 00 80 41 B8 03 00 00 00 E8 ?? ?? ?? ?? 33 C9 48 83 F8 FF 48 0F 44 C1 48 83 C4 28 C3")
static const size_t kSigPhysfsOpenReadCallOffset = 15;

// --- Game lifecycle ------------------------------------------------------------------------
// In-game idler "game entered": runs for a new game and for a loaded save; fires on_startup
// only when !IsLoadedFromSave(gamestate). Function start. (0x140dd9b20)
SIG(kSigGameEntered, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 55 41 56 41 57 48 8D 6C 24 C9 48 81 EC 00 01 00 00 48 8B F9 E8 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? E8 ?? ?? ?? ?? E8")
// void CApplication::DoFrame(bool topLevel): one frame on the main thread (events, current idler,
// whose session executes commands, including the hourly tick). CApplication::Run calls it with
// true; long ticks call it with false to keep the UI alive. Function start. (0x14222eeb0)
SIG(kSigAppDoFrame, "40 53 55 56 57 41 56 48 83 EC 70 0F 29 74 24 60 0F 29 7C 24 50 44 0F 29 44 24 40 44 0F B6 F2 48 8B F1 48 8D 3D ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 74 ?? 80 3D ?? ?? ?? ?? 00 75 ?? E8 ?? ?? ?? ?? 84 C0 75 ??")
// bool CGameState::IsLoadedFromSave() { return this->_bLoaded; } (0x1401e2930)
SIG(kSigIsLoadedFromSave, "0F B6 81 34 0A 00 00 C3")
// CSetGlobalFlagEffect::Execute: mov rax,[gamestate]; ...; mov rdi,[rax+<flags>].
// +3: rel32 of the gamestate pointer (insn ends at +7). +0x24: disp32 of the flags member.
SIG(kSigGameStateAndFlags, "48 8B 05 ?? ?? ?? ?? 48 8D 8D 50 01 00 00 45 33 C9 C6 44 24 20 00 4C 8B C6 48 8D 94 24 88 00 00 00 48 8B B8 ?? ?? ?? ??")
static const size_t kSigGameStatePtrRel = 3, kSigGameStateFlagsDisp = 0x24;

// --- Lexer tokens --------------------------------------------------------------------------
// Sets the "lexer synchronized initialized" byte at its end; dynamic tokens may be created only
// afterwards. Hooked to register native effects at the right moment. Function start. (0x140176f30)
SIG(kSigLexerSync, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 B0 F2 FF FF 48 81 EC 50 0E 00 00 48 8D 8D 20 05 00 00 E8 ?? ?? ?? ?? 90 33 F6 89 74 24 20 45 33 C9 4C 8D 05")
// int* Intern(int* outToken, const StringView* s): string -> (possibly new) token. (0x1424bb460)
SIG(kSigTokenIntern, "48 89 5C 24 10 57 48 83 EC 40 80 3D ?? ?? ?? ?? 00 48 8B FA 48 8B D9 75 ?? 80 3D ?? ?? ?? ?? 00 74 ?? 80 3D ?? ?? ?? ?? 00 75")
// const std::string* TokenToString(int token). (0x1424bc260)
SIG(kSigTokenToString, "40 53 48 83 EC 30 48 63 D9 80 3D ?? ?? ?? ?? 00 75 05 E8 ?? ?? ?? ?? 3B 1D ?? ?? ?? ?? 7E")

// --- Global flags --------------------------------------------------------------------------
// void SetFlag(CScriptFlags* flags, int token, short value, short days). (0x140cbfea0)
SIG(kSigFlagSet, "48 89 5C 24 08 57 48 83 EC 20 41 0F B7 F9 41 8B D8 E8 ?? ?? ?? ?? 66 89 58 28 66 85 FF 7E 04 66 89 78 2A")
// void ClearFlag(CScriptFlags* flags, int token): linear search (entries 0x30 bytes, token at
// +8) then erase. (0x140cbfe60)
SIG(kSigFlagClear, "48 63 41 14 45 33 C0 85 C0 7E ?? 4C 8D 51 08 4C 8B C8 49 8B 02 41 8B C8 48 83 C0 08 0F 1F 40 00 39 10 74 ?? 41 FF C0 48 FF C1 48 83 C0 30 49 3B C9 7C ?? C3")

// --- Strategic regions ---------------------------------------------------------------------
// const std::string* CStrategicRegion::GetNameKey(): custom name (+0x38, size +0x48) if set,
// else template(+0x30)->nameKey(+0x20). Whole function. (0x140e23410)
SIG(kSigRegionGetNameKey, "48 83 79 48 00 75 09 48 8B 41 30 48 83 C0 20 C3 48 8D 41 38 C3")
// Region by id inside a trigger: if (1 <= id < gs->regionCount) return gs->regions[id].
// +0x0e: disp32 of regionCount, +0x17: disp32 of regions array. (0x1413a78a3)
SIG(kSigRegionArray, "48 8B C2 48 C1 E8 3F 48 03 D0 83 FA 01 7C ?? 3B 93 ?? ?? ?? ?? 7D ?? 48 8B 83 ?? ?? ?? ?? 48 63 CA 48 8B 04 C8")
static const size_t kSigRegionCountDisp = 0x11, kSigRegionArrayDisp = 0x1a;

// --- Map / UI ------------------------------------------------------------------------------
// Map manager getter followed by its "names dirty" setter (*(u16*)(this+0x81) = 0x101), the same
// refresh set_state_name triggers. +3: rel32 of the manager pointer. (0x140e139b0)
SIG(kSigMapManagerDirty, "48 8B 05 ?? ?? ?? ?? C3 CC CC CC CC CC CC CC CC 66 C7 81 81 00 00 00 01 01 C3")
static const size_t kSigMapManagerPtrRel = 3;

// --- Localisation --------------------------------------------------------------------------
// std::string* Localize(std::string* out, const char* key, CPdxLocalizeKeyValuePair* args, int n).
// (0x142245e60) Arguments fill $NAME$ (FUN_142248c20 matches the name, FUN_1422479f0 formats):
// pair stride 0x68 = { int type @0 (1 = std::string value), const char* key @8, std::string key
// @0x10, std::string value @0x30, union @0x60 }; an unmatched $NAME$ is localised as a key.
SIG(kSigLocalize, "48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 50 45 33 FF 41 8B E9 44 38 3D ?? ?? ?? ?? 4D 8B F0 48 8B F2 48 8B F9 74")

// --- Script parsing / engine strings (native effect and trigger API) -----------------------
// void ReadString(CParser* p, std::string* out, bool allowNewline): copies the current value's
// text ("Unreadable String" error for multi-line text unless allowed). (0x1424c0ab0)
SIG(kSigParserReadString, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 40 41 0F B6 D8 48 8B FA 48 8B F1 0F 57 C0 0F 11 44 24 20 66 0F 6F 0D ?? ?? ?? ?? F3 0F 7F 4C 24 30 C6")
// void Unexpected(CParser* p): reports "Unexpected token" (file/line in error.log) and skips the
// value, as set_province_name does for unknown keys. (0x1424c2060)
SIG(kSigParserUnexpected, "40 53 48 83 EC 40 48 8B D9 0F 57 C0 0F 11 44 24 20 B9 20 00 00 00 E8 ?? ?? ?? ?? 48 89 44 24 20 66 0F 6F 05 ?? ?? ?? ?? F3 0F 7F 44 24 30 0F 10")
// std::string* Construct(std::string* raw, const char* p, size_t n): builds an engine-owned
// string on raw storage (used by Localize for its result). (0x14011d970)
SIG(kSigStringConstruct, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 41 56 48 83 EC 20 48 BE FF FF FF FF FF FF FF 7F 49 8B D8 48 8B EA 4C 8B F1 4C 3B C6 0F 87")

// --- Effect registry -----------------------------------------------------------------------
// set_province_name's static registration stub references its help text:
//   mov rbx,[registry]; ... lea rcx,[help]; mov [rax+8],rcx; lea rcx,[entry vtable];
//   mov [rax],rcx; mov r8,rax; mov edx,<token>; mov rcx,rbx; add rsp,20; pop rbx; jmp Register
ANCHOR(kAnchorRenameProvinceHelp, "set_province_name = { id = <province id> name = <string> } - Set name for a province")

// --- Trigger registry ----------------------------------------------------------------------
// has_global_flag's registration stub (same shape as the effect stub, 0x18-byte entry with a
// byte flag at +0x10): lea rcx,[help] at A; mov byte [rax+10h],1; mov [rax+8],rcx;
// lea rcx,[entry vtable] at A+0x0f; ...; mov edx,<token> at A+0x1c; ...; jmp Register at A+0x29;
// mov rbx,[registry] at A-0x2c.
ANCHOR(kAnchorGlobalFlagTriggerHelp, "has global flag been set.Check flag val date set and days since set.\nExample: has_global_flag = test_flag\nhas_global_flag = { \n\tflag = <name> (mandatory)\n\tvalue < <int> (optional)\n\tdate > <date> (optional)\n\tdays > <int> (optional)\n}")

// --- On actions / session (game_loaded; NOTES.md Part D) ------------------------------------
// In the game-entered function, new games only: build a scope for the local player, use it,
// destroy it:
//   xor edx,edx; lea rcx,[scope]; call CEventScope::CEventScope(scope, seed)   ; E8 at +0x06
//   mov edx,<observer tag offset>; mov eax,<player tag offset>                ; imm32 at +0x0d / +0x12
//   cmp dword [rsi+<player tag offset>],0; cmovg edx,eax; add rdx,rsi; mov r8b,1
//   lea rcx,[scope]; call SetCountry(scope, const int* tag, bool)              ; E8 at +0x2a
//   call ...; lea rdx,[scope]; mov rcx,rax; call ...; nop
//   lea rcx,[scope]; call CEventScope::~CEventScope(scope)                     ; E8 at +0x45
// (0x140dd9cf2)
SIG(kSigPlayerScope, "33 D2 48 8D 4D ?? E8 ?? ?? ?? ?? 90 BA ?? ?? 00 00 B8 ?? ?? 00 00 83 BE ?? ?? 00 00 00 0F 4F D0 48 03 D6 41 B0 01 48 8D 4D ?? E8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 55 ?? 48 8B C8 E8 ?? ?? ?? ?? 90 48 8D 4D ?? E8 ?? ?? ?? ??")
static const size_t kSigPlayerScopeCtorCall = 0x06, kSigPlayerScopeObserverImm = 0x0d, kSigPlayerScopePlayerImm = 0x12,
                    kSigPlayerScopePlayerDisp = 0x18, kSigPlayerScopeSetCountryCall = 0x2a, kSigPlayerScopeDtorCall = 0x45;
// Same function, before on_startup: if (!IsLoadedFromSave(gs)) { seed = SyncedRandom(file, line);
// CEventScope scope(seed & 0x7fffffff); ... }. SyncedRandom is the OOS-checked game RNG.
// E8 at +0x1c: SyncedRandom(const char* file, int line); E8 at +0x2b: CEventScope ctor. (0x140dd9d44)
SIG(kSigOnStartupSeed, "48 8B CE E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? BA ?? ?? 00 00 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 0F BA F0 1F 8B D0 48 8D 4D ?? E8 ?? ?? ?? ??")
static const size_t kSigOnStartupSeedRandomCall = 0x1c, kSigOnStartupSeedCtorCall = 0x2b;
// Same function: list = Find(db, std::string("on_startup")); Fire(db, list, &scope, false).
// +3: rel32 of the COnActionDataBase* global; +0x21: rel32 of the "on_startup" literal (checked);
// E8 at +0x44: Find(db, const std::string*); E8 at +0x56: Fire(db, list, scope, bool). (0x140dd9dd3)
SIG(kSigOnStartupFire, "48 8B 1D ?? ?? ?? ?? 0F 57 C0 0F 11 44 24 ?? 66 0F 6F 0D ?? ?? ?? ?? F3 0F 7F 4C 24 ?? F2 0F 10 05 ?? ?? ?? ?? F2 0F 11 44 24 ?? 0F B7 05 ?? ?? ?? ?? 66 89 44 24 ?? C6 44 24 ?? 00 48 8D 54 24 ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B D0 45 33 C9 4C 8D 45 ?? 48 8B CB E8 ?? ?? ?? ??")
static const size_t kSigOnStartupFireDbRel = 3, kSigOnStartupFireNameRel = 0x21, kSigOnStartupFireFindCall = 0x44,
                    kSigOnStartupFireFireCall = 0x56;
// playsession_start telemetry: session = idler->vtable[+disp32 at +8](); "hot_join" =
// session->bIsHotjoin (disp32 at +0x1c). (0x14021c06a)
SIG(kSigSessionHotjoin, "48 8B 06 48 8B CE FF 90 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 80 B8 ?? ?? ?? ?? 00 48 0F 45 D1")
static const size_t kSigSessionGetterDisp = 8, kSigSessionHotjoinDisp = 0x1c;
// Same telemetry: server = session->server (disp8 at +0xf), then dynamic_cast to CNetworkServer /
// CProxyServer ("multiplayer"). (0x14021bcad)
SIG(kSigSessionServer, "48 8B 06 48 8B CE FF 90 ?? ?? ?? ?? 48 8B 58 ?? C7 44 24 20 00 00 00 00 4C 8D 0D ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 33 D2 48 8B CB E8")
static const size_t kSigSessionServerDisp8 = 0xf;
// const std::string* CountryTagName(const int* tag): "FRA" etc. (the telemetry's "nation" field
// and many UI texts use it). Function start. (0x140bb4e70)
SIG(kSigCountryTagName, "40 53 48 83 EC 30 48 83 3D ?? ?? ?? ?? 00 48 8B D9 0F 84 ?? ?? ?? ?? 83 39 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 75")

// CCountryTag from text (FUN_140bb4640): first the static tag database, db = [rip+disp32 at
// +0x15] (insn +0x12, 7 bytes), lookup(db, const std::string*) -> tag or -1 = E8 at +0x1e (a hash
// map read, FUN_14071bc80); then event targets. Used to parse literal tags such as GER.
SIG(kSigCountryTagFromText, "40 53 56 57 48 83 EC 30 33 DB 48 8B F9 89 19 48 8B F2 48 8B 0D ?? ?? ?? ?? 48 85 C9 74 ?? E8 ?? ?? ?? ?? 89 07 85 C0 0F 8F")
static const size_t kSigTagDbInsn = 0x12, kSigTagLookupCall = 0x1e;

// --- Data triggers: region_control (NOTES.md E1/E2) -----------------------------------------
// Region panel air superiority bar: country = TagToCountry(&tag) (E8 at +4); air = CountryAir(country)
// (E8 at +0xc); entry = AirRegionEntry(air, region) (E8 at +0x1b) = { int64 our, int64 enemy }.
// (0x1418811e8)
SIG(kSigAirSuperiorityUi, "48 8D 0C 38 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 49 8B 96 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 89 85 ?? ?? ?? ?? 48 8B 70 08 48 8B 38 4C 8D 04 37 4D 85 C0 7E ?? 48 B9 FE FF FF FF FF FF FF 7F")
static const size_t kSigAirUiTagToCountry = 4, kSigAirUiCountryAir = 0xc, kSigAirUiRegionEntry = 0x1b;
// has_naval_control evaluate: naval = region->[disp32 at +0x16]. (0x140528a50)
SIG(kSigNavalControlEval, "40 53 48 83 EC 30 48 8B DA E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B 88 ?? ?? ?? ?? 48 85 C9 74 ?? 48 8D 53 08 E8 ?? ?? ?? ?? 83 F8 01 0F 94 C0")
static const size_t kSigNavalRegionDisp = 0x16;
// Naval control sums (FUN_141003f50): entries naval+0x40 (count +0x4c, 0x50 bytes, tag at +0,
// dominance int64 at +0x20); country = TagToCountry(entry) (E8 at +0x3f); relation =
// country->[disp32 +0x47]->relations(+8)[TagIndex(&tag) (E8 at +0x59)]; IsFriendly(relation)
// (E8 at +0x6c) -> friendly, else at war if relation->[disp32 +0x7e] war && !war[+0x49]. (0x141003f5a)
SIG(kSigNavalSums, "48 8B 71 40 45 33 FF 48 63 41 4C 41 8B FF 48 89 6C 24 58 41 8B DF 48 8B 69 78 4C 89 64 24 60 4C 8D 24 80 4C 89 6C 24 68 49 C1 E4 04 4C 8B EA 4C 03 E6 49 3B F4 74 ?? 4C 89 74 24 20 48 8B CE E8 ?? ?? ?? ?? 4C 8B B0 ?? ?? ?? ?? 45 39 7D 00 75 05 41 8B C7 EB 08 49 8B CD E8 ?? ?? ?? ?? 48 63 C8 49 8B 46 08 4C 8B 34 C8 49 8B CE E8 ?? ?? ?? ?? 84 C0 74 06 48 03 5E 20 EB 16 49 8B 86 ?? ?? ?? ?? 48 85 C0 74 0A 44 38 78 49 75 04 48 03 7E 20 48 83 C6 50")
static const size_t kSigNavalSumsTagToCountry = 0x3f, kSigNavalSumsDiplomacyDisp = 0x47, kSigNavalSumsTagIndex = 0x59,
                    kSigNavalSumsIsFriendly = 0x6c, kSigNavalSumsWarDisp = 0x7e;

// --- Data triggers: military_counts (NOTES.md E1/E2) ----------------------------------------
// divisions_in_state: state = gamestate->[disp32 +0x12][id], count [disp32 +9]. (0x1403ec5b6)
SIG(kSigStateArray, "48 8B 05 ?? ?? ?? ?? 3B 98 ?? ?? ?? ?? 7D 0D 48 8B 80 ?? ?? ?? ?? 48 8B 14 D8 EB 02 33 D2 48 85 D2 0F 85 ?? ?? ?? ?? 41 B9 00 10 00 00 41 B8 ?? ?? 00 00 48 8D 15 ?? ?? ?? ?? 48 8D 4C 24 ?? E8 ?? ?? ?? ?? 48 8B F0 48 8D 54 24")
static const size_t kSigStateCountDisp = 9, kSigStateArrayDisp = 0x12;
// divisions_in_state unit loop: provinces state->[disp8 +3] (count [disp8 +7]); land units
// province->[disp32 +0x1a] (count [disp32 +0x21]); owner tag unit->[disp32 +0x38]. (0x1403ec7ee)
SIG(kSigStateLandUnits, "4C 8B 72 ?? 48 63 42 ?? 4D 8D 3C C6 4D 3B F7 74 ?? 90 49 8B 06 33 DB 48 8B B8 ?? ?? ?? ?? 48 63 80 ?? ?? ?? ?? 48 8D 34 C7 48 3B FE 74 ?? 0F 1F 40 00 48 8B 0F 48 81 C1 ?? ?? ?? ?? 8B 01 41 8B 55 08 3B C2")
static const size_t kSigLandProvincesDisp = 3, kSigLandProvinceCountDisp = 7, kSigLandUnitsDisp = 0x1a,
                    kSigLandUnitCountDisp = 0x21, kSigLandOwnerDisp = 0x38;
// ships_in_area: region array/count (disp32 +0x19 / +9), provinces region->[disp8 +0x63] (count
// [disp8 +0x32]), naval units province->[disp32 +0x83] (count [disp32 +0x6d]), owner
// unit->[disp32 +0x92]; ships of a naval unit: E8 at +0xb6 -> array, count at [+0xc]. (0x1403eee00)
SIG(kSigShipsInArea, "48 8B 15 ?? ?? ?? ?? 3B 82 ?? ?? ?? ?? 0F 8D ?? ?? ?? ?? 48 8B C8 48 8B 82 ?? ?? ?? ?? 48 8B 0C C8 48 89 4C 24 ?? 48 85 C9 0F 84 ?? ?? ?? ?? 48 63 41 ?? 48 89 84 24 ?? ?? ?? ?? 48 85 C0 0F 8E ?? ?? ?? ?? 48 89 74 24 ?? 4C 89 64 24 ?? 45 33 E4 4C 89 74 24 ?? 4C 89 7C 24 ?? 0F 1F 44 00 00 48 8B 41 ?? 33 F6 4E 8B 34 E0 4D 63 BE ?? ?? ?? ?? 4D 85 FF 0F 8E ?? ?? ?? ?? 66 0F 1F 44 00 00 49 8B 86 ?? ?? ?? ?? 41 8B 55 08 48 8B 3C F0 48 8D 8F ?? ?? ?? ?? 8B 01 3B C2 74 ?? 85 C0 74 ?? 85 D2 74 ?? E8 ?? ?? ?? ?? 84 C0 74 ?? 83 7D 58 00 48 8B CF 74 ?? E8 ?? ?? ?? ?? 4C 63 40 0C")
static const size_t kSigShipsRegionCountDisp = 9, kSigShipsRegionArrayDisp = 0x19, kSigShipsProvinceCountDisp = 0x32,
                    kSigShipsProvincesDisp = 0x63, kSigShipsNavalCountDisp = 0x6d, kSigShipsNavalUnitsDisp = 0x83,
                    kSigShipsOwnerDisp = 0x92, kSigShipsShipsCall = 0xb6;
// province->AddCombat(combat): combats province->[disp32 +0x22], count [disp32 +0x16]. (0x140e797f0)
SIG(kSigProvinceAddCombat, "48 89 6C 24 20 41 56 48 83 EC 20 48 8B E9 4C 8B F2 33 C9 4C 63 8D ?? ?? ?? ?? 45 85 C9 7E ?? 48 8B 85 ?? ?? ?? ?? 33 D2 4C 39 30")
static const size_t kSigProvinceCombatCountDisp = 0x16, kSigProvinceCombatsDisp = 0x22;
// unit->AddCombat(combat): combats unit->[disp32 +0x23], count [disp32 +0xe]. (0x140bf9670)
SIG(kSigUnitAddCombat, "48 89 6C 24 20 41 56 48 83 EC 20 4C 63 89 ?? ?? ?? ?? 45 33 C0 4C 8B F2 48 8B E9 45 85 C9 7E ?? 48 8B 81 ?? ?? ?? ?? 33 D2 0F 1F 80 00 00 00 00 4C 39 30")
static const size_t kSigUnitCombatCountDisp = 0xe, kSigUnitCombatsDisp = 0x23;
// num_planes_stationed_in_regions: air = CountryAir(country) (E8 at +0xa); wings air->[disp8 +0x12]
// (count [disp8 +0x16]); region = WingBaseRegion(wing) (E8 at +0x2f), region id [disp8 +0x3b];
// planes = WingPlanes(wing) (E8 at +0x68). (0x1403d1897)
SIG(kSigPlanesStationed, "E8 ?? ?? ?? ?? 48 8B C8 33 F6 E8 ?? ?? ?? ?? 48 8B 58 ?? 48 63 40 ?? 4C 8D 34 C3 49 3B DE 74 ?? 48 89 6C 24 ?? 0F 1F 40 00 48 8B 2B 48 8B CD E8 ?? ?? ?? ?? 33 D2 33 C9 44 8B 48 ?? 48 63 47 ?? 85 C0 7E ?? 4C 8B C0 48 8B 47 ?? 44 39 08 74 ?? FF C2 48 FF C1 48 83 C0 04 49 3B C8 7C ?? EB ?? 83 FA FF 74 ?? 48 8B CD E8 ?? ?? ?? ?? 03 F0")
static const size_t kSigPlanesTagToCountry = 0, kSigPlanesCountryAir = 0xa, kSigPlanesWingsDisp = 0x12,
                    kSigPlanesWingCountDisp = 0x16, kSigPlanesWingRegion = 0x2f, kSigPlanesRegionIdDisp = 0x3b,
                    kSigPlanesWingPlanes = 0x68;
// CCountry::DailyUpdate "army.daily": the divisions list country->[disp32 at lea+0x17], count
// [disp32 at lea+0x1e]; checked with kCodeArmyDailyLoop at lea+0x14.
ANCHOR(kAnchorArmyDaily, "army.daily")
static const size_t kArmyDailyLoopFromLea = 0x14, kArmyDailyListDisp = 0x17, kArmyDailyCountDisp = 0x1e;

// Flag get-or-create stores the current game date: date = gamestate->[disp32 +9] (hours).
// (0x140cbf8f5)
SIG(kSigGameDate, "48 8B 05 ?? ?? ?? ?? 8B 88 ?? ?? ?? ?? 89 4C 33 18 48 8B 45 08 48 03 C3 E9")
static const size_t kSigGameDateDisp = 9;

// --- Data triggers: production_data (NOTES.md E2) -------------------------------------------
// Equipment reference by name (has_equipment's resolver): if the database global (rip rel32 at
// +0x26, cmp qword ...,0 at +0x23, length 8) is set, def = Lookup(DbGetter() (E8 at +0x2d),
// token) (E8 at +0x37); a def counts only if its byte [disp8 +0x47] is set. (0x1413b0970)
SIG(kSigEquipmentLookup, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 60 49 8B E8 48 8B F2 48 8B F9 8B 1A 85 DB 74 ?? 48 83 3D ?? ?? ?? ?? 00 74 ?? E8 ?? ?? ?? ?? 8B D3 48 8B C8 E8 ?? ?? ?? ?? 48 89 47 10 48 85 C0 74 ?? 80 78 ?? 00")
static const size_t kSigEquipDbCmp = 0x23, kSigEquipDbGetter = 0x2d, kSigEquipLookup = 0x37, kSigEquipValidDisp = 0x47;
// production.daily_serial line loop: lines production->[disp8 +3] ... line->[disp8 +0x2a] is the
// amount still to build (-1 = unlimited; "Deleting non productive line" when 0), NOT factories.
// (0x140e67130)
SIG(kSigProductionLineFactories, "48 8B 43 ?? 48 8B 0C 07 48 8B 01 FF 50 50 48 8B 43 ?? 48 8B 0C 07 48 8B 01 FF 90 F0 00 00 00 48 8B 43 ?? 48 8B 0C 07 44 39 71 ?? 75")
static const size_t kSigLineFactoriesListDisp = 3;
// Production::SetLineFactories (0x140e611b0) tail: the assigned factories are split into two line
// fields, mov [rdi+disp8 +4],edx; mov [rdi+disp8 +7],ecx (and re-zeroed via disp8 +0xe); the rest of
// the requested count (+0x15, disp32) is queued ("nNewQueuedFactories >= 0").
SIG(kSigLineAssignFactories, "2B CA 89 57 ?? 89 4F ?? 85 D2 79 ?? C7 47 ?? 00 00 00 00 8B 9F ?? ?? ?? ?? 2B D9 2B DA")
static const size_t kSigAssignFieldA = 4, kSigAssignFieldB = 7, kSigAssignFieldAAgain = 0xe;
// "production.daily_serial" profiler zone; kCodeProductionDaily at lea+0x13: lines
// production->[disp8 +0x1d] (count [disp8 +0x21]).
ANCHOR(kAnchorProductionDaily, "production.daily_serial")
static const size_t kProductionDailyCodeFromLea = 0x13, kProductionDailyLinesDisp = 0x1d, kProductionDailyCountDisp = 0x21;

// --- production_line_pause (NOTES.md Part X) -------------------------------------------------
// The production line item's factory +/- click (0x141dea6d0 on 1.20), after the step: requested =
// line->[disp32 +3]; new = requested + step; max = line->vtable[disp8 +0x12](). A decrease that
// would leave 0 or less is clamped to mov ebx,1 (imm32 at +0x26); ebx -= requested is the step the
// CAddProductionLineFactoriesCommand gets (its own check accepts 0 .. max).
SIG(kSigLineFactoriesClamp, "41 8B BE ?? ?? ?? ?? 8D 34 1F 49 8B 06 49 8B CE FF 50 ?? 85 DB 7E 08 3B F0 7E 15 8B D8 EB 0B 79 0B 85 F6 7F 0B BB 01 00 00 00 2B DF 85 DB 74")
static const size_t kSigClampRequestedDisp = 3, kSigClampMaxSlotDisp = 0x12, kSigClampMinImm = 0x26;
// CMilitaryProductionLine's daily efficiency loss (0x1419c61c0 on 1.20), function start: every
// factory slot i in [line->[disp8 +0x13] (assigned), line->vtable[disp8 +0x16]() (max)) loses
// EFFICIENCY_LOSS_PER_UNUSED_DAY (int, rip rel32 at +0x33, insn ends +0x37) << imm8 +0x3a from
// line->[disp32 +0x28] (int64 per slot). Its only reader of that define.
SIG(kSigLineEfficiencyLoss, "48 89 5C 24 08 57 48 83 EC 20 48 8B 01 48 8B D9 48 63 79 ?? FF 50 ?? 4C 63 C0 85 C0 7E 28 33 C0 48 3B C7 7C 19 48 8B 8B ?? ?? ?? ?? 48 8D 14 C1 48 63 0D ?? ?? ?? ?? 48 C1 E1 ?? 48 29 0A 48 FF C0 49 3B C0 7C DA")
// The line's current efficiency (0x1419c25c0 on 1.20), function start: Average(line, out,
// line->[disp8 +9] (used slots)) (E8 at +0xd), the mean of the first n slots, 0 when n is 0. The
// production view's efficiency bar and tooltip read it (and the AI's line evaluation).
SIG(kSigLineEfficiency, "40 53 48 83 EC 20 44 8B 41 ?? 48 8B DA E8 ?? ?? ?? ?? 48 8B C3 48 83 C4 20 5B C3")
static const size_t kSigEffUsedDisp = 9, kSigEffAverageCall = 0xd;
static const size_t kSigLossAssignedDisp = 0x13, kSigLossMaxSlotDisp = 0x16, kSigLossSlotsDisp = 0x28, kSigLossDefineInsn = 0x30,
                    kSigLossShift = 0x3a;

// --- Scope blocks and iterators (region_scope, NOTES.md F5) --------------------------------
// CEventScope::SetStrategicRegion(scope, CStrategicRegion*, bool clear): clear the other scope
// fields if asked, then mov [rbx+0x48],rdi (the region field Scope::types reads). (0x14053b670)
SIG(kSigScopeSetRegion, "48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9 45 84 C0 74 ?? E8 ?? ?? ?? ?? 48 89 7B 48 48 8B 5C 24 30 48 83 C4 20 5F C3 48 8B 5C 24 30 48 89 79 48")
// Console region command: cmp qword [rbx+<sea share>],0; jg; else "Selected region has no sea
// province" (length 0x23). The share (fixed point) of the region's provinces that are sea; disp32
// at +3. (0x140235c46)
SIG(kSigRegionSeaShare, "48 83 BB ?? ?? ?? ?? 00 7F ?? 49 8D 4F 08 41 B8 23 00 00 00 48 8D 15")
static const size_t kSigRegionSeaShareDisp = 3;

// --- Armies (create_army, NOTES.md G1) ----------------------------------------------------
// start_border_war: the country's army manager is **(country+disp32) (its own handle at +8);
// disp32 at +3. Then mov rax,[rip+x] loads the null handle (rel32 at +0xd, insn at +0xa).
// (0x140337197)
SIG(kSigBorderWarManager, "48 8B 80 ?? ?? ?? ?? 48 8B 08 48 8B 05 ?? ?? ?? ?? 48 89 45 ?? 48 85 C9 0F 84 ?? ?? ?? ?? 48 8B 41 08")
static const size_t kSigBorderWarManagerDisp = 3, kSigBorderWarNullHandle = 0xa;
// start_border_war: army = create_army(&null theatre, &manager handle, &unit handles, false), call
// at +0x1b. (0x140337237)
SIG(kSigBorderWarArmy, "48 8B 05 ?? ?? ?? ?? 48 89 45 ?? 45 33 C9 4C 8D 44 24 ?? 48 8D 55 ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 48 8B D8")
static const size_t kSigBorderWarCreateCall = 0x1b;
// --- Railways (railways, NOTES.md Part H) --------------------------------------------------
// Addresses in this section are 1.19.4.2 (v1.19.4.2.2da5), the build they were found on.
// Gamestate setup: new CSupplySystem (E8 at +0) stored at gamestate+[disp32 +0x10] (again at
// +0x27), then new CRailwayManager (constructor E8 at +0x42) stored at gamestate+[disp32 +0x52]
// (again at +0x68). (0x140202a40)
SIG(kSigRailGameStateInit, "E8 ?? ?? ?? ?? 48 8B F8 EB 03 48 8B FD 48 8B 8B ?? ?? ?? ?? 48 85 C9 74 0B 48 8B 01 BA 01 00 00 00 FF 50 08 48 89 BB ?? ?? ?? ?? B9 38 00 00 00 E8 ?? ?? ?? ?? 48 89 44 24 ?? 48 85 C0 74 0D 48 8B C8 E8 ?? ?? ?? ?? 48 8B F8 EB 03 48 8B FD 48 8B 8B ?? ?? ?? ?? 48 85 C9 74 0A 48 8B 01 BA 01 00 00 00 FF 10 48 89 BB ?? ?? ?? ??")
static const size_t kSigRailSupplyDisp = 0x10, kSigRailSupplyStoreDisp = 0x27, kSigRailManagerCtorCall = 0x42,
                    kSigRailManagerDisp = 0x52, kSigRailManagerStoreDisp = 0x68;
// CRailwayManager constructor: sizes its CProvinceRailwayInfo* array (manager+[disp8 +0x21]) to the
// gamestate's province count (gamestate pointer rip rel32 at +3, length 7; count disp32 at +0xa)
// and stores the size at manager+[disp8 +0x11]. (0x140f0532e, inside the constructor 0x140f051e0)
SIG(kSigRailManagerCtor, "48 8B 05 ?? ?? ?? ?? 48 63 A8 ?? ?? ?? ?? 49 63 46 ?? 3B E8 7E ?? 41 B8 01 00 00 00 8B D5 49 8D 4E ?? E8")
static const size_t kSigRailCtorGameStateRel = 3, kSigRailProvinceCountDisp = 0xa, kSigRailInfoCountDisp = 0x11,
                    kSigRailInfoArrayDisp = 0x21;
// CProvinceRailwayInfo::SetRailway(neighbour, level) (0x140f08540), three parts. Neighbour lookup:
// mov rcx,[rcx+<province> disp8 +3]; ...; E8 at +9 = NeighborIndex(province, id). (0x140f085c1)
SIG(kSigRailSetNeighbor, "48 8B 49 ?? 48 89 6C 24 ?? E8 ?? ?? ?? ?? 48 63 E8 85 C0 79")
static const size_t kSigRailProvinceDisp = 3, kSigRailNeighborIndexCall = 9;
// After the MAX_RAILWAY_LEVEL clamp: per-neighbour levels int[] at info+[disp8 +3] (again at +0x15),
// the sorted (neighbour, level) pairs at info+[disp8 +0x19], their count at info+[disp8 +0x11].
// (0x140f0872c)
SIG(kSigRailSetLevels, "48 8B 47 ?? 41 39 0C 06 7E 04 41 89 0C 06 48 63 57 ?? 4C 8B 4F ?? 4C 8B 57 ?? 4D 03 CE 4C 8B 74 24 ?? 4D 8B C2 4C 8D 1C D5 00 00 00 00 48 85 D2 7E ??")
static const size_t kSigRailLevelsDisp = 3, kSigRailPairCountDisp = 0x11, kSigRailLevelsAgainDisp = 0x15,
                    kSigRailPairsDisp = 0x19;
// The mirror rail_way building at info+[disp8 +3] (stored again at +0x28), created on first use;
// E8 at +0x32 = CBuilding::SetLevel(building, short level, bool). (0x140f087ef)
SIG(kSigRailSetMirror, "48 8B 4F ?? 48 85 C9 75 ?? 85 F6 74 ?? 48 8B 5F ?? E8 ?? ?? ?? ?? 48 8B CB 48 8B 90 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 89 47 ?? 48 8B C8 41 B0 01 0F B7 D6 E8")
static const size_t kSigRailMirrorDisp = 3, kSigRailMirrorStoreDisp = 0x28, kSigRailSetLevelCall = 0x32;
// int NeighborIndex(province, id): linear search of province+0x70 (stride 0x30, id at +8, count
// +0x7c); -1 if not a neighbour. Whole function. (0x1414a6290)
SIG(kSigRailNeighborIndex, "48 63 41 ?? 45 33 C9 85 C0 7E ?? 4C 8B D0 45 8B C1 48 8B 41 ?? 48 83 C0 ?? 0F 1F 80 00 00 00 00 3B 10 74 ?? 41 FF C1 49 FF C0 48 83 C0 ?? 4D 3B C2 7C ?? B8 FF FF FF FF C3")
// build_railway's path update (0x140f05780) tail: for each province on the path,
// gamestate(rip rel32 at +3)->[disp32 +0xd] (CSupplySystem)->vtable[disp8 +0x2e](supply, province):
// marks the province and its rail neighbours dirty in the supply system. (0x140f0597c)
SIG(kSigRailSupplyNotify, "48 8B 05 ?? ?? ?? ?? 48 8B 1E 48 8B B8 ?? ?? ?? ?? 48 63 46 0C 48 8D 34 83 48 3B DE 74 1A 66 0F 1F 44 00 00 48 8B 07 48 8B CF 8B 13 FF 50 ??")
static const size_t kSigRailNotifySupplyDisp = 0xd, kSigRailNotifySlotDisp = 0x2e, kSigRailNotifyGameStateRel = 3;
// The supply system's full refresh (after loading) ends with the railway graphics: ui (rip rel32 at
// +3, length 7) -> vtable[disp32 +0x11]() -> [disp8 +0x18] -> [disp32 +0x1c] = the railway
// graphics; Clear(gfx) (E8 at +0x28: every railway piece, the moving trains and their entities),
// then Rebuild(gfx) (E9 at +0x35: a piece for every province with a railway). Vanilla never
// removes a railway; after it does, the loader runs the same pair so nothing on the map still
// refers to a removed piece (NOTES.md H4). (0x140f46dea)
SIG(kSigRailGfxRefresh, "48 8B 0D ?? ?? ?? ?? 48 85 C9 74 ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B 48 ?? 48 8B 99 ?? ?? ?? ?? 48 85 DB 74 ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B CB 48 83 C4 20 5B E9")
static const size_t kSigRailGfxUiRel = 3, kSigRailGfxUiSlotDisp = 0x11, kSigRailGfxViewDisp = 0x18,
                    kSigRailGfxDisp = 0x1c, kSigRailGfxClearCall = 0x28, kSigRailGfxRebuildJmp = 0x35;

// --- Railway construction lines (railways: queued dismantling, NOTES.md H3) -----------------
// End of CBuildRailwayCommand execute, for the player's country: ui (rip rel32 at +0x10, length 7)
// -> vtable[disp32 +0x19]() -> Post(that, &event 0x11) (E8 at +0x30): the construction view
// refreshes now instead of at its next routine update. (0x1411dcf25)
SIG(kSigRailUiRefresh, "49 8D 4D 28 E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 85 C0 74 ?? C7 45 ?? 11 00 00 00 48 8D 55 ?? 48 8B C8 E8")
static const size_t kSigRailUiRefreshUiRel = 0x10, kSigRailUiRefreshSlotDisp = 0x19, kSigRailUiRefreshPostCall = 0x30;
static const int kRailUiConstructionChanged = 0x11;
// CBuildRailwayCommand execute (slot 10): country = TagToCountry(&command.tag) (E8 at +4), then
// CreateRailwayLine(country->[disp32 +0xc] (construction), path, from, to, flag) (E8 at +0x24).
// (0x1411dcbba)
SIG(kSigRailCreateLine, "49 8D 4D ?? E8 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 49 8D 55 ?? 41 0F B6 45 ?? 88 44 24 20 45 8B 4D ?? 45 8B C6 E8")
static const size_t kSigRailTagToCountryCall = 4, kSigRailConstructionDisp = 0xc, kSigRailCreateLineCall = 0x24;
// CRailwayProductionLine::Init(path, from, to) tail: base level at line+[disp8 +6], target at
// line+[disp8 +9]. (0x141a96142)
SIG(kSigRailLineInit, "48 8B CE 44 89 7E ?? 89 6E ?? 48 8B 6C 24 ?? 48 83 C4 20 41 5F 41 5E 5E E9")
static const size_t kSigRailLineBaseDisp = 6, kSigRailLineTargetDisp = 9;
// CRailwayProductionLine daily progress (vtable slot 24), function start: the link being worked,
// line+[disp32 +0x21], is reset to -1 first. Hooked. (0x141a944c0)
SIG(kSigRailLineDaily, "40 55 53 56 57 41 54 41 56 41 57 48 8B EC 48 83 EC 70 8B 3D ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? C7 81 ?? ?? ?? ?? FF FF FF FF")
static const size_t kSigRailLineCurrentDisp = 0x21;
// Its head: path count line+[disp32 +0xa], manager gamestate+[disp32 +0x11], the line's country
// line+[disp8 +0x18], the country's tag holder country+[disp32 +0x20] (tag at holder+[disp8
// +0x2b]), path line+[disp32 +0x3b]; PathUsable(tag*, first, last) E8 at +0x49; if it fails,
// jmp [vtable+disp32 +0x69] (cancel). (0x141a945cc)
SIG(kSigRailLineDailyHead, "48 8B 05 ?? ?? ?? ?? 49 63 8E ?? ?? ?? ?? 4C 8B B8 ?? ?? ?? ?? 49 8B 46 ?? 4C 89 7D ?? 48 8B 80 ?? ?? ?? ?? 48 89 45 ?? 48 8D 58 ?? 8D 41 FF 48 89 5D ?? 83 F8 01 7C ?? 49 8B 96 ?? ?? ?? ?? 44 8B 44 8A FC 48 8B CB 8B 12 E8 ?? ?? ?? ?? 84 C0 75 ?? 49 8B 06 49 8B CE 48 83 C4 ?? 41 5F 41 5E 41 5C 5F 5E 5B 5D 48 FF A0 ?? ?? ?? ??")
static const size_t kSigRailHeadCountDisp = 0xa, kSigRailHeadManagerDisp = 0x11, kSigRailHeadCountryDisp = 0x18,
                    kSigRailHeadHolderDisp = 0x20, kSigRailHeadTagDisp = 0x2b, kSigRailHeadPathDisp = 0x3b,
                    kSigRailHeadPathUsableCall = 0x49, kSigRailHeadCancelDisp = 0x69;
// The per-link control check in the same loop: path line+[disp32 +3]; ProvinceUsable(tag*,
// province) E8 at +0x14. (0x141a94660)
SIG(kSigRailLineControl, "49 8B 86 ?? ?? ?? ?? 48 8B CB 8B 74 02 04 4C 63 2C 02 8B D6 E8 ?? ?? ?? ?? 84 C0 0F 84")
static const size_t kSigRailControlPathDisp = 3, kSigRailControlCall = 0x14;
// After the link loop: call [vtable+disp8 +0x17], the end-of-day refresh (progress, then the
// output bookkeeping). The production manager removes the line once slot 25 reports it finished.
// (0x141a94aef)
SIG(kSigRailLineAfterDaily, "89 4D ?? 48 89 55 ?? 3B C8 0F 8C ?? ?? ?? ?? 49 8B 06 49 8B CE FF 50 ??")
static const size_t kSigRailAfterDailySlotDisp = 0x17;
// In the link loop: the day's output, call [vtable+disp8 +0xf] (the output getter, slot 14 on the
// checked build; its shape is kCodeRailLineOutput). (0x141a94822)
SIG(kSigRailLineDailyOutput, "49 8B 06 48 8D 55 E0 45 32 E4 49 8B CE FF 50 ?? 48 8B 38")
static const size_t kSigRailDailyOutputSlotDisp = 0xf;
// CRailwayProductionLine progress recompute (called by Init, SetTarget and the daily refresh),
// function start. Hooked. (0x141a961b0)
SIG(kSigRailLineProgress, "4C 8B DC 53 56 57 41 54 41 55 48 81 EC 90 00 00 00 45 33 E4 32 DB 38 1D ?? ?? ?? ?? 4C 8B E9 41 8B F4")
// Its tail: total cost line+[disp8 +3], remaining line+[disp32 +0xd] (saved), done line+[disp8
// +0x1e], then call [vtable+disp32 +0x25](line, levels still to build) (stores the count the
// target-change command checks, then refreshes the UI), then jmp SetSpeed(line, speed) (E9 at
// +0x43): the line's daily progress ("vSpeed"), which slot 14 returns to the daily step.
// (0x141a9650c)
SIG(kSigRailLineProgressTail, "49 8B 4D ?? 49 8B C4 48 2B CE 49 89 B5 ?? ?? ?? ?? 48 85 C9 48 0F 4F C1 49 8B CD 49 89 45 ?? 49 8B 45 00 FF 90 ?? ?? ?? ?? 84 DB 49 8B CD 4C 0F 44 E7 49 8B D4 48 81 C4 ?? ?? ?? ?? 41 5D 41 5C 5F 5E 5B E9")
static const size_t kSigRailTotalDisp = 3, kSigRailRemainingDisp = 0xd, kSigRailDoneDisp = 0x1e,
                    kSigRailRefreshSlotDisp = 0x25, kSigRailSetSpeedJmp = 0x43;
// In the same function, per link still to build: LinkSpeed(line, int64* out, province, next, 0) (E8
// at +0x18): the daily progress on that link. The line's speed is the first such link's; 0 if any
// link reports less than 1. (0x141a96497)
SIG(kSigRailLineSpeed, "44 8B 44 24 ?? 48 8D 54 24 ?? 45 8B CB C6 44 24 20 00 49 8B CD 49 03 F6 E8")
static const size_t kSigRailLinkSpeedCall = 0x18;
// Building one railway level: Cost(int64* out, level, country->[disp32 +0x13] (tag holder)), E8 at
// +0x17; the line's country at line+[disp8 +3]. (0x141a96450)
SIG(kSigRailLineCost, "4D 8B 45 ?? 44 8D 7D 01 41 8B D7 48 8D 4C 24 ?? 4D 8B 80 ?? ?? ?? ?? E8")
static const size_t kSigRailCostCountryDisp = 3, kSigRailCostHolderDisp = 0x13, kSigRailCostCall = 0x17;
// The construction queue's railway entry tooltip builder (item, hovered element, out), function
// start: line = LookupLine(item+[disp8 +0x41]) (E8 at +0x4f); base level 0 -> "RAILWAY_CONSTUCTION_
// TOOLTIP", else "RAILWAY_UPGRADE_TOOLTIP" (START_LEVEL, TARGET_LEVEL) through Localize. Hooked.
// (0x141de2200)
SIG(kSigRailTooltip, "48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 0F 29 B4 24 ?? ?? ?? ?? 49 8B F0 4C 8B E2 4C 8B F1 33 C0 89 85 ?? ?? ?? ?? 89 85 ?? ?? ?? ?? 48 83 C1 ?? 39 01 75 09 39 41 04 0F 84 ?? ?? ?? ?? E8")
static const size_t kSigRailTooltipIdDisp = 0x41, kSigRailTooltipLookupCall = 0x4f;
// The upgrade text key; its one lea must lie inside the tooltip builder.
ANCHOR(kAnchorRailUpgradeTooltip, "RAILWAY_UPGRADE_TOOLTIP")
// The railway queue entry's update (item), function start: line = LookupLine(item+[disp32 +0x23])
// (E8 at +0x34; the same lookup as the tooltip builder's). Sets the title ("A - B"), the progress
// bar, the level buttons and the scorched icon. Hooked. (0x141ded950)
SIG(kSigRailEntryUpdate, "48 89 5C 24 18 55 56 57 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 4C 8B F1 33 DB 89 5D ?? 48 81 C1 ?? ?? ?? ?? 39 19 75 09 39 59 04 0F 84 ?? ?? ?? ?? E8")
static const size_t kSigRailEntryIdDisp = 0x23, kSigRailEntryLookupCall = 0x34;
// In it, the title: SetText(item->[disp32 +3] (title text element), std::string* text) (E8 at
// +0x1b; the string is the caller's temporary copy). (0x141deda04)
SIG(kSigRailEntryTitle, "49 8B BE ?? ?? ?? ?? 48 8D 55 ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 48 8D 55 ?? 48 8B CF E8")
static const size_t kSigRailEntryTitleDisp = 3, kSigRailEntrySetTextCall = 0x1b;

// --- Who may dismantle where (railway_queue game rules, NOTES.md H5) ------------------------
// CIsSubjectOfTrigger evaluate: country = TagToCountry(&scope tag) (E8 at +4), its diplomacy at
// country+[disp32 +0x17], relations diplomacy->[disp8 +0x3b][TagIndex(&target) (E8 at +0x30)],
// IsSubject(relation) (E8 at +0x40): the scope country is a subject of the target. (0x1403fa285)
SIG(kSigRailSubjectOf, "48 8D 4A 08 E8 ?? ?? ?? ?? 4C 8B C3 48 8D 54 24 ?? 48 8B CF 48 8B B0 ?? ?? ?? ?? 48 8B 07 FF 90 ?? ?? ?? ?? 83 38 00 75 04 33 C0 EB 08 48 8B C8 E8 ?? ?? ?? ?? 48 63 C8 48 8B 46 ?? 48 8B 0C C8 E8")
static const size_t kSigRailSubjectTagToCountry = 4, kSigRailSubjectDiplomacyDisp = 0x17, kSigRailSubjectTagIndex = 0x30,
                    kSigRailSubjectRelationsDisp = 0x3b, kSigRailSubjectIsSubject = 0x40;
// CIsInFactionWithTrigger evaluate: diplomacy country+[disp32 +3], faction diplomacy+[disp32 +0xa]
// (null: none); same faction = same pointer. (0x1403f911b)
SIG(kSigRailFaction, "48 8B 88 ?? ?? ?? ?? 48 83 B9 ?? ?? ?? ?? 00 74 ?? 48 8D 4C 24 ?? E8 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 83 B9 ?? ?? ?? ?? 00 74")
static const size_t kSigRailFactionDiplomacyDisp = 3, kSigRailFactionDisp = 0xa;
// CBuildRailwayCommand execute: province = gamestate+[disp8 +3] -> vtable[0](id); its controller tag
// at province+[disp32 +0x16]. (0x1411dca83)
SIG(kSigRailController, "48 8D 4F 08 48 89 4D ?? 48 8B 01 8B D3 FF 10 48 89 45 ?? 48 8D 88 ?? ?? ?? ?? 44 8B 01 41 8B 55 ??")
static const size_t kSigRailProvincesDisp = 3, kSigRailControllerDisp = 0x16;

// --- Railway map badges (CRailwayMapIcon: the level circle on each railway segment) ---------
// Left click, function start: Clickable(icon) (E8 at +0x19: the player may build here, railway
// construction view), then the segment's province path at icon+[disp32 +0x29] (CPdxArray<int>,
// count at +0xc). Vanilla: queue an upgrade (Shift: to the maximum). Hooked. (0x141992860)
SIG(kSigRailIconClick, "48 89 5C 24 08 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 30 48 8B F1 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 4C 8D BE ?? ?? ?? ??")
static const size_t kSigRailIconClickableCall = 0x19, kSigRailIconPathDisp = 0x29;
// The badge update, function start (both province objects at icon+[disp32 +0x2e] and +0x3b must
// exist). Hooked. (0x141992ce0)
SIG(kSigRailIconUpdate, "48 89 5C 24 10 55 56 57 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 0F 29 B4 24 ?? ?? ?? ?? 48 8B F9 33 F6 89 B5 ?? ?? ?? ?? 48 39 B1 ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? 48 39 B1 ?? ?? ?? ?? 0F 84")
// In it, the level text: Colorize(std::string* out, char 'W' or 'O', string_view*) (E8 at +0x18),
// SetText(icon->[disp32 +0x2b] (text element), that string) (E8 at +0x23), then clear the hidden
// flag (and byte [element+disp8 +0x31], imm8 +0x32: 0x75 and ~0x10 on the checked build) and call
// [vtable+disp8 +0x38] (show). (0x141993061)
SIG(kSigRailIconText, "BA 57 00 00 00 B8 4F 00 00 00 45 3B FE 0F 4F D0 4C 8D 45 ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 48 8B D0 48 8B CB E8 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 80 61 ?? ?? 48 8B 01 FF 50 ??")
static const size_t kSigRailIconColorizeCall = 0x18, kSigRailIconSetTextCall = 0x23, kSigRailIconTextDisp = 0x2b,
                    kSigRailIconFlagsDisp = 0x31, kSigRailIconShownMask = 0x32, kSigRailIconShowSlotDisp = 0x38;
// In the badge update: level = icon->[disp32 +3], construction target = icon->[disp32 +0x1a] (both
// copied from the engine's segment data; the text shows "level -> target" while target > level).
// (0x141992db8)
SIG(kSigRailIconLevels, "44 8B B7 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 B8 00 00 00 44 8B BF ?? ?? ?? ?? 83 B8 ?? ?? ?? ?? 11")
static const size_t kSigRailIconLevelDisp = 3, kSigRailIconTargetDisp = 0x1a;
// The badge's under-construction mark (NOTES.md H7), in the update: rbx = icon->[disp32 +3];
// shown with and byte [rbx+disp8 +0x14],imm8 +0x15 and call [rax+disp8 +0x18] (the same flags,
// mask and show slot as the text). (0x1419930cd)
SIG(kSigRailIconHammer, "48 8B 9F ?? ?? ?? ?? 48 8B 03 48 8B CB 45 3B FE 7E ?? 80 63 ?? ?? FF 50 ??")
static const size_t kSigRailHammerDisp = 3, kSigRailHammerFlagsDisp = 0x14, kSigRailHammerMask = 0x15,
                    kSigRailHammerShowDisp = 0x18;
// The badge tooltip (its second vtable's slot 0; this = icon + (icon target offset - [disp32 at
// +0x5d])), function start: the engine's segment text into out (+0), then the click hints into
// out+[imm8 +0x54]: AppendNewline (E8 at +0x66), Localize "RAILWAY_UPGRADE", Append(str, chars,
// len) (E8 at +0x97). Hooked. (0x141992570)
SIG(kSigRailBadgeTooltip, "48 89 5C 24 08 48 89 74 24 10 55 57 41 56 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 49 8B F8 4C 8B F2 48 8B D9 C7 45 ?? 00 00 00 00 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 78 48 8B D7 48 8B 88 30 07 00 00 E8 ?? ?? ?? ?? 0F B6 F0 84 C0 0F 84 ?? ?? ?? ?? 48 83 C7 20 8B 0D ?? ?? ?? ?? 39 8B ?? ?? ?? ?? 7D ?? 48 8B CF E8 ?? ?? ?? ?? 45 33 C9 45 33 C0 48 8D 15 ?? ?? ?? ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 90 48 8D 55 ?? 48 83 7D ?? 0F 48 0F 47 55 ?? 4C 8B 45 ?? 48 8B CF E8")
static const size_t kSigRailTipHintsImm = 0x54, kSigRailTipTargetDisp = 0x5d, kSigRailTipNewlineCall = 0x66,
                    kSigRailTipAppendCall = 0x97;
// The badge's right click, function start: Clickable(icon) (E8 at +0x12, the same as the left
// click's), then the segment path at icon+[disp32 +0x22]. Vanilla lowers a pending upgrade.
// Hooked. (0x141992b10)
SIG(kSigRailIconRightClick, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B D9 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 8D BB ?? ?? ?? ??")
static const size_t kSigRailRightClickableCall = 0x12, kSigRailRightPathDisp = 0x22;
// The railway segment builder (NOTES.md H6), function start, 11 arguments: it walks the railway
// graph from node to node and emits the segment records the badges are made from (level = the
// lowest link). Its second argument is the supply system's per-province array (CPdxArray: data,
// then count at +0xc; 0x20-byte entries). rbp = entry rsp - [disp32 at +0x22, negative]. Hooked.
// (0x1416fcc50)
SIG(kSigRailSegmentBuilder, "48 8B C4 4C 89 48 20 4C 89 40 18 48 89 50 10 48 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D A8 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 4C 8B E2 4C 8B E9 33 DB")
static const size_t kSigRailBuilderRbpDisp = 0x22;
// In it, the node test for the next province: entry = id << 5 (+0) plus the array data read
// through the second argument's home slot [rbp+disp32 at +7]; a node if byte [entry+disp8 +0x10]
// or [entry+disp8 +0x1a] is set, or word +0x24, or bit 0 of +0x31. (0x1416fd500)
SIG(kSigRailSegmentNodeTest, "48 C1 E1 05 48 8B 85 ?? ?? ?? ?? 48 03 08 80 79 ?? 00 0F 87 ?? ?? ?? ?? 80 79 ?? 00 0F 87 ?? ?? ?? ?? 66 83 79 ?? 00 0F 85 ?? ?? ?? ?? F6 41 ?? 01 0F 85")
static const size_t kSigRailNodeTestHomeDisp = 7, kSigRailNodeTestFlagDisp = 0x1a;
// In it, a segment record emitted (NOTES.md H7): the badge table (home slot [rbp+disp32 at +0xa])
// gets the entry for the path's middle province (insert E8 at +0xe), a 0x30-byte record is appended
// to the entry's array (+[disp8 at +0x1d]), then level -> [rec+disp8 at +0x43] and the target ->
// [rec+disp8 at +0x53]. (0x1416fd8e8)
SIG(kSigRailSegmentRecord, "48 8D 95 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ?? 48 83 C1 ?? E8 ?? ?? ?? ?? 4C 8B F0 41 8B 47 ?? 99 2B C2 D1 F8 48 63 D0 48 8B 0E 8B 14 91 41 89 56 ?? 41 8B 4F ?? 41 89 4E ?? 41 8B 4F ?? 41 89 4E ?? 41 8B 47 ?? 41 89 46 ??")
static const size_t kSigRailRecTableHome = 0xa, kSigRailRecInsertCall = 0xe, kSigRailRecArrayImm = 0x1d,
                    kSigRailRecLevelDisp = 0x43, kSigRailRecTargetDisp = 0x53;
// The badge table's insert (the call above), function start: a Robin Hood hash table with mask
// +0x14, entries +0x8 (0x28 bytes: probe length byte +4, 0 = empty; key +8), probe limit byte
// +0x18. Shared by several tables of the same template, so not scanned: checked with SigMatchAt at
// the call's target. (0x1416f5630)
static const char kShapeRailSegmentTableInsert[] = "48 89 5C 24 10 48 89 74 24 18 55 57 41 54 41 56 41 57 48 8B EC 48 83 EC 60 4D 8B F9 45 8B E0 48 8B F2 48 8B F9 8B 49 14 8B C1 41 23 C0 48 98 4C 8D 14 80 48 8B 47 08 4A 8D 1C D0 41 B6 01 44 38 73 04 72 ?? 41 8B 01 3B 43 08 74 ?? 41 FE C6 48 83 C3 28 44 3A 73 04 76 ?? 44 3A 77 18";
// FindRailwayLine(path, tag), function start: the country's railway line whose path equals the
// segment's (or its reverse). Only the badge click calls it. Hooked. Then country(E8 at +0x22)->
// [disp32 +0x2a] (construction), its lines at +[disp8 +0x31], count +[disp8 +0x35]. (0x14157d360)
SIG(kSigRailLineList, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 83 EC 40 48 8B E9 48 8B CA E8 ?? ?? ?? ?? 48 8B 90 ?? ?? ?? ?? 4C 8B 72 ?? 48 63 42 ?? 4D 8D 24 C6 4D 3B F4")
static const size_t kSigRailListConstructionDisp = 0x2a, kSigRailListLinesDisp = 0x31, kSigRailListCountDisp = 0x35;

// --- Time control (time_control, NOTES.md Part K; addresses 1.19.4.2, 1.19.3 unchecked) --------
// Console `gamespeed <0-5>`: n = atoi(arg); if (n > 5) error; paused = idler->IsPaused();
// if (n == 0) { if (!paused) idler->TogglePause(1); ... }. The bound is the number of speeds.
// imm8 at +0xc: speeds; +0x13: mov rcx,[rip+idler] (rel32 at +0x16, insn 7); +0x1f: IsPaused
// vtable disp32; +0x2f: the same idler load again; +0x40: TogglePause vtable disp32. (0x140274878)
SIG(kSigConsoleSpeedPause, "48 8B 0A E8 ?? ?? ?? ?? 8B F0 83 F8 ?? 0F 87 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 85 F6 0F 85 ?? ?? ?? ?? 84 C0 75 ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 BA 01 00 00 00 FF 90 ?? ?? ?? ??")
static const size_t kSigConsoleSpeedCountImm = 0xc, kSigConsoleIdlerLoad = 0x13, kSigConsoleIsPausedDisp = 0x1f,
                    kSigConsoleIdlerLoad2 = 0x2f, kSigConsoleToggleDisp = 0x40;
// Same command, n > 0: if (paused) idler->TogglePause(1); RequestGameSpeed(idler, n - 1, true).
// +4: idler load (rel32 at +7); +0x15: TogglePause disp32; +0x22: idler load; E8 at +0x29: the
// request (refuses for observers / game over and for MP clients, then posts CSetGameSpeedCommand).
// (0x140274a25)
SIG(kSigConsoleSpeedSet, "84 C0 74 ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 BA 01 00 00 00 FF 90 ?? ?? ?? ?? 8D 56 FF 41 B8 01 00 00 00 48 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ??")
static const size_t kSigConsoleSetIdlerLoad = 4, kSigConsoleSetToggleDisp = 0x15, kSigConsoleSetIdlerLoad2 = 0x22,
                    kSigConsoleSetRequestCall = 0x29;
// void CGameState::SetGameSpeed(int speed): clamp to 0..max (imm32 at +0x14), store (disp32 at
// +0x1f), notify the UI. The only writer of the field; the three speed commands call it on the
// main thread (ThreadIsMainThread assert). Function start. (0x140203f10)
SIG(kSigSetGameSpeed, "40 55 48 83 EC 40 4C 89 74 24 30 85 D2 79 04 33 D2 EB 0A B8 ?? 00 00 00 3B D0 0F 4F D0 89 91 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90")
static const size_t kSigSetGameSpeedMaxImm = 0x14, kSigSetGameSpeedFieldDisp = 0x1f;
// CIncreaseGameSpeedCommand::Execute tail: SetGameSpeed(gamestate, gamestate->speed + 1) as a
// tail jmp. +3: gamestate rel32 (insn 7); +0xc: speed field disp32; E9 at +0x27. (0x140f85b86)
SIG(kSigIncreaseSpeedTail, "48 8B 05 ?? ?? ?? ?? 48 8B CF 8B 90 ?? ?? ?? ?? FF C2 48 8B 5C 24 40 48 8B 6C 24 50 48 8B 7C 24 58 48 83 C4 30 41 5E E9 ?? ?? ?? ??")
static const size_t kSigIncreaseGameStateRel = 3, kSigIncreaseSpeedDisp = 0xc, kSigIncreaseSetSpeedJmp = 0x27;
// void CTopBar::UpdateDate(): SetText(this->DateText, FormatDate(&gamestate->date)). Called from
// the top bar's game state listener when the date changes, and from its setup. Function start;
// disp32 at +0x10: the DateText widget member. (0x14192f460)
SIG(kSigTopBarUpdateDate, "40 57 48 83 EC 50 80 3D ?? ?? ?? ?? 00 48 8B B9 ?? ?? ?? ?? 0F 84")
static const size_t kSigTopBarDateTextDisp = 0x10;
// The top bar's pause button (and its Space shortcut): this->idler->TogglePause(1) (idler member
// disp8 at +0x11, TogglePause disp32 at +0x17), then jmp to the pause button refresh at +0x23.
// (0x14192efc0)
SIG(kSigTopBarPauseClick, "40 53 48 83 EC 20 48 8B D9 BA 01 00 00 00 48 8B 49 ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B CB 48 83 C4 20 5B E9")
static const size_t kSigTopBarPauseIdlerDisp = 0x11, kSigTopBarPauseToggleDisp = 0x17, kSigTopBarPauseRefreshJmp = 0x23;
// CTopBar setup hides a whole window (the music player's): window->widget.Hide(), widget at
// window + disp8 (+3, again at +7), Hide vtable disp32 at +0xa; or byte [window+flags],bit (disp32
// at +0x10 = widget + the widget flags byte, imm8 at +0x14); then the next lookup loads the top
// bar's root window (disp8 at +0x18). (0x14192d487)
SIG(kSigTopBarHideWindow, "48 8B 46 ?? 48 8D 4E ?? FF 90 ?? ?? ?? ?? 80 8E ?? ?? ?? ?? ?? 48 8B 4F ??")
static const size_t kSigHideWindowWidgetDisp = 3, kSigHideWindowWidgetDisp2 = 7, kSigHideWindowHideDisp = 0xa,
                    kSigHideWindowFlagsDisp = 0x10, kSigHideWindowBit = 0x14, kSigHideWindowRootDisp = 0x18;

// --- Province building removal (province_building_removal, NOTES.md Part I3) ----------------
// CProvinceBuildingItem update (0x141e462a0), function start, hooked: window = item+[disp8 +0x31],
// its button finder is window vtable +[disp8 +0x5f] ("building_picture"), building type =
// item+[disp8 +0x70].
SIG(kSigPbUpdate, "48 89 5C 24 18 48 89 74 24 20 55 57 41 55 41 56 41 57 48 8D 6C 24 80 48 81 EC 80 01 00 00 4C 8B E9 45 33 FF 41 8B F7 44 89 BD B8 00 00 00 48 8B 49 10 48 8B 01 48 8D 15 ?? ?? ?? ?? 48 89 54 24 30 48 C7 44 24 38 10 00 00 00 0F 28 44 24 30 66 0F 7F 44 24 30 41 B0 01 48 8D 54 24 30 FF 50 68 48 8B D8 48 8B 08 4C 8B 81 B0 00 00 00 49 8B 4D 28 8B 91 E4 02 00 00")
static const size_t kSigPbUpdateWindowDisp = 0x31, kSigPbUpdateFinderSlotDisp = 0x5f, kSigPbUpdateTypeDisp = 0x70;
// CProvinceBuildingItem tooltip (second vtable slot 0, 0x141e41e80), hooked. `this` is the tooltip
// sub-object: type = this+[disp8 +0x2d], state view = this+[disp8 +0x31]; the type is a province
// building if type+[disp32 +0x34] > 0; then province = view+[disp32 +0x3e], its buildings at
// province+[disp32 +0x45]; else state = view+[disp32 +0x4e]. Window = this+[disp8 +0x5c] (-8).
SIG(kSigPbTooltip, "48 89 5C 24 10 48 89 74 24 18 55 57 41 56 48 8D 6C 24 C0 48 81 EC 40 01 00 00 4D 8B F0 48 8B F2 48 8B F9 C7 45 60 00 00 00 00 48 8B 41 10 48 8B 59 08 83 B8 BC 02 00 00 00 7E 10 48 8B 9B 00 06 00 00 48 81 C3 90 01 00 00 EB 0E 48 8B 9B 08 06 00 00 48 81 C3 20 01 00 00 48 8B 49 F8 48 8B 01")
static const size_t kSigPbTipTypeDisp = 0x2d, kSigPbTipViewDisp = 0x31, kSigPbTipProvinceFlagDisp = 0x34,
                    kSigPbTipProvinceDisp = 0x3e, kSigPbTipBuildingsDisp = 0x45, kSigPbTipStateDisp = 0x4e,
                    kSigPbTipWindowDisp = 0x5c;
// CContainerWindow's button finder (window vtable slot 13 forwards to it; 0x142332250): looks the
// name up in window+[disp32 +0x21] with Lookup (E8 at +0x32), which returns null for a missing name
// and logs nothing. "Could not find" is logged only with the flag set (line 0x3d1 at +0x4e).
SIG(kSigPbButtonFind, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 60 41 0F B6 D8 48 8B F2 48 8B F9 48 81 C1 ?? ?? ?? ?? 0F 10 02 0F 29 44 24 30 48 8D 54 24 30 E8 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? 84 DB 0F 84 ?? ?? ?? ?? 41 B9 00 10 00 00 41 B8 D1 03 00 00")
static const size_t kSigPbButtonMapDisp = 0x21, kSigPbButtonLookupCall = 0x32;
// CButtonWrapper(out, button, std::function<void()>* click, std::function<void()>* other)
// (0x142359ed0), function start; stores its vtable (lea rip rel32 at +0x37) at out+0.
SIG(kSigButtonWrapperCtor, "4C 89 4C 24 20 4C 89 44 24 18 48 89 4C 24 08 55 53 56 57 41 54 41 56 41 57 48 8D AC 24 D0 FA FF FF 48 81 EC 30 06 00 00 49 8B F1 4D 8B F0 4C 8B FA 48 8B F9 48 8D 05 ?? ?? ?? ?? 48 89 01 45 33 E4 4C 89 61 08 48 8D 59 10 48 89 5C 24 20 33 D2 41 B8 80 05 00 00")
static const size_t kSigButtonWrapperVtableLea = 0x34;
// CStateSharedSlotBuildingItem destructor (0x141e41b00): its two CButtonWrapper members at
// this+[disp32 +0x27] and this+[disp8 +0x33], each destroyed by the same function (E8 at +0x2b and
// +0x34). The members' distance is the wrapper's size (0x5d8).
SIG(kSigSharedSlotDtor, "48 89 5C 24 08 57 48 83 EC 20 48 8D 05 ?? ?? ?? ?? 48 8B F9 48 89 01 8B DA 48 8D 05 ?? ?? ?? ?? 48 89 41 18 48 81 C1 28 06 00 00 E8 ?? ?? ?? ?? 48 8D 4F 50 E8")
static const size_t kSigSharedSlotSecondDisp = 0x27, kSigSharedSlotFirstDisp = 0x33, kSigSharedSlotDtorCall1 = 0x2b,
                    kSigSharedSlotDtorCall2 = 0x34;
// Building container lookup by type (0x141202610), the whole function: the province's or state's
// building of a type, or null.
SIG(kSigBuildingLookup, "80 7A 20 00 74 24 83 79 2C 00 74 1E 48 63 92 E0 02 00 00 48 8B 41 20 4C 63 04 90 41 83 F8 FF 74 09 48 8B 41 38 4A 8B 04 C0 C3 33 C0 C3")
// Building removal permission (0x140a25c50): (state, building, std::string* why or null) -> true
// if a level may be removed now (false during the wartime removal cooldown; then *why says until
// when). Function start; BUILDING_SLOT_REMOVE_COOLDOWN is referenced inside.
SIG(kSigRemovePermission, "48 89 5C 24 08 48 89 7C 24 10 4C 89 74 24 18 55 48 8D AC 24 70 FF FF FF 48 81 EC 90 01 00 00 49 8B F8 48 8B D9 C7 44 24 34 00 00 00 00 48 8B CA E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 8D 8B C8 00 00 00 E8")
ANCHOR(kAnchorRemoveCooldown, "BUILDING_SLOT_REMOVE_COOLDOWN")
// CRemoveBuildingLevelCommand execute (0x1411e2e77), before it removes a level: the state's last
// removal date state+[disp32 +0xf] = gamestate (rip rel32 at +3)->[disp32 +9] (today), which the
// permission check's wartime cooldown counts from.
SIG(kSigRemoveCooldownStamp, "48 8B 05 ?? ?? ?? ?? 8B 88 68 04 00 00 89 8E 70 08 00 00 0F B7 53 40 66 85 D2 7E")
static const size_t kSigStampGameStateRel = 3, kSigStampDateDisp = 9, kSigStampStateDisp = 0xf;
// CRemoveBuildingLevelCommand execute, last: when the player's country controls the state, ui (rip
// rel32 at +3, length 7) -> vtable[disp32 +0x3e]() -> Post(that, &event imm32 +0x5c) (E8 at +0x63):
// the state view shows the change now instead of at the next tick. (0x1411e2ead)
SIG(kSigRemoveUiRefresh, "48 8B 1D ?? ?? ?? ?? 48 8B CB 48 8D 78 08 48 8B 03 FF 90 A0 00 00 00 44 8B 07 8B 10 44 3B C2 74 15 45 85 C0 74 42 85 D2 74 3E 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 32 48 8B 03 48 8B CB FF 90 B8 00 00 00 48 85 C0 74 21 48 8B 03 48 8B CB FF 90 B8 00 00 00 48 8D 54 24 50 C7 44 24 50 00 00 00 00 48 8B C8 E8")
static const size_t kSigRemoveUiRel = 3, kSigRemoveUiSlotDisp = 0x3e, kSigRemoveUiEventDisp = 0x5c,
                    kSigRemoveUiPostCall = 0x63;
// The shared slot cross's click (0x141e47d3e): the confirmation dialog. Dialog manager =
// view+[disp8 +3]->[disp32 +7]->[disp32 +0xe]; dialog = new(imm32 +0x13 bytes) (E8 at +0x17);
// CConfirmRemoveBuildingLevel(dialog, ui (rip rel32 at +0x43, length 7), state->[disp8 +0x3f]
// (state id), type->[disp32 +0x38] (type index), mode) (E8 at +0x4a); Open(manager, dialog) (E8
// at +0x58).
SIG(kSigConfirmRemoveOpen, "48 8B 43 38 48 8B 88 F0 05 00 00 4C 8B B1 F8 04 00 00 B9 90 11 00 00 E8 ?? ?? ?? ?? 48 89 44 24 70 48 85 C0 74 2C 48 8B 4B 20 48 8B 91 08 06 00 00 89 74 24 20 44 8B 8F E0 02 00 00 44 8B 42 58 48 8B 15 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B E8 48 8B D5 49 8B CE E8")
static const size_t kSigConfirmViewDisp = 3, kSigConfirmMgrDisp1 = 7, kSigConfirmMgrDisp2 = 0xe, kSigConfirmSizeImm = 0x13,
                    kSigConfirmAllocCall = 0x17, kSigConfirmTypeIndexDisp = 0x38, kSigConfirmStateIdDisp = 0x3f,
                    kSigConfirmUiRel = 0x43, kSigConfirmCtorCall = 0x4a, kSigConfirmOpenCall = 0x58;
// remove_building's loop: level = building+[disp8 +3] (short), then SetLevel(building, level - 1,
// notify = 1) (E8 at +0x12).
SIG(kSigRemoveBuildingLoop, "0F B7 57 40 66 3B F2 7D 14 66 FF CA 41 B0 01 48 8B CF E8 ?? ?? ?? ?? FF CB 85 DB 7F E3")
static const size_t kSigRemoveLevelDisp = 3, kSigRemoveSetLevelCall = 0x12;
// The shared slot's cross, shown and hidden (0x141e4774c): Hide = vtable +[disp32 +2], then
// or byte [element+disp8 +8],imm8 +9 (the hidden flag); Show = and that byte, then vtable +[disp8
// +0x3e].
SIG(kSigGuiHideShow, "FF 92 80 00 00 00 80 4F 75 10 48 8D 4D E0 E8 ?? ?? ?? ?? 41 03 C4 49 8B 0E 4C 8B 81 B0 00 00 00 39 46 34 41 0F 9E C7 41 8D 57 01 49 8B CE 41 FF D0 41 80 66 75 EF 49 8B 06 49 8B CE FF 50 78")
static const size_t kSigGuiHideDisp = 2, kSigGuiFlagsDisp = 8, kSigGuiHiddenBit = 9, kSigGuiShowDisp = 0x3e;
// The shared slot's hover (0x141e44d69): the player's tag (gamestate +0x520 or +0x524), state =
// view+[disp32 +0x1e], then owner = TagToCountry(state+[disp32 +0x2e]) (E8 at +0x32), checked
// against the player before the cross shows. The state's owner tag is read from here; the view's
// state field must be the one the tooltip reads.
SIG(kSigStateOwnerCheck, "BB ?? ?? ?? ?? B9 ?? ?? ?? ?? 83 B8 ?? ?? ?? ?? 00 0F 4F D9 48 03 D8 48 8B 47 ?? 4C 8B B0 ?? ?? ?? ?? 4D 85 F6 0F 84 ?? ?? ?? ?? 49 8D 8E ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 8B 0B")
static const size_t kSigOwnerViewStateDisp = 0x1e, kSigOwnerStateOwnerDisp = 0x2e;
// --- Equipment conversion (equipment_conversion, NOTES.md Part J) --------------------------
// BuildConvertFromList(CEquipmentType*, database) (0x140cf2490), the hook target: count = 0
// (mov [rcx+disp32],r13d, disp at +0x2f), then the equal range of the type's base key (E8 at +0x3e).
// kAnchorConvertFromList's lea lies inside it.
SIG(kSigConvertListBuild, "48 8B C4 48 89 58 10 48 89 68 18 48 89 70 20 57 41 54 41 55 41 56 41 57 48 81 EC ?? ?? ?? ?? 0F 29 70 C8 4C 8B E2 48 8B E9 45 33 ED 44 89 A9 ?? ?? ?? ?? 4C 8B C1 48 8D 54 24 ?? 49 8B CC E8")
static const size_t kSigConvListCountDisp = 0x2f;
ANCHOR(kAnchorConvertFromList, " in can_convert_from list for type ")
static const size_t kConvListAnchorWithin = 0x500;  // the anchor's lea: at most this far into the function
// The per-type post-load (0x140cf2110): generation depth = parent hops. parent = [rcx+disp32 +0x1c]
// (root: itself), again in the loop at +0x44; it ends with BuildConvertFromList (E8 within 0x300).
SIG(kSigEquipPostLoad, "40 53 56 57 48 83 EC 40 8B 91 ?? ?? ?? ?? 33 F6 89 91 ?? ?? ?? ?? 48 8B D9 48 8B 81 ?? ?? ?? ?? 48 89 6C 24 68 48 3B C1 74 ?? 66 0F 1F 44 00 00 03 90 ?? ?? ?? ?? 48 8B C8 89 93 ?? ?? ?? ?? FF C6 48 8B 80 ?? ?? ?? ?? 48 3B C1")
static const size_t kSigPostLoadParentDisp = 0x1c, kSigPostLoadParentLoopDisp = 0x44, kPostLoadCallsBuildWithin = 0x300;
// CanConvert(targetDesign, sourceDesign) (0x140c2cb00), the hook target: design->type [disp32 +0xf],
// design->parent design [disp32 +0x16], type "derived" byte [disp32 +0x1d]. The list test inside is
// kCodeCanConvertList.
SIG(kSigCanConvert, "4C 8B CA 48 3B CA 0F 84 ?? ?? ?? ?? 4C 8B 91 ?? ?? ?? ?? 48 8B 81 ?? ?? ?? ?? 41 80 BA ?? ?? ?? ?? 00 74 ?? 48 85 C0 74 ?? 0F 1F 80 00 00 00 00 48 8B C8 48 8B 80 ?? ?? ?? ?? 48 85 C0 75 F1")
static const size_t kSigCanConvertTypeDisp = 0xf, kSigCanConvertParentDisp = 0x16;
// IsNaval(CEquipmentType*) (0x140cf5570): recursion through the archetype [disp32 +0xc] (E8 at
// +0x15 calls itself), archetype again at +0x3c; then the unit-type bits tested against the naval
// mask (mov rcx,0x80004003c1, the mask ConversionCost also picks its naval formula by). Four
// sibling tests (other masks) share everything before the mask.
SIG(kSigEquipIsNaval, "40 53 48 83 EC 20 48 8B D9 48 8B 89 ?? ?? ?? ?? 48 3B CB 74 ?? E8 ?? ?? ?? ?? 84 C0 74 ?? B0 01 48 83 C4 20 5B C3 48 8B 83 ?? ?? ?? ?? 48 8B 8B ?? ?? ?? ?? 48 85 C0 75 ?? 48 8B 83 ?? ?? ?? ?? 48 8B 80 ?? ?? ?? ?? 48 0B C8 E8 ?? ?? ?? ?? 48 B9 C1 03 40 00 80 00 00 00")
static const size_t kSigIsNavalArchetypeDisp = 0xc, kSigIsNavalSelfCall = 0x15, kSigIsNavalArchetypeDisp2 = 0x3c;
// ConversionCost(sourceDesign, out cost, targetDesign, organisation, out breakdown[8]) (0x140c29eb0),
// the hook target: *cost = 0 (mov [rdx],rsi), the resource list at cost+8 constructed. The naval
// chassis part inside is kCodeConvCostChassis.
// A production line's source rebuild RebuildSources(line, const int* tag) (0x1419c2c30), the hook
// target for the role mode: line target design [disp32 +0x2b], its type [disp32 +0x3b], parent
// design [disp32 +0x42], the type's list count [disp32 +0x4b] (convert only if one is set).
SIG(kSigLineRebuildSources, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 48 8B FA 48 8B D9 E8 ?? ?? ?? ?? 48 8B 83 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 83 B8 ?? ?? ?? ?? 00 75 ?? 83 B9 ?? ?? ?? ?? 00 0F 84")
static const size_t kSigRebuildTargetDisp = 0x2b, kSigRebuildTypeDisp = 0x3b, kSigRebuildParentDisp = 0x42,
                    kSigRebuildCountDisp = 0x4b;
// CProductionLineMilitaryItem's `convert` click (0x141de8e30), the hook target for Shift+click: the
// item's line [disp32 +0x15] (again at +0x2a), the line's "Convert from Stockpile" byte [disp32 +0x31].
SIG(kSigConvertClick, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B D9 48 8B 89 ?? ?? ?? ?? 48 85 C9 74 ?? E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8B 8B ?? ?? ?? ?? 0F B6 81 ?? ?? ?? ?? 84 C0 40 0F 94 C7")
static const size_t kSigClickLineDisp = 0x15, kSigClickLineDisp2 = 0x2a, kSigClickToggleDisp = 0x31;
// The line's convert tooltip ConvertTooltip(line, ?, std::string* out) (0x1419c2fd0), the hook target
// for the mode line: line target design [disp32 +0x39]. kAnchorConvertHeader's lea is inside.
SIG(kSigConvertTooltip, "48 89 5C 24 18 48 89 54 24 10 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 C0 48 81 EC ?? ?? ?? ?? 49 8B F8 4C 8B E9 45 33 E4 44 89 A5 ?? ?? ?? ?? 4C 8B 89 ?? ?? ?? ?? 4D 85 C9 0F 84")
static const size_t kSigTooltipTargetDisp = 0x39;
ANCHOR(kAnchorConvertHeader, "PRODUCTION_LINE_CONVERT_HEADER")
// The tooltip's per-source entry (0x141ac3390) names the source with DesignName(design, std::string*
// out) (0x140c30510): kCodeConvVariantName before and after this anchor's lea.
ANCHOR(kAnchorConvertOrderEntry, "PRODUCTION_LINE_CONVERT_ORDER_OF_CONVERSION_ENTRY")
static const size_t kConvOrderEntryNameBefore = 0x180, kConvOrderEntryNameAfter = 0x200;
static const size_t kConvTooltipAnchorWithin = 0x100, kConvTooltipAppendWithin = 0x300;
// ConversionCost; the edx constant (BA ??) is 0x4D up to 1.20.1 and 0x4E on 1.20.2.
SIG(kSigConversionCost,"4C 89 4C 24 20 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 49 8B F9 4D 8B F8 4C 8B E2 4C 8B E9 33 F6 89 74 24 ?? 48 89 32 48 8D 4A 08 E8 ?? ?? ?? ?? C7 44 24 ?? 01 00 00 00 48 89 75 ?? 4C 8D 45 ?? BA ?? 00 00 00 49 8B CF E8")

// --- Attention areas (attention_area, NOTES.md Part M; addresses 1.19.4.2) --------------------
// Camera LookAt(const float pos[3]): both targets (+0x698 eye, +0x6a4 look-at) keeping the tilt.
// Function. (0x1412f15c0)
SIG(kSigCameraLookAt, "48 89 5C 24 08 57 48 83 EC 20 F2 0F 10 02 48 8B DA F2 0F 11 81 98 06 00 00 48 8B F9 8B 42 08 89 81 A0 06 00 00 F2 0F 10 02 F2 0F 11 81 A4 06 00 00")
// goto_state's execute tail (CGoToStateEffect): ui = [rip] (rel32 +3); province = state's first
// province (E8 at +0xa); ui->CentreOn(province->id) (id disp32 +0x17, vtable disp32 +0x1e);
// camera = ui->Camera() (disp32 +0x2a); SetTargetHeight(camera, 0) (E8 at +0x34). (0x1403713a1)
SIG(kSigGotoStateTail, "48 8B 1D ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 4C 8B 03 48 8B CB 8B 90 ?? ?? ?? ?? 41 FF 90 ?? ?? ?? ?? 48 8B 03 48 8B CB FF 90 ?? ?? ?? ?? 48 8B C8 0F 57 C9 E8 ?? ?? ?? ??")
static const size_t kSigGotoUiRel = 3, kSigGotoProvinceIdDisp = 0x17, kSigGotoCentreDisp = 0x1e, kSigGotoCameraDisp = 0x2a,
                    kSigGotoSetHeight = 0x34;
// Console debug_zoom: camera (vtable disp32 +0xc) min height = 0 (field disp32 +0x12), max = 1200
// (disp32 +0x2c). (0x1402678ab)
SIG(kSigDebugZoom, "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? C7 80 ?? ?? ?? ?? 00 00 00 00 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? C7 80 ?? ?? ?? ?? B0 04 00 00")
static const size_t kSigZoomCameraDisp = 0xc, kSigZoomMinDisp = 0x12, kSigZoomMaxDisp = 0x2c;
// State "is coastal" refresh: any province with map data [rip] (rel32 +0x1c, insn ends +0x20)
// ->provinces (disp32 +0x39, count disp32 +0x2d) [id]->flags (disp32 +0x4f) & bit (imm8 +0x53).
// Function. (0x140b0f110)
SIG(kSigStateCoastal, "48 63 41 ?? 4C 8B D1 C6 81 ?? ?? ?? ?? 00 85 C0 7E ?? 4C 8B 41 ?? 4C 8B D8 4C 8B 0D ?? ?? ?? ?? 33 D2 49 63 00 83 F8 01 7C ?? 41 3B 81 ?? ?? ?? ?? 7D ?? 48 8B C8 49 8B 81 ?? ?? ?? ?? 48 8D 04 C8 EB ?? 49 8B 81 ?? ?? ?? ?? 48 8B 00 F6 80 ?? ?? ?? ?? ??")
static const size_t kSigCoastalMapRel = 0x1c, kSigCoastalCountDisp = 0x2d, kSigCoastalArrayDisp = 0x39,
                    kSigCoastalFlagsDisp = 0x4f, kSigCoastalBit = 0x53;
// A border's fill: province = gamestate->provinces.Get(id); rect = province->gfx (disp32 +0x16)
// ->pixel rect {x, y, w, h} (disp32 +0x1d). (0x141636010)
SIG(kSigProvinceRect, "49 8B 06 4C 8B 00 48 8B 46 18 8B 14 B8 49 8B CE 41 FF D0 48 8B 88 ?? ?? ?? ?? 0F 10 81 ?? ?? ?? ??")
static const size_t kSigRectGfxDisp = 0x16, kSigRectDisp = 0x1d;
// Province group outlines (the thin coloured lines the construction mode draws around build
// targets): CreateHighlight(owner, shared_ptr* out, CPdxArray<int>* provinces, const int style[2]
// {kind, palette index}) builds a CProvinceGroupHighlight (its outer edges) and registers a weak
// reference in owner+0x430; it is drawn while the shared_ptr lives. Function start. (0x140bb9490)
SIG(kSigHighlightCreate, "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 48 89 54 24 10 57 48 83 EC 30 49 8B F9 49 8B F0 48 8B DA 48 8B E9 B9 48 00 00 00 E8")
// A caller (construction mode's secondary targets): ui = [rip] (rel32 +3); style = lea [rip]
// (rel32 +0xa, insn ends +0xe); owner = ui->[disp32 +0x19]; E8 at +0x1d = CreateHighlight. (0x141dfae8c)
SIG(kSigHighlightCreateSite, "48 8B 05 ?? ?? ?? ?? 4C 8D 0D ?? ?? ?? ?? 4D 8B C6 48 8D 54 24 ?? 48 8B 88 ?? ?? ?? ?? E8 ?? ?? ?? ??")
static const size_t kSigHlUiRel = 3, kSigHlStyleRel = 0xa, kSigHlOwnerDisp = 0x19, kSigHlCreateCall = 0x1d;
// Decision highlight colour validation: colours = [rip] (rel32 +2, the float count of
// BORDER_COLOR_CUSTOM_HIGHLIGHTS, a CPdxArray<float> whose data pointer is 0xc before) / 4. (0x1407784ec)
SIG(kSigHighlightPaletteCount, "8B 05 ?? ?? ?? ?? 99 83 E2 03 8D 3C 02 C1 FF 02 8B 8B ?? ?? ?? ??")
static const size_t kSigPaletteCountRel = 2;
// The map renderer's colour table build (once, in the map graphics setup FUN_14130c570, before the
// defines are read, so it holds the built-in vanilla palette): table = fixed colours (imm8 at
// +0x32, 10), then the palette; its count field disp32 at +0x35 (CPdxArray<float4>, data 0xc
// before); palette float count rel32 at +8. Function start. (0x14130b730)
SIG(kSigHighlightColourTable, "40 57 48 83 EC 40 8B 05 ?? ?? ?? ?? 48 8B F9 99 48 89 6C 24 ?? 83 E2 03 48 89 74 24 ?? 03 C2 4C 89 7C 24 ?? C1 F8 02 BE 10 00 00 00 4C 63 F8 41 8D 6F ?? 3B A9 ?? ?? ?? ??")
static const size_t kSigTablePaletteRel = 8, kSigTableFixedImm = 0x32, kSigTableCountDisp = 0x35;
// The outline owner's "hovered item" setters (the construction queue sets the hovered entry's
// province or state; the draw code gives that object's edges colour id 5 before any outline):
// SetHoveredProvince(owner, province) at +0: type (disp32 +2) = 0, item (disp32 +0xd) = province;
// a +0x428 setter at +0x20; SetHoveredState at +0x30: type (disp32 +0x32) = 1, item (+0x3d). (0x140bbff00)
SIG(kSigHoverSetters, "C7 81 ?? ?? 00 00 00 00 00 00 48 89 91 ?? ?? 00 00 C3 CC CC CC CC CC CC CC CC CC CC CC CC CC CC 48 89 91 ?? ?? 00 00 C3 CC CC CC CC CC CC CC CC C7 81 ?? ?? 00 00 01 00 00 00 48 89 91 ?? ?? 00 00 C3")
static const size_t kSigHoverTypeDisp = 2, kSigHoverItemDisp = 0xd, kSigHoverStateTypeDisp = 0x32, kSigHoverStateItemDisp = 0x3d;
// The stripe texture's paint (CMapSecondaryMask, NOTES.md M9): Paint(mask, gamestate, tiles, out),
// called from the gradient border update; paints the queued provinces (or all, when the byte at
// mask +0x44 is set: the `cmp byte [rcx+0x44], 0` and `mov byte [rcx+0x44], 0` in the pattern)
// from the colour per province at mask +0 (count +0xc). Function start. (0x141a6ecb0)
SIG(kSigStripePaint, "48 89 5C 24 20 4C 89 44 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? 00 00 4D 8B E9 48 8B F9 80 79 44 00 0F 84 ?? ?? ?? ?? 41 C6 01 01 C6 41 44 00")
// --- Enemy battle plans (attention_area's enemy_plan, NOTES.md M19; addresses 1.20.2.1) ---------
// SeenInvasions(CCountry* player, CPdxArray<{CProvince*, int kind}>* out): the target provinces, held by
// the player or a faction ally, of the enemy naval invasions the player knows of. Called by the alert
// update alone. Function start. (0x140b5df60)
SIG(kSigSeenInvasions, "48 8B C4 48 89 58 10 48 89 48 08 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 ?? 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 4C 8B F2 48 8B D9 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B 80 ?? ?? ?? ?? 48 83 C0 ?? 48 89 45")
static const size_t kSeenInvasionsSpan = 0x600;  // the next four lie within this many bytes of it
// Its walk: country->diplomacy (disp32 +3), whose enemies' tags have the count at disp32 +0x17.
SIG(kSigPlanEnemies, "4C 8B A3 ?? ?? ?? ?? 4C 89 65 ?? 4D 8B AC 24 ?? ?? ?? ?? 41 8B 84 24 ?? ?? ?? ?? 85 C0 0F 8E")
static const size_t kPlanDiplomacyDisp = 3, kPlanEnemiesCountDisp = 0x17;
// each enemy country's theatres: count disp32 +3, data disp32 +0x18;
SIG(kSigPlanTheatres, "48 63 8A ?? ?? ?? ?? 48 89 4D ?? 48 85 C9 0F 8E ?? ?? ?? ?? 90 48 8B 8A ?? ?? ?? ?? 48 8B 04 C1")
static const size_t kPlanTheatresCountDisp = 3, kPlanTheatresDataDisp = 0x18;
// each theatre's armies: count disp32 +3, data disp32 +0x1d; an army's owner tag: imm8 +0x28;
SIG(kSigPlanArmies, "48 63 90 ?? ?? ?? ?? 48 89 55 ?? 48 85 D2 0F 8E ?? ?? ?? ?? 66 0F 1F 44 00 00 48 8B 80 ?? ?? ?? ?? 48 8B 0C C8 48 83 C1 ?? 8B 19")
static const size_t kPlanArmiesCountDisp = 3, kPlanArmiesDataDisp = 0x1d, kPlanArmyOwnerImm = 0x28;
// each order's province ids, a CPdxArray<int>: imm8 +0xc.
SIG(kSigPlanProvinces, "48 8B 44 24 ?? 48 8B 3C D8 48 83 C7 ?? 48 89 7D ?? 45 33 E4 48 63 47 0C")
static const size_t kPlanProvincesImm = 0xc;
// A country-wide search for orders of one type, its loop over a theatre's army groups: count disp32
// +2, data disp32 +0xf. An army group is laid out as an army. (0x140fcc8f4)
SIG(kSigPlanGroups, "39 B3 ?? ?? ?? ?? 7E ?? 33 FF 66 90 48 8B 8B ?? ?? ?? ?? 45 33 C9 4C 8B C5 41 8B D6 48 8B 0C ?? E8")
static const size_t kPlanGroupsCountDisp = 2, kPlanGroupsDataDisp = 0xf;
// OrdersOfType(army, type, out, filter): the army's first orders, count disp32 +0x1f, data disp32
// +0x43; an order's type: disp8 +0x53. Function start. (0x140c483d0)
SIG(kSigPlanOrders, "40 55 56 41 54 41 55 41 57 48 83 EC 20 45 33 E4 4D 8B F9 49 8B F0 44 8B EA 48 8B E9 44 39 A1 ?? ?? ?? ?? 0F 8E ?? ?? ?? ?? 48 89 5C 24 ?? 4C 89 74 24 ?? 45 33 F6 48 89 7C 24 ?? 0F 1F 44 00 00 48 8B 85 ?? ?? ?? ?? ?? 8B 1C ?? 48 89 5C 24 ?? 44 39 6B ?? 75")
static const size_t kPlanOrdersCountDisp = 0x1f, kPlanOrdersDataDisp = 0x43, kPlanOrderTypeDisp = 0x53;
// The game's "order by id" (0x140c44050) looks through three lists of an army: the orders, the pieces of
// its fallback lines (+0xb0) and the fallback lines as a whole (+0xc8, not read).
SIG(kSigPlanFallbacks, "39 BB ?? ?? ?? ?? 7E ?? 33 F6 0F 1F 40 00 48 8B 83 ?? ?? ?? ?? 8B D5 48 8B 0C 06 E8 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? FF C7 48 83 C6 08 3B BB ?? ?? ?? ?? 7C ?? 33 FF 39 BB ?? ?? ?? ?? 7E")
static const size_t kPlanByIdOrdersCountDisp = 2, kPlanByIdOrdersDataDisp = 0x11, kPlanFallbacksCountDisp = 0x3b;
// The order update's launch of a paradrop (type, disp8 +2, is 4; divisions count disp32 +0xc): the start
// province at disp32 +0x1a, then the target, the first of the province ids (count disp8 +0x24). The
// commands that set an invasion's or a paradrop's start write the same field. (0x1410c2ba8)
SIG(kSigPlanSource, "83 7E ?? 04 0F 85 ?? ?? ?? ?? 83 BE ?? ?? ?? ?? 00 0F 8E ?? ?? ?? ?? 44 8B B6 ?? ?? ?? ?? 44 89 75 ?? 83 7E ?? 00")
static const size_t kPlanSourceTypeDisp = 2, kPlanSourceDivisionsDisp = 0xc, kPlanSourceDisp = 0x1a, kPlanSourceProvincesDisp = 0x24;
// The orders that follow an order (its children): data disp32 +3, count disp32 +0xd. (0x1410bef42)
SIG(kSigPlanChildren, "48 8B B1 ?? ?? ?? ?? 49 8B E9 48 63 81 ?? ?? ?? ?? 4D 8B F0 44 8B FA 4C 8B E9 4C 8D 24 C6 49 3B F4")
static const size_t kPlanChildrenDataDisp = 3, kPlanChildrenCountDisp = 0xd;
// Is an invasion known: over the order's divisions (data disp32 +3, pointers to a base inside CUnit,
// whose start is disp32 +0x11 away), skipping those not aboard ship (pointer at disp32 +0x1c): E8 at +0x35 =
// IsVisible(unit), to the local player. (0x140b651e0)
SIG(kSigPlanVisible, "49 8B 87 ?? ?? ?? ?? 48 8B 0C E8 48 85 C9 48 8D 99 ?? ?? ?? ?? 48 0F 44 DF 48 83 BB ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B CB 48 8B F8 E8 ?? ?? ?? ?? 44 0F B6 E0")
static const size_t kPlanDivisionsDisp = 3, kPlanUnitBaseDisp = 0x11, kPlanUnitTransportDisp = 0x1c, kPlanVisibleCall = 0x35;
// The arrow graphics' name of a line order (type 2): "virtual_line" if the byte at disp32 +0x18 is
// set, else "fallback_line" (+0x2a), "blitz_line" (+0x41), "withdraw_line" (+0x58), else
// "offence_line". (0x1412e89b5)
SIG(kSigPlanLineFlags, "41 83 FF 02 0F 85 ?? ?? ?? ?? 48 C7 45 ?? 00 00 00 00 C6 45 ?? 00 80 BA ?? ?? ?? ?? 00 74 ?? 48 8D 15 ?? ?? ?? ?? EB ?? 80 BA ?? ?? ?? ?? 00 74 ?? 48 8D 15 ?? ?? ?? ?? BF 0D 00 00 00 EB ?? 80 BA ?? ?? ?? ?? 00 74 ?? 48 8D 15 ?? ?? ?? ?? BF 0A 00 00 00 EB ?? 80 BA ?? ?? ?? ?? 00")
static const size_t kPlanVirtualDisp = 0x18, kPlanFallbackDisp = 0x2a, kPlanBlitzDisp = 0x41, kPlanWithdrawDisp = 0x58;

// --- Code shapes at RTTI-found addresses (numeric triggers, NOTES.md E2) -------------------
// CODE(name, "..."): checked with SigMatchAt at an address reached through an RTTI vtable, not
// scanned (so not required to be unique). tools/check_code_shapes.py checks them on exe copies.
#ifndef CODE
#define CODE(name, pattern) static const char name[] = pattern;
#endif
// CTriggerEntry<T>::Create (entry vtable slot 1): new(size) T. Size imm32 at +7, operator new
// E8 at +0xb, constructor E8 at +0x20, lea of T's vtable at +0x25 (rel32 at +0x28, length 7).
CODE(kCodeTriggerFactory, "40 53 48 83 EC 20 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B D8 48 89 44 24 38 48 85 C0 74 ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 89 03")
static const size_t kCodeFactorySizeImm = 7, kCodeFactoryNewCall = 0xb, kCodeFactoryCtorCall = 0x20,
                    kCodeFactoryVtableLea = 0x25;
// CIntTrigger::Evaluate (slot 22): right side = flag +0x70 ? ScriptValue(+0x68)/100000 : int +0x60;
// E8 at +0x30 = ScriptValueEval(holder, int64* out, scope, 0, false).
CODE(kCodeIntCompare, "40 57 48 83 EC 30 80 79 70 00 48 89 5C 24 48 48 8B D9 48 89 74 24 50 48 8B F2 74 ?? 4C 8B C2 C6 44 24 20 00 48 8D 54 24 40 48 83 C1 68 45 33 C9 E8")
static const size_t kCodeIntCompareEvalCall = 0x30;
// Numeric ReadClause (slot 5, shared by CIntTrigger and CValueTrigger): op = parser+0x78 stored
// at this+0x58; imm32 at +0x20 = -token('>'); '<' is the next token. Then slot 4(parser+0xc0).
CODE(kCodeNumericReadClause, "4C 8B DC 49 89 5B 10 49 89 73 18 57 48 81 EC ?? ?? ?? ?? 48 8B FA 48 8B F1 8B 42 78 89 41 58 05 ?? ?? ?? ?? 83 F8 01")
static const size_t kCodeNumericOpImm = 0x20;
// CValueTrigger::ReadValue (slot 4): right side read into the CScopedVariable at this+0x60.
CODE(kCodeValueReadValue, "48 89 5C 24 08 57 48 83 EC 40 48 8B DA 48 8B F9 E8 ?? ?? ?? ?? 84 C0 75 ?? 48 8D 4F 60")
// CTrigger block ReadClause (base slot 5): "cmp dword [parser+0xc0], 3" (3 = block value),
// somewhere in the first 0x80 bytes.
CODE(kCodeBlockValueCheck, "83 BE C0 00 00 00 03")
// CArmy strength / organisation ratio (RTTI .?AVCArmy@@ slots 34 and 39): cur (slot at +0x1f) *
// 100000 / max (slot at +0x34), clamped to 0..1. Both slots must have this shape.
CODE(kCodeArmyRatio, "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 20 48 8B 01 48 8B FA 48 8D 54 24 30 48 8B D9 FF 90 ?? ?? ?? ?? 4C 8B 03 48 8D 54 24 38 48 8B CB 48 8B F0 41 FF 90 ?? ?? ?? ?? 48 8B 08 48 85 C9")
// CArmy fighting strength (slot 35), what the division UI shows as "Strength": the strength ratio
// (call [rax+disp32 at +0x1a], must be slot 34) * the equipment ratio [rbx+disp32 at +0x30] / 1e5,
// clamped to 0..1.
CODE(kCodeArmyFightingStrength, "48 89 5C 24 10 57 48 83 EC 20 48 8B 01 48 8B FA 48 8D 54 24 30 48 8B D9 FF 90 ?? ?? ?? ?? 4C 8B 00 48 B8 09 E1 D1 C6 11 6B F1 29 4C 0F AF 83")
static const size_t kCodeArmyFightingInnerSlotDisp = 0x1a;
// After the "production.daily_serial" lea (+0x13): the production object's line list.
CODE(kCodeProductionDaily, "48 8D 8B ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 83 ?? ?? ?? ?? 4C 8B B0 ?? ?? ?? ?? 48 8B 7B ?? 48 63 43 ?? 48 8D 34 C7 48 3B FE 74 ?? 49 8B D6 48 8B 0F E8")
// CNumOfAvailableMilitaryFactoriesTrigger slot 23: production = TagToCountry(tag)->[disp32 +0x32].
CODE(kCodeAvailableMilitaryFactories, "40 53 48 83 EC 20 48 8B 01 48 8B DA 4C 8B C2 48 8D 54 24 30 FF 50 40 83 7C 24 30 00 7F 07 8B 43 08 89 44 24 30 48 8D 4C 24 30 E8 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ??")
static const size_t kCodeAvailMilTagToCountry = 0x2a, kCodeAvailMilProductionDisp = 0x32;
// CMilitaryProductionLine slot 11: equipment line->[disp32 +3], its type ->[disp32 +0xa], the
// type's archetype ->[disp32 +0x23].
CODE(kCodeLineEquipment, "48 8B 81 ?? ?? ?? ?? 48 8B 90 ?? ?? ?? ?? 48 8B 82 ?? ?? ?? ?? 48 8B C8 48 C1 E9 20 84 C9 75 ?? 48 8B 82 ?? ?? ?? ??")
static const size_t kCodeLineEquipmentDisp = 3, kCodeLineTypeDisp = 0xa, kCodeLineArchetypeDisp = 0x23;
// production_line_pause: the efficiency average kSigLineEfficiency calls (E8 at +0xd), function
// start: Average(line, out, n), n in r8d; max = line->vtable[disp8 +0x1d]().
CODE(kCodeLineEffAverage, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 01 41 8B D8 48 8B F2 48 8B F9 FF 50 ??")
static const size_t kCodeEffAverageMaxSlotDisp = 0x1d;
// CNavalProductionLine slot 11: mov rcx,[rcx+<equipment>]; jmp ... (same equipment field).
CODE(kCodeNavalLineEquipment, "48 8B 89 ?? ?? ?? ?? E9")
// The divisions loop right after the "army.daily" profiler zone (kAnchorArmyDaily, lea+0x14):
// mov rbx,[rdi+list]; movsxd rax,[rdi+count]; ...; call [rax+0x98] per division.
CODE(kCodeArmyDailyLoop, "48 8B 9F ?? ?? ?? ?? 48 63 87 ?? ?? ?? ?? 48 8D 34 C3 48 3B DE 74 ?? 0F 1F 40 00 48 8B 0B 48 8B 01 FF 90 98 00 00 00")

// --- Region scope templates (NOTES.md F5): the vanilla state iterators ----------------------
// CAnyStateTrigger slot 22: child scope = CEventScope copy of the scope (rdx; E8 at +0x26), then
// the parent's ROOT (mov rax,[rsi+0x18]) and FROM.
CODE(kCodeAnyStateEvaluate, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 81 EC ?? ?? ?? ?? 48 8B F2 48 8B F9 48 8D 4C 24 ?? E8 ?? ?? ?? ?? 90 48 8B 46 18")
static const size_t kCodeAnyStateScopeCopyCall = 0x26;
// CEveryStateEffect / CRandomStateEffect slot 13: candidates.count (+0xdc) = 0, then slot 25
// (collect) via call [rax+0xc8]. The candidates are a CPdxArray at +0xd0 { T** data, int cap,
// int count @+0xc, allocator* @+0x10 }.
CODE(kCodeTargetEffectExecute, "48 89 5C 24 10 48 89 74 24 18 57 48 81 EC ?? ?? ?? ?? 48 8B ?? 48 8B ?? C7 81 DC 00 00 00 00 00 00 00 48 8B 01 FF 90 C8 00 00 00")
// The `limit` key's handler in the every / random item handler: cmp dword [rcx+0x8c],0, else
// "Multiple limits in target effect": the limit trigger is embedded at +0x78 (child count +0x14).
CODE(kCodeTargetEffectLimit, "83 B9 8C 00 00 00 00 0F 84")
// CEveryStateEffect scalar deleting destructor: operator delete(this, size), E8 at +0x21.
CODE(kCodeScalarDeletingDtor, "48 89 5C 24 08 57 48 83 EC 20 8B DA 48 8B F9 E8 ?? ?? ?? ?? F6 C3 01 74 ?? BA ?? ?? ?? ?? 48 8B CF E8")
static const size_t kCodeDtorDeleteCall = 0x21;
// CProvinceBuildingItem scalar deleting destructor (its vtable slot 0, 0x141e41a20), hooked: stores
// the vtable (lea rel32 at +0xd) and the tooltip sub-object's vtable (lea at +0x19) at this+[disp8
// +0x23].
CODE(kCodePbDtor, "48 89 5C 24 08 57 48 83 EC 20 48 8D 05 ?? ?? ?? ?? 48 8B F9 48 89 01 8B DA 48 8D 05 ?? ?? ?? ?? 48 89 41 18 48 83 C1 38 E8")
static const size_t kCodePbDtorVtableLea = 0xa, kCodePbDtorTipVtableLea = 0x19, kCodePbDtorTipSubDisp = 0x23;
// Inside the CProvinceBuildingItem update (kSigPbUpdate, within 0x400 bytes; the custom icon item
// has the same code): the picture's enable test. IsEnabled = vtable +[disp32 +6], Enable +[disp32
// +0x16], Disable +[disp32 +0x2e] (the GUI element's vtable).
CODE(kCodePbUpdateEnable, "84 C0 74 18 FF 92 18 02 00 00 84 C0 ?? ?? 48 8B 03 48 8B CB FF 90 98 02 00 00 EB 16 FF 92 18 02 00 00 84 C0 ?? ?? 48 8B 03 48 8B CB FF 90 A0 02 00 00")
static const size_t kCodePbIsEnabledDisp = 6, kCodePbEnableDisp = 0x16, kCodePbDisableDisp = 0x2e,
                    kCodePbUpdateEnableRange = 0x400;
// CConfirmRemoveBuildingLevel (the "Remove Building" dialog), reached through kSigConfirmRemoveOpen
// and its RTTI vtable (NOTES.md I4):
// constructor (0x141fe6290): vtable lea rel32 at +0x26; state id at this+[disp32 +0x45], type
// index at this+[disp32 +0x4b], mode at this+[disp32 +0x55].
CODE(kCodeConfirmCtor, "48 89 5C 24 10 48 89 74 24 18 48 89 4C 24 08 57 48 83 EC 20 41 8B F9 41 8B D8 48 8B F1 E8 ?? ?? ?? ?? 90 48 8D 05 ?? ?? ?? ?? 48 89 06 48 8D 05 ?? ?? ?? ?? 48 89 46 10 48 8D 05 ?? ?? ?? ?? 48 89 46 38 89 9E ?? ?? ?? ?? 89 BE ?? ?? ?? ?? 8B 44 24 50 89 86 ?? ?? ?? ??")
static const size_t kCodeConfirmCtorVtableLea = 0x23, kCodeConfirmStateDisp = 0x45, kCodeConfirmTypeDisp = 0x4b,
                    kCodeConfirmModeDisp = 0x55;
// vtable slot 0, scalar deleting destructor (0x141fe6320), hooked: stores the vtable (lea at +0xa).
CODE(kCodeConfirmDtor, "48 89 5C 24 08 57 48 83 EC 20 48 8D 05 ?? ?? ?? ?? 8B DA 48 89 01 48 8B F9")
static const size_t kCodeConfirmDtorVtableLea = 0xa;
// vtable slot 1, still valid (0x141fe6bf0; the dialog goes when it says no), hooked.
CODE(kCodeConfirmValid, "48 89 5C 24 20 57 41 54 41 57 48 83 EC 30 80 3D ?? ?? ?? ?? 00 48 8B D9 41 BC E8 20 00 00")
// vtable slot 16, OK (0x141fe6380; posts CRemoveBuildingLevelCommand for the state building), hooked.
CODE(kCodeConfirmAccept, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 30 48 8B F1 41 BC E8 20 00 00 41 BF 10 00 00 00 44 8B 35")
// Both read the state id the constructor stores: movsxd rax,[reg+disp32] within 0x200 bytes.
CODE(kCodeConfirmReadState, "48 63 ?? ?? ?? 00 00")
static const int kConfirmDtorSlot = 0, kConfirmValidSlot = 1, kConfirmAcceptSlot = 16;
static const size_t kCodeConfirmReadRange = 0x200;

// CRailwayProductionLine slot 14 (shared getter): *out = this->[disp8 +3], the construction output
// assigned to the line today (fixed point). (0x140c17400)
CODE(kCodeRailLineOutput, "48 8B 41 ?? 48 89 02 48 8B C2 C3")
static const size_t kCodeRailLineOutputDisp = 3;
// CRailwayProductionLine cancel (the slot kSigRailLineDailyHead jumps to): mov byte [rcx+disp32 +2],1;
// ret. That byte (saved) makes slot 25 report the line finished. (0x141a944b0)
CODE(kCodeRailLineCancel, "C6 81 ?? ?? ?? ?? 01 C3")
static const size_t kCodeRailLineCancelFlagDisp = 2;
// CRailwayProductionLine slot 25, IsFinished (the production manager deletes a line when it returns
// true): cancelled, or every link at the target. Hooked. Function start. (0x141a958c0)
CODE(kCodeRailLineFinished, "40 55 48 83 EC 50 80 3D ?? ?? ?? ?? 00 40 B5 01 48 89 5C 24 ?? 48 89 7C 24 ?? 48 8B F9")
static const int kRailLineDailySlot = 24, kRailLineFinishedSlot = 25;

// --- Registry layouts ------------------------------------------------------------------------
// The trigger Register (reached through the has_global_flag stub's jmp): the trigger registry
// object keeps its std::map<int, entry*> at +disp8 (0x18 on the checked builds; an array and its
// allocator come first). lea rdi,[rcx+disp8] at +0x1f, disp8 at +0x22. The effect registry is the
// map itself (effect Register reads head = *registry).
CODE(kCodeTriggerRegisterMap, "48 8D 79 ?? 48 8B 37 48 8B 46 08")
static const size_t kCodeTriggerRegisterMapAt = 0x1f, kCodeTriggerRegisterMapDisp = 3;

// --- Armies (create_army, NOTES.md G1) ----------------------------------------------------
// Right after kSigBorderWarArmy (SigFindIn; 1.19.3 checks the army for null first, 1.19.2 does
// not): set_leader(army, leader, true) (call at +9), then the leader's virtual refresh
// (call [reg+disp32], disp at +0x16). The registers differ by build (1.19.3: army in rax, vtable
// in rdx; 1.19.4.2: rbx and rax), so those bytes are wildcards.
CODE(kCodeBorderWarSetLeader, "41 B0 01 48 8B D7 48 8B ?? E8 ?? ?? ?? ?? 48 8B ?? 48 8B CF FF ?? ?? ?? ?? ??")
static const size_t kCodeBorderWarSetLeaderCall = 9, kCodeBorderWarLeaderSlotDisp = 0x16;
// COrderGroupCommand slot 10 (the UI's "create army"): resolves the manager handle (call at +0x31
// = the reference-handle resolver) ...
CODE(kCodeOrderGroupExecute, "48 89 5C 24 10 57 48 83 EC 40 83 79 ?? 00 48 8B D9 7F ?? 80 79 ?? 00 75 ?? 48 83 C1 ?? 48 89 74 24 50 33 FF 39 39 75 ?? 39 79 04 75 ?? 8B F7 EB ?? E8 ?? ?? ?? ??")
static const size_t kCodeOrderGroupResolveCall = 0x31;
// ... and further in (SigFindIn) calls create_army (call at +0x11), the same as start_border_war's.
CODE(kCodeOrderGroupCreate, "44 0F B6 4B ?? 4C 8D 41 ?? 48 8D 51 ?? 48 83 C1 ?? E8 ?? ?? ?? ??")
static const size_t kCodeOrderGroupCreateCall = 0x11;
// CSetArmyLeaderCommand slot 9 (can execute): resolves the army (call at +0x2a), then
// can_change_leader(army, nullptr) (call at +0x6d).
CODE(kCodeSetLeaderCheck, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 50 48 8B D9 48 83 C1 ?? 83 39 00 75 ?? 83 79 04 00 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F8 48 85 C0 0F 84 ?? ?? ?? ?? 33 ED 39 6B ?? 75 ?? 39 6B ?? 75 ?? 8B F5 EB ?? 48 8D 4B ?? E8 ?? ?? ?? ?? 48 8B F0 48 8B CF E8 ?? ?? ?? ?? 48 3B C6 0F 84 ?? ?? ?? ?? 33 D2 48 8B CF E8 ?? ?? ?? ??")
static const size_t kCodeSetLeaderCheckResolveCall = 0x2a, kCodeSetLeaderCheckCanChangeCall = 0x6d;
// 1.19.4.2 restructured that function (new checks first; the army in rsi, the general in rbx).
// When kCodeSetLeaderCheck does not match at its start, this is searched in its first 0x200 bytes
// (SigFindIn): the army's current leader compared with the general, can_change_leader(army,
// nullptr) (call at +0x16), then the general's led group (add rbx,disp32, disp at +0x27) resolved
// (call at +0x37) for the second can_change_leader.
CODE(kCodeSetLeaderCheck1194, "48 8B CE E8 ?? ?? ?? ?? 48 3B C3 0F 84 ?? ?? ?? ?? 33 D2 48 8B CE E8 ?? ?? ?? ?? 84 C0 74 ?? 48 85 DB 74 ?? 48 81 C3 ?? ?? ?? ?? 39 3B 75 ?? 39 7B 04 74 ?? 48 8B CB E8 ?? ?? ?? ??")
static const size_t kCodeSetLeaderCheck1194CanChangeCall = 0x16, kCodeSetLeaderCheck1194LedGroupDisp = 0x27,
                    kCodeSetLeaderCheck1194ResolveCall = 0x37;
// set_leader(army, leader, link) itself: its debug log reads the leader's name (std::string,
// capacity disp8 at +0x4c, text disp8 at +0x51), then the army's current leader (disp32 at +0x76).
CODE(kCodeSetLeaderStart, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 80 3D ?? ?? ?? ?? 00 41 0F B6 E8 48 8B FA 48 8B D9 74 ?? 41 B9 05 00 00 00 48 8D 15 ?? ?? ?? ?? 41 B8 ?? ?? ?? ?? 48 8D 4C 24 20 E8 ?? ?? ?? ?? 48 85 FF 74 ?? 48 83 7F ?? 0F 4C 8D 4F ?? 76 ?? 4D 8B 09 EB ?? 4C 8D 0D ?? ?? ?? ?? 44 8B 43 ?? 48 8D 15 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B B3 ?? ?? ?? ??")
static const size_t kCodeSetLeaderNameCapDisp = 0x4c, kCodeSetLeaderNameDisp = 0x51, kCodeSetLeaderArmyLeaderDisp = 0x76;
// can_change_leader(army, reasonOut) itself (from kCodeSetLeaderCheck), only to tell which of its
// refusals applies: army groups always may (flag disp8 at +0x1c); "in a border war" when a field
// (disp32 at +0x2d) is set and the army has a leader (disp32 at +0x3b) ...
CODE(kCodeCanChangeStart, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 40 48 8B FA 48 8B D9 80 79 ?? 00 74 ?? B0 01 E9 ?? ?? ?? ?? 40 B5 01 48 83 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 83 B9 ?? ?? ?? ?? 00")
static const size_t kCodeCanChangeGroupDisp = 0x1c, kCodeCanChangeWarDisp = 0x2d, kCodeCanChangeLeaderDisp = 0x3b;
// ... then (SigFindIn) "being deployed" when either of two flags is set (disp32 at +2 and +0xb) ...
CODE(kCodeCanChangeDeploying, "80 BB ?? ?? ?? ?? 00 75 ?? 80 BB ?? ?? ?? ?? 00 75")
static const size_t kCodeCanChangeDeployDisp = 2, kCodeCanChangeDeploy2Disp = 0xb;
// ... and after it "being withdrawn" (flag disp32 at +2).
CODE(kCodeCanChangeWithdrawing, "80 BB ?? ?? ?? ?? 00 0F 84")
static const size_t kCodeCanChangeWithdrawDisp = 2;
// CIsArmyLeader slot 22 (is_army_leader): character -> army leader role (call at +0x34), role
// type disp32 at +0x48 (< 2: field marshal 0, corps commander 1).
CODE(kCodeIsArmyLeaderEval, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B F1 48 8B FA 48 8B CA E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 74 ?? 48 8B CF E8 ?? ?? ?? ?? 84 C0 75 ?? 48 8B CB E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B CB E8 ?? ?? ?? ?? 83 B8 ?? ?? ?? ?? 01")
static const size_t kCodeIsArmyLeaderRoleCall = 0x34, kCodeIsArmyLeaderTypeDisp = 0x48;
// CIsLeadingArmy slot 22 (is_leading_army): role type disp32 at +0x18, the led group's handle
// (lea, disp32 at +0x27), the resolver (call at +0x3e), the group's army-group flag (disp8 at +0x61).
CODE(kCodeIsLeadingArmyEval, "40 56 48 83 EC 20 48 8B F1 48 8B CA E8 ?? ?? ?? ?? 48 85 C0 74 ?? 83 B8 ?? ?? ?? ?? 01 77 ?? 48 89 5C 24 30 48 8D 98 ?? ?? ?? ?? 48 89 7C 24 38 33 FF 39 3B 75 ?? 39 7B 04 74 ?? 48 8B CB E8 ?? ?? ?? ?? 48 85 C0 74 ?? 39 3B 75 ?? 39 7B 04 75 ?? 48 8B C7 EB ?? 48 8B CB E8 ?? ?? ?? ?? 40 38 78 ??")
static const size_t kCodeLeadingTypeDisp = 0x18, kCodeLeadingGroupDisp = 0x27, kCodeLeadingResolveCall = 0x3e,
                    kCodeLeadingArmyGroupDisp = 0x61;
// CIsGeneralCapturedTrigger slot 22 (is_general_captured): the leader's "captured" virtual
// (call [rdx+disp32], disp at +0x27).
CODE(kCodeIsCapturedEval, "40 53 48 83 EC 20 48 8B D9 48 8B CA E8 ?? ?? ?? ?? 48 85 C0 74 ?? 83 B8 ?? ?? ?? ?? 01 77 ?? 48 8B 10 48 8B C8 FF 92 ?? ?? ?? ??")
static const size_t kCodeIsCapturedSlotDisp = 0x27;
// CRecruitCharacterEffect slot 13 (recruit_character), found inside it (SigFindIn): mov rax,
// [rip+gamestate]; mov edx,[r?+0x58] (the token); mov rcx,[rax+<characters>]; call find_character.
// gamestate rel32 at +3 (insn 7), characters disp32 at +0xe, call at +0x12.
CODE(kCodeCharacterLookup, "48 8B 05 ?? ?? ?? ?? 41 8B ?? 58 48 8B 88 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B D8 48 85 C0 0F 85 ?? ?? ?? ??")
static const size_t kCodeCharacterGameStateRel = 3, kCodeCharacterManagerDisp = 0xe, kCodeCharacterFindCall = 0x12;
// ... then the owner check: call owner_tag_address(character) (+3); mov r?,rax (rsi on 1.19.3,
// rdi on 1.19.4.2); cmp dword [rax],0; jle.
CODE(kCodeCharacterOwnerCheck, "48 8B CB E8 ?? ?? ?? ?? 48 8B ?? 83 38 00 0F 8E")
static const size_t kCodeCharacterOwnerCall = 3;
// owner_tag_address: lea rax,[rcx+disp8]; ret.
CODE(kCodeCharacterOwnerGetter, "48 8D 41 ?? C3")
// CSetOrderGroupNameCommand slot 10 (rename army): resolves the army (call at +0x1c); the name
// std::string at disp32 +0x3c; the engine's std::string assign (jmp at +0x58).
CODE(kCodeSetArmyName, "40 53 48 83 EC 20 48 8B D9 48 83 C1 ?? 83 39 00 75 ?? 83 79 04 00 75 ?? 33 C0 EB ?? E8 ?? ?? ?? ?? 48 83 7B ?? 00 75 ?? 48 8B C8 48 83 C4 20 5B E9 ?? ?? ?? ?? 48 8D 53 ?? 48 8D 88 ?? ?? ?? ?? 48 3B CA 74 ?? 48 83 7A 18 0F 4C 8B 42 10 76 ?? 48 8B 12 48 83 C4 20 5B E9 ?? ?? ?? ??")
static const size_t kCodeSetArmyNameResolveCall = 0x1c, kCodeSetArmyNameDisp = 0x3c, kCodeSetArmyNameAssign = 0x58;
// CHasCharacterTrigger slot 22 (has_character): resolves its character target (call at +0x38).
// That resolver falls back to a lookup of the character among the scope country's characters,
// which works after a save is loaded (recruit_character's global table above does not).
CODE(kCodeHasCharacterEval, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B D9 48 8B FA 48 8D 4A 08 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8D 4B ?? 45 33 C0 48 8B D7 48 8B E8 E8 ?? ?? ?? ??")
static const size_t kCodeHasCharacterResolveCall = 0x38;
// ... in a function the resolver calls (SigFindIn): intern the name (+0), tag -> country (+8),
// country -> its characters (+0x10), find(characters, token, true) (+0x1f).
CODE(kCodeCountryCharacterLookup, "E8 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 8B 54 24 ?? 41 B0 01 48 8B C8 E8 ?? ?? ?? ??")
static const size_t kCodeCountryCharactersCall = 0x10, kCodeCountryCharacterFindCall = 0x1f;

// --- Joining an army (add_to_army, NOTES.md G4) ---------------------------------------------
// Addresses are 1.19.4.2 (v1.19.4.2.2da5), the build these were found on.
// In create_army (SigFindIn from its start): the move of each unit into the new army,
// move(army, unit, true, true) (call at +0x12). The unit register differs by build, so its byte is
// a wildcard. (0x140c41a40)
CODE(kCodeCreateArmyMove, "41 B1 01 45 0F B6 C1 49 8B ?? 4C 8B 74 24 ?? 49 8B CE E8 ?? ?? ?? ??")
static const size_t kCodeCreateArmyMoveCall = 0x12;
// ... after it (SigFindIn), the loop over the units' old armies: cleanup(old army) (call at +6),
// which deletes an army left without members. (0x140c41acf)
CODE(kCodeCreateArmyCleanup, "7E ?? 49 8B 0C ?? E8 ?? ?? ?? ??")
static const size_t kCodeCreateArmyCleanupCall = 6;
// move(army, unit, skipIfMember, flag) itself (COrdersGroup), found inside it (SigFindIn):
// the tag assert: the unit's tag (disp32 at +2) against the army's (disp8 at +0x17). (0x140c456ad)
CODE(kCodeArmyMoveTag, "8B 87 ?? ?? ?? ?? 89 44 24 ?? 74 ?? 80 3D ?? ?? ?? ?? 00 75 ?? 8B 53 ??")
static const size_t kCodeArmyMoveUnitTagDisp = 2, kCodeArmyMoveArmyTagDisp = 0x17;
// ... the member test: the unit's entry (lea, disp32 at +6) searched in the army's member list
// (disp8 at +0x24), count disp8 at +0xf. (0x140c45724)
CODE(kCodeArmyMoveMembers, "40 84 F6 48 8D B7 ?? ?? ?? ?? 74 ?? 48 63 43 ?? 33 D2 85 C0 7E ?? 48 85 FF 4C 8B C6 4C 8B C8 8B CA 48 8B 43 ??")
static const size_t kCodeArmyMoveEntryDisp = 6, kCodeArmyMoveCountDisp = 0xf, kCodeArmyMoveListDisp = 0x24;
// ... then the unit's current army (disp32 at +3) leaves it (UngroupMember), the entry is appended
// to the member list (lea, disp8 at +0x25), and the unit's army field is compared (disp32 at
// +0x35) and set (disp32 at +0x41) to the new army. (0x140c4576a)
CODE(kCodeArmyMoveUnitArmy, "48 8B 8F ?? ?? ?? ?? 48 85 C9 74 ?? 44 0F B6 C5 48 8B D7 E8 ?? ?? ?? ?? 48 8D 54 24 ?? 48 89 74 24 ?? 48 8D 4B ?? E8 ?? ?? ?? ?? 48 8D 87 ?? ?? ?? ?? 48 39 9F ?? ?? ?? ?? 74 03 C6 00 01 48 89 9F ?? ?? ?? ??")
static const size_t kCodeArmyMoveUnitArmyDisp = 3, kCodeArmyMoveAppendListDisp = 0x25, kCodeArmyMoveUnitArmyCmpDisp = 0x35,
                    kCodeArmyMoveUnitArmySetDisp = 0x41;
// cleanup(army) itself: nothing unless the member count (disp8 at +0xb) is 0; then the army leaves
// its manager and is deleted. Function start. (0x140f70840)
CODE(kCodeArmyCleanup, "48 83 EC 28 48 85 C9 74 ?? 83 79 ?? 00 75 ?? 48 89 4C 24 ?? 48 8D 54 24 ?? 48 89 5C 24 ?? 48 8B 59 ??")
static const size_t kCodeArmyCleanupCountDisp = 0xb;
// CDestroyUnitEffect slot 13 (destroy_unit) calls the scope's division getter first (call at +9):
// the unit handle in the scope (disp8 at +7), resolved (call at +0x13), minus the reference offset
// (imm8 at +0x20, 0xF0 = -0x10). (0x14057cba0)
static const size_t kDestroyUnitGetterCall = 9;
CODE(kCodeScopeDivision, "48 83 EC 28 48 83 C1 ?? 83 39 00 75 06 83 79 04 00 74 ?? E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 83 C0 ?? 48 83 C4 28 C3")
static const size_t kCodeScopeDivisionDisp = 7, kCodeScopeDivisionResolveCall = 0x13, kCodeScopeDivisionRefImm = 0x20;

// --- Sending divisions home (send_home, NOTES.md Part V) -------------------------------------------
// Addresses are 1.20 (v1.20.0.0.8873); every shape is the same on 1.19.5. The game's own return
// of volunteers (CVolunteerForceTransfer), reached from recall_volunteers_from.
// CRecallVolunteersFromEffect slot 13: the target country (scope slot 0xc8), tag -> country of the
// scope's own tag (+0x25), recall(owner, &target) (call at +0x32). Function start. (0x140374f00)
CODE(kCodeRecallVolunteersExecute, "40 53 48 83 EC 20 48 8B 01 48 8B DA 4C 8B C2 48 8D 54 24 30 FF 90 ?? ?? ?? ?? 83 7C 24 30 00 7E ?? 48 8D 4B 08 E8 ?? ?? ?? ?? 48 8D 54 24 30 48 8B C8 E8 ?? ?? ?? ??")
static const size_t kCodeRecallVolunteersCall = 0x32;
// recall(owner, &host) itself: the owner's division list (disp32 at +0x37) and count (disp32 at
// +0x3e), each division tested by the game's is-volunteer (call at +0x66), then its "fighting for"
// tag (disp32 at +0x76). Function start. (0x14071f8d0)
CODE(kCodeRecallVolunteers, "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 57 41 54 41 55 41 56 41 57 48 81 EC 90 00 00 00 0F 29 70 C8 4C 8B FA 4C 8B E9 48 8D 4C 24 30 E8 ?? ?? ?? ?? 90 4D 8B B5 ?? ?? ?? ?? 49 63 85 ?? ?? ?? ?? 49 8D 2C C6 45 33 E4 4C 3B F5 0F 84 ?? ?? ?? ?? F3 0F 10 35 ?? ?? ?? ?? 66 0F 1F 44 00 00 49 8B 1E 48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 8D 8B ?? ?? ?? ??")
static const size_t kCodeRecallDivisionsDisp = 0x37, kCodeRecallDivisionCountDisp = 0x3e, kCodeRecallIsVolunteerCall = 0x66,
                    kCodeRecallFightingForDisp = 0x76;
// ... and later in it (SigFindIn): create(owner, &host, &owner's tag, &divisions, sending = 0)
// (call at +0x14). (0x14071faba)
CODE(kCodeRecallCreateCall, "44 88 64 24 20 4C 8D 4C 24 30 4D 8D 45 08 49 8B D7 48 8B C8 E8 ?? ?? ?? ??")
static const size_t kCodeRecallCreateCallAt = 0x14;
// create(owner, &from, &to, &divisions, sending) itself: the arrival province first,
// choose(&from, &to) (call at +0x3f); none = nothing created. Function start. (0x14072fef0)
CODE(kCodeTransferCreate, "48 8B C4 48 89 58 20 4C 89 40 18 48 89 50 10 48 89 48 08 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 A9 48 81 EC A0 00 00 00 0F 29 70 B8 49 8B D9 4D 8B F8 48 8B C2 4C 8B E9 49 8B D0 48 8B C8 E8 ?? ?? ?? ?? 48 89 45 F7 48 85 C0 0F 84")
static const size_t kCodeTransferChooseCall = 0x3f;
// ... in it (SigFindIn): the divisions it takes: land units (+8 == 0) whose second tag (disp32 at
// +0x18) is not set, grouped by their army (disp32 at +0x2c). (0x14072ffa0)
CODE(kCodeTransferUnitFilter, "48 8B 1F 48 85 DB 0F 84 ?? ?? ?? ?? 83 7B 08 00 0F 85 ?? ?? ?? ?? 83 BB ?? ?? ?? ?? 00 0F 8F ?? ?? ?? ?? 41 8B D1 89 55 ?? 48 8B 83 ?? ?? ?? ??")
static const size_t kCodeTransferSecondTagDisp = 0x18, kCodeTransferUnitArmyDisp = 0x2c;
// ... (SigFindIn) each new transfer appended to the owner's transfer list (disp32 at +3; count
// disp32 at +0xe), then start(transfer, province) (call at +0x19). (0x140730271)
CODE(kCodeTransferAppend, "49 8B 85 ?? ?? ?? ?? 4C 89 24 C8 41 FF 85 ?? ?? ?? ?? 48 8B 55 F7 49 8B CC E8 ?? ?? ?? ??")
static const size_t kCodeTransferListDisp = 3, kCodeTransferCountDisp = 0xe, kCodeTransferStartCall = 0x19;
// start(transfer, province) itself: the province's id (disp32 at +0x29) into the transfer's arrival
// province (disp8 at +0x2f); the days from VOLUNTEERS_TRANSFER_SPEED (rip rel32 at +0x45, insn
// ends at +0x49) into the transfer's days (disp8 at +0x4c). Function start. (0x1415c1820)
CODE(kCodeTransferStart, "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 0F 29 B4 24 ?? ?? ?? ?? 4C 8B E9 8B 82 ?? ?? ?? ?? 89 41 ?? 48 83 C1 0C E8 ?? ?? ?? ?? 4C 8B F8 48 89 85 ?? ?? ?? ?? 8B 15 ?? ?? ?? ?? 41 89 55 ??")
static const size_t kCodeTransferProvinceIdDisp = 0x29, kCodeTransferArrivalDisp = 0x2f, kCodeTransferDaysDefineRel = 0x45,
                    kCodeTransferDaysDisp = 0x4c;
// ... in it (SigFindIn): each division leaves its province (the unit's province, disp32 at +6), then
// its army (disp32 at +0x1d) is recorded once (the transfer's flag, disp8 at +0x2d). (0x1415c1d42)
CODE(kCodeTransferLeave, "48 8B D6 48 8B 8E ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B CE E8 ?? ?? ?? ?? 48 8B F8 48 8B 9E ?? ?? ?? ?? 48 85 DB 0F 84 ?? ?? ?? ?? 41 80 7D ?? 00 0F 85")
static const size_t kCodeTransferUnitProvinceDisp = 6, kCodeTransferLeaveArmyDisp = 0x1d, kCodeTransferArmyRecordedDisp = 0x2d;

// --- Division pathing (division_pathing, NOTES.md Part W) -----------------------------------------
// Addresses are 1.20 (v1.20.0.0.8873); every shape is the same on 1.19.5. The game's own route and
// travel time, as the unit tooltip's "arrives in N days" computes them.
ANCHOR(kAnchorUnitMovingDaysHours, "UNIT_MOVING_DAYS_HOURS")
// Before that lea (SigFindIn, kPathUiBlockRange back): the tooltip's time call: the unit's path-time
// cache (call at +3), its path end (+0xe), then ui_time(unit, &out, unit->[disp32 +0x28] (the
// province it stands in), end, flag, cache) (call at +0x36) and hours(&t) (call at +0x3e).
// (0x14196383a)
CODE(kCodePathUiBlock, "49 8B CC E8 ?? ?? ?? ?? 48 8B D8 49 8B CC E8 ?? ?? ?? ?? 48 89 5C 24 28 0F B6 4C 24 38 88 4C 24 20 4C 8B C8 4D 8B 84 24 ?? ?? ?? ?? 48 8D 95 ?? ?? ?? ?? 49 8B CC E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ??")
static const size_t kPathUiBlockRange = 0x100, kCodePathUiProvinceDisp = 0x28, kCodePathUiTimeCall = 0x36,
                    kCodePathUiHoursCall = 0x3e;
// hours(const int64* t): ceil(t / 100000) (imm32 100000 at +0x21): time is fixed point, 100000 = one
// hour. Function start. (0x14049c240)
CODE(kCodePathHours, "4C 8B 01 48 B8 09 E1 D1 C6 11 6B F1 29 49 F7 E8 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 D0 48 69 C2 A0 86 01 00 4C 2B C0 33 C0 4D 85 C0 0F 9F C0 03 C2 C3")
// ui_time(unit, int64* out, from, to, flag, cache) itself: a path array on its stack (data at
// rsp+0x50, count +0x5c, allocator +0x60 from the lea at +0x5b (rel32 +0x5e, length 7), a dword
// +0x68), path_time(... useCache = 1) (call at +0xa5), then, if the array has data, count = 0 and
// allocator->vtable[+0x10](allocator, data). Function start. (0x140c53fa0)
CODE(kCodePathUiTime, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 70 49 8B F9 49 8B F0 48 8B DA 48 8B E9 45 33 F6 4C 89 74 24 50 4C 89 74 24 58 44 8B 15 ?? ?? ?? ?? 65 48 8B 04 25 58 00 00 00 B9 ?? ?? ?? ?? 4A 8B 04 D0 8B 04 01 39 05 ?? ?? ?? ?? 0F 8F ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 48 89 44 24 60 44 89 74 24 68 C6 44 24 40 01 0F B6 84 24 A0 00 00 00 88 44 24 38 48 8B 84 24 A8 00 00 00 48 89 44 24 30 C6 44 24 28 00 48 8D 44 24 50 48 89 44 24 20 4C 8B CF 4C 8B C6 48 8B D3 48 8B CD E8 ?? ?? ?? ?? 90 48 8B 54 24 50 48 85 D2 74 ?? 44 89 74 24 5C 48 8B 4C 24 60 48 8B 01 FF 50 10")
static const size_t kCodePathUiTimeAllocLea = 0x5b, kCodePathUiTimePathCall = 0xa5;
// path_time(unit, int64* out, from, to, CPdxArray<int>* path, bool p6, cache*, bool strategic, bool
// useCache) itself: path->count (+0xc) = 0; strategic if unit->[disp32 +0x3a] (in strategic
// redeployment) or the argument. Function start. (0x140c540c0)
CODE(kCodePathTime, "48 89 5C 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 4D 8B E9 4D 8B E0 4C 8B D2 48 8B F1 48 8B 7D ?? C7 47 0C 00 00 00 00 80 B9 ?? ?? ?? ?? 00 75 ?? 80 7D ?? 00 75 ?? 45 32 F6 EB ?? 41 B6 01")
static const size_t kCodePathTimeStrategicDisp = 0x3a, kPathTimeRange = 0x600;
// In it (SigFindIn): the "path starts at sea" test of its p6 branch: province->[disp32 +3] ->
// byte [disp32 +9] & 3 (imm8 at +0xd); 0 = a sea province. (0x140c54406)
CODE(kCodePathSeaTest, "48 8B 88 ?? ?? ?? ?? F6 81 ?? ?? ?? ?? 03 0F 85")
static const size_t kCodePathSeaInfoDisp = 3, kCodePathSeaFlagsDisp = 9;
// ... and (SigFindIn) the time along the path: time(unit, &t, path) (call at +0xa). (0x140c544ab)
CODE(kCodePathTimeCall, "4C 8B C7 48 8D 55 ?? 48 8B CE E8 ?? ?? ?? ??")
static const size_t kCodePathTimeCallAt = 0xa;
// time(unit, int64* out, path) itself: starts from the unit's province (disp32 at +0x28). Function
// start. (0x140c53cb0)
CODE(kCodePathAlong, "48 89 5C 24 10 4C 89 44 24 18 55 56 57 41 54 41 55 41 56 41 57 48 83 EC ?? 4D 8B 38 33 DB 49 63 40 0C 4C 8B EA 4C 8B B1 ?? ?? ?? ?? 4C 8B E1")
static const size_t kCodePathAlongProvinceDisp = 0x28;
// The volunteer transfer's arrival choice (send_home's choose, reached as there), at its start
// (SigFindIn kPathChooseRange): tag -> country, capital_state(country) (call at +0x13), none ->
// nothing; capital_province(country) (call at +0x27). (0x1415bf22a)
CODE(kCodeChooseCapital, "48 8B CA E8 ?? ?? ?? ?? 48 8B D8 48 89 44 24 ?? 48 8B C8 E8 ?? ?? ?? ?? 4C 8B F0 48 85 C0 0F 84 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ??")
static const size_t kPathChooseRange = 0x60, kCodeChooseCapitalStateCall = 0x13, kCodeChooseCapitalProvinceCall = 0x27;
// capital_province(country) itself: capital_state(country) (call at +4), its best victory point
// province, null without a capital. Function start. (0x1407356a0)
CODE(kCodeCapitalProvince, "48 83 EC 38 E8 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 74")
static const size_t kCodeCapitalProvinceStateCall = 4;

// --- Time control (time_control, NOTES.md Part K) ------------------------------------------------
// CInGameIdler::TogglePause(int mode) at the slot the console calls (kSigConsoleSpeedPause): mode 1
// = the player (button, Space, console), mode 0 = automatic (event popups: CAutomaticPause). Single
// player: flips the paused byte; multiplayer: posts CPauseGame. Function start.
CODE(kCodeIdlerTogglePause, "48 89 5C 24 10 48 89 6C 24 20 56 57 41 54 41 55 41 57 48 83 EC 30 8B F2 48 8B D9 48 8B 89 ?? ?? ?? ?? E8")
static const size_t kCodeIdlerToggleCheckDisp = 0x1e;  // the observer / game-over check's member
// CInGameIdler::IsPaused(): return this->paused (disp32 at +3).
CODE(kCodeIdlerIsPaused, "0F B6 81 ?? ?? ?? ?? C3")
static const size_t kCodeIdlerPausedDisp = 3;
// RequestGameSpeed(idler, speed 0-based, bool fromPlayer), the console's call target: the same
// observer / game-over check as TogglePause (idler member disp32 at +0x1d). Function start.
CODE(kCodeGameSpeedRequest, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 56 48 83 EC 30 45 8B F0 8B F2 48 8B D9 48 8B 89 ?? ?? ?? ?? E8")
static const size_t kCodeGameSpeedRequestCheckDisp = 0x1d;
// End of CTopBar::UpdateDate (SigFindIn from its start): lea rcx,[gamestate+date] (disp32 at +3);
// E8 at +0xa: FormatDate(CGameDate*, out, bool); E8 at +0x15: SetText(widget, text); ret.
CODE(kCodeTopBarDateTail, "48 81 C1 ?? ?? ?? ?? 41 B0 01 E8 ?? ?? ?? ?? 48 8B D0 48 8B CF E8 ?? ?? ?? ?? 48 83 C4 50 5F C3")
static const size_t kCodeTopBarDateObjDisp = 3, kCodeTopBarFormatCall = 0xa;
// FormatDate: the hour count (CGameDate +disp8 at +0x1a) minus the base (imm32 at +0x21) = hours
// since year 0, 8760 per year (no leap years), shown as " %d:00, %d %s, %d" with hour % 24 + 1.
CODE(kCodeGameDateFormat, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 81 EC A0 00 00 00 44 8B 49 ?? 48 8B FA 41 81 E9 ?? ?? ?? ??")
static const size_t kCodeGameDateHoursDisp = 0x1a, kCodeGameDateBaseImm = 0x21;
// The pause button refresh (kSigTopBarPauseClick's jmp target) hides one button and shows the
// other, the engine's idiom for a widget (SigFindIn within 0x200):
//   hide: w->Hide() (vtable disp32 at +5); or byte [w+flags],bit (disp8 at +0xb, imm8 at +0xc)
CODE(kCodeWidgetHide, "48 8B 10 FF 92 ?? ?? ?? ?? 80 4B ?? ??")
static const size_t kCodeWidgetHideDisp = 5, kCodeWidgetFlagsDisp = 0xb, kCodeWidgetHiddenBit = 0xc;
//   show: and byte [w+flags],~bit (disp8 at +2, imm8 at +3); ...; w->Show() (vtable disp8 at +0x18)
CODE(kCodeWidgetShow, "80 60 ?? ?? 48 8B 07 66 0F 7F 44 24 20 FF 50 68 48 8B C8 48 8B 10 FF 52 ??")
static const size_t kCodeWidgetShowFlagsDisp = 2, kCodeWidgetShowMask = 3, kCodeWidgetShowDisp = 0x18;
// The pause button refresh itself starts by looking up "time_control_window": a string view
// { lea of the name (rel32 at +0x1b, insn at +0x18), length imm8 at +0x14 }, the top bar's root
// window (disp8 at +0x2a), its find-window vtable disp32 at +0x43: root->FindWindow(&view, true).
CODE(kCodeTopBarPauseRefresh, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 C7 44 24 28 ?? 00 00 00 48 8D 15 ?? ?? ?? ?? 48 89 54 24 20 48 8B D9 48 8B 49 ?? 48 8D 54 24 20 0F 28 44 24 20 41 B0 01 66 0F 7F 44 24 20 48 8B 01 FF 90 ?? ?? ?? ??")
static const size_t kCodeRefreshNameLen = 0x14, kCodeRefreshNameLea = 0x18, kCodeRefreshRootDisp = 0x2a,
                    kCodeRefreshFindDisp = 0x43;
// The CTopBar destructor (RTTI vtable slot 0) has the kCodeScalarDeletingDtor shape.
// --- Equipment conversion (NOTES.md Part J), found inside the SIG functions with SigFindIn ----
// BuildConvertFromList grows the list: alloc = allocator [disp32 +3] vtable [disp8 +0x18]
// (size, 8); count [+0x1f]; memcpy from list [+0x2a]; free = allocator [+0x39] vtable [disp8
// +0x49] (list [+0x43]); list = new [+0x4d]; capacity = new [+0x53].
CODE(kCodeConvListGrow, "48 8B 8D ?? ?? ?? ?? 48 8B 01 8B D7 48 C1 E2 03 41 B8 08 00 00 00 FF 50 ?? 48 8B D8 4C 63 85 ?? ?? ?? ?? 49 C1 E0 03 48 8B 95 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ?? 48 8B 01 48 8B 95 ?? ?? ?? ?? FF 50 ?? 48 89 9D ?? ?? ?? ?? 89 BD ?? ?? ?? ??")
static const size_t kCodeConvGrowAlloc = 3, kCodeConvGrowAllocSlot = 0x18, kCodeConvGrowCount = 0x1f, kCodeConvGrowList = 0x2a,
                    kCodeConvGrowAlloc2 = 0x39, kCodeConvGrowList2 = 0x43, kCodeConvGrowFreeSlot = 0x49,
                    kCodeConvGrowList3 = 0x4d, kCodeConvGrowCap = 0x53;
// CanConvert's list test: count = target type [disp32 +3]; source type = design [disp32 +0xc];
// list = target type [disp32 +0x17].
CODE(kCodeCanConvertList, "49 63 82 ?? ?? ?? ?? 33 D2 4D 8B 89 ?? ?? ?? ?? 85 C0 7E ?? 49 8B 8A ?? ?? ?? ??")
static const size_t kCodeCanConvListCount = 3, kCodeCanConvListType = 0xc, kCodeCanConvListList = 0x17;
// The post-load stores the generation depth: mov [rbx+disp32 +0xe],esi (esi = the parent hops).
CODE(kCodePostLoadDepth, "83 BB ?? ?? ?? ?? 00 48 8B 6C 24 68 89 B3 ?? ?? ?? ?? 0F 84")
static const size_t kCodePostLoadDepthDisp = 0xe;
// ConversionCost: the source design's unit-type bits (its role: what its modules'
// add_equipment_type make it) [disp32 +0xd] and the naval mask pick the formula; naval chassis IC =
// source design->type [disp32 +0x1e] ->chassis IC, times the BASE_NAVAL define (imul rcx,[rip]).
CODE(kCodeConvCostChassis, "48 B9 C1 03 40 00 80 00 00 00 49 8B 85 ?? ?? ?? ?? 48 23 C1 48 89 44 24 ?? 74 ?? 49 8B 8D ?? ?? ?? ?? 48 8B 89 ?? ?? ?? ?? 48 0F AF 0D")
static const size_t kCodeConvCostRoleDisp = 0xd, kCodeConvCostTypeDisp = 0x1e;
// ConvertTooltip appends with std::string::append(out, p, n): lea rdx,[rsp+x]; cmp; cmova; mov
// r8,[size]; mov rcx,rdi (out); E8 at +0x19.
CODE(kCodeConvTipAppend, "48 8D 54 24 ?? 48 83 7C 24 ?? 0F 48 0F 47 54 24 ?? 4C 8B 44 24 ?? 48 8B CF E8")
static const size_t kCodeConvTipAppendCall = 0x19;
// The stockpile walk (0x1419bd150, the rebuild's call that reaches CanConvert), after CanConvert
// said yes: a design whose byte [disp32 +2] (obsolete) is 0 is skipped if its owner [disp8 +0xc]
// is the country, or if both tags are set and Friendly(&owner, tag) (E8 at +0x21) is true.
CODE(kCodeStockpileSkip, "80 BB ?? ?? ?? ?? 00 75 ?? 48 8D 4B ?? 8B 01 8B 17 3B C2 0F 84 ?? ?? ?? ?? 85 C0 74 ?? 85 D2 74 ?? E8")
static const size_t kCodeStockpileObsoleteDisp = 2, kCodeStockpileOwnerDisp = 0xc, kCodeStockpileFriendlyCall = 0x21;
// DesignName(design (rsi), out (lea rdx,[rbp+x])): E8 at +7, result kept in rbx.
CODE(kCodeConvVariantName, "48 8D 55 ?? 48 8B CE E8 ?? ?? ?? ?? 48 8B D8")
static const size_t kCodeConvVariantNameCall = 7;
// At kAnchorConvertFromList's lea: the error message's type name, lea rdx,[rbp+disp8 +0xf] (the
// type's name std::string).
CODE(kCodeConvListTypeName, "48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 55 ?? 48 8B C8 E8")
static const size_t kCodeConvListTypeNameDisp = 0xf;

// --- Air scenarios (air_scenarios, NOTES.md Part L) ------------------------------------------
// Checked on 1.19.4.2 (v1.19.4.2.2da5) and 1.19.5 (v1.19.5.0.7c6c); addresses are 1.19.4.2.
// The scenario manager's constructor: one template per scenario slot, manager+[disp8 +3] + 8*i,
// i = 0 .. imm8 +0x35 (0x15 = 21 slots): template = alloc(imm32 +5, 0x40) (call at +9), then
// load(template, i) (call at +0x20). (0x1412d0eff)
SIG(kSigAirTemplates, "48 8D ?? ?? B9 ?? 00 00 00 E8 ?? ?? ?? ?? 48 89 84 24 ?? ?? ?? ?? 48 85 C0 74 ?? 8B D3 48 8B C8 E8 ?? ?? ?? ?? EB ?? 49 8B C4 48 89 07 FF C3 48 83 C7 08 83 FB ?? 7C")
static const size_t kSigAirTemplatesDisp = 3, kSigAirTemplateSizeImm = 5, kSigAirAllocCall = 9, kSigAirLoaderCall = 0x20,
                    kSigAirSlotCountImm = 0x35;
// Playing a scenario (the mission handlers' common path): instance = new_instance(manager, ...,
// slot, ...) (call at +0xa), then start(instance, ..., attacker designs, defender designs, ...)
// (call at +0x3c). (0x1412dcbb6)
SIG(kSigAirSpawn, "44 89 74 24 28 48 89 44 24 20 E8 ?? ?? ?? ?? 48 8B 8C 24 ?? ?? ?? ?? 4C 8B 8C 24 ?? ?? ?? ?? 4C 8B 84 24 ?? ?? ?? ?? 48 8B 94 24 ?? ?? ?? ?? 4C 89 64 24 28 48 89 4C 24 20 48 8B C8 E8")
static const size_t kSigAirSpawnInstanceCall = 0xa, kSigAirSpawnStartCall = 0x3c;
// In the template loader (SigFindIn): template+0 = slot, the entity at template+[disp8 +6], the
// attacker nodes at +[disp8 +0xa] and the defender nodes at +[disp8 +0x14] (CPdxArrays, count at
// +0xc); the entity database (call at +0x1b); the slot's name = [image base (lea at +0x23) +
// slot*8 + disp32 +0x2e] (the name table; "_entity" is appended). (0x1412cfcf7)
CODE(kCodeAirLoaderHead, "44 89 31 48 89 59 ?? 48 83 C1 ?? E8 ?? ?? ?? ?? 90 49 8D 4F ?? E8 ?? ?? ?? ?? 90 E8 ?? ?? ?? ?? 4C 8B E0 48 8D 05 ?? ?? ?? ?? 4A 8B 94 F0 ?? ?? ?? ??")
static const size_t kCodeAirEntityDisp = 6, kCodeAirAttackersDisp = 0xa, kCodeAirDefendersDisp = 0x14,
                    kCodeAirDatabaseCall = 0x1b, kCodeAirImageBaseLea = 0x23, kCodeAirNameTableDisp = 0x2e;
// ... then (SigFindIn) entity = lookup(database, name + "_entity") (call at +0xb), stored at
// template+[disp8 +0x13]. (0x1412cfe2b)
CODE(kCodeAirLoaderLookup, "48 0F 47 95 ?? ?? ?? ?? 49 8B CC E8 ?? ?? ?? ?? 49 89 47 ?? 48 85 C0")
static const size_t kCodeAirLookupCall = 0xb, kCodeAirLookupEntityDisp = 0x13;
// The instance constructor (SigFindIn): instance+[disp8 +0x24] = manager+[disp8 +0xd] + 8*slot,
// the slot's template. (0x1412d1e76)
CODE(kCodeAirInstance, "48 63 44 24 ?? 48 8D 4B ?? 4C 8B 54 C6 ?? 48 8B 44 24 ?? 48 89 43 ?? 8B 44 24 ?? 89 43 ?? 48 89 33 4C 89 53 ??")
static const size_t kCodeAirInstanceTemplatesDisp = 0xd, kCodeAirInstanceTemplateDisp = 0x24;
// The start function itself (hooked): instance->[disp8 +0x39] (the template) ->[disp8 +0x4b]
// (its entity) is instantiated first. (0x1412db6c0)
CODE(kCodeAirStart, "48 8B C4 48 89 58 10 4C 89 40 18 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 4D 8B E1 4D 8B F8 4C 8B EA 48 8B F9 33 F6 48 8B 49 ?? 45 33 C9 BA 07 00 00 00 41 B8 06 00 00 00 48 8B 49 ??")
static const size_t kCodeAirStartTemplateDisp = 0x39, kCodeAirStartEntityDisp = 0x4b;
// A function the start calls per attachment node (found among its calls): the plane's model
// from its design: creator(design) (call at +0x20), then model(scene, design, creator) (call at
// +0x2f). (0x1412d1820)
CODE(kCodeAirAttach, "40 55 53 56 57 41 54 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 48 8B F1 49 8B F9 48 8B 4D ?? 4C 8B E2 E8 ?? ?? ?? ?? 48 8B 55 ?? 4C 8B C0 48 8B CE E8")
static const size_t kCodeAirAttachCreatorCall = 0x20, kCodeAirAttachModelCall = 0x2f;
// creator(design): &design->creator tag (disp8 +6, again at +0xb), the tag that picks the plane
// model (<tag>_<equipment>_entity). Function start. (0x140c323c0)
CODE(kCodeAirCreator, "48 83 EC 28 83 79 ?? 00 48 8D 41 ?? 7F")
static const size_t kCodeAirCreatorTagDisp = 6, kCodeAirCreatorTagDisp2 = 0xb;
// In model() (SigFindIn), its error message: design->[disp32 +3] (the equipment type) + disp8
// +0xa (the type's name, std::string). (0x1412d8739)
CODE(kCodeAirModelType, "48 8B 8F ?? ?? ?? ?? 48 83 C1 ?? 48 8D 54 24")
static const size_t kCodeAirDesignTypeDisp = 3, kCodeAirTypeNameDisp = 0xa;
// --- Attention areas (NOTES.md Part M) ------------------------------------------------------------
// CInGameIdler's centre-on-province-id (the vtable slot goto_state calls, kSigGotoStateTail): looks
// the province up, then tail-jumps to centre-on-province-object (vtable disp32 at +0xe), province
// in rdx. Searched with SigFindIn within 0x200 bytes. (0x140e3494b)
CODE(kCodeIdlerCentreTail, "48 8B 07 48 8B CF 48 83 C4 30 5F 48 FF A0 ?? ?? ?? ??")
static const size_t kCodeCentreTailDisp = 0xe;

// --- Equipment designers (equipment_designers, NOTES.md Part N; addresses 1.19.5) ------------------
// bool CanOpenDesigner(ctx, CEquipmentType*): designable(type) (E8 at +0x13: slots and the DLC
// designer mask) && layout(ctx, type) (E8 at +0x22: an equipment_designer_<type|archetype> window
// exists). False opens the old upgrade window. Hooked; 9 callers, all UI. (0x141820c00)
SIG(kSigEqdCanOpen, "48 89 5C 24 08 57 48 83 EC 20 48 8B F9 48 8B DA 48 8B CA E8 ?? ?? ?? ?? 84 C0 74 1C 48 8B D3 48 8B CF E8")
static const size_t kSigEqdCanOpenDesignableCall = 0x13, kSigEqdCanOpenLayoutCall = 0x22;
// The window picker (variant, rcx view): type = variant->[disp32 +0x1c]; naval(type) (E8 at
// +0x23) picks the ship window, else land A (E8 at +0x44) or land B (E8 at +0x58) the tank window.
// Not hooked: the two land tests are called to check that an archetype goes to the tank window.
// (0x140bbf870)
SIG(kSigEqdPickWindow, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 57 48 83 EC 30 48 8B F9 45 0F B6 F8 48 8B 8A ?? ?? ?? ?? 48 8B DA E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8B B7 ?? ?? ?? ?? BD 10 00 00 00 E9 ?? ?? ?? ?? 48 8B 8B ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 48 8B 8B ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 75")
static const size_t kSigEqdPickTypeDisp = 0x1c, kSigEqdPickLandACall = 0x44, kSigEqdPickLandBCall = 0x58;
// CEquipmentDesignerView::Open(view, variant): shows a design in a designer window, then sets the
// title (kCodeEqdTitle). Hooked (after). (0x14181ce00)
SIG(kSigEqdOpenVariant, "48 89 5C 24 18 55 56 57 48 83 EC 50 48 8B F9 48 8B DA 48 8B 8A ?? ?? ?? ?? 48 85 C9 74 12 E8 ?? ?? ?? ?? 84 C0 74 09")
// The window's refresh (rcx = view + disp8 at +0x26, negative): first assigns the slot windows
// (E8 at +0x2a, kCodeEqdSlotAssign). Hooked (after). (0x141821be0)
SIG(kSigEqdRefresh, "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 48 8B D9 C6 81 ?? ?? ?? ?? 00 48 8D 71 ?? 48 8B CE E8")
static const size_t kSigEqdRefreshViewDisp = 0x26, kSigEqdRefreshAssignCall = 0x2a;
// Setup: the slot windows, one per positionType pos_custom_module_slot_window_%i (then the
// fixed ones, kSigEqdSlotsFixed): vector view+[disp32 +7], positions container view->[disp32
// +0x13], creator E8 at +0x1a (kCodeEqdSlotLookup / Place). (0x14182037c, 0x14182043f)
SIG(kSigEqdSlotsCustom, "C6 40 20 00 4C 8D 8B ?? ?? ?? ?? 4C 8D 44 24 20 48 8B 93 ?? ?? ?? ?? 48 8B CB E8")
SIG(kSigEqdSlotsFixed, "C6 42 1F 00 4C 8D 8B ?? ?? ?? ?? 4C 8D 44 24 20 48 8B 93 ?? ?? ?? ?? 48 8B CB E8")
static const size_t kSigEqdSlotsVecDisp = 7, kSigEqdSlotsContainerDisp = 0x13, kSigEqdSlotsCreatorCall = 0x1a;
// Setup stores the role dropdown: lea of its name, then (SigFindIn 0x80, kCodeEqdRolesStore)
// view->[disp32] = container->Find(name). (0x14181dfdb)
ANCHOR(kAnchorEqdRoles, "dropdown_tank_roles")
// The title's loc key by window kind; its error branch is the only lea of this string. (0x141813d5d)
ANCHOR(kAnchorEqdTitle, "EQUIPMENT_DESIGNER_TITLE")
// The tank window's stats: Fill(panel, &{begin, end}, a, &{b, 1}, view->[disp32 +0x38]) (E8 at
// +0x5e) for the base, combat and misc panels (r9, then the stack), over static {int id; int8 kind}
// arrays: base begin/end lea at +0x1e/+0x2a, combat +0x64/+0x70, misc +0xae/+0xba. Not hooked:
// gives Fill (hooked) and the stat ids the checks use. (0x141823950)
SIG(kSigEqdStats, "48 89 5C 24 08 48 89 74 24 10 57 48 81 EC 80 00 00 00 4D 8B D1 49 8B F8 48 8B F2 48 8B D9 48 8D 05 ?? ?? ?? ?? 48 89 44 24 30 48 8D 05 ?? ?? ?? ?? 48 89 44 24 38 8B 81 ?? ?? ?? ?? 41 0F 10 00")
static const size_t kSigEqdStatsExtraDisp = 0x38, kSigEqdStatsFillCall = 0x5e;
static const size_t kSigEqdStatsLea0 = 0x1e, kSigEqdStatsLea1 = 0x2a, kSigEqdStatsLea2 = 0x64, kSigEqdStatsLea3 = 0x70,
                    kSigEqdStatsLea4 = 0xae, kSigEqdStatsLea5 = 0xba;
// The stats dispatcher (view, from the refresh): by kind view->[disp32 +0xf] the ship filler (E8 at
// +0x9b, same arguments as kSigEqdStats), the tank filler (E8 at +0x1e5, kSigEqdStats) or the
// plane filler (view) (kCodeEqdStatsPlane). Each filler calls Fill three times: base, combat, misc.
// Hooked (marks the view for the Fill hook). (0x141823510)
SIG(kSigEqdStatsDispatch, "40 55 53 57 41 56 48 8B EC 48 83 EC 78 8B 81 ?? ?? ?? ?? 4C 8B F1 85 C0 0F 85")
static const size_t kSigEqdStatsDispatchKindDisp = 0xf, kSigEqdStatsDispatchShipCall = 0x9b, kSigEqdStatsDispatchTankCall = 0x1e5;
// In the dispatcher (SigFindIn 0x300): cmp eax,2; jne; call the plane filler (E8 at +5). Hooked
// too (it has three more callers). (0x141823775 -> 0x141823790)
CODE(kCodeEqdStatsPlane, "83 F8 02 75 05 E8")
static const size_t kCodeEqdStatsPlaneCall = 5;
// The tank window's role dropdown (inside its builder): rbx = the design's type mask (design
// ->[disp32 +3]) without the six role bits (0x7e000000), then Entry(ctx, mask) (E8 at +0x15,
// kCodeEqdRoleEntry), once per role. ctx = {view, archetype token, ...}. (0x141826c8f)
SIG(kSigEqdRoleBuild, "48 8B 9E ?? ?? ?? ?? 48 81 E3 FF FF FF 81 48 8B D3 48 8D 4D ?? E8")
static const size_t kSigEqdRoleBuildMaskDisp = 3, kSigEqdRoleBuildEntryCall = 0x15;
// Entry(ctx, mask): adds one role entry (role bits & 0x7e000000 tested first), label from
// Label(out, mask, token) (E8 at +0xba). Hooked (the definition's roles). (0x14180f740)
CODE(kCodeEqdRoleEntry, "48 89 54 24 10 55 53 56 57 41 54 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 4C 8B D2 4C 8B F9 C7 85 ?? ?? ?? ?? 00 00 00 00 4C 8B C2 41 81 E0 00 00 00 7E")
static const size_t kCodeEqdRoleEntryLabelCall = 0xba, kCodeEqdRoleEntryTypesCall = 0x8f;
// DesignTypes(design) (the entry's E8 at +0x8f): the types the design can have: for a type without
// slots (count design->[disp32 +0xc]->[disp8 +0x12]) TypeMask(type) (jmp at +0x1b), else
// TypeMask(type->[disp32 +0x23], the base) (E8 at +0x27) plus what its modules allow. TypeMask is a
// type's mask as roles compare it; the loader calls it for each role's equipment. (0x140c2ee50)
CODE(kCodeEqdDesignTypes, "40 53 48 83 EC 20 48 8B D9 48 8B 89 ?? ?? ?? ?? 83 79 ?? 00 75 0A 48 83 C4 20 5B E9 ?? ?? ?? ?? 48 8B 89 ?? ?? ?? ?? E8")
static const size_t kCodeEqdDesignTypesTypeDisp = 0xc, kCodeEqdDesignTypesCountDisp = 0x12, kCodeEqdDesignTypesJmp = 0x1b,
                    kCodeEqdDesignTypesBaseDisp = 0x23, kCodeEqdDesignTypesCall = 0x27;
// Label(out std::string, mask, archetype token): the role's loc key, a switch on the exact mask.
// Hooked (the definition's role names). (0x14100de60)
CODE(kCodeEqdRoleLabel, "48 89 5C 24 18 48 89 4C 24 08 57 48 83 EC 40 48 8B D9 33 FF 89 7C 24 30 48 81 FA 00 00 04 00")
// In the builder before kSigEqdRoleBuild (SigFindIn 0x200 back): an equipment type's mask
// type->[disp32 +3] without bit 24 compared with the design's mask design->[disp32 +0xf]. (0x141826b43)
CODE(kCodeEqdRoleTypeMask, "48 8B 81 ?? ?? ?? ?? 48 0F BA F0 18 48 39 86 ?? ?? ?? ??")
static const size_t kCodeEqdRoleTypeMaskDisp = 3, kCodeEqdRoleTypeMaskDesignDisp = 0xf;
// In the builder (SigFindIn 0x400 back from kSigEqdRoleBuild): the label's token is the design's
// type (->[disp32 +3]) ->[disp32 +0xa] (the base a duplicate_archetypes copy was made from; an
// original points to itself) ->[disp32 +0x11] (its archetype) ->+8. (0x141826908)
CODE(kCodeEqdRoleBase, "48 8B 86 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 8B 99 ?? ?? ?? ?? 8B 5B 08")
static const size_t kCodeEqdRoleBaseTypeDisp = 3, kCodeEqdRoleBaseDisp = 0xa, kCodeEqdRoleBaseArchetypeDisp = 0x11;
// The comparison panels (ref_*_stats, view): the ship filler (E8 at +0x13c), the tank filler (E8 at
// +0x1bb) or, for planes, Fill itself, three times. Hooked (marks the view). (0x1418247c0)
SIG(kSigEqdStatsRef, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D 6C 24 B9 48 81 EC 90 00 00 00 4C 8B F1 48 83 B9 ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 8D B1")
static const size_t kSigEqdStatsRefShipCall = 0x13c, kSigEqdStatsRefTankCall = 0x1bb;
// A stat row's label: Localize(table[id]); the table's lea rel32 at +0xc: one loc key per stat id
// (STAT_ARMY_DEFAULT_MORALE ... STAT_COMMON_BUILD_COST_IC). (0x1414822a0)
SIG(kSigEqdStatName, "40 53 48 83 EC 30 48 63 D2 48 8D 05 ?? ?? ?? ?? 45 33 C9 45 33 C0 48 8B D9 48 8B 14 D0 E8")
static const size_t kSigEqdStatNameTableLea = 9;
// The experience pool of a type: Pool(container, out, type): land (two tests) -> container +disp8 at
// +0xd3 (kCodeEqdPoolArmy), naval (E8 at +0x3b) -> +disp8 +0x47, air (E8 at +0x50) -> +disp8 +0x5c.
// Hooked. (0x141338880)
SIG(kSigEqdPool, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 48 8B F1 49 8B F8 49 8B C8 48 8B DA E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8D 56 ?? E9 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8D 56 ??")
static const size_t kSigEqdPoolNavalCall = 0x3b, kSigEqdPoolNavyDisp = 0x47, kSigEqdPoolAirCall = 0x50, kSigEqdPoolAirDisp = 0x5c;
// The tank kind's experience line: session->vt[disp32 +0xc]() -> Container(country) (E8 at +0x13)
// -> +disp8 +0x1f (the army pool), shown on view->[disp32 +0x28]. The ship kind's twin reads +0x28.
// (0x1418236fa)
SIG(kSigEqdXpShown, "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8D 4D ?? 48 8D 50 10 E8 ?? ?? ?? ?? 49 8B 9E ?? ?? ?? ??")
static const size_t kSigEqdXpSessionRel = 3, kSigEqdXpCountrySlot = 0xc, kSigEqdXpContainerCall = 0x13,
                    kSigEqdXpArmyDisp = 0x1f, kSigEqdXpTextDisp = 0x28;
// The experience icon name for a type mask (army_experience / navy_experience / air_experience),
// for the designer's and the module picker's cost texts ($XPICON$, $EXPERIENCE_TYPE$). Hooked.
// (0x14100ea20)
SIG(kSigEqdXpIcon, "48 83 EC 38 48 85 C9 75 ?? 38 0D ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? 38 0D ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ?? 88 4C 24 40 48 89 44 24 28 48 8D 15")
// The window's buttons update (view): shows or hides the historical design button and others; called
// by open, refresh and other UI paths. Hooked (after) for `hide`; root container view->[disp32 +0x2e].
// (0x141823230)
SIG(kSigEqdButtons, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 50 48 8B E9 33 C0 89 81 ?? ?? ?? ?? 48 8B 89 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 8D ?? ?? ?? ??")
static const size_t kSigEqdButtonsRootDisp = 0x2e;
// The experience cost tooltip: Tooltip(?, typeMask, ?, ?, out) picks army / navy / air text by three
// masks (kCodeEqdTooltipMask). Hooked. (0x1415c8470)
SIG(kSigEqdTooltip, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 48 8B FA C7 45 ?? 00 00 00 00 48 8D 55 ?? E8 ?? ?? ?? ?? 48 8B 5D ?? 48 85 DB 0F 84 ?? ?? ?? ?? 48 B8")
// --- Equipment designers (NOTES.md Part N; addresses 1.19.5) ------------------------------------
// designable(type) (kSigEqdCanOpen's first call): type->[disp8 +8] (slot count) != 0, then the DLC
// designer mask (E8 at +0x14). Not hooked (gameplay callers). (0x140cf5670)
CODE(kCodeEqdDesignable, "40 53 48 83 EC 20 83 79 ?? 00 48 8B D9 74 ?? 48 89 7C 24 30 E8")
static const size_t kCodeEqdDesignableCountDisp = 8, kCodeEqdDesignableMaskCall = 0x14;
// The DLC designer mask: per DLC (id imm8 at +0xb, +0x17, +0x35) its designer type bits: Man the
// Guns (ships) imm64 at +0x1d, No Step Back (tanks) ORs imm8 +0x3b, By Blood Alone (planes) imm64
// at +0x4e. (0x14100bfe0)
CODE(kCodeEqdDlcMask, "48 89 5C 24 08 57 48 83 EC 20 B9 ?? 00 00 00 E8 ?? ?? ?? ?? F6 D8 B9 ?? 00 00 00 48 B8 ?? ?? ?? ?? ?? ?? ?? ?? 48 1B DB 48 23 D8 E8 ?? ?? ?? ?? 48 8B FB B9 ?? 00 00 00 48 83 CF ?? 84 C0 48 0F 44 FB E8 ?? ?? ?? ?? 48 8B 5C 24 30 48 BA ?? ?? ?? ?? ?? ?? ?? ?? 48 8B CF 48 0B CA")
static const size_t kCodeEqdDlcTankBit = 0x3b, kCodeEqdDlcShipMask = 0x1d, kCodeEqdDlcPlaneMask = 0x4e;
// In Open (SigFindIn 0x300): title = TitleText(view->[disp32 +2] window kind) (E8 at +0x12) on
// element view->[disp32 +0xe] through SetText (E8 at +0x1d). (0x14181cfe7)
CODE(kCodeEqdTitle, "8B 97 ?? ?? ?? ?? 48 8D 4C 24 ?? 48 8B 9F ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B D0 48 8B CB E8")
static const size_t kCodeEqdKindDisp = 2, kCodeEqdTitleDisp = 0xe, kCodeEqdTitleTextCall = 0x12, kCodeEqdSetTextCall = 0x1d;
// TitleText(out, kind): kind 0 `test edx,edx; jz` (rel8 at +0xc) to the ship title's lea, then `sub
// edx,1; jz` (rel8 at +0x11) to the tank title's, then `cmp edx,1; jz` (rel8 at +0x1c) to the plane
// title's. (0x141813d40)
CODE(kCodeEqdTitleText, "40 53 48 83 EC 30 48 8B D9 85 D2 74 ?? 83 EA 01 74 ?? 45 33 C9 45 33 C0 83 FA 01 74 ??")
static const size_t kCodeEqdTitleShipJump = 0xb, kCodeEqdTitleTankJump = 0x10, kCodeEqdTitlePlaneJump = 0x1b;
// The slot assignment (kSigEqdRefresh's call): archetype view->[disp32 +0x31], its slots
// ->[disp8 +0x48] (0x50 bytes each), count ->[disp8 +0x4c]. (0x14181bb90)
CODE(kCodeEqdSlotAssign, "48 8B C4 53 57 41 54 48 83 EC 60 48 89 68 18 48 8B F9 48 89 70 E0 48 81 C1 ?? ?? ?? ?? 4C 89 68 D8 4C 89 70 D0 4C 89 78 C8 E8 ?? ?? ?? ?? 48 8B 87 ?? ?? ?? ?? 4C 8D 3D ?? ?? ?? ?? 45 33 E4 41 8B DC 41 8B EC 48 8B 70 ?? 48 63 40 ?? 4C 8D 2C 80 49 C1 E5 04")
static const size_t kCodeEqdArchetypeDisp = 0x31, kCodeEqdSlotsDisp = 0x48, kCodeEqdSlotCountDisp = 0x4c;
// In the assignment loop (SigFindIn 0x100): the slot's name token slot->[disp8 +2], compared with
// "fixed_" (length 6). (0x14181bc00)
CODE(kCodeEqdSlotToken, "8B 4E ?? E8 ?? ?? ?? ?? 48 8D 54 24 ?? 4C 89 74 24 ?? 48 8B C8 48 C7 44 24 ?? 06 00 00 00 E8")
static const size_t kCodeEqdSlotTokenDisp = 2;
// Unused windows lose their slot (SigFindIn 0x400): Clear(window) (E8 at +4, kCodeEqdSlotClear),
// the fixed / custom window count view->[disp32 +0x11]. (0x14181bdf7, 0x14181be97)
CODE(kCodeEqdSlotHideFixed, "49 8B 0C 36 E8 ?? ?? ?? ?? FF C3 48 83 C6 08 3B 9F ?? ?? ?? ??")
CODE(kCodeEqdSlotHideCustom, "48 8B 0C 1E E8 ?? ?? ?? ?? FF C5 48 83 C3 08 3B AF ?? ?? ?? ??")
static const size_t kCodeEqdSlotHideCall = 4, kCodeEqdSlotCountVecDisp = 0x11;
// Clear(window): window->[disp32 +3] (its slot) = null; the game then draws the window locked
// ("not available for this equipment type"), it doesn't hide it. (0x141e5d840)
CODE(kCodeEqdSlotClear, "48 C7 81 ?? ?? ?? ?? 00 00 00 00 C3")
static const size_t kCodeEqdSlotClearDisp = 3;
// SetPosition(window, &pos) (kCodeEqdSlotPlace's call): forwards to the window's GUI element
// window->[disp32 +3] (its vtable slot [disp32 +0xd]). (0x141e5d6c0)
CODE(kCodeEqdSetPosition, "48 8B 89 ?? ?? ?? ?? 48 8B 01 48 FF A0 ?? ?? ?? ??")
static const size_t kCodeEqdSlotElementDisp = 3;
// The creator (SigFindIn 0x400) builds each slot window: new(0x690), then its constructor (E8 at
// +0x11). (0x14181ff8a)
CODE(kCodeEqdSlotNew, "4D 8D 8D ?? ?? ?? ?? 4C 8B C3 48 8B 55 ?? 48 8B C8 E8")
static const size_t kCodeEqdSlotCtorCall = 0x11;
// In the constructor (SigFindIn 0x200): the element window->[disp32 +3] is a container window; its
// GUI object (the one hide/show and the +0x75 flags belong to, as Find returns them) is at
// element + imm8 +0xa, which the constructor hands to the parent. The loader hides that one.
// (0x141e5c920)
CODE(kCodeEqdSlotGuiBase, "49 8B 86 ?? ?? ?? ?? 48 8D 58 ?? 48 85 C0")
static const size_t kCodeEqdSlotGuiElementDisp = 3, kCodeEqdSlotGuiBaseImm = 0xa;
// The slot window creator (kSigEqdSlotsCustom's call), SigFindIn 0x200: Find(container, &name, 0)
// is the container's vtable slot [disp32 +6]. (0x14181ff28)
CODE(kCodeEqdSlotLookup, "48 8B 03 4C 8B 88 ?? ?? ?? ?? 48 8D 45 ?? 48 83 7D ?? 0F 48 0F 47 45 ??")
static const size_t kCodeEqdLookupSlotDisp = 6;
// ... then (SigFindIn 0x400) SetPosition(window, &positionType->[disp32 +3]) (E8 at +0x12) and
// IsMissing(found) (E8 at +0x1a). (0x141820171)
CODE(kCodeEqdSlotPlace, "48 8B 87 ?? ?? ?? ?? 48 89 45 ?? 48 8D 55 ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B CE E8")
static const size_t kCodeEqdPositionDisp = 3, kCodeEqdSetPositionCall = 0x12, kCodeEqdIsMissingCall = 0x1a;
// After the roles anchor (SigFindIn 0x80): root = view->[disp32 +3] (the window's root container),
// view->[disp32 +0x46] = root->Find(&name, 0) (vtable slot [disp32 +0x3f]). (0x14181dff4)
CODE(kCodeEqdRolesStore, "48 8B 9E ?? ?? ?? ?? 48 8B 8E ?? ?? ?? ?? 48 85 C9 74 ?? 48 8B 01 33 D2 FF 90 ?? ?? ?? ?? 48 8B 03 0F 28 85 ?? ?? ?? ?? 66 0F 7F 85 ?? ?? ?? ?? 45 33 C0 48 8D 95 ?? ?? ?? ?? 48 8B CB FF 90 ?? ?? ?? ?? 48 89 86 ?? ?? ?? ??")
static const size_t kCodeEqdRootDisp = 3, kCodeEqdRootFindSlot = 0x3f, kCodeEqdRolesDisp = 0x46;
// Setup's element lookups on the root (rbx): Find(root, &{name, len}, flag) through several vtable
// slots, one per element class (a missing name gives that slot's placeholder object, not null). The
// loader collects the slots from these calls (around the roles anchor) whose result the window
// keeps (mov [rsi+disp32], rax next): the call (FF) at +0x1f, its slot disp8 (FF 50) or disp32
// (FF 90) at +0x21. 1.19.5: 0x78, 0x88, 0x68, 0xa0, 0x1b0. (0x14181da50 ...)
CODE(kCodeEqdRootFind, "48 8B 03 0F 28 85 ?? ?? ?? ?? 66 0F 7F 85 ?? ?? ?? ?? ?? ?? ?? 48 8D 95 ?? ?? ?? ?? 48 8B CB FF")
static const size_t kCodeEqdRootFindCall = 0x1f;
// Setup's lookup of the plane window's role line (a container window): rcx = view->[root] (`48 8B 8E
// disp32; 48 8B 01` right before the lea), then Find through the root's container slot (disp32 at
// +0x34 of kCodeEqdRootFindContainer, from the lea). `hide` adds that slot. (0x14181e188)
ANCHOR(kAnchorEqdPlaneRole, "plane_role")
CODE(kCodeEqdRootFindContainer, "48 8D 15 ?? ?? ?? ?? 48 89 95 ?? ?? ?? ?? 48 C7 85 ?? ?? ?? ?? 0A 00 00 00 0F 28 85 ?? ?? ?? ?? 66 0F 7F 85 ?? ?? ?? ?? 45 33 C0 48 8D 95 ?? ?? ?? ?? FF 90")
static const size_t kCodeEqdRootFindContainerSlot = 0x34;
// Pool: the land branch (SigFindIn 0x100): container +disp8 at +3, Copy(out, pool) (E8 at +7).
// (0x141338950)
CODE(kCodeEqdPoolArmy, "48 8D 56 ?? 48 8B CB E8")
static const size_t kCodeEqdPoolArmyDisp = 3, kCodeEqdPoolCopyCall = 7;
// Tooltip: `mov rax, imm64; test rax, rdi` three times (SigFindIn 0x300 each): the army, navy and
// air masks (imm64 at +2). (0x1415c84ac, 0x1415c85a4, 0x1415c869c)
CODE(kCodeEqdTooltipMask, "48 B8 ?? ?? ?? ?? ?? ?? ?? ?? 48 85 F8")
// The create command's execute (RTTI .?AVCCreateEquipmentVariantCommand@@ slot 10, SigFindIn
// 0x1000): IsAir(command->[+0x28]->type) (E8 at +0xb) chooses the air deduction; later IsNaval
// the same way (kCodeEqdCreateNaval). The loader answers them for listed designs by return address.
// (0x141a38d0e, 0x141a38dde)
CODE(kCodeEqdCreateAir, "48 8B 4F 28 48 8B 89 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 83 BF ?? ?? ?? ?? 00")
CODE(kCodeEqdCreateNaval, "48 8B 4F 28 48 8B 89 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 84 C0 74")
static const size_t kCodeEqdCreateCall = 0xb;
// The update command's execute (.?AVCUpdateEquipmentVariantCommand@@ slot 10): the same two tests,
// IsAir first, then IsNaval, both in this shape (E8 at +7). (0x141a3a930, 0x141a3a9cf)
CODE(kCodeEqdUpdateTest, "48 8B 8F ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 49 8B 95 ?? ?? ?? ?? 48 8D 8D ?? ?? ?? ?? E8")
static const size_t kCodeEqdUpdateCall = 7;

// --- Production tabs (production_tabs, NOTES.md Part O; addresses 1.19.5, same on 1.19.4.2) -------
// The production view's setup (CProductionView, 0x1417d8f10): finds its elements by name (the four
// "add production line" buttons and their glow icons among them) and keeps them in the view.
// Hooked (after it) to bind the mod's tab buttons. Function start.
SIG(kSigPtabSetup, "48 89 5C 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 70 0F 29 74 24 60 48 8B F1 45 33 ED 44 89 6D 40 4C 8D B1 ?? ?? ?? ?? 45 89 6E 0C C7 45 40 ?? ?? ?? ?? 48 8D 55 40 49 8B CE E8")
// The four buttons' click handlers, one after another (air, infantry, naval, tank; 0x1417d6ff0):
// Open(view, mask, naval, view->[window], view->[button]). Each at kSigPtabClickThunk[i]: button
// disp32 at +7, r8 at +0xb (45 33 C0: land, 41 B0 01: naval), window disp32 at +0x11, the tab's type
// mask as imm64 (48 BA, +0x15; value at +0x17, E8 at +0x24) or imm32 (BA, value at +0x16, E8 at +0x1f).
SIG(kSigPtabClicks, "48 83 EC 38 48 8B 81 ?? ?? ?? ?? 45 33 C0 4C 8B 89 ?? ?? ?? ?? 48 BA ?? ?? ?? ?? ?? ?? ?? ?? 48 89 44 24 20 E8 ?? ?? ?? ?? 48 83 C4 38 C3 CC CC 48 83 EC 38 48 8B 81 ?? ?? ?? ?? 45 33 C0 4C 8B 89 ?? ?? ?? ?? BA ?? ?? ?? ?? 48 89 44 24 20 E8 ?? ?? ?? ?? 48 83 C4 38 C3 CC CC CC CC CC CC CC 48 83 EC 38 48 8B 81 ?? ?? ?? ?? 41 B0 01 4C 8B 89 ?? ?? ?? ?? 48 BA ?? ?? ?? ?? ?? ?? ?? ?? 48 89 44 24 20 E8 ?? ?? ?? ?? 48 83 C4 38 C3 CC CC 48 83 EC 38 48 8B 81 ?? ?? ?? ?? 45 33 C0 4C 8B 89 ?? ?? ?? ?? BA ?? ?? ?? ?? 48 89 44 24 20 E8 ?? ?? ?? ?? 48 83 C4 38 C3")
static const size_t kSigPtabClickThunk[4] = {0, 0x30, 0x60, 0x90};
static const size_t kSigPtabThunkButtonDisp = 7, kSigPtabThunkNaval = 0xb, kSigPtabThunkWindowDisp = 0x11, kSigPtabThunkMaskOp = 0x15;
// The buttons' state (0x1417d66b0, (view, open button)): State(button, glow, open, mask) for each tab
// (the last as a tail jump). Hooked (after it) for the new buttons and the vanilla ones with add /
// remove. Per call i: glow disp32, button disp32, mask (imm32 for the first two, imm64 for the
// others), call. Function start.
SIG(kSigPtabStates, "48 89 5C 24 08 57 48 83 EC 20 48 8B DA 4C 8B C2 48 8B 91 ?? ?? ?? ?? 48 8B F9 48 8B 89 ?? ?? ?? ?? 41 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 97 ?? ?? ?? ?? 41 B9 ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 4C 8B C3 E8 ?? ?? ?? ?? 48 8B 97 ?? ?? ?? ?? 49 B9 ?? ?? ?? ?? ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 4C 8B C3 E8 ?? ?? ?? ?? 48 8B 97 ?? ?? ?? ?? 49 B9 ?? ?? ?? ?? ?? ?? ?? ?? 48 8B 8F ?? ?? ?? ?? 4C 8B C3 48 8B 5C 24 30 48 83 C4 20 5F E9")
static const size_t kSigPtabStateGlow[4] = {0x13, 0x2f, 0x4b, 0x6b};
static const size_t kSigPtabStateButton[4] = {0x1d, 0x3c, 0x5c, 0x7c};
static const size_t kSigPtabStateMask[4] = {0x23, 0x35, 0x51, 0x71};  // imm32, imm32, imm64, imm64
static const size_t kSigPtabStateCall[4] = {0x27, 0x43, 0x63, 0x8d};  // E8, E8, E8, E9
// The add-line window's lists: (window, const variants*, int* used). Land and air designs
// (0x141e3c020) and ships (0x141e3cd40); the window's refresh calls them with the country's design
// array. Hooked to list a tab's members. Function starts.
SIG(kSigPtabListLand, "4C 89 44 24 18 48 89 54 24 10 55 53 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 78 4D 8B F8 48 8B FA 4C 8B F1 45 33 ED 44 89 6D 48 48 8B 81 ?? ?? ?? ?? 48 8B 80 ?? ?? ?? ?? 48 89 45 B8")
SIG(kSigPtabListNaval, "48 89 5C 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 70 4D 8B E0 48 8B F2 48 8B F9 45 33 FF 44 89 BC 24 B0 00 00 00 48 8B 81 ?? ?? ?? ?? 48 8B 80 ?? ?? ?? ?? 48 89 44 24 30")
// The equipment category of a type name (`type = { ... }` names: infantry, armor, artillery ...) as
// a type mask bit, 0 for any other name (0x14100c8c0): CategoryOf(const std::string*). The same
// masks the tabs and designs use (checked at first use: "armor" is the tank tab's mask). Function start.
SIG(kSigPtabTypeByName, "48 83 EC 28 48 83 79 18 0F 76 03 48 8B 09 48 8B D1 41 B8 ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ?? 8B 4C 24 30 81 F9 ?? ?? ?? ?? 74 09 48 83 C4 28 E9 ?? ?? ?? ?? 33 C0 48 83 C4 28 C3")
static const size_t kSigPtabTypeDefaultToken = 0x13, kSigPtabTypeDefaultToken2 = 0x27;
// The trigger parser on a scripted trigger's name (0x14059771c): db = [rip+rel32 at +3] (the
// CScriptedTriggerTemplateDatabase), ... Find(db, const std::string* name) (E8 at +0x51): the
// template, or a dummy whose valid byte is 0 (kCodePtabScriptedValid).
SIG(kSigPtabScriptedTrigger, "4C 8B 3D ?? ?? ?? ?? 4D 8D 66 ?? 41 83 3C 24 00 48 8B D6 74 04 49 8B 56 ?? 0F 57 C0 0F 11 44 24 48 0F 57 C9 F3 0F 7F 4C 24 58 49 C7 C0 FF FF FF FF 0F 1F 00 49 FF C0 42 80 3C 02 00 75 F6 48 8D 4C 24 48 E8 ?? ?? ?? ?? 90 48 8D 54 24 48 49 8B CF E8 ?? ?? ?? ?? 4C 8B F8")
static const size_t kSigPtabScriptedDbRel = 3, kSigPtabScriptedFindCall = 0x51;

// --- Production tabs (NOTES.md Part O; addresses 1.19.5, same on 1.19.4.2) ------------------------
// In the setup (SigFindIn 0x100): root = GetRoot(view) (E8 at +3); container = root->vtable[disp32
// +0xe](root, &{"military_tab"}, 1) (the name's lea at +0x12). (0x1417d8fb7)
CODE(kCodePtabRoot, "48 8B CE E8 ?? ?? ?? ?? 48 8B 08 4C 8B 89 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? 48 89 4D C0 48 C7 45 C8 ?? 00 00 00 0F 28 45 C0 66 0F 7F 45 C0 41 B0 01 48 8D 55 C0 48 8B C8 41 FF D1 48 8B D8")
static const size_t kCodePtabRootCall = 3, kCodePtabRootSlot = 0xe, kCodePtabRootName = 0x12;
// Next (SigFindIn 0x100): the buttons' container = that container->vtable[disp32 +0x2b](&{name at
// lea +3: "production_win_top"}, 1). (0x1417d9014)
CODE(kCodePtabTop, "48 8B 03 48 8D 0D ?? ?? ?? ?? 48 89 4D C0 48 C7 45 C8 ?? 00 00 00 0F 28 45 C0 66 0F 7F 45 C0 41 B0 01 48 8D 55 C0 48 8B CB FF 90 ?? ?? ?? ?? 48 8B D8")
static const size_t kCodePtabTopName = 3, kCodePtabTopSlot = 0x2b;
// Then the named lookups on that container, each kept in the view (mov [rsi+disp32], rax), in three
// shapes: A (the first, tank_button): slot disp8 +6, name lea +7, view disp32 +0x33; B (buttons):
// name lea +3, slot disp8 +0x2b, view disp32 +0x2f; C (icons): name lea +3, slot disp32 +0x2b, view
// disp32 +0x32. The loader reads every one within kCodePtabFindRange of the setup.
CODE(kCodePtabFindA, "48 8B 08 4C 8B 49 ?? 48 8D 05 ?? ?? ?? ?? 48 89 45 C0 48 C7 45 C8 ?? 00 00 00 0F 28 45 C0 66 0F 7F 45 C0 41 B0 01 48 8D 55 C0 48 8B CB 41 FF D1 48 89 86 ?? ?? ?? ??")
CODE(kCodePtabFindB, "48 8B 03 48 8D 0D ?? ?? ?? ?? 48 89 4D C0 48 C7 45 C8 ?? 00 00 00 0F 28 45 C0 66 0F 7F 45 C0 41 B0 01 48 8D 55 C0 48 8B CB FF 50 ?? 48 89 86 ?? ?? ?? ??")
CODE(kCodePtabFindC, "48 8B 03 48 8D 0D ?? ?? ?? ?? 48 89 4D C0 48 C7 45 C8 ?? 00 00 00 0F 28 45 C0 66 0F 7F 45 C0 41 B0 01 48 8D 55 C0 48 8B CB FF 90 ?? ?? ?? ?? 48 89 86 ?? ?? ?? ??")
static const size_t kCodePtabFindRange = 0x400;
// State(button, glow, open, mask) (kSigPtabStates' first call, 0x1417d8cc0): CanHave(mask) (E8 at +0,
// SigFindIn 0x80) and HasFactories(mask) (E8 at +0x16); the latter asserts on a mask that is not one
// of the four tabs'.
CODE(kCodePtabFactories, "E8 ?? ?? ?? ?? 41 BD 01 00 00 00 84 C0 0F 84 ?? ?? ?? ?? 48 8B CD E8 ?? ?? ?? ?? 84 C0 0F 84")
static const size_t kCodePtabFactoriesCall2 = 0x16;
// Its loop over the country's designs (SigFindIn 0x200): country->[disp32 +3] (production) ->
// {designs disp32 +0xa, count disp32 +0x11}; design mask disp32 +0x25, "new" byte disp32 +0x2d, design
// -> type disp32 +0x3b, type "buildable" byte disp32 +0x44. (0x1417d8e31)
CODE(kCodePtabVariants, "48 8B 88 ?? ?? ?? ?? 48 8B 91 ?? ?? ?? ?? 48 63 81 ?? ?? ?? ?? 48 8D 0C C2 48 3B D1 74 ?? 90 48 8B 02 48 85 A8 ?? ?? ?? ?? 74 ?? 80 B8 ?? ?? ?? ?? 00 45 0F B6 F5 74 ?? 48 8B 80 ?? ?? ?? ?? 0F B6 DB 80 B8 ?? ?? ?? ?? 00")
static const size_t kCodePtabProdDisp = 3, kCodePtabDesignsDisp = 0xa, kCodePtabCountDisp = 0x11, kCodePtabMaskDisp = 0x25,
                    kCodePtabNewDisp = 0x2d, kCodePtabTypeDisp = 0x3b, kCodePtabBuildableDisp = 0x44;
// Then the button's state (SigFindIn 0x280): open -> frame 2 (imm32 +3); else enable (vtable disp32
// +0x13, frame 1) or disable (disp32 +0x1e, frame 3); SetFrame (disp32 +0x2f). (0x1417d8e97)
CODE(kCodePtabState, "75 07 BA 02 00 00 00 EB 21 48 8B CF 45 84 F6 74 0B FF 90 ?? ?? ?? ?? 41 8B D5 EB 0B FF 90 ?? ?? ?? ?? BA 03 00 00 00 48 8B 07 48 8B CF FF 90 ?? ?? ?? ?? 48 8B 16 84 DB")
static const size_t kCodePtabOpenFrame = 3, kCodePtabEnableSlot = 0x13, kCodePtabDisableSlot = 0x1e, kCodePtabFrameSlot = 0x2f;
// And the glow (SigFindIn 0x80 after it): shown: flags byte disp8 +4 &= imm8 +5, vtable disp8 +0xe;
// hidden: vtable disp32 +0x11, flags disp8 +0x17 |= imm8 +0x18. (0x1417d8ee6)
CODE(kCodePtabGlow, "74 0D 80 66 ?? ?? 48 83 C4 50 5E 48 FF 62 ?? FF 92 ?? ?? ?? ?? 80 4E ?? ??")
static const size_t kCodePtabGlowFlags = 4, kCodePtabGlowClear = 5, kCodePtabShowSlot = 0xe, kCodePtabHideSlot = 0x11,
                    kCodePtabGlowFlags2 = 0x17, kCodePtabGlowSet = 0x18;
// The lists' member test (SigFindIn 0x400): window->[disp32 +3] (the tab's mask) & design->[disp32
// +0xa]. Land: 0x141e3c29b, naval: 0x141e3cf42.
CODE(kCodePtabMaskTestLand, "49 8B 86 ?? ?? ?? ?? 48 85 86 ?? ?? ?? ?? 0F 84")
CODE(kCodePtabMaskTestNaval, "48 8B 87 ?? ?? ?? ?? 48 85 83 ?? ?? ?? ?? 0F 84")
static const size_t kCodePtabWindowMaskDisp = 3, kCodePtabDesignMaskDisp = 0xa, kCodePtabMaskTestRange = 0x400;
// After kSigPtabScriptedTrigger's Find (SigFindIn 0x100): template null or its valid byte (disp8 +8)
// zero: not a scripted trigger. (0x1405977c9)
CODE(kCodePtabScriptedValid, "4D 85 FF 74 ?? 41 80 7F ?? 00 74 ?? B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 89 44 24 ?? 48 85 C0 74 ?? 49 8B D7 48 8B C8 E8")
static const size_t kCodePtabScriptedValidDisp = 8;
// CScriptedTrigger::Evaluate (RTTI .?AVCScriptedTrigger@@ slot 22, 0x14143e120): template = this->[disp8
// +0xc]; template->vtable[disp8 +0x12](template, scope) (the CTrigger evaluate entry) == this's yes/no.
CODE(kCodePtabScriptedEval, "40 53 48 83 EC 20 48 8B D9 48 8B 49 ?? 48 8B 01 FF 50 ?? 38 43 ?? 0F 94 C0")
static const size_t kCodePtabScriptedTemplateDisp = 0xc, kCodePtabScriptedEvalSlot = 0x12, kScriptedTriggerEvalSlot = 22;

// --- Province terrain (province_terrain, NOTES.md Part P; addresses 1.19.5, same on 1.19.4.2) ----
// CCombat::SetLocation (slot 17 of CCombat / CLandCombat / CLandBorderWarCombat, 0x14147faa0):
// combat->[disp8 +3] = province; combat->[disp8 +0x15] = province->[disp32 +7] (the map province)
// ->[disp32 +0xe] (its CTerrainType*).
SIG(kSigTerrainCombatLocation, "48 89 51 ?? 48 8B 82 ?? ?? ?? ?? 48 8B 90 ?? ?? ?? ?? 48 89 51 ?? C3")
static const size_t kSigTerrainCombatProvince = 3, kSigTerrainCombatMap = 7, kSigTerrainCombatTerrain = 0xe,
                    kSigTerrainCombatCopy = 0x15;

// --- map_adjacency (NOTES.md Part R) -----------------------------------------------------------
// Can a unit attack across a border (0x141ad1ca0, at 0x141ad1d2c): the neighbour finder
// 0x1414a6240(mapProvince, id) (call +0x10; its code gives the list: count [disp8 +3], array
// [disp8 +0xe], id [disp8 +0x18], stride [imm8 +0x2d]), then the entry's type byte [disp8 +0x17]
// compared with the impassable type [imm8 +0x18] (4, the csv's "impassable").
SIG(kSigAdjAttackCheck, "48 8B BF ?? ?? ?? ?? 8B 93 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 80 78 ?? 04 74 ?? F6 87 ?? ?? ?? ?? 02")
static const size_t kSigAdjFindCall = 0x10, kSigAdjTypeDisp = 0x17;
// The state trigger impassable (CIsImpassableTrigger slot 22, at 0x1404837e3): its getter (call +9)
// is mov rax, [rcx+def]; movzx eax, byte [rax+flag]; ret (0x140a26120).
SIG(kSigAdjStateImpassable, "48 8B 0C C8 48 85 C9 74 ?? E8 ?? ?? ?? ?? 3A 46 ?? 75 ?? B0 01")
static const size_t kSigAdjStateGetterCall = 9;
// A province's controller change (0x140ef2121, NOTES.md R6): after the map's controller update, the
// map updater getter (call +0x1b: mov rax, [rip+global]; ret) and the province refresh (call +0x2a,
// (updater, CProvince): mov rcx, [rcx+8]; jmp ...), which marks the province's border segments for
// the per-frame type update.
SIG(kSigAdjMapRefresh, "48 8B 05 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 8B 01 4C 8D 45 ?? 49 8B D7 FF 50 10 E8 ?? ?? ?? ?? 4C 8D 45 ?? 49 8B D7 48 8B C8 E8")
static const size_t kSigAdjMapGetterCall = 0x1b, kSigAdjMapRefreshCall = 0x2a;
// The periodic resistance check (0x14101f475): after a restart, the refresh of the active flag
// (call +0x1b, (resistance)): occupied country <= 0 -> inactive, else the validity check.
SIG(kSigAdjResistRefresh, "48 8B 57 08 4C 8D 44 24 ?? 48 81 C2 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 48 8B CF E8 ?? ?? ?? ?? 80 BF ?? ?? ?? ?? 00")
static const size_t kSigAdjResistRefreshCall = 0x1b;
// The state controller change (0x140a28924): lea rcx, [rdi+resistance] (disp32 +3) before the restart.
SIG(kSigAdjStateResistance, "48 8D 8F ?? ?? ?? ?? 39 B7 ?? ?? ?? ?? 7F ?? 89 B5 ?? ?? ?? ?? 4C 8D 85 ?? ?? ?? ?? 48 8D 95 ?? ?? ?? ?? E8")
static const size_t kSigAdjStateResistanceDisp = 3;
// A province's supply value (0x140eee51c): province->[disp32 +3] (map province)->[disp32 +0xa]
// (terrain); later the province's state province->[disp32 +0x28] and its province count
// state->[disp8 +0x3a].
SIG(kSigTerrainProvinceState, "48 8B 81 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 63 81 ?? ?? ?? ?? 48 69 C8 A0 86 01 00 49 03 C8 45 33 C0 48 89 0F 48 8B 9B ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B D0 48 63 43 ??")
static const size_t kSigTerrainStateMap = 3, kSigTerrainStateTerrain = 0xa, kSigTerrainStateDisp = 0x28,
                    kSigTerrainStateCount = 0x3a;
// has_terrain's parser (CHasTerrainTrigger slot 5, 0x1404546f7): the terrain database's count
// db->[disp8 +8] and array [disp8 +0x10] (index 0 is the default), each entry's name token [disp8
// +0x1f], the valid byte [disp8 +0x3d]; then the database getter (E8 at +0x45).
SIG(kSigTerrainLookup, "BA 01 00 00 00 48 63 47 ?? 3B C2 7E ?? 4C 8B 47 ?? 4C 8B C8 8B CA 0F 1F 00 49 8B 04 C8 39 58 ?? 0F 84 ?? ?? ?? ?? FF C2 48 FF C1 49 3B C9 7C ?? 48 8B 47 ?? 48 8B 00 48 89 46 ?? 80 78 ?? 00 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ??")
static const size_t kSigTerrainDbCount = 8, kSigTerrainDbArray = 0x10, kSigTerrainToken = 0x1f, kSigTerrainValid = 0x3d,
                    kSigTerrainDbGetter = 0x45;
// has_terrain's evaluate (slot 22, 0x1403f72b2): country->[disp32 +0xc] (its terrain mask) &
// terrain->[disp32 +0x12] (the terrain's mask bits); the valid byte terrain->[disp8 +6].
SIG(kSigTerrainHasEval, "48 8B 4B ?? 80 79 ?? 00 74 ?? 8B 80 ?? ?? ?? ?? 85 81 ?? ?? ?? ?? 74 ?? B0 01")
static const size_t kSigTerrainCountryMask = 0xc, kSigTerrainBits = 0x12, kSigTerrainHasValid = 6;
// The country's terrain mask rebuild (0x140745fa6): if country->[disp32 +2] (dirty byte): mask
// [disp32 +0xd] = OR over the owned states country->[disp32 +0x14] (count [disp32 +0x1b]) of
// state->[disp32 +0x2f] (the state's mask).
SIG(kSigTerrainCountryRebuild, "80 BB ?? ?? ?? ?? 00 74 ?? 33 D2 89 93 ?? ?? ?? ?? 48 8B 8B ?? ?? ?? ?? 48 63 83 ?? ?? ?? ?? 4C 8D 04 C1 49 3B C8 74 ?? 66 90 48 8B 01 0B 90 ?? ?? ?? ?? 89 93 ?? ?? ?? ?? 81 FA")
static const size_t kSigTerrainCountryDirty = 2, kSigTerrainCountryMask2 = 0xd, kSigTerrainCountryStates = 0x14,
                    kSigTerrainCountryStateCount = 0x1b, kSigTerrainStateMask = 0x2f;

// --- Engine on_actions (engine_on_actions, NOTES.md Part Q; addresses 1.19.5, same on 1.19.4.2) ---
// on_state_control_changed's scopes (0x140a2972c): SetCountry(scope, &tag, 1) (E8 at +0x11; the
// one player_scope resolves) and SetState(scope, state->[disp8 +0x1b], 1) (E8 at +0x20).
SIG(kSigEventScopeState, "41 B0 01 48 8D 95 ?? ?? ?? ?? 48 8D 8D ?? ?? ?? ?? E8 ?? ?? ?? ?? 41 B0 01 8B 57 ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 74 ?? 80 3D ?? ?? ?? ?? 00 75 ?? 48 8D 45 ?? 48 39 45")
static const size_t kSigEventScopeSetCountryCall = 0x11, kSigEventScopeStateIdDisp = 0x1b, kSigEventScopeSetStateCall = 0x20;
// A finished construction level, FUN_140edba60(construction, building) (start): country =
// construction->[disp32 +0x49], tag at country + imm8 +0x57; the building's type [disp32 +0x50].
SIG(kSigEvConstructionDone, "40 53 48 83 EC 40 C7 44 24 38 00 00 00 00 48 8D 05 ?? ?? ?? ?? 48 89 44 24 30 48 8B D9 0F 28 44 24 30 4C 8B C2 48 89 6C 24 58 48 83 C1 38 48 8B EA 66 0F 7F 44 24 30 48 8D 54 24 30 48 89 7C 24 68 E8 ?? ?? ?? ?? 48 8B 9B ?? ?? ?? ?? 48 8B BD ?? ?? ?? ?? 48 83 C3 08")
static const size_t kSigEvConsCountryDisp = 0x49, kSigEvConsTypeDisp = 0x50, kSigEvConsTagImm = 0x57;
// A building's province (null for state buildings) and state: two getters through its location
// object (disp32 +3 and +0x13), at +0 and +0x10. (0x141163280)
SIG(kSigEvBuildingLocation, "48 8B 89 ?? ?? ?? ?? E9 ?? ?? ?? ?? CC CC CC CC 48 8B 89 ?? ?? ?? ?? E9 ?? ?? ?? ?? CC CC CC CC 48 8B 81 ?? ?? ?? ?? 8B 40 6C C3")
static const size_t kSigEvLocationDisp = 3, kSigEvLocationDisp2 = 0x13, kSigEvStateGetter = 0x10;
// production.daily_serial (a country's construction pass, 0x140ed8390): matched 0x19 into it.
SIG(kSigEvConstructionPass, "48 8B D9 41 B9 02 00 00 00 4C 8D 05 ?? ?? ?? ?? 33 D2 48 8D 4D E7 E8")
static const size_t kSigEvConstructionPassStart = 0x19;
// A country's research update (0x14072f220, serial in gamestate.daily): matched 0x18 into it.
SIG(kSigEvResearchUpdate, "48 81 EC F0 01 00 00 48 8B F9 45 33 E4 44 89 A5 ?? ?? ?? ?? 41 B9 01 00")
static const size_t kSigEvResearchUpdateStart = 0x18;
// A technology's researched level, FUN_140f5ffe0(status, level) (start): template status->[disp32
// +9], level [disp32 +0x1f] (written again at +0x25).
SIG(kSigEvTechLevel, "40 53 48 83 EC 30 48 8B 81 ?? ?? ?? ?? 48 8B D9 48 89 74 24 40 44 8B 80 ?? ?? ?? ?? 44 39 81 ?? ?? ?? ?? 89 91 ?? ?? ?? ??")
static const size_t kSigEvTechTemplateDisp = 9, kSigEvTechLevelDisp = 0x1f, kSigEvTechLevelDisp2 = 0x25;
// Its owner (0x140f520b0): status->[disp32 +3]->[disp32 +0x13] = the country.
SIG(kSigEvTechOwner, "49 8B 86 ?? ?? ?? ?? 44 8B 05 ?? ?? ?? ?? 8B 13 48 8B 88 ?? ?? ?? ?? 48 8B 89 ?? ?? ?? ?? E8")
static const size_t kSigEvTechOwnerDisp = 3, kSigEvTechCountryDisp = 0x13;
// Its name (std::string): template + [disp8 +0x17], from the getter of a template's shown name
// (1.20.0: 0x140b253e0). The start of the alike getter right behind it tells it from a third one.
SIG(kSigEvTechName, "40 53 48 83 EC 30 48 83 B9 ?? ?? ?? ?? 00 49 8B C0 48 8B DA 4C 8D 41 ?? 48 8B D0 74 07 4C 8D 81 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B C3 48 83 C4 30 5B C3 CC CC CC CC CC CC CC CC CC CC CC 40 53 48 83 EC 30 48 83 B9")
static const size_t kSigEvTechNameDisp = 0x17;
// A battle's sides (0x14147e6e3, re-adding battles after a load; rsi = battle + 0x10, the lea's
// disp8 +0x24 = -0x10): side (rsi)->[disp8 +3], its units [disp8 +0x20], count [disp8 +0x14].
SIG(kSigEvBattleSides, "4C 8B 7E ?? 33 ED 66 C7 46 ?? 01 00 48 89 5C 24 40 4D 63 67 ?? 4D 85 E4 7E ?? 8B FD 90 49 8B 47 ?? 48 8D 56 ?? 48 8B 1C F8 48 8B CB E8")
static const size_t kSigEvSideDisp = 3, kSigEvSideCountDisp = 0x14, kSigEvSideUnitsDisp = 0x20, kSigEvSideBaseDisp = 0x24;
// CLandCombat slot 24, OnBattleEnd(battle, loser side, winner side) (0x1413491a0, start): each
// side's leader through its vtable [disp32 +0x18].
SIG(kSigEvBattleEnd, "48 89 5C 24 08 57 48 83 EC 20 48 8B 02 48 8B CA 49 8B D8 48 8B FA FF 90 ?? ?? ?? ?? 48 85 C0 74 0D 4C 8B C7 33 D2 48 8B C8 E8")
// CCombatant slot 33 (0x14147d4a0, start): a division of the side destroyed in battle (side, unit).
SIG(kSigEvDivisionKilled, "40 53 41 57 48 83 EC 58 48 8B 02 4C 8B FA 48 89 7C 24 40 48 8B F9 48 8B CA 4C 89 74 24 30 FF 50 38 4C 8B F0 48 85 C0 0F 84")
// Deploying a trained division (0x140d48ad0): matched 0x15 into it.
SIG(kSigEvDeploy, "48 81 EC 80 01 00 00 4C 8B F1 33 D2 E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 49 8B")
static const size_t kSigEvDeployStart = 0x15;
// CCountry::AddUnit(country, unit, flag) (0x14071a7f0): a thunk (xor r9d; jmp).
SIG(kSigEvAddUnit, "45 33 C9 E9 ?? ?? ?? ?? CC CC CC CC CC CC CC CC 40 55 41 57 48 83 EC 48 80 3D")
// Second round (NOTES.md Q8). A decision taken, FUN_14077d990(decisions, decision) (start): country = decisions->[disp8 +0x15].
SIG(kSigEvDecisionTaken, "48 89 54 24 10 53 56 57 48 83 EC 20 48 8B F2 48 8B F9 48 8B 51 08 48 8B CE E8 ?? ?? ?? ?? 48 8D 4F 40 48 8D 54 24 48 E8")
static const size_t kSigEvDecisionCountryDisp = 0x15;
// A decision's "<name>_desc" key (0x140774ae0, start): its name std::string decision->[disp32 +0x22];
// the "_desc" literal through rip+[disp32 +0x29].
SIG(kSigEvDecisionName, "48 89 5C 24 08 57 48 83 EC 70 48 8B FA C7 44 24 20 00 00 00 00 48 83 B9 ?? ?? ?? ?? 00 75 20 48 8D 91 ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 48 8D 4C 24 48 E8")
static const size_t kSigEvDecisionNameDisp = 0x22, kSigEvDecisionDescRel = 0x29;
// A province's controller set, FUN_140ef1860(province, const int* tag, char, char) (start).
SIG(kSigEvControllerSet, "44 88 4C 24 20 44 88 44 24 18 48 89 54 24 10 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC 88 00 00 00 45 0F B6 F1 48 8B FA 4C 8B")
// A naval battle side's result, FUN_1416b9b10(side, won) (start): its leaders side->[disp32 +0x17],
// count [disp32 +0x21].
SIG(kSigEvNavalSideResult, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 48 8B 99 ?? ?? ?? ?? 0F B6 EA 48 63 81 ?? ?? ?? ?? 48 8B F1 48 8D 3C C3 48 3B DF 74")
static const size_t kSigEvNavalLeadersDisp = 0x17, kSigEvNavalLeaderCountDisp = 0x21;
// A unit leader's country tag (0x140c748f0, in the leader's battle result): leader + [disp32 +0x1d].
SIG(kSigEvLeaderCountry, "41 B0 01 48 8B D3 48 8D 4D ?? E8 ?? ?? ?? ?? 48 8D 4C 24 30 E8 ?? ?? ?? ?? 90 48 8D 93 ?? ?? ?? ?? 41 B0 01 48 8D 4C 24 30 E8")
static const size_t kSigEvLeaderTagDisp = 0x1d;
// A ship sunk, FUN_140dde4a0(ship, ?, ?, const int* sinkerTag, ?, reason) (start); fires vanilla's
// on_pride_of_the_fleet_sunk. The byte after 4D 8B is E0 (r12) up to 1.20.1, E8 (r13) on 1.20.2.
SIG(kSigEvShipSunk, "48 89 5C 24 20 4C 89 44 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 20 FF FF FF 48 81 EC E0 01 00 00 4D 8B F1 4D 8B ?? 48")
// A national focus completed: the focus progress's complete, FUN_1402e7d00(progress, focus, const int*
// tag, info) (start). The daily progress (0x1402e8bd0) and complete_national_focus (through
// 0x14072c6d0) both end here; it marks the focus done, runs its reward (focus vtable slot 10) and
// shows the popup. The progress's country: [disp8 +0x38] (its tag read at country+8 right after).
SIG(kSigEvFocusComplete, "4C 89 4C 24 20 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 78 49 8B F1 4D 8B F8 48 8B FA 48 8B D9 4C 8B 61 ?? E8 ?? ?? ?? ?? 48 8B D7 48 8B CB E8 ?? ?? ?? ?? 48 8B 53 ?? 48 8D 4A 08 44 8B 01 41 8B 07 44 3B C0")
static const size_t kSigEvFocusCountryDisp = 0x38;
// A focus's id (std::string): focus + [disp8 +6], in CNationalFocus slot 10 (0x1402e82e6, the
// reward), which passes the id on with its length and capacity checks.
SIG(kSigEvFocusName, "83 CE 03 49 8D 56 ?? 0F 57 C0 0F 11 44 24 50 66 0F 6F 15")
static const size_t kSigEvFocusNameDisp = 6;

// --- Continuous research (continuous_research, NOTES.md Part Z; addresses 1.20.0) ----------------
// A research slot completes, FUN_140f61300(status, slot, levels) (start): slot->tech [disp8 +0x21];
// the level setter (the ev_tech_level function) called at +0x7c after reading tech [disp32 +0x73];
// the slot emptied through FUN_140f63720 (call at +0xcf).
SIG(kSigResearchComplete, "48 89 5C 24 08 48 89 6C 24 18 56 57 41 56 48 81 EC 70 01 00 00 41 8B D8 48 8B EA 4C 8B F1 48 8B 72 18 48 85 F6")
static const size_t kSigResearchCompleteSlotTechDisp = 0x21, kSigResearchCompleteLevelDisp = 0x73,
                    kSigResearchCompleteLevelCall = 0x7c, kSigResearchCompleteAssignCall = 0xcf;
// In between it clears the progress: two values (`mov qword [rsi+disp32],0`) and a record (lea, call).
static const size_t kSigResearchCompleteClear = 0x81, kSigResearchCompleteClear2 = 0x8c,
                    kSigResearchCompleteRecordLea = 0x97, kSigResearchCompleteRecordCall = 0x9e;
// Putting a technology (or none) into a slot, FUN_140f63720(slot, tech, notify, extra) (start).
SIG(kSigResearchAssign, "48 89 5C 24 20 44 88 44 24 18 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 60 48 8B 59 18 45 33 F6 48 89 51 18")
// The daily research's loop over the slots (tech.daily, 0x140f59d2f): status count [disp32 +3] and
// array [disp32 +0x24].
SIG(kSigResearchSlots, "48 63 AE ?? ?? ?? ?? 48 85 ED 0F 8E ?? ?? ?? ?? 33 DB 49 BE ?? ?? ?? ?? ?? ?? ?? ?? 0F 1F 44 00 00 48 8B 86 ?? ?? ?? ?? 48 8B 3C D8")
static const size_t kSigResearchSlotsCountDisp = 3, kSigResearchSlotsArrayDisp = 0x24;
// The rising cost: a slot's daily progress (0x140f59b60(slot), start); a technology's daily research
// speed (0x140f56900(tech, out), start; used by the daily progress and by the slot assignment); the
// days left the research view shows (0x140f59e10(tech, ...), start).
// A technology template's name, from the getter of its shown name (0x140b253e0): the key at +0x10. Its
// twin follows it, which tells it from a third alike.
SIG(kSigResearchName, "40 53 48 83 EC 30 48 83 B9 ?? ?? ?? ?? 00 49 8B C0 48 8B DA 4C 8D 41 ?? 48 8B D0 74 07 4C 8D 81 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 8B C3 48 83 C4 30 5B C3 CC CC CC CC CC CC CC CC CC CC CC 40 53 48 83 EC 30 48 83 B9")
static const size_t kSigResearchNameDisp = 0x17;
// A technology's cached state for the research view (0x140f56ab0(tech, notify), start), recomputed
// after the level was lowered again.
SIG(kSigResearchRefresh, "40 55 57 41 57 48 83 EC 20 44 8B B9 ?? ?? ?? ?? 0F B6 EA 48 8B D1 48 8B F9 48 8B 89 ?? ?? ?? ?? E8")
// Does a technology get the small square in the research tree (0x140f63e60(tech), start: true unless
// it unlocks equipment)? And the tree builder's call to it (0x141475922, call at +3).
SIG(kSigResearchSmallBox, "48 8B 81 60 01 00 00 48 85 C0 74 09 80 B8 ?? ?? ?? ?? 00 75 ?? 83 79 74 00")
SIG(kSigResearchTreeBox, "48 8B CB E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 45 84 FF 0F 85 ?? ?? ?? ?? 48 8B B5 ?? ?? ?? ?? 48 63 56 20 3B 56 14")
static const size_t kSigResearchTreeBoxCall = 3;
SIG(kSigResearchDaily, "48 89 74 24 18 57 48 83 EC 20 48 8B 71 18 48 8B F9 48 85 F6 0F 84 ?? ?? ?? ?? 48 8B 41 10")
SIG(kSigResearchSpeed, "48 89 5C 24 10 57 48 83 EC 50 44 0F B6 81 E8 01 00 00 48 8D 44 24 40 C6 44 24 38 00 48 8B FA 0F 28 44 24 30")
SIG(kSigResearchDays, "4C 8B DC 49 89 5B 18 49 89 6B 20 56 57 41 56 48 81 EC 80 00 00 00 4C 8B B1 60 01 00 00 33 FF 0F 29 74 24 70")
// A country's script variables: the
// variable resolver's country branch has them at country [disp32 +0x2f]; the get-or-create of a
// value slot by name (0x140c1d310(variables, name, target)).
SIG(kSigScopeCountryVariables, "48 83 C1 18 E8 ?? ?? ?? ?? 84 C0 74 ?? 45 33 C9 4D 8B C6 48 8D 55 ?? 49 8D 4F 18 E8 ?? ?? ?? ?? 8B 08 89 0E 48 8B CE E8 ?? ?? ?? ?? 48 8B 98 ?? ?? ?? ??")
static const size_t kSigScopeCountryVariablesDisp = 0x2f;
SIG(kSigVariableSlot, "4C 89 44 24 18 48 83 EC 48 8B 42 08 48 83 C1 10 4C 8B 0A 4C 8B DA 41 B8 C5 9D 1C 81 85 C0 7E ?? 44 8B D0 41 0F B6 11 4D 8D 49 01 41 33 D0 44 69 C2 93 01 00 01 49 83 EA 01 75 ?? 48 8D 44 24 60 4D 8B CB 48 8D 54 24 30 48 89 44 24 20 E8 ?? ?? ?? ?? 48 8B 44 24 30 48 83 C0 28")

// --- Equipment consumption (equipment_consumption, NOTES.md Part Y; addresses 1.20.1) ------------
// An equipment pool's Add(pool, design, +/- amount) (0x1410963c0, start): design->type [disp32 +0x1b],
// type->archetype [disp32 +0x2f]. The pool: archetypes at +8 (0x18 each), count +0x14.
SIG(kSigPoolAdd, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 56 41 57 48 83 EC 30 48 8B 82 ?? ?? ?? ?? 33 FF 49 8B D8 4C 8B FA 48 8B F1 8B EF 4C 8B 98 ?? ?? ?? ?? 48 63 41 14 45 8B 93 ?? ?? ?? ?? 85 C0 7E ?? 48 8B 56 08")
static const size_t kSigPoolAddTypeDisp = 0x1b, kSigPoolAddArchetypeDisp = 0x2f, kSigPoolAddAmounts = 0x131;
// Its end: the archetype's total at [+0x10], the design's entry at pool->[+0x20] + 0x10 * i, amount +8.
CODE(kCodePoolAddAmounts, "48 8B 4E 08 49 B9 ?? ?? ?? ?? ?? ?? ?? ?? 49 B8 ?? ?? ?? ?? ?? ?? ?? ?? 4A 8B 54 31 10 48 03 D3 49 3B D1 7E 05 49 8B D1 EB 08 49 3B D0 7D 03 49 8B D0 4A 89 54 31 10 48 63 D5 48 C1 E2 04 48 03 56 20 48 8B 4A 08 48 03 CB")
// A division gets a template (0x140ced070, at +0x18): division->template [disp32 +0x24], the
// template's need [disp32 +0x2b], the division's pool (lea at +0x7f), the need's lookup by archetype
// (call at +0xb4).
SIG(kSigUnitSetTemplate, "48 8B F9 48 8B 81 ?? ?? ?? ?? 48 85 C0 0F 85 ?? ?? ?? ?? 48 8B 81 ?? ?? ?? ?? 48 89 81 ?? ?? ?? ?? 48 89 91 ?? ?? ?? ?? 4C 8D BA ?? ?? ?? ?? B8 ?? ?? ?? ?? 48 85 D2 4C 0F 44 F8")
static const size_t kSigUnitSetTemplateDisp = 0x24, kSigUnitSetTemplateNeedDisp = 0x2b, kSigUnitSetTemplatePoolLea = 0x7f,
                    kSigUnitSetTemplateLookupCall = 0xb4;
CODE(kCodeUnitTemplatePool, "48 8D 8F ?? ?? ?? ?? E8")
// The need's lookup (0x1410980f0): pairs at +8 (archetype, amount at +8; 0x10 each), count +0x14.
CODE(kCodeNeedLookup, "4D 8B 88 ?? ?? ?? ?? 41 80 79 10 00 74 ?? 48 63 41 14 45 33 C0 85 C0 7E ?? 4C 8B 59 08 4C 8B D0 49 8B C3 33 C9 4C 39 08 74 ?? 41 FF C0 48 FF C1 48 83 C0 10 49 3B CA 7C ?? 48 C7 02 00 00 00 00 48 8B C2 C3 49 63 C0 48 C1 E0 04 49 03 C3 74 ?? 48 8B 40 08")
// A battle side's average against the other side (0x14134adc0, start): is this side the attacker
// [disp32 +0xf]; if so the other is battle->[disp8 +0x24], else battle->[disp8 +0x2f]; its divisions
// in the front line, count [disp32 +0x33], list (load at +0x5e).
SIG(kSigCombatFront, "40 53 56 41 54 41 56 41 57 48 83 EC 40 80 B9 ?? ?? ?? ?? 00 4C 8B FA 4C 8B F1 74 ?? E8 ?? ?? ?? ?? 4C 8B 50 ?? EB ?? E8 ?? ?? ?? ?? 4C 8B 50 ?? 4D 63 82 ?? ?? ?? ??")
static const size_t kSigCombatFrontFlagDisp = 0xf, kSigCombatFrontDefenderDisp = 0x24, kSigCombatFrontAttackerDisp = 0x2f,
                    kSigCombatFrontCountDisp = 0x33, kSigCombatFrontListLoad = 0x5e;
CODE(kCodeCombatFrontList, "4D 8B 82 ?? ?? ?? ?? 4D 8B CB 0F 1F 84 00 00 00 00 00 49 8B 08 4D 8D 40 08")
// A division's stats (0x140befe60, start; hooked; runs on worker threads): (template + n, out, pool,
// manpower, archetypes only, stats out, ...; 10 arguments). In it (SigFindIn kStatsNeedRange): the
// template's need, lea r9,[template + n + disp32 at +3]; and (kStatsAddRange) AddDesign (E8 at +0x16).
SIG(kSigDivisionStats, "48 89 5C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 0F 29 B4 24 ?? ?? ?? ?? 49 8B D9 49 8B F0 48 8B FA 4C 8B F1 45 33 ED")
static const size_t kStatsNeedRange = 0x200, kStatsAddRange = 0x1200;
CODE(kCodeStatsNeed, "4D 8D 8E ?? ?? ?? ?? 49 8D 96 ?? ?? ?? ?? 4C 8B C6 48 8D 4D ?? E8")
CODE(kCodeStatsAddDesign, "C6 44 24 28 00 48 89 74 24 20 48 8B 54 24 ?? 48 8B 8D ?? ?? ?? ?? E8")
static const size_t kCodeStatsNeedDisp = 3, kCodeStatsAddDesignCall = 0x16;
// AddDesign (0x1410a3550; hooked; it has a twin, so only reached by the call): (sum, battalion, design,
// multiplier, fuel factor, max, support, slots). The stats are at sum + disp8 at +0x23 ...
CODE(kCodeAddDesign, "40 53 48 83 EC 40 8B 84 24 88 00 00 00 48 8B D9 89 44 24 38 48 83 C2 40 0F B6 84 24 80 00 00 00 48 83 C1 ?? 88 44 24 30 0F B6 44 24 78 88 44 24 28 48 8B 44 24 70 48 89 44 24 20 E8")
static const size_t kCodeAddDesignSumDisp = 0x23, kCodeAddDesignCall = 0x3b;
// ... its callee: design->type [disp32 +0x2c], type->archetype [disp32 +0x33]; the adder (E8 at +0x71) ...
CODE(kCodeAddDesignStats, "40 53 48 83 EC 50 44 0F B6 9C 24 88 00 00 00 48 8B DA 45 84 DB 75 05 4D 85 C9 74 5A 4C 8B 51 08 4D 85 D2 75 04 B2 01 EB 11 49 8B 80 ?? ?? ?? ?? 4C 3B 90 ?? ?? ?? ??")
static const size_t kCodeAddDesignTypeDisp = 0x2c, kCodeAddDesignArchetypeDisp = 0x33, kCodeAddDesignAdder = 0x71;
// ... in which (SigFindIn 0x40) stat 0 is at + disp8 at +3, 8 bytes each, in the order of the game's stat table.
CODE(kCodeAdderFirstStat, "48 8D 79 ??")
// A design's modules (in 0x1410a44f0, "has the modules an equipment limit asks for"): list [disp32 +3],
// count [disp32 +0xc], 0x10 each, the module at +8. The test (E8 at +0x29): the module's name token at +8
// or its category's at [disp8 +7].
SIG(kSigDesignModules, "48 8B B5 ?? ?? ?? ?? 33 FF 48 63 AD ?? ?? ?? ?? 41 8B 1E 45 8B 7E 04 48 C1 E5 04 48 03 EE 48 3B F5 74 ?? 48 8B 4E 08 8B D3 E8")
static const size_t kSigDesignModulesDisp = 3, kSigDesignModulesCountDisp = 0xc, kSigDesignModulesTest = 0x29;
CODE(kCodeModuleIs, "3B 51 ?? 74 08 3B 51 ?? 74 03 32 C0 C3 B0 01 C3")
static const size_t kCodeModuleIsNameDisp = 2, kCodeModuleIsCategoryDisp = 7;
// A wing's start of a mission (0x140fe98c0): the missions chosen [disp32 +0xd], the mission object inside
// the wing [disp32 +0x2e]. In it (SigFindIn kWingActiveRange): the missions being flown, bits [disp32 +3],
// 0 while the wing is at its base.
SIG(kSigWingMission, "40 56 57 41 54 41 56 48 83 EC 48 83 B9 ?? ?? ?? ?? 00 4D 8B E0 4C 8B F2 48 8B F9 0F 84 ?? ?? ?? ?? 83 79 ?? 00 0F 8E ?? ?? ?? ?? 48 81 C1 ?? ?? ?? ?? E8")
static const size_t kSigWingMissionObjectDisp = 0x2e, kWingActiveRange = 0x100;
CODE(kCodeWingActive, "44 8B 8F ?? ?? ?? ?? 45 85 C9 75 ?? 8B CE 66 90 41 B9 01 00 00 00 41 D3 E1 44 85 CA 75 ?? FF C1 83 F9 12 7C")
static const size_t kCodeWingActiveDisp = 3;
// What a mission's planes cost in fuel: how many fly it, mission->[disp32 +0x2b] (an int).
SIG(kSigMissionFlying, "40 53 48 83 EC 20 48 8B D9 F7 C2 FB F6 FF FF 74 ?? 48 8B 49 28 44 8B CA 48 8D 54 24 40 41 B8 33 00 00 00 E8 ?? ?? ?? ?? 48 63 8B ?? ?? ?? ?? 48 0F AF 08 B8 ?? ?? ?? ?? 48 89 0C 03")
static const size_t kSigMissionFlyingDisp = 0x2b;
// The planes of a group of wings (kSigPlanesWingPlanes' target, 0x140fe3f70, start): its wings [disp8 +3],
// count [disp8 +9].
CODE(kCodeWingPlanes, "48 8B 51 ?? 33 C0 48 63 49 ?? 4C 8D 04 CA 49 3B D0 74 ?? 0F 1F 40 00 66 0F 1F 84 00 00 00 00 00 48 8B 0A 48 83 C2 08 03 41 ?? 49 3B D0 75 F1 C3")
static const size_t kCodeWingPlanesListDisp = 3, kCodeWingPlanesCountDisp = 9;
// The end of tag -> country (SigFindIn kCountryListRange): gamestate->[disp32 +6], a list by tag.
CODE(kCodeCountryList, "48 63 C8 48 8B 87 ?? ?? ?? ?? 48 8B 04 C8 48 83 C4 30 5F C3")
static const size_t kCodeCountryListDisp = 6, kCountryListRange = 0x200;
// A mission attacks one target (mission, its bit, target, planes still free, flag); every ground attack
// comes through here. mission->[disp8 +0x45] = its wing. (0x14100a7e0)
SIG(kSigAirAttack, "4C 89 4C 24 20 89 54 24 10 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 45 33 E4 4C 8B F9 41 8B C4 44 89 65 ?? 89 45 ?? 4D 8B E9 89 45 ?? 49 8B F0 41 8B 01 8B DA 89 45 ?? 48 8B 41 ??")
static const size_t kSigAirAttackWingDisp = 0x45;
// One country's planes against the enemies in one region (region, province, country tag, own list, enemy
// list). Lists: { entries, int, int count }, an entry 0x18 bytes: mission, int planes (of the enemy: those
// spotted), int left. mission->[disp32 +0x5b] = its planes. (0x141009560)
SIG(kSigAirFight, "4C 89 4C 24 20 4C 89 44 24 18 89 54 24 10 48 89 4C 24 08 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 48 49 8B 39 33 DB 49 63 41 0C 4D 8B F9 4D 8B E8 4C 8B F1 44 8B E3 4C 8D 14 40 4A 8D 2C D7")
static const size_t kSigAirFightPlanes = 0x59, kSigAirFightPlanesDisp = 0x5b, kAirFightRange = 0x2c0;
CODE(kCodeAirFightPlanes, "8B B0 ?? ?? ?? ?? 74 ?? 38 1D")
// In it (SigFindIn kAirFightRange): how many planes can shoot at one enemy, an int64 at [rip disp32 +0x20].
CODE(kCodeAirFightCap, "48 63 84 24 ?? ?? ?? ?? 49 B9 09 E1 D1 C6 11 6B F1 29 48 69 C8 A0 86 01 00 49 8B C1 48 0F AF 0D ?? ?? ?? ??")
static const size_t kCodeAirFightCapDisp = 0x20;
// Whose wing it is: wing->[disp8 +0xf]->[disp8 +0x13]->[disp32 +0x16], a country tag. (0x140fe25b0)
SIG(kSigWingOwner, "48 8D 81 ?? ?? ?? ?? 83 38 00 7F ?? 48 8B 41 ?? 48 8B 40 ?? 48 05 ?? ?? ?? ?? C3")
static const size_t kSigWingOwnerGroupDisp = 0xf, kSigWingOwnerAirDisp = 0x13, kSigWingOwnerTagDisp = 0x16;

// --- naval_reinforcements (engine_naval.cpp, NOTES.md Part AA) -----------------------------------
// One side of a naval battle, its hourly update (0x1416bcc40, CNavalCombatant slot 19, start; hooked):
// (side, other side). combat = Combat(side) (E8 at +0x23 and +0x34); combat->[disp32 +0x2a] and [+0x3b]:
// a convoy raid / a battle built for one air strike. In it (SigFindIn kNavalSideRange): entry->[disp32 +5]
// & 0x34 = the ship takes no part (the state).
SIG(kSigNavalSide, "48 89 54 24 10 53 55 56 41 54 41 55 41 57 48 83 EC 48 41 B0 03 48 8B DA 4C 8B E9 E8 ?? ?? ?? ?? 49 8B CD E8 ?? ?? ?? ?? 80 B8 ?? ?? ?? ?? 00 75 ?? 49 8B CD E8 ?? ?? ?? ?? 80 B8 ?? ?? ?? ?? 00 75 ?? 45 32 E4")
static const size_t kSigNavalSideCombatCall = 0x23, kSigNavalSideFlagDisp = 0x2a, kSigNavalSideCombatCall2 = 0x34, kSigNavalSideFlagDisp2 = 0x3b,
                    kNavalSideRange = 0x3a0;
CODE(kCodeNavalSideState, "48 8B 01 F6 80 ?? ?? ?? ?? 34 8D 46 01")
static const size_t kCodeNavalSideStateDisp = 5;
// A ship on its way to the battle (in 0x141a094b0): entry->[disp32 +3] hours less one; once below 1 the
// state [disp32 +0x18] becomes 1 (fighting) and the hours behind it 0. (0x141a09a65)
SIG(kSigNavalArrival, "41 FF 8D ?? ?? ?? ?? 41 83 BD ?? ?? ?? ?? 00 0F 8F ?? ?? ?? ?? 49 C7 85 ?? ?? ?? ?? 01 00 00 00 E9")
static const size_t kSigNavalArrivalCountdownDisp = 3, kSigNavalArrivalCountdownDisp2 = 0xa, kSigNavalArrivalStateDisp = 0x18;
// A side's positioning, screening and shared AA (0x1416bb830, CNavalCombatant slot 22, start; hooked).
SIG(kSigNavalFleetAa, "40 53 57 41 54 41 55 48 83 EC 38 45 33 C0 48 8D 54 24 60 4C 8B E9 E8 ?? ?? ?? ?? 4D 8D 85 ?? ?? ?? ?? 48 C7 44 24 20 00 00 00 00")
static const size_t kNavalAaCount = 0x47, kNavalAaSum = 0x73, kNavalAaFactor = 0xd9, kNavalAaStore = 0x117;
// At those offsets: how many groups [disp32 +3], the positioning [disp32 +0xc] ...
CODE(kCodeNavalAaCount, "4D 63 A5 ?? ?? ?? ?? 33 DB 49 8B BD ?? ?? ?? ?? 4D 85 E4")
static const size_t kCodeNavalAaCountDisp = 3, kCodeNavalAaEfficiencyDisp = 0xc;
// ... the groups [disp32 +3], a group's ships: count [disp8 +0x10], list [disp8 +0x20]; Ship(entry) (E8 at
// +0x25), its AA (ship, out, null) (E8 at +0x3a) ...
CODE(kCodeNavalAaSum, "49 8B 85 ?? ?? ?? ?? 33 F6 4E 8B 34 F8 49 63 6E ?? 48 85 ED 7E ?? 0F 1F 80 00 00 00 00 49 8B 46 ?? 48 8B 0C F0 E8 ?? ?? ?? ?? 48 85 C0 74 ?? 45 33 C0 48 8D 54 24 60 48 8B C8 E8 ?? ?? ?? ?? 48 03 18")
static const size_t kCodeNavalAaGroupsDisp = 3, kCodeNavalAaEntryCountDisp = 0x10, kCodeNavalAaEntriesDisp = 0x20, kCodeNavalAaShipCall = 0x25,
                    kCodeNavalAaValueCall = 0x3a;
// ... the sum times SHIP_TO_FLEET_ANTI_AIR_RATIO [rip disp32 +4] ...
CODE(kCodeNavalAaFactor, "48 0F AF 1D ?? ?? ?? ?? 49 B8 09 E1 D1 C6 11 6B F1 29")
static const size_t kCodeNavalAaFactorRel = 4, kCodeNavalAaFactorLen = 8;
// ... and the result, side->[disp32 +3].
CODE(kCodeNavalAaStore, "49 89 95 ?? ?? ?? ?? 48 83 C4 38 41 5D 41 5C 5F 5B C3")
static const size_t kCodeNavalAaStoreDisp = 3;
// A ship's strength and organisation as a share of its maximum: (ship, int64* out). Function starts.
// (0x140c930b0, 0x140c91980)
SIG(kSigShipStrength, "48 8B 81 ?? ?? ?? ?? 4C 8B C2 48 8B 91 ?? ?? ?? ?? B9 64 00 00 00 48 3B C1 48 0F 4F C8 48 85 C9 74")
SIG(kSigShipOrganisation, "48 89 5C 24 10 57 48 83 EC 20 48 8B B9 ?? ?? ?? ?? 48 8B DA 48 8D 54 24 30 E8 ?? ?? ?? ?? 48 8B 08 48 85 C9 74 ?? 48 B8 FE FF FF FF FF FF FF 7F 48 03 C7 48 83 F8 FC 77 ?? 48 69 C7 A0 86 01 00")
// What a ship is, bits of ship->[disp32], the equipment types' own: IsCapital (bit 6) and behind it, at +0x10,
// IsCarrier (bit 22 or 37, of the ship or its equipment). (0x140c93360)
SIG(kSigShipCarrier, "0F B6 81 ?? ?? ?? ?? C0 E8 06 24 01 C3 CC CC CC 48 89 5C 24 08 57 48 83 EC 20 8B 81 ?? ?? ?? ?? 48 8B D9 48 C1 E8 16 A8 01")
static const size_t kSigShipCarrierDisp = 3, kSigShipCarrierFn = 0x10, kSigShipCarrierDisp2 = 0x1c;
// IsScreen (bit 8), IsSubmarine (bit 7), IsSupport (bit 39), one behind the other. (0x140c93630)
SIG(kSigShipTypes, "8B 81 ?? ?? ?? ?? 48 C1 E8 08 24 01 C3 CC CC CC 0F B6 81 ?? ?? ?? ?? C0 E8 07 24 01 C3 CC CC CC 48 8B 81 ?? ?? ?? ?? 48 C1 E8 27 24 01 C3")
static const size_t kSigShipTypesDisp = 2, kSigShipTypesDisp2 = 0x13, kSigShipTypesDisp3 = 0x23;
static const int kShipCapitalBit = 6, kShipSubmarineBit = 7, kShipScreenBit = 8, kShipCarrierBit = 22, kShipSupportBit = 39;

#undef CODE
#undef SIG
#undef ANCHOR
