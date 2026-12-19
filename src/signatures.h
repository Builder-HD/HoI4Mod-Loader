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
// chassis part inside is kCodeConvCostChassis. The imm32 passed in edx is 0x4d on 1.20.1 and 0x4e on
// 1.20.2.1 (0x140c2dc60; a value the loader does not use), so it is a wildcard.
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
// on_pride_of_the_fleet_sunk. The third parameter goes to r12 on 1.20.1, to r13 on 1.20.2.1 (0x140de38f0):
// that register is a wildcard.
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

// --- Globe view (globe, NOTES.md Part S; addresses 1.20) ----------------------------------------
// The map camera's visible ground area, FUN_1412f3c90(mapCamera) (start): the last step of the
// camera's per-frame update; the main engine camera is mapCamera + [imm8 +0x46] (add rcx, 0x10).
SIG(kSigGlobeArea, "48 8B C4 48 89 58 08 48 89 78 10 55 48 8D 68 A1 48 81 EC B0 00 00 00 66 0F 6F 05 ?? ?? ?? ?? 4C 8D 4D D7 66 0F 6F 0D ?? ?? ?? ?? 4C 8D 45 C7 0F 29 70 E8 48 8D 55 E7 0F 29 78 D8 48 8B D9 44 0F 29 40 C8 48 83 C1 10")
static const size_t kSigGlobeAreaMainCam = 0x46;
// Inside it (the first match from its start, SigFindIn), the first of the five area points (four
// screen corners and the centre, 12 bytes each): mapCamera + [disp32 +4]. (0x1412f3d9c)
CODE(kCodeGlobeAreaStore, "F3 0F 11 83 ?? ?? ?? ?? F3 0F 10 05 ?? ?? ?? ?? F3 0F 11 83 ?? ?? ?? ?? F3 0F 11 8B ?? ?? ?? ?? E8")
static const size_t kCodeGlobeAreaStoreDisp = 4;
// Engine camera: screen pixel -> ray, FUN_142358dc0(camera, const int px[2], float depth, float dir[3]*,
// float origin[3]*) (start); the camera's position camera + [disp32 +0x3d].
SIG(kSigGlobeScreenRay, "48 8B C4 48 89 58 10 48 89 70 18 57 48 83 EC 70 0F 29 70 E8 48 8B DA 48 8B F9 0F 29 78 D8 48 8B 0D ?? ?? ?? ?? 48 8D 50 08 44 0F 29 40 C8 49 8B F1 0F 28 F2 E8 ?? ?? ?? ?? F2 0F 10 87 ?? ?? ?? ??")
static const size_t kSigGlobeRayPosDisp = 0x3d;
// The map camera's north/south edge clamp, FUN_1412f4550(mapCamera, float out[3]*, const float in[3]*)
// (start): the map [rip rel32 +0x16, cmp ends +0x1b].
SIG(kSigGlobeEdgeClamp, "4C 8B DC 49 89 5B 10 49 89 73 18 57 48 81 EC A0 00 00 00 48 83 3D ?? ?? ?? ?? 00 49 8B D8 48 8B FA 48 8B F1 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 0F 84")
static const size_t kSigGlobeEdgeMapRel = 0x16, kSigGlobeEdgeMapEnd = 0x1b;
// Engine camera: the frustum planes rebuilt from the view-projection matrix, FUN_142359430(camera)
// (start): six float4 planes at camera + [disp32 +0x28].
SIG(kSigGlobeFrustum, "48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 48 89 78 20 41 55 41 56 41 57 48 83 EC 60 F3 0F 10 A1 ?? ?? ?? ?? 4C 8D B1 ?? ?? ?? ??")
static const size_t kSigGlobeFrustumPlanesDisp = 0x28;
// Map object picking tries the map camera's three engine cameras (0x141304a62): main = + [imm8 +3];
// wrap flag [disp32 +0xc]; copy 1 in use [disp32 +0x16], copy 1 [disp32 +0x20]; copy 2 in use
// [disp32 +0x40], copy 2 [imm32 +0x49].
SIG(kSigGlobePickCams, "48 8D 50 ?? 48 89 54 24 ?? 0F B6 90 ?? ?? ?? ?? 84 D2 74 ?? 80 B8 ?? ?? ?? ?? 00 74 ?? 48 8D 88 ?? ?? ?? ?? 48 89 8C 24 ?? ?? ?? ?? EB ?? 48 C7 84 24 ?? ?? ?? ?? 00 00 00 00 84 D2 74 ?? 80 B8 ?? ?? ?? ?? 00 74 ?? 48 05 ?? ?? ?? ??")
static const size_t kSigGlobePickMain = 3, kSigGlobePickWrap = 0xc, kSigGlobePickCopy1Flag = 0x16, kSigGlobePickCopy1 = 0x20,
                    kSigGlobePickCopy2Flag = 0x40, kSigGlobePickCopy2 = 0x49;
// The map camera's clamp to the map (0x1412f3a06): the map [rip rel32 +3, ends +7]; eye
// mapCamera + [disp32 +0x21], look-at [disp32 +0x29]; the map's width [disp8 +0x34], height [disp8 +0x39].
SIG(kSigGlobeCameraClamp, "48 8B 05 ?? ?? ?? ?? 48 8B D9 48 85 C0 0F 84 ?? ?? ?? ?? 80 78 ?? 00 0F 84 ?? ?? ?? ?? F2 0F 10 81 ?? ?? ?? ?? F2 0F 10 89 ?? ?? ?? ?? 0F 28 E0 66 0F 6E 58 ?? 66 0F 6E 50 ??")
static const size_t kSigGlobeClampMapRel = 3, kSigGlobeClampEyeDisp = 0x21, kSigGlobeClampLookDisp = 0x29,
                    kSigGlobeClampWidthDisp = 0x34, kSigGlobeClampHeightDisp = 0x39;
// The map camera's own screen rays (the screen-ray hook tells them from picking by their return
// address): the pan direction under the cursor, FUN_1412f4810 (call at +0xe, 0x1412f4897), and the
// second update path's ray, FUN_1412f5a10 (call at +0x1d, 0x1412f5b44). Both calls must reach
// kSigGlobeScreenRay.
SIG(kSigGlobePanRay, "89 44 24 48 48 8D 44 24 40 48 89 44 24 20 E8 ?? ?? ?? ?? 0F 28 FE 41 0F 28 E8 F3 0F 59 6C 24 30")
SIG(kSigGlobeZoomRay, "48 8D 4E 10 48 8D 44 24 40 48 89 44 24 20 4C 8D 4C 24 50 0F 57 D2 48 8D 95 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 4E 08 48 8B 01 FF 50 78")
static const size_t kSigGlobePanRayCall = 0xe, kSigGlobeZoomRayCall = 0x1d;
// The map camera's second update path asks the screen-to-map helper (FUN_140ba89e0, its point under
// the cursor; also used by hover and clicks) twice: drag and zoom (0x1412f5b82, 0x1412f5f34; calls at
// +0xf and +0x10). Both calls must reach the same helper.
SIG(kSigGlobeCamPoint1, "41 B1 01 4C 8D 45 70 48 8D 54 24 30 48 8B C8 E8 ?? ?? ?? ?? F2 0F 10 8E ?? ?? ?? ?? F2 0F 10 10")
SIG(kSigGlobeCamPoint2, "41 B1 01 4C 8D 44 24 40 48 8D 54 24 70 48 8B C8 E8 ?? ?? ?? ?? F2 0F 10 9E ?? ?? ?? ??")
static const size_t kSigGlobeCamPoint1Call = 0xf, kSigGlobeCamPoint2Call = 0x10;
// The map icons' update, FUN_140bb03c0(manager, ui, float) (start): hands each province's icons the
// engine camera that sees it; the icons compare their cutoffs (NGraphics *_CUTOFF) with its height.
SIG(kSigGlobeIcons, "48 8B C4 48 89 58 18 48 89 50 10 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 78 FD FF FF 48 81 EC 50 03 00 00 0F 29 70 B8 0F 29 78 A8 44 0F 29 40 98 44 0F 29 48 88 44 0F 29 90 78 FF FF FF 44 0F 29 98 68 FF FF FF 44 0F 28 C2 4C 8B E2 4C 8B F9")

// --- large_map (NOTES.md Part T; addresses 1.20) -------------------------------------------------
// The application's start (1.20 0x1422963aa, in FUN_142296360): the map scratch buffer, 50 MB, never
// checked by the map texture builders (FUN_1412f2550 & co.): `mov dword [rdi+0x350], 0x3200000;
// mov ecx, 0x3200000; call new; mov [rdi+0x348], rax`. The loader raises both immediates for a larger map.
SIG(kSigMapScratchSize, "C7 87 ?? ?? 00 00 00 00 20 03 B9 00 00 20 03 E8 ?? ?? ?? ?? 48 89 87 ?? ?? 00 00")
static const size_t kSigMapScratchSizeImm1 = 6, kSigMapScratchSizeImm2 = 11, kSigMapScratchSizePtrDisp = 23;
// The texture file loader (1.20 FUN_14248da20, at 0x14248da47): refuses a file over 16 MB ("Failed to
// load texture larger than MAX_TEXTURE_SIZE"): `mov rcx, r8; call size; cmp eax, 0x1000000; jbe ok`.
// The file is read into a buffer grown to its size, so only the limit stands in the way.
SIG(kSigTextureFileLimit, "49 8B C8 E8 ?? ?? ?? ?? 3D 00 00 00 01 0F 86 ?? ?? ?? ?? 80 3D")
static const size_t kSigTextureFileLimitImm = 9;
// The terrain is drawn in blocks of 256 x 256 map pixels; the renderer keeps one entry per block in a
// fixed array of 256 (1.20 renderer +0x5348, 8 bytes each, filled by FUN_1413155d0) and each terrain
// chunk stores its block as a byte (FUN_141bbc520 builds the chunks, keyed type * 256 + block). Both
// count the blocks as (width >> 8) x (height >> 8); a map of more than 256 blocks overflows the array
// into the renderer's texture pointers. The loader makes both use larger blocks (a larger shift).
// The chunk builder: `cdq; movzx r10d, dl; add r10d, eax; sar r10d, 8` (width) and `... sar ecx, 8` (height).
SIG(kSigTerrainBlocksBuild, "44 0F B6 D2 44 03 D0 41 C1 FA 08 44 89 54 24 ?? 44 8B 41 0C 41 8B C0 99 0F B6 CA 03 C8 C1 F9 08 41 8B C1 99 41 F7 FA")
static const size_t kSigTerrainBlocksBuildShift1 = 10, kSigTerrainBlocksBuildShift2 = 31;
// The per-block camera choice (FUN_1413155d0): `... sar r12d, 8` (width) and `... sar ecx, 8` (height).
SIG(kSigTerrainBlocksCamera, "44 0F B6 E2 44 03 E0 41 8B 40 44 99 41 C1 FC 08 0F B6 CA 03 C8 41 8B 40 40 99 C1 F9 08 41 F7 FC")
static const size_t kSigTerrainBlocksCameraShift1 = 15, kSigTerrainBlocksCameraShift2 = 28;
// The same function from its start (globe, NOTES.md Part U): (renderer, map camera); each block's box
// against the four side planes of the map camera's engine cameras, read as `lea rax, [r8+disp32]`
// with disp32 = the frustum planes + 8 (kCodeTerrainBlocksPlanes, within its first 0x300 bytes). Over
// space the globe opens the main camera's planes for this call alone, so the terrain draws the planets'
// blocks while everything else keeps the real view. Not the bytes large_map rewrites.
SIG(kSigTerrainBlocksCameraStart, "40 53 41 54 41 57 48 81 EC ?? ?? ?? ?? 4C 8B 05 ?? ?? ?? ?? 48 8B DA 4C 8B D9 44 0F 29 5C 24 ?? F3 44 0F 10 1D ?? ?? ?? ?? F3 44 0F 59 1D ?? ?? ?? ?? 41 8B 40 40 99")
CODE(kCodeTerrainBlocksPlanes, "49 8D 80 ?? ?? 00 00")  // lea rax, [r8+disp32]
// The terrain's per-patch detail and camera choice (FUN_1413146e0 on 1.20: (renderer, ?, map camera)):
// each 64 x 64 patch against the same planes (the `lea rax, [r8+disp32]` of kCodeTerrainBlocksPlanes
// right after this), written to the renderer's patch array that the terrain draw reads. Found inside
// (`mov rax, [r14+patches]; mov [rbx+rax+1], dl; ...` then the copy cameras' choice); the function's
// start comes from the unwind table. Opened over space with the block choice.
SIG(kSigTerrainPatches, "49 8B 86 ?? ?? ?? ?? 88 54 03 01 4C 8B 45 ?? 41 B1 01 48 8B 85 ?? ?? ?? ?? 0F 1F 00 83 FA 01 75 ?? 80 B8 ?? ?? ?? ?? 00 74 ?? 80 B8 ?? ?? ?? ?? 00 74 ?? 4C 8D 80")

// --- province_limit (NOTES.md V6; addresses 1.20.1) ---------------------------------------------
// The index map builder FUN_1415e4180(provinces bitmap object, bitmap, add unknown colours): sizes the
// 16-bit index map (+0x18, capacity +0x20, size +0x24 vs +0x30 * +0x34), fills the colour table and
// writes each pixel's id. Function start; the loader replaces it.
SIG(kSigProvinceIndexBuild, "48 89 5C 24 10 44 88 44 24 18 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 4C 8B E2 48 8B F1 45 32 F6 44 88 B4 24 90 00 00 00 45 33 FF 8B 69 34 0F AF 69 30 3B 69 24 0F 8E ?? ?? ?? ?? 8B 41 20")
// Its call of the definition append FUN_1415e25b0(object, definition) for an unknown colour (`lea rdx,
// [rsp+x]; mov rcx, rsi; call`, the E8 at +8, within the builder's first 0x400 bytes), and the append's
// start (a push_back of 0x28-byte elements: data +0, capacity +8, count +0xc, allocator +0x10; the game
// has many copies of it, so it is reached through the call).
CODE(kCodeProvinceDefinitionAddCall, "48 8D 54 24 ?? 48 8B CE E8")
static const size_t kCodeProvinceDefinitionAddCallOffset = 8;
CODE(kCodeProvinceDefinitionAdd, "48 89 6C 24 18 48 89 74 24 20 41 56 48 83 EC 20 48 63 41 0C 48 8B F1 8B 49 08 4C 8B F2 3B C1 0F 85 ?? ?? ?? ?? 66 0F 6E C1 FF C0 48 8B 4E 10 41")
// Every read of the index map (NOTES.md V6.3), one signature each; the plugin's table
// (province_limit_sites.inc) gives the load's offset in it and how it is rewritten.
SIG(kSigProvinceIndexRead_14027dc1a, "44 0F B7 34 48 EB ?? 45 33 F6 80 3D ?? ?? ?? ?? 00")  // in FUN_14027da50
SIG(kSigProvinceIndexRead_140aafb79, "44 0F B7 44 48 FE EB ?? 45 33 C0 44 3B C6 0F 85 ?? ?? ?? ?? 41 8D 42 FF 45 8D 43 FE")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafbb8, "0F B7 54 48 FE EB ?? 33 D2 3B D6 0F 85 ?? ?? ?? ??")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafbfd, "44 0F B7 44 48 FE EB ?? 45 33 C0 44 3B C6 0F 85 ?? ?? ?? ?? 41 8D 42 FF 45 85 C9")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafc3c, "0F B7 14 48 EB ?? 33 D2 3B D6 0F 85 ?? ?? ?? ??")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafc7f, "44 0F B7 04 48 EB ?? 45 33 C0 44 3B C6")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafcbd, "0F B7 54 48 02 EB ?? 33 D2 3B D6 75 ??")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafcf6, "44 0F B7 44 48 02 EB ?? 45 33 C0 44 3B C6")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140aafd2d, "0F B7 54 48 02 EB ?? 33 D2 3B D6 74 ??")  // in FUN_140aaf960
SIG(kSigProvinceIndexRead_140ab115a, "0F B7 04 48 89 44 24 68 85 C0 0F 84 ?? ?? ?? ??")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab11a7, "44 0F B7 14 48 EB ?? 44 8B D3 8D 4E 01")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab11dd, "44 0F B7 0C 48 44 89 4C 24 60 EB ??")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab121f, "44 0F B7 04 48 45 8B F8 EB ?? 44 8B C3")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab124b, "0F B7 14 48 8B CA EB ?? 8B D3 48 8B CB")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab14ae, "44 0F B7 04 48 45 85 C0 0F 84 ?? ?? ?? ??")  // in FUN_140ab10a0
SIG(kSigProvinceIndexRead_140ab2bda, "41 0F B7 34 04 89 74 24 30 3B D6 0F 84 ?? ?? ?? ??")  // in FUN_140ab2a20
SIG(kSigProvinceIndexRead_140ba90c5, "0F B7 34 48 EB ?? 33 F6 8B C6 48 8B B4 24 C8 00 00 00")  // in FUN_140ba9050
SIG(kSigProvinceIndexRead_140ba927c, "0F B7 34 48 44 0F 28 4C 24 70 8B C6")  // in FUN_140ba9050
SIG(kSigProvinceIndexRead_140ba9791, "0F B7 1C 48 EB ?? 41 8B DC 85 DB 74 ??")  // in FUN_140ba9360
SIG(kSigProvinceIndexRead_140bab610, "0F B7 1C 48 EB ?? 33 DB EB ?? BB FF FF FF FF")  // in FUN_140bab5b0
SIG(kSigProvinceIndexRead_140bb05e0, "0F B7 3C 48 EB ?? 41 8B FD EB ?? BF FF FF FF FF")  // in FUN_140bb03c0
SIG(kSigProvinceIndexRead_140e3c18e, "0F B7 3C 48 EB ?? 8B FB 41 3B F8 75 ??")  // in FUN_140e3b980
// 1.20.2.1 (0x140e97484) reads into edx and stores it after a jump back (mov [r14+0x64], edx): an alternative.
SIG(kSigProvinceIndexRead_140e957a2, "0F B7 0C 48 89 4D 64 EB ?? | 0F B7 14 48 E9 ?? ?? ?? ?? 33 FF")  // in FUN_140e94e40
SIG(kSigProvinceIndexRead_140f177df, "0F B7 04 48 EB ?? 33 C0 48 83 C4 78")  // in FUN_140f174f0
SIG(kSigProvinceIndexRead_140f9b972, "44 0F B7 24 48 41 8B CC EB ?? 45 33 E4")  // in FUN_140f9b850
SIG(kSigProvinceIndexRead_140fda1bf, "0F B7 0C 48 EB ?? 33 C9 49 8B 82 68 02 00 00")  // in FUN_140fd9c50
SIG(kSigProvinceIndexRead_1410025be, "0F B7 14 48 EB ?? 33 D2 41 3B D0 0F 84 ?? ?? ?? ??")  // in FUN_141002280
SIG(kSigProvinceIndexRead_14103a871, "0F B7 34 48 89 B4 24 80 00 00 00 EB ??")  // in FUN_14103a6a0
SIG(kSigProvinceIndexRead_1412e3799, "44 0F B7 04 48 EB ?? 45 33 C0 48 8B 45 A0")  // in FUN_1412e30f0
SIG(kSigProvinceIndexRead_1412e3832, "44 0F B7 0C 48 EB ?? 45 33 C9 41 2B DA")  // in FUN_1412e30f0
SIG(kSigProvinceIndexRead_1412e3860, "44 0F B7 04 48 33 FF EB ?? 33 FF 44 8B C7")  // in FUN_1412e30f0
SIG(kSigProvinceIndexRead_1412e3c42, "0F B7 3C 48 85 FF 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 75 ?? 48 83 3D ?? ?? ?? ?? 00 75 ?? C6 44 24 3B 00")  // in FUN_1412e30f0
SIG(kSigProvinceIndexRead_1412ebefe, "0F B7 14 48 EB ?? 33 D2 41 3B D5 0F 84 ?? ?? ?? ??")  // in FUN_1412ea670
SIG(kSigProvinceIndexRead_1412ec051, "0F B7 14 48 85 D2 74 ?? 41 3B D5 75 ?? 48 8B 4D C8")  // in FUN_1412ea670
SIG(kSigProvinceIndexRead_1412ec119, "0F B7 14 48 85 D2 74 ?? 41 3B D5 75 ?? 48 8B 45 C8")  // in FUN_1412ea670
SIG(kSigProvinceIndexRead_1414a8982, "0F B7 04 48 EB ?? 33 C0 49 8B 04 C3")  // in FUN_1414a8040
SIG(kSigProvinceIndexRead_1414a8ba7, "0F B7 14 48 EB ?? 33 C0 8B D0 48 8B 45 98")  // in FUN_1414a8040
SIG(kSigProvinceIndexRead_1415e98fd, "0F B7 14 48 EB ?? 33 D2 3B 95 A4 00 00 00")  // in FUN_1415e96c0
SIG(kSigProvinceIndexRead_1415ea79a, "0F B7 14 48 83 FA 01 72 ?? 41 3B 90 74 02 00 00")  // in FUN_1415ea650
SIG(kSigProvinceIndexRead_1415ea839, "44 0F B7 0C 48 41 83 F9 01 72 ?? 45 3B 88 74 02 00 00")  // in FUN_1415ea650
SIG(kSigProvinceIndexRead_14163818a, "44 0F B7 1C 48 EB ?? 45 33 DB 44 8B 42 30")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416381b4, "44 0F B7 24 48 EB ?? 45 33 E4 45 8B C8")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416381db, "44 0F B7 54 48 02 8D 6B FF 45 8B FA")  // in FUN_141638070
SIG(kSigProvinceIndexRead_141638218, "44 0F B7 0C 48 8D 73 01 8B C6 EB ??")  // in FUN_141638070
SIG(kSigProvinceIndexRead_141638245, "0F B7 14 48 EB ?? 33 D2 48 8B 84 24 C0 10 00 00")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416382cc, "44 0F B7 4C 48 02 45 8B F9 EB ?? 45 33 FF")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416382fe, "44 0F B7 1C 48 8B 42 30 EB ?? 45 33 DB")  // in FUN_141638070
SIG(kSigProvinceIndexRead_141638329, "0F B7 14 48 EB ?? 33 D2 48 89 7C 24 38")  // in FUN_141638070
SIG(kSigProvinceIndexRead_141638399, "44 0F B7 14 48 EB ?? 45 33 D2 45 85 ED")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416383c6, "44 0F B7 0C 48 EB ?? 45 33 C9 45 85 ED")  // in FUN_141638070
SIG(kSigProvinceIndexRead_1416383f1, "0F B7 14 48 EB ?? 33 D2 48 8B AC 24 C0 10 00 00")  // in FUN_141638070
SIG(kSigProvinceIndexRead_14163a64d, "0F B7 0C 48 EB ?? 49 8B CC 49 8B 45 18")  // in FUN_14163a600
SIG(kSigProvinceIndexRead_14163a740, "0F B7 1C 48 EB ?? 49 8B DC 49 8B 45 18 48 8B 1C D8 48 85 DB 0F 84 ?? ?? ?? ?? 44 8B 4B 58 41 FF C6 41 8B C1 45 0F B6 C1 C1 F8 08 0F B6 D0 41 8B C1 C1 F8 10 41 C1 E9 18 0F B6 C8 66 41 0F 6E C8 66 0F 6E D2 66 41 0F 6E D9 66 0F 6E C1 66 0F 62 D8 66 0F 62 D1 66 0F 6C DA 66 0F FE E3 44 38 63 57 74 ?? F3 41 0F 10 42 0C F3 0F 58 C5 F3 41 0F 11 42 0C 0F B6 43 54 41 00 42 10 0F B6 43 55 41 00 42 11 F3 0F 10 43 50 F3 41 0F 58 42 08 F3 41 0F 11 42 08 0F B7 43 4C 66 85 C0 78 ?? 66 03 F0 FF C7 41 0F BF 4B 02")  // in FUN_14163a600
SIG(kSigProvinceIndexRead_14163a81f, "0F B7 1C 48 EB ?? 49 8B DC 49 8B 45 18 48 8B 1C D8 48 85 DB 0F 84 ?? ?? ?? ?? 44 8B 4B 58 41 FF C6 41 8B C1 45 0F B6 C1 C1 F8 08 0F B6 D0 41 8B C1 C1 F8 10 41 C1 E9 18 0F B6 C8 66 41 0F 6E C8 66 0F 6E D2 66 41 0F 6E D9 66 0F 6E C1 66 0F 62 D8 66 0F 62 D1 66 0F 6C DA 66 0F FE E3 44 38 63 57 74 ?? F3 41 0F 10 42 0C F3 0F 58 C5 F3 41 0F 11 42 0C 0F B6 43 54 41 00 42 10 0F B6 43 55 41 00 42 11 F3 0F 10 43 50 F3 41 0F 58 42 08 F3 41 0F 11 42 08 0F B7 43 4C 66 85 C0 78 ?? 66 03 F0 FF C7 41 0F BF 4B 06")  // in FUN_14163a600
SIG(kSigProvinceIndexRead_14163a8ff, "0F B7 1C 48 EB ?? 49 8B DC 49 8B 45 18 48 8B 1C D8 48 85 DB 0F 84 ?? ?? ?? ?? 44 8B 4B 58 41 FF C6 41 8B C1 45 0F B6 C1 C1 F8 08 0F B6 D0 41 8B C1 C1 F8 10 41 C1 E9 18 0F B6 C8 66 41 0F 6E C8 66 0F 6E D2 66 41 0F 6E D9 66 0F 6E C1 66 0F 62 D8 66 0F 62 D1 66 0F 6C DA 66 0F FE E3 44 38 63 57 74 ?? F3 41 0F 10 42 0C F3 0F 58 C5 F3 41 0F 11 42 0C 0F B6 43 54 41 00 42 10 0F B6 43 55 41 00 42 11 F3 0F 10 43 50 F3 41 0F 58 42 08 F3 41 0F 11 42 08 0F B7 43 4C 66 85 C0 78 ?? 66 03 F0 FF C7 41 0F BF 4B 0A")  // in FUN_14163a600
SIG(kSigProvinceIndexRead_14163a9df, "0F B7 1C 48 EB ?? 49 8B DC 49 8B 45 18 48 8B 1C D8 48 85 DB 0F 84 ?? ?? ?? ?? 44 8B 4B 58 41 FF C6 41 8B C1 45 0F B6 C1 C1 F8 08 0F B6 D0 41 8B C1 C1 F8 10 41 C1 E9 18 0F B6 C8 66 41 0F 6E C8 66 0F 6E D2 66 41 0F 6E D9 66 0F 6E C1 66 0F 62 D8 66 0F 62 D1 66 0F 6C DA 66 0F FE E3 44 38 63 57 74 ?? F3 41 0F 10 42 0C F3 0F 58 C5 F3 41 0F 11 42 0C 0F B6 43 54 41 00 42 10 0F B6 43 55 41 00 42 11 F3 0F 10 43 50 F3 41 0F 58 42 08 F3 41 0F 11 42 08 0F B7 43 4C 66 85 C0 78 ?? 66 03 F0 FF C7 49 83 C3 10")  // in FUN_14163a600
SIG(kSigProvinceIndexRead_1416449ee, "0F B7 34 48 EB ?? 33 F6 80 3D ?? ?? ?? ?? 00")  // in FUN_141644950
SIG(kSigProvinceIndexRead_141645a26, "0F B7 3C 48 EB ?? 33 FF 80 3D ?? ?? ?? ?? 00")  // in FUN_1416459e0
SIG(kSigProvinceIndexRead_1416b56a8, "0F B7 04 48 8B C8 83 F8 01 72 ?? 41 3B 83 74 02 00 00")  // in FUN_1416b5540
SIG(kSigProvinceIndexRead_1416b591d, "41 0F B7 04 02 83 F8 01 72 ?? 41 3B 83 74 02 00 00")  // in FUN_1416b5800
SIG(kSigProvinceIndexRead_1416b5b97, "0F B7 04 50 8B D0 83 F8 01 72 ?? 41 3B 83 74 02 00 00")  // in FUN_1416b5a50
SIG(kSigProvinceIndexRead_1416b5dbd, "41 0F B7 04 03 83 F8 01 72 ?? 3B 83 74 02 00 00")  // in FUN_1416b5cc0
SIG(kSigProvinceIndexRead_1416ebe6f, "41 0F B7 0C 44 41 3B CD 75 ?? 66 48 0F 6E C7")  // in FUN_1416ebbb0
SIG(kSigProvinceIndexRead_1416ef20a, "0F B7 0C 48 EB ?? 33 C9 48 8B 87 68 02 00 00 48 8B 0C C8 48 85 C9 74 ?? F6 81 D2 00 00 00 01 75 ?? 45 84 DB 74 ?? 48 63 81 C4 00 00 00 8B 8C 24 F0 00 00 00 41 39 4C 85 00 74 ?? 41 FF CA")  // in FUN_1416ef130
SIG(kSigProvinceIndexRead_1416ef2aa, "0F B7 0C 48 EB ?? 33 C9 48 8B 87 68 02 00 00 48 8B 0C C8 48 85 C9 74 ?? F6 81 D2 00 00 00 01 75 ?? 45 84 DB 74 ?? 48 63 81 C4 00 00 00 8B 8C 24 F0 00 00 00 41 39 4C 85 00 74 ?? 41 FF C2")  // in FUN_1416ef130
SIG(kSigProvinceIndexRead_1416ef3ab, "0F B7 0C 48 EB ?? 33 C9 48 8B 0C CF")  // in FUN_1416ef130
SIG(kSigProvinceIndexRead_1416f67cb, "0F B7 04 48 EB ?? 41 8B C6 89 45 B0")  // in FUN_1416f6280
SIG(kSigProvinceIndexRead_1416f71dc, "0F B7 14 48 85 D2 75 ?? 48 8B 45 B0")  // in FUN_1416f6280
SIG(kSigProvinceIndexRead_141714b63, "0F B7 14 48 EB ?? 41 8B D7 3B 57 08")  // in FUN_141714900
SIG(kSigProvinceIndexRead_141715102, "0F B7 3C 48 EB ?? 41 8B FE 8B D7 49 8B CF")  // in FUN_141714cf0
SIG(kSigProvinceIndexRead_14171530a, "44 0F B7 34 48 44 89 76 30 33 D2 44 89 76 34")  // in FUN_141714cf0
SIG(kSigProvinceIndexRead_141715607, "0F B7 1C 48 EB ?? 33 DB 85 DB 7E ?? 3B 9E BC 02 00 00 7D ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 80 00 00 00 48 8B C8 8B D3 E8 ?? ?? ?? ?? 48 8B D7 48 8B C8 E8 ?? ?? ?? ?? 48 FF C5")  // in FUN_141715390
SIG(kSigProvinceIndexRead_1417158d0, "0F B7 1C 48 EB ?? 33 DB 85 DB 7E ?? 3B 9E BC 02 00 00 7D ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 80 00 00 00 48 8B C8 8B D3 E8 ?? ?? ?? ?? 48 8B D7 48 8B C8 E8 ?? ?? ?? ?? 48 8B 5C 24 58")  // in FUN_141715690
SIG(kSigProvinceIndexRead_141715a91, "0F B7 3C 48 3B BB C4 00 00 00 0F 84 ?? ?? ?? ??")  // in FUN_1417159e0
SIG(kSigProvinceIndexRead_14171606d, "0F B7 3C 48 85 FF 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 75 ?? 48 83 3D ?? ?? ?? ?? 00 75 ?? C6 44 24 30 00")  // in FUN_141715bd0
SIG(kSigProvinceIndexRead_1417163f0, "0F B7 2C 48 85 ED 0F 84 ?? ?? ?? ??")  // in FUN_141716370
SIG(kSigProvinceIndexRead_1417168f9, "0F B7 04 48 48 83 C4 30 5B C3 33 C0")  // in FUN_1417167a0
SIG(kSigProvinceIndexRead_141717766, "0F B7 3C 48 4C 8B 7C 24 70 49 8B 47 08")  // in FUN_141716d60
SIG(kSigProvinceIndexRead_141718c8d, "44 0F B7 24 48 EB ?? 44 8B E3 38 1D ?? ?? ?? ??")  // in FUN_141718c10
SIG(kSigProvinceIndexRead_141719b65, "0F B7 1C 48 EB ?? 33 DB 8B D3 48 8B 8D A0 03 00 00")  // in FUN_141719a20
SIG(kSigProvinceIndexRead_14171bc74, "0F B7 3C 48 85 FF 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 48 8D 05 ?? ?? ?? ??")  // in FUN_14171bc00
SIG(kSigProvinceIndexRead_14171c5a1, "0F B7 34 48 EB ?? 41 8B F1 45 84 FF")  // in FUN_14171c000
SIG(kSigProvinceIndexRead_141bb63af, "44 0F B7 24 48 48 8B 45 90 33 C9 EB ??")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb6460, "44 0F B7 0C 48 EB ?? 33 C0 44 8B C8 48 8B 45 90 48 8B 80 68 02 00 00 4E 39 24 C8 75 ?? 66 89 14 9E")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb64f0, "44 0F B7 0C 48 EB ?? 33 C0 44 8B C8 48 8B 45 90 48 8B 80 68 02 00 00 4E 39 24 C8 75 ?? 8B CB 66 89 14 8E")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb656d, "44 0F B7 0C 48 EB ?? 33 C0 44 8B C8 48 8B 45 90 48 8B 80 68 02 00 00 4E 39 24 C8 75 ?? 8B CB 8D 42 FF")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb65eb, "0F B7 0C 48 EB ?? 33 C0 8B C8 48 8B 45 90")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb6e42, "0F B7 14 48 89 54 24 74 48 8B 93 30 08 00 00")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb6e6f, "0F B7 0C 48 33 D2 EB ?? 33 D2 8B CA")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bb6fb5, "0F B7 3C 48 0F B7 44 24 3A 66 41 3B 04 4A")  // in FUN_141bb61b0
SIG(kSigProvinceIndexRead_141bbbca6, "0F B7 14 48 66 85 D2 0F 84 ?? ?? ?? ??")  // in FUN_141bba720
// The per-thread scratch buffer's size (NOTES.md V8): the game's startup (FUN_140128470 on 1.20.1) sets it with
// `mov ecx, 0x400000; call FUN_14256cf30` before any thread allocates one; the imm32 is at +1. The
// buildings loader (FUN_141716d60) takes (provinces + states) x building types bytes from it.
SIG(kSigScratchBufferSize, "B9 00 00 40 00 E8 ?? ?? ?? ?? 48 8B D3 41 8B CC E8")
// The buildings loader's two scratch allocations (FUN_141716d60 on 1.20.1: states x types, then provinces
// x types): the second call (+40) leads to the scratch allocator (FUN_140690e70; the game has an identical
// copy of it, so it is found through this call). Its `cmp ecx, [cap]` (+58, rel32 at +2, 6 bytes) gives the
// buffer size in use. province_limit watches it to warn before the buffer runs out (NOTES.md V9).
SIG(kSigBuildingsScratchAlloc, "41 8B 85 D4 02 00 00 89 45 ?? 8B D8 41 0F AF DF 48 8D 4D ?? E8 ?? ?? ?? ?? 90 44 8B C3 48 8D 95 ?? ?? ?? ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 45 8B AD BC 02 00 00")
static const size_t kSigBuildingsScratchAllocCall = 40;
CODE(kCodeScratchAlloc, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 20 57 48 83 EC 30 48 8B 31 48 8B DA 49 63 E8 8D 7D 07 83 E7 F8 80 3D ?? ?? ?? ?? 00 74 ?? 80 3D ?? ?? ?? ?? 00 75 ?? 8B 4E 08 03 CF 3B 0D ?? ?? ?? ?? 7E")
static const size_t kCodeScratchAllocCap = 58;
// The border code (NOTES.md V8): each change of tools/province_limit_borders.txt, generated by
// tools/code_sites.py; the pattern starts at the change (province_limit_borders.inc gives its length).
SIG(kSigBorderLabel_141bb6292, "44 8B C0 41 8B D4 48 8D 8D 48 01 00 00")  // in FUN_141bb61b0: mov r8d,eax; mov edx,r12d -> lea edx,[r12+r12] (2n uint16; growth flag left as is, either way >= 2n)
SIG(kSigBorderLabel_141bb62bb, "48 8D 3C 41 85 D2 7E ?? 4C 63 C2 4D 03 C0")  // in FUN_141bb61b0: lea rdi,[rcx+rax*2] -> *4 (the clear's start)
SIG(kSigBorderLabel_141bb62c3, "4C 63 C2 4D 03 C0 33 D2 48 8B CF E8 ?? ?? ?? ?? 8B 7C 24 68")  // in FUN_141bb61b0: movsxd r8,edx; add r8,r8 -> imul r8d,edx,4 (the clear's size)
SIG(kSigBorderLabel_141bb62f4, "45 0F B7 FD 44 89 7C 24 6C E8 ?? ?? ?? ??")  // in FUN_141bb61b0: movzx r15d,r13w -> mov r15d,r13d
SIG(kSigBorderLabel_141bb637a, "66 41 83 3C 7A 00 0F 85 ?? ?? ?? ??")  // in FUN_141bb61b0: cmp word [r10+rdi*2],0
SIG(kSigBorderLabel_141bb63e9, "66 41 FF C7 83 C3 01 66 45 89 3C 7A")  // in FUN_141bb61b0: inc r15w -> inc r15d
SIG(kSigBorderLabel_141bb63f0, "66 45 89 3C 7A 44 8B E9 0F 84 ?? ?? ?? ??")  // in FUN_141bb61b0: mov word [r10+rdi*2],r15w
SIG(kSigBorderLabel_141bb642f, "66 42 83 3C 58 00 75 ?? 48 8B 45 90")  // in FUN_141bb61b0: cmp word [rax+r11*2],0
SIG(kSigBorderLabel_141bb6491, "66 47 89 3C 5E 44 8B 5C 24 30 EB ??")  // in FUN_141bb61b0: mov word [r14+r11*2],r15w
SIG(kSigBorderLabel_141bb64c3, "66 43 83 3C 5E 00 75 ?? 48 8B 45 90")  // in FUN_141bb61b0: cmp word [r14+r11*2],0
SIG(kSigBorderLabel_141bb651e, "66 47 89 3C 5E 44 8B 5C 24 30 66 85 D2")  // in FUN_141bb61b0: mov word [r14+r11*2],r15w
SIG(kSigBorderLabel_141bb653a, "66 43 83 7C 56 FE 00 75 ?? 83 E9 01")  // in FUN_141bb61b0: cmp word [r14+r10*2-2],0
SIG(kSigBorderLabel_141bb659b, "66 47 89 7C 56 FE 41 8D 43 FF 3B D0")  // in FUN_141bb61b0: mov word [r14+r10*2-2],r15w
SIG(kSigBorderLabel_141bb65b4, "66 43 83 7C 5E 02 00 75 ?? 8D 42 01")  // in FUN_141bb61b0: cmp word [r14+r11*2+2],0
SIG(kSigBorderLabel_141bb6617, "66 47 89 7C 5E 02 44 8B 5C 24 30 85 DB")  // in FUN_141bb61b0: mov word [r14+r11*2+2],r15w
SIG(kSigBorderLabel_141bb68f7, "45 0F B7 04 7C 66 85 F6 74 ?? 41 8B C1")  // in FUN_141bb61b0: movzx r8d,word [r12+rdi*2]
SIG(kSigBorderLabel_141bb690b, "66 45 39 04 44 74 ?? 41 C6 04 BF 01")  // in FUN_141bb61b0: cmp word [r12+rax*2],r8w
SIG(kSigBorderLabel_141bb6923, "66 45 39 04 4C 74 ?? 41 C6 44 BF 02 01")  // in FUN_141bb61b0: cmp word [r12+rcx*2],r8w
SIG(kSigBorderLabel_141bb693d, "66 45 39 44 4C FE 74 ?? 41 C6 44 BF 03 01")  // in FUN_141bb61b0: cmp word [r12+rcx*2-2],r8w
SIG(kSigBorderLabel_141bb6957, "66 45 39 44 4C 02 74 ?? 41 C6 44 BF 01 01")  // in FUN_141bb61b0: cmp word [r12+rcx*2+2],r8w
SIG(kSigBorderLabel_141bb69c0, "66 41 FF C7 41 0F B7 CF BF 01 00 00 00")  // in FUN_141bb61b0: inc r15w -> inc r15d
SIG(kSigBorderLabel_141bb69c4, "41 0F B7 CF BF 01 00 00 00 8B D7 E8 ?? ?? ?? ??")  // in FUN_141bb61b0: movzx ecx,r15w -> mov ecx,r15d
SIG(kSigBorderLabel_141bb6dea, "45 0F B7 1C 4A 66 44 89 5C 24 3A 48 8B 45 50")  // in FUN_141bb61b0: movzx r11d,word [r10+rcx*2]
SIG(kSigBorderLabel_141bb6def, "66 44 89 5C 24 3A 48 8B 45 50 0F B6 7C 88 02")  // in FUN_141bb61b0: mov word [rsp+0x3a],r11w
SIG(kSigBorderLabel_141bb6f4c, "0F B7 54 24 3A 66 41 3B 14 42 74 ??")  // in FUN_141bb61b0: movzx edx,word [rsp+0x3a]
SIG(kSigBorderLabel_141bb6f51, "66 41 3B 14 42 74 ?? 48 FF C7 48 89 7D F8")  // in FUN_141bb61b0: cmp dx,word [r10+rax*2]
SIG(kSigBorderLabel_141bb6fb9, "0F B7 44 24 3A 66 41 3B 04 4A 0F 82 ?? ?? ?? ??")  // in FUN_141bb61b0: movzx eax,word [rsp+0x3a]
SIG(kSigBorderLabel_141bb6fbe, "66 41 3B 04 4A 0F 82 ?? ?? ?? ?? 3B 7D 9C")  // in FUN_141bb61b0: cmp ax,word [r10+rcx*2] (then jc: unsigned either way)
SIG(kSigBorderLabel_141bb75e4, "41 0F B7 0C 47 66 43 39 0C 4F 75 ??")  // in FUN_141bb61b0: movzx ecx,word [r15+rax*2]
SIG(kSigBorderLabel_141bb75e9, "66 43 39 0C 4F 75 ?? 44 89 5C 95 60")  // in FUN_141bb61b0: cmp word [r15+r9*2],cx
SIG(kSigBorderSlot_141bb6d47, "BA 02 00 00 00 E8 ?? ?? ?? ?? 48 8B F8 48 89 45 88")  // in FUN_141bb61b0: mov edx,2 -> 4: element size of the slot array
SIG(kSigBorderSlot_141bb6d91, "66 89 74 24 7C 66 66 0F 1F 84 00 00 00 00 00")  // in FUN_141bb61b0: mov word [rsp+0x7c],si
SIG(kSigBorderSlot_141bb71f8, "66 89 74 24 7C 44 8B 74 24 68 41 FF CE")  // in FUN_141bb61b0: mov word [rsp+0x7c],si
SIG(kSigBorderSlot_141bb7a82, "66 89 74 24 7C 8B 4D A0 48 8B 7D 88")  // in FUN_141bb61b0: mov word [rsp+0x7c],si
SIG(kSigBorderSlot_141bb76a0, "0F B7 7C 24 7C 66 FF CF 48 8B 4D 88")  // in FUN_141bb61b0: movzx edi,word [rsp+0x7c]
SIG(kSigBorderSlot_141bb76a5, "66 FF CF 48 8B 4D 88 48 8D 0C 41 0F B7 01")  // in FUN_141bb61b0: dec di -> dec edi
SIG(kSigBorderSlot_141bb76ac, "48 8D 0C 41 0F B7 01 66 3B C7 74 ??")  // in FUN_141bb61b0: lea rcx,[rcx+rax*2] -> *4
SIG(kSigBorderSlot_141bb76b0, "0F B7 01 66 3B C7 74 ?? 66 85 C0 74 ??")  // in FUN_141bb61b0: movzx eax,word [rcx]
SIG(kSigBorderSlot_141bb76b3, "66 3B C7 74 ?? 66 85 C0 74 ?? 48 FF C2")  // in FUN_141bb61b0: cmp ax,di
SIG(kSigBorderSlot_141bb76b8, "66 85 C0 74 ?? 48 FF C2 48 83 C1 02")  // in FUN_141bb61b0: test ax,ax
SIG(kSigBorderSlot_141bb76c0, "48 83 C1 02 48 83 FA 04 7C ?? EB ??")  // in FUN_141bb61b0: add rcx,2 -> 4
SIG(kSigBorderSlot_141bb76cc, "66 89 39 44 89 45 A0 44 89 4D A4 49 8B D6")  // in FUN_141bb61b0: mov word [rcx],di
SIG(kSigBorderSlot_141bb7aa3, "48 8D 0C 47 0F B7 01 3B C6 74 ?? 48 FF C2")  // in FUN_141bb61b0: lea rcx,[rdi+rax*2] -> *4
SIG(kSigBorderSlot_141bb7aa7, "0F B7 01 3B C6 74 ?? 48 FF C2 48 83 C1 02")  // in FUN_141bb61b0: movzx eax,word [rcx]
SIG(kSigBorderSlot_141bb7ab1, "48 83 C1 02 48 83 FA 04 7C ?? 44 8B 64 24 30")  // in FUN_141bb61b0: add rcx,2 -> 4
SIG(kSigBorderSlot_141bb7acd, "66 44 89 21 44 8B 64 24 30 44 8B 7D 98")  // in FUN_141bb61b0: mov word [rcx],r12w
SIG(kSigBorderRecord_141bb8163, "41 0F B7 7E 0C 66 41 89 7F 0E 49 63 46 0C")  // in FUN_141bb61b0: movzx edi,word [r14+0xc] (the record count, an int)
SIG(kSigBorderRecord_141bb82fa, "66 39 7C 48 FE 0F 84 ?? ?? ?? ?? 49 63 44 24 0C")  // in FUN_141bb61b0: cmp word [rax+rcx*2-2],di (the cell's last record)
SIG(kSigBorderRecord_141bb833f, "48 03 D2 41 B8 02 00 00 00 FF 50 08 4C 8B F0 49 63 4C 24 0C")  // in FUN_141bb61b0: add rdx,rdx -> shl edx,2 (the grown list's bytes)
SIG(kSigBorderRecord_141bb8342, "41 B8 02 00 00 00 FF 50 08 4C 8B F0 49 63 4C 24 0C")  // in FUN_141bb61b0: mov r8d,2 -> 4 (its alignment)
SIG(kSigBorderRecord_141bb8353, "66 89 3C 48 4D 63 44 24 0C 4D 03 C0")  // in FUN_141bb61b0: mov word [rax+rcx*2],di
SIG(kSigBorderRecord_141bb8357, "4D 63 44 24 0C 4D 03 C0 49 8B 14 24")  // in FUN_141bb61b0: movsxd r8,[r12+0xc]; add r8,r8 -> imul r8d,[r12+0xc],4 (bytes copied)
SIG(kSigBorderRecord_141bb83af, "66 89 3C 48 41 FF 44 24 0C 48 8B 54 24 50")  // in FUN_141bb61b0: mov word [rax+rcx*2],di
SIG(kSigBorderRecord_141312e79, "46 0F B7 0C 40 48 8B 05 ?? ?? ?? ??")  // in FUN_141312930: movzx r9d,word [rax+r8*2] (the renderer's cell read)
SIG(kSigBorderRecord_141313a74, "88 4C 24 53 F3 0F 11 44 24 54 0F B6 C3")  // in FUN_141312930: mov [rsp+0x53],cl; movss [rsp+0x54],xmm0: the draw entry's mask byte
SIG(kSigBorderRecord_14130cb63, "44 0F B7 3C D8 4B 8D 3C BF 48 8B B5 B8 49 00 00")  // in FUN_14130c900: movzx r15d,word [rax+rbx*8]: the draw entry's record
SIG(kSigBorderProvince_141bb8134, "66 89 4D 38 66 89 55 3A 44 89 45 40")  // in FUN_141bb61b0: mov word [rbp+0x38],cx -> dword: province A at +0
SIG(kSigBorderProvince_141bb8138, "66 89 55 3A 44 89 45 40 41 0F B7 4F 04")  // in FUN_141bb61b0: mov word [rbp+0x3a],dx -> dword: province B at +4
SIG(kSigBorderProvince_141bb8148, "66 89 4D 3C C7 45 44 00 00 00 00 41 0F B6 47 0D")  // in FUN_141bb61b0: vertices x2: +4 -> +0xc
SIG(kSigBorderProvince_141bb814c, "C7 45 44 00 00 00 00 41 0F B6 47 0D")  // in FUN_141bb61b0: mov dword [rbp+0x44],0 -> nop (+0xc holds the counts now)
SIG(kSigBorderProvince_141bb815f, "66 89 4D 3E 41 0F B7 7E 0C 66 41 89 7F 0E")  // in FUN_141bb61b0: vertices x2 - 2: +6 -> +0xe
SIG(kSigBorderProvince_14130c240, "0F B7 4C 03 06 66 D1 E9 66 44 3B E9")  // in FUN_14130bf10: movzx ecx,word [rbx+rax+6]
SIG(kSigBorderProvince_14130cc60, "0F B7 44 BE 06 44 0F B7 44 BE 04 8D 14 40")  // in FUN_14130c900: movzx eax,word [rsi+rdi*4+6]
SIG(kSigBorderProvince_14130cc65, "44 0F B7 44 BE 04 8D 14 40 49 8B CE")  // in FUN_14130c900: movzx r8d,word [rsi+rdi*4+4]
SIG(kSigBorderProvince_141312e96, "66 44 39 24 81 74 ?? 66 44 39 64 81 02")  // in FUN_141312930: cmp word [rcx+rax*4],r12w (r12 = 0)
SIG(kSigBorderProvince_141312e9d, "66 44 39 64 81 02 74 ?? 48 8B 05 ?? ?? ?? ??")  // in FUN_141312930: cmp word [rcx+rax*4+2],r12w
SIG(kSigBorderProvince_14131350f, "42 0F B7 04 A7 4C 8B 34 C1 4C 89 75 90")  // in FUN_141312930: movzx eax,word [rdi+r12*4]
SIG(kSigBorderProvince_14131351c, "42 0F B7 44 A7 02 48 8B 34 C1 48 89 75 88")  // in FUN_141312930: movzx eax,word [rdi+r12*4+2]
SIG(kSigBorderProvince_1413135e2, "46 0F B7 5C A7 02 42 0F B7 34 A7 48 8B 85 90 00 00 00")  // in FUN_141312930: movzx r11d,word [rdi+r12*4+2]
SIG(kSigBorderProvince_1413135e8, "42 0F B7 34 A7 48 8B 85 90 00 00 00")  // in FUN_141312930: movzx esi,word [rdi+r12*4]
SIG(kSigBorderProvince_141313847, "43 0F B7 7C A3 02 47 0F B7 1C A3 33 F6")  // in FUN_141312930: movzx edi,word [r11+r12*4+2]
SIG(kSigBorderProvince_14131384d, "47 0F B7 1C A3 33 F6 44 8B D6 44 8B 65 A0")  // in FUN_141312930: movzx r11d,word [r11+r12*4]
SIG(kSigBorderProvince_141313360, "0F B7 73 04 4B 63 44 2C 0C 43 8B 4C 2C 08")  // in FUN_141312930: movzx esi,word [rbx+4] (the set's int key)
SIG(kSigBorderProvince_14131339b, "48 03 D2 41 B8 02 00 00 00 FF 50 08 4C 8B F0 4B 63 4C 2C 0C")  // in FUN_141312930: add rdx,rdx -> shl edx,2 (the grown list's bytes)
SIG(kSigBorderProvince_14131339e, "41 B8 02 00 00 00 FF 50 08 4C 8B F0 4B 63 4C 2C 0C")  // in FUN_141312930: mov r8d,2 -> 4 (its alignment)
SIG(kSigBorderProvince_1413133af, "66 89 34 48 4F 63 44 2C 0C 4D 03 C0")  // in FUN_141312930: mov word [rax+rcx*2],si
SIG(kSigBorderProvince_1413133b3, "4F 63 44 2C 0C 4D 03 C0 4B 8B 14 2C")  // in FUN_141312930: movsxd r8,[r12+r13+0xc]; add r8,r8 -> imul r8d,[r12+r13+0xc],4 (bytes copied)
SIG(kSigBorderProvince_141313402, "66 89 34 48 43 FF 44 2C 0C 80 3D ?? ?? ?? ?? 00")  // in FUN_141312930: mov word [rax+rcx*2],si
SIG(kSigBorderProvince_141313930, "66 39 38 74 ?? FF C2 48 FF C1 48 83 C0 02")  // in FUN_141312930: cmp word [rax],di
SIG(kSigBorderProvince_14131393a, "48 83 C0 02 49 3B C9 7C ?? 8B D6 48 8B C6")  // in FUN_141312930: add rax,2 -> 4
SIG(kSigBorderProvince_141313960, "66 44 39 19 74 ?? FF C2 48 FF C0 48 83 C1 02")  // in FUN_141312930: cmp word [rcx],r11w
SIG(kSigBorderProvince_14131396b, "48 83 C1 02 49 3B C1 7C ?? BA FF FF FF FF")  // in FUN_141312930: add rcx,2 -> 4
SIG(kSigBorderProvince_1413125e5, "43 0F B7 04 81 3B C5 7C ?? 43 0F B7 44 81 02")  // in FUN_1413123e0: movzx eax,word [r9+r8*4]
SIG(kSigBorderProvince_1413125ee, "43 0F B7 44 81 02 3B C5 7D ?? 43 0F B7 44 81 02")  // in FUN_1413123e0: movzx eax,word [r9+r8*4+2]
SIG(kSigBorderProvince_1413125f8, "43 0F B7 44 81 02 33 D2 8B CA EB ??")  // in FUN_1413123e0: movzx eax,word [r9+r8*4+2]
SIG(kSigBorderProvince_141312610, "43 0F B7 44 81 02 3B C5 7D ?? 0F B7 D0")  // in FUN_1413123e0: movzx eax,word [r9+r8*4+2]
SIG(kSigBorderProvince_14131261a, "0F B7 D0 49 8B 06 48 8B 14 D0 47 0F B6 44 81 12")  // in FUN_1413123e0: movzx edx,ax -> mov edx,eax
SIG(kSigBorderProvince_14131288e, "43 0F B7 04 07 4B 8D 14 07 3B C5 7C ??")  // in FUN_141312640: movzx eax,word [r15+r8]
SIG(kSigBorderProvince_14131289b, "0F B7 42 02 3B C5 7D ?? 33 C9 EB ??")  // in FUN_141312640: movzx eax,word [rdx+2]
SIG(kSigBorderProvince_1413128b2, "44 0F B7 4A 02 33 C0 44 3B CD 7D ??")  // in FUN_141312640: movzx r9d,word [rdx+2]
SIG(kSigBorderProvince_141a7037b, "42 0F B7 04 2A 66 85 C0 0F 84 ?? ?? ?? ??")  // in FUN_141a70230: movzx eax,word [rdx+r13]
SIG(kSigBorderProvince_141a70380, "66 85 C0 0F 84 ?? ?? ?? ?? 48 8D 2C 40 4D 8B 34 24 49 63 44 EE 0C 41 8B 4C EE 08 3B C1 0F 85 ?? ?? ?? ??")  // in FUN_141a70230: test ax,ax
SIG(kSigBorderProvince_141a70440, "42 0F B7 44 2A 02 66 85 C0 0F 84 ?? ?? ?? ??")  // in FUN_141a70230: movzx eax,word [rdx+r13+2]
SIG(kSigBorderProvince_141a70446, "66 85 C0 0F 84 ?? ?? ?? ?? 48 8D 2C 40 4D 8B 34 24 49 63 44 EE 0C 41 8B 4C EE 08 3B C1 75 ??")  // in FUN_141a70230: test ax,ax
// The supply code (NOTES.md V10): each change of tools/province_limit_supply.txt, generated by
// tools/code_sites.py; the pattern starts at the change (province_limit_supply.inc gives its length). A CODE
// line's pattern is not unique (the game has two copies of the flow search): it is checked at another change + a distance.
SIG(kSigSupplyLink_141aa3092, "8D 3C B5 07 00 00 00 83 E7 F8 80 3D ?? ?? ?? ?? 00 74 ?? 80 3D ?? ?? ?? ?? 00 75 ?? 8B 4B 08 03 CF 3B 0D ?? ?? ?? ?? 7E ?? C6 85 70 01 00 00 00")  // in FUN_141aa2eb0: LEA EDI,[0x7 + RSI*0x4] the path table's bytes: provinces x 8
SIG(kSigSupplyLink_141aa3120, "49 C1 E0 02 33 D2 E8 ?? ?? ?? ?? 49 63 B4 24 BC 02 00 00")  // in FUN_141aa2eb0: SHL R8,0x2 shl r8,2 -> 3 (the path table's clear)
SIG(kSigSupplyLink_141aa34f3, "0F B7 44 24 70 48 8B 74 24 50 84 1C 06")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] the popped province (visited test)
SIG(kSigSupplyLink_141aa3526, "66 41 83 7C 85 00 00 74 ?? C6 85 70 01 00 00 00")  // in FUN_141aa2eb0: CMP word ptr [R13 + RAX*0x4],0x0 (debug assert) rail parent set
SIG(kSigSupplyLink_141aa357a, "0F B7 4C 24 70 0F B7 44 24 72 66 41 89 44 8D 00")  // in FUN_141aa2eb0: MOVZX ECX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa357f, "0F B7 44 24 72 66 41 89 44 8D 00 EB ??")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x72] popped parent
SIG(kSigSupplyLink_141aa3584, "66 41 89 44 8D 00 EB ?? F6 C1 08 74 ??")  // in FUN_141aa2eb0: MOV word ptr [R13 + RCX*0x4],AX rail parent of the province
SIG(kSigSupplyLink_141aa35a3, "66 41 83 7C 85 02 00 74 ?? C6 85 70 01 00 00 00")  // in FUN_141aa2eb0: CMP word ptr [R13 + RAX*0x4 + 0x2],0x0 (debug assert) river parent set
SIG(kSigSupplyLink_141aa35f7, "0F B7 4C 24 70 0F B7 44 24 72 66 41 89 44 8D 02")  // in FUN_141aa2eb0: MOVZX ECX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa35fc, "0F B7 44 24 72 66 41 89 44 8D 02 0F B7 44 24 70")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x72] popped parent
SIG(kSigSupplyLink_141aa3601, "66 41 89 44 8D 02 0F B7 44 24 70 08 1C 30")  // in FUN_141aa2eb0: MOV word ptr [R13 + RCX*0x4 + 0x2],AX river parent of the province
SIG(kSigSupplyLink_141aa3607, "0F B7 44 24 70 08 1C 30 44 0F B7 44 24 70")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] popped province (visited)
SIG(kSigSupplyLink_141aa360f, "44 0F B7 44 24 70 F6 44 24 79 01 0F 84 ?? ?? ?? ??")  // in FUN_141aa2eb0: MOVZX R8D,word ptr [RSP + 0x70] popped province (the record's key)
SIG(kSigSupplyLink_141aa37a7, "66 41 89 9F 90 00 00 00 0F B7 44 24 70")  // in FUN_141aa2eb0: MOV word ptr [R15 + 0x90],BX record from (slot +0x90 = record +0x80)
SIG(kSigSupplyLink_141aa37af, "0F B7 44 24 70 66 41 89 87 92 00 00 00")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa37b4, "66 41 89 87 92 00 00 00 48 8B 44 24 60")  // in FUN_141aa2eb0: MOV word ptr [R15 + 0x92],AX record to: +0x82 -> +0x84
SIG(kSigSupplyLink_141aa37cd, "41 88 87 96 00 00 00 48 8B 44 24 68")  // in FUN_141aa2eb0: MOV byte ptr [R15 + 0x96],AL record level: +0x86 -> +0x8a
SIG(kSigSupplyLink_141aa37ea, "41 88 87 98 00 00 00 0F B6 44 24 79")  // in FUN_141aa2eb0: MOV byte ptr [R15 + 0x98],AL record +0x88 -> +0x8c
SIG(kSigSupplyLink_141aa37fb, "41 88 87 99 00 00 00 0F B6 44 24 79")  // in FUN_141aa2eb0: MOV byte ptr [R15 + 0x99],AL record +0x89 -> +0x8d
SIG(kSigSupplyLink_141aa380b, "41 88 87 97 00 00 00 0F B7 44 24 74")  // in FUN_141aa2eb0: MOV byte ptr [R15 + 0x97],AL record +0x87 -> +0x8b
SIG(kSigSupplyLink_141aa3812, "0F B7 44 24 74 66 41 89 87 94 00 00 00")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x74] popped river
SIG(kSigSupplyLink_141aa3817, "66 41 89 87 94 00 00 00 0F B6 44 24 79")  // in FUN_141aa2eb0: MOV word ptr [R15 + 0x94],AX record river: +0x84 -> +0x88
SIG(kSigSupplyLink_141aa3830, "44 0F B7 64 24 70 45 85 E4 0F 84 ?? ?? ?? ??")  // in FUN_141aa2eb0: MOVZX R12D,word ptr [RSP + 0x70] popped province (path walk start)
SIG(kSigSupplyLink_141aa39c2, "43 0F B7 44 A5 02 EB ?? 43 0F B7 44 A5 00")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [R13 + R12*0x4 + 0x2] river parent (path walk)
SIG(kSigSupplyLink_141aa39ca, "43 0F B7 44 A5 00 44 0F B7 E0 45 85 E4")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [R13 + R12*0x4] rail parent (path walk)
SIG(kSigSupplyLink_141aa39d0, "44 0F B7 E0 45 85 E4 0F 85 ?? ?? ?? ??")  // in FUN_141aa2eb0: MOVZX R12D,AX movzx r12d,ax
SIG(kSigSupplyLink_141aa3a94, "44 0F B7 44 24 70 44 89 45 C8 C7 45 CC 02 00 00 00")  // in FUN_141aa2eb0: MOVZX R8D,word ptr [RSP + 0x70] popped province (node lookup)
SIG(kSigSupplyLink_141aa3cc3, "0F B7 4C 24 70 48 8B 46 08 48 8B 1C C8")  // in FUN_141aa2eb0: MOVZX ECX,word ptr [RSP + 0x70] popped province (its railways)
SIG(kSigSupplyLink_141aa3d53, "41 0F B7 C7 48 8B 4C 24 50 F6 04 08 02")  // in FUN_141aa2eb0: MOVZX EAX,R15W neighbour (visited test)
SIG(kSigSupplyLink_141aa3e69, "66 89 45 94 66 44 89 7D 90 0F B7 44 24 70")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6c],AX new entry river = -1
SIG(kSigSupplyLink_141aa3e6d, "66 44 89 7D 90 0F B7 44 24 70 66 89 45 92")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x70],R15W new entry province
SIG(kSigSupplyLink_141aa3e72, "0F B7 44 24 70 66 89 45 92 48 2B D7")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa3e77, "66 89 45 92 48 2B D7 48 89 55 80 44 88 45 98")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6e],AX new entry parent
SIG(kSigSupplyLink_141aa3e95, "0F B7 44 24 76 66 FF C0 66 89 45 96 48 63 74 24 30")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x76] popped steps
SIG(kSigSupplyLink_141aa3e9d, "66 89 45 96 48 63 74 24 30 44 8D 7E 01")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6a],AX new entry steps
SIG(kSigSupplyLink_141aa404d, "0F B7 4C 24 70 48 8B 82 68 02 00 00")  // in FUN_141aa2eb0: MOVZX ECX,word ptr [RSP + 0x70] popped province (its rivers)
SIG(kSigSupplyLink_141aa409c, "41 0F B7 C4 F6 04 30 04 0F 85 ?? ?? ?? ??")  // in FUN_141aa2eb0: MOVZX EAX,R12W river neighbour (visited test)
SIG(kSigSupplyLink_141aa4197, "66 89 45 90 0F B7 44 24 70 66 89 45 92")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x70],AX new entry province
SIG(kSigSupplyLink_141aa419b, "0F B7 44 24 70 66 89 45 92 48 8B C3")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa41a0, "66 89 45 92 48 8B C3 48 2B C7 48 89 45 80")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6e],AX new entry parent
SIG(kSigSupplyLink_141aa41cf, "66 44 89 4D 94 0F B6 45 99 24 FE 41 0A C7")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6c],R9W new entry river
SIG(kSigSupplyLink_141aa41e2, "0F B7 44 24 76 66 FF C0 66 89 45 96 4C 63 7C 24 30")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x76] popped steps
SIG(kSigSupplyLink_141aa41ea, "66 89 45 96 4C 63 7C 24 30 41 8D 4F 01")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6a],AX new entry steps
SIG(kSigSupplyLink_141aa4398, "66 83 7C 24 74 00 7D ?? C6 85 70 01 00 00 00")  // in FUN_141aa2eb0: CMP word ptr [RSP + 0x74],0x0 (debug assert) popped river
SIG(kSigSupplyLink_141aa4403, "44 0F BF 4C 24 74 49 8B 45 28 0F 1F 00")  // in FUN_141aa2eb0: MOVSX R9D,word ptr [RSP + 0x74] popped river
SIG(kSigSupplyLink_141aa4435, "66 44 89 65 90 0F B7 44 24 70 66 89 45 92")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x70],R12W new entry province
SIG(kSigSupplyLink_141aa443a, "0F B7 44 24 70 66 89 45 92 48 89 5D 80")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x70] popped province
SIG(kSigSupplyLink_141aa443f, "66 89 45 92 48 89 5D 80 0F B6 54 24 78")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6e],AX new entry parent
SIG(kSigSupplyLink_141aa446c, "0F B7 44 24 74 66 89 45 94 0F B7 44 24 76")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x74] popped river
SIG(kSigSupplyLink_141aa4471, "66 89 45 94 0F B7 44 24 76 66 FF C0")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6c],AX new entry river
SIG(kSigSupplyLink_141aa4475, "0F B7 44 24 76 66 FF C0 66 89 45 96 4C 63 6C 24 30")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RSP + 0x76] popped steps
SIG(kSigSupplyLink_141aa447d, "66 89 45 96 4C 63 6C 24 30 45 8D 7D 01")  // in FUN_141aa2eb0: MOV word ptr [RBP + -0x6a],AX new entry steps
SIG(kSigSupplyLink_141aa330c, "42 0F B7 44 31 16 66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F9")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x16]
SIG(kSigSupplyLink_141aa3312, "66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F9")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x16],AX
SIG(kSigSupplyLink_141aa331a, "42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F9")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x10]
SIG(kSigSupplyLink_141aa3320, "66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F9")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x10],AX
SIG(kSigSupplyLink_141aa3fbc, "42 0F B7 44 31 16 66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F2")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x16]
SIG(kSigSupplyLink_141aa3fc2, "66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F2")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x16],AX
SIG(kSigSupplyLink_141aa3fca, "42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F2")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x10]
SIG(kSigSupplyLink_141aa3fd0, "66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 41 8B F2")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x10],AX
SIG(kSigSupplyLink_141aa430e, "42 0F B7 44 31 16 66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 45 8B FA")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x16]
SIG(kSigSupplyLink_141aa4314, "66 42 39 44 32 16 75 ?? 42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 45 8B FA")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x16],AX
SIG(kSigSupplyLink_141aa431c, "42 0F B7 44 31 10 66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 45 8B FA")  // in FUN_141aa2eb0: MOVZX EAX,word ptr [RCX + R14*0x1 + 0x10]
SIG(kSigSupplyLink_141aa4322, "66 42 39 44 32 10 0F 92 C0 84 C0 75 ?? 42 0F 10 14 31 42 0F 10 5C 31 10 42 0F 10 04 32 42 0F 11 04 31 42 0F 10 4C 32 10 42 0F 11 4C 31 10 42 0F 11 14 32 42 0F 11 5C 32 10 45 8B FA")  // in FUN_141aa2eb0: CMP word ptr [RDX + R14*0x1 + 0x10],AX
SIG(kSigSupplyLink_141aa24f3, "0F B7 41 16 66 41 3B 42 16 75 ?? 41 0F B7 42 10")  // in FUN_141aa2460: MOVZX EAX,word ptr [RCX + 0x16]
SIG(kSigSupplyLink_141aa24f7, "66 41 3B 42 16 75 ?? 41 0F B7 42 10")  // in FUN_141aa2460: CMP AX,word ptr [R10 + 0x16]
SIG(kSigSupplyLink_141aa24fe, "41 0F B7 42 10 66 39 41 10 0F 92 C0")  // in FUN_141aa2460: MOVZX EAX,word ptr [R10 + 0x10]
SIG(kSigSupplyLink_141aa2503, "66 39 41 10 0F 92 C0 41 BA 19 00 00 00")  // in FUN_141aa2460: CMP word ptr [RCX + 0x10],AX
SIG(kSigSupplyLink_141aa254c, "0F B7 41 16 66 41 3B 40 16 75 ?? 41 0F B7 40 10")  // in FUN_141aa2460: MOVZX EAX,word ptr [RCX + 0x16]
SIG(kSigSupplyLink_141aa2550, "66 41 3B 40 16 75 ?? 41 0F B7 40 10 66 39 41 10")  // in FUN_141aa2460: CMP AX,word ptr [R8 + 0x16]
SIG(kSigSupplyLink_141aa2557, "41 0F B7 40 10 66 39 41 10 0F 92 C0")  // in FUN_141aa2460: MOVZX EAX,word ptr [R8 + 0x10]
SIG(kSigSupplyLink_141aa255c, "66 39 41 10 0F 92 C0 84 C0 0F 85 ?? ?? ?? ??")  // in FUN_141aa2460: CMP word ptr [RCX + 0x10],AX
SIG(kSigSupplyLink_141aa25aa, "0F B7 42 16 66 41 3B 40 16 75 ?? 41 0F B7 40 10")  // in FUN_141aa2460: MOVZX EAX,word ptr [RDX + 0x16]
SIG(kSigSupplyLink_141aa25ae, "66 41 3B 40 16 75 ?? 41 0F B7 40 10 66 39 42 10")  // in FUN_141aa2460: CMP AX,word ptr [R8 + 0x16]
SIG(kSigSupplyLink_141aa25b5, "41 0F B7 40 10 66 39 42 10 0F 92 C0")  // in FUN_141aa2460: MOVZX EAX,word ptr [R8 + 0x10]
SIG(kSigSupplyLink_141aa25ba, "66 39 42 10 0F 92 C0 49 C1 E1 05 4C 03 CE")  // in FUN_141aa2460: CMP word ptr [RDX + 0x10],AX
SIG(kSigSupplyLink_141aa2688, "41 0F B7 40 16 66 3B 41 16 75 ?? 0F B7 41 10")  // in FUN_141aa2460: MOVZX EAX,word ptr [R8 + 0x16]
SIG(kSigSupplyLink_141aa268d, "66 3B 41 16 75 ?? 0F B7 41 10 66 41 39 40 10")  // in FUN_141aa2460: CMP AX,word ptr [RCX + 0x16]
SIG(kSigSupplyLink_141aa2693, "0F B7 41 10 66 41 39 40 10 0F 92 C0")  // in FUN_141aa2460: MOVZX EAX,word ptr [RCX + 0x10]
SIG(kSigSupplyLink_141aa2697, "66 41 39 40 10 0F 92 C0 84 C0 75 ??")  // in FUN_141aa2460: CMP word ptr [R8 + 0x10],AX
SIG(kSigSupplyLink_141aa2738, "0F B7 42 16 66 41 3B 41 16 75 ?? 41 0F B7 41 10")  // in FUN_141aa26e0: MOVZX EAX,word ptr [RDX + 0x16]
SIG(kSigSupplyLink_141aa273c, "66 41 3B 41 16 75 ?? 41 0F B7 41 10")  // in FUN_141aa26e0: CMP AX,word ptr [R9 + 0x16]
SIG(kSigSupplyLink_141aa2743, "41 0F B7 41 10 66 39 42 10 0F 92 C0")  // in FUN_141aa26e0: MOVZX EAX,word ptr [R9 + 0x10]
SIG(kSigSupplyLink_141aa2748, "66 39 42 10 0F 92 C0 84 C0 75 ?? 41 0F 10 11")  // in FUN_141aa26e0: CMP word ptr [RDX + 0x10],AX
SIG(kSigSupplyLink_141aa46a7, "66 89 70 10 80 48 19 01 4C 8B C7 8B D6")  // in FUN_141aa45e0: MOV word ptr [RAX + 0x10],SI seed province
SIG(kSigSupplyLink_141aa1df9, "41 0F B7 01 0F 1F 00 3B 43 08 74 ??")  // in FUN_141aa1db0: MOVZX EAX,word ptr [R9]
SIG(kSigSupplyLink_141aa2300, "41 0F B7 01 89 45 B7 0F 57 C0 0F 11 45 BF")  // in FUN_141aa22e0: MOVZX EAX,word ptr [R9]
SIG(kSigSupplyLink_141aa1cfe, "C7 44 01 14 FF FF 00 00 C6 44 01 18 FF 48 8B C8")  // in FUN_141aa1c70: MOV dword ptr [RCX + RAX*0x1 + 0x14],0xffff default entry: [+0x18] = level 0xff, flags 0, river -1 (was [+0x14] = river -1, steps 0)
SIG(kSigSupplyLink_141aa1d06, "C6 44 01 18 FF 48 8B C8 4C 63 46 0C")  // in FUN_141aa1c70: MOV byte ptr [RCX + RAX*0x1 + 0x18],0xff default entry: parent 0 at +0x14 (was level 0xff at +0x18; ebp = 0)
SIG(kSigSupplyLink_141aa1d7c, "C7 44 01 14 FF FF 00 00 C6 44 01 18 FF FF 46 0C")  // in FUN_141aa1c70: MOV dword ptr [RCX + RAX*0x1 + 0x14],0xffff the same, second path
SIG(kSigSupplyLink_141aa1d84, "C6 44 01 18 FF FF 46 0C 44 8B 76 0C")  // in FUN_141aa1c70: MOV byte ptr [RCX + RAX*0x1 + 0x18],0xff
SIG(kSigSupplyLink_141aa234d, "C7 45 43 FF FF FF 00 66 89 7D 47 8B 45 B7")  // in FUN_141aa22e0: MOV dword ptr [RBP + 0x43],0xffffff new slot's default record: +0x88 river -1, +0x8a level 0xff (was +0x84..)
SIG(kSigSupplyLink_141aa2354, "66 89 7D 47 8B 45 B7 89 43 08 48 8D 4B 10")  // in FUN_141aa22e0: MOV word ptr [RBP + 0x47],DI +0x8c / +0x8d = 0 (was +0x88 / +0x89)
SIG(kSigSupplyRecord_141aa23f2, "0F B7 83 80 00 00 00 66 89 87 80 00 00 00")  // in FUN_141aa23c0: MOVZX EAX,word ptr [RBX + 0x80]
SIG(kSigSupplyRecord_141aa23f9, "66 89 87 80 00 00 00 0F B7 83 82 00 00 00")  // in FUN_141aa23c0: MOV word ptr [RDI + 0x80],AX
SIG(kSigSupplyRecord_141aa2400, "0F B7 83 82 00 00 00 66 89 87 82 00 00 00")  // in FUN_141aa23c0: MOVZX EAX,word ptr [RBX + 0x82]
SIG(kSigSupplyRecord_141aa2407, "66 89 87 82 00 00 00 0F B7 83 84 00 00 00")  // in FUN_141aa23c0: MOV word ptr [RDI + 0x82],AX
SIG(kSigSupplyRecord_141aa240e, "0F B7 83 84 00 00 00 66 89 87 84 00 00 00")  // in FUN_141aa23c0: MOVZX EAX,word ptr [RBX + 0x84]
SIG(kSigSupplyRecord_141aa2415, "66 89 87 84 00 00 00 0F B6 83 86 00 00 00")  // in FUN_141aa23c0: MOV word ptr [RDI + 0x84],AX
SIG(kSigSupplyRecord_141aa241c, "0F B6 83 86 00 00 00 88 87 86 00 00 00 0F B6 83 87 00 00 00 88 87 87 00 00 00 0F B6 83 88 00 00 00 88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOVZX EAX,byte ptr [RBX + 0x86]
SIG(kSigSupplyRecord_141aa2423, "88 87 86 00 00 00 0F B6 83 87 00 00 00 88 87 87 00 00 00 0F B6 83 88 00 00 00 88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOV byte ptr [RDI + 0x86],AL
SIG(kSigSupplyRecord_141aa2429, "0F B6 83 87 00 00 00 88 87 87 00 00 00 0F B6 83 88 00 00 00 88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOVZX EAX,byte ptr [RBX + 0x87]
SIG(kSigSupplyRecord_141aa2430, "88 87 87 00 00 00 0F B6 83 88 00 00 00 88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOV byte ptr [RDI + 0x87],AL
SIG(kSigSupplyRecord_141aa2436, "0F B6 83 88 00 00 00 88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOVZX EAX,byte ptr [RBX + 0x88]
SIG(kSigSupplyRecord_141aa243d, "88 87 88 00 00 00 0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOV byte ptr [RDI + 0x88],AL
SIG(kSigSupplyRecord_141aa2443, "0F B6 83 89 00 00 00 48 8B 5C 24 30")  // in FUN_141aa23c0: MOVZX EAX,byte ptr [RBX + 0x89]
SIG(kSigSupplyRecord_141aa244f, "88 87 89 00 00 00 48 8B C7 48 83 C4 20")  // in FUN_141aa23c0: MOV byte ptr [RDI + 0x89],AL
SIG(kSigSupplyRecord_1412aa010, "0F B7 87 80 00 00 00 66 89 86 80 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,word ptr [RDI + 0x80]
SIG(kSigSupplyRecord_1412aa017, "66 89 86 80 00 00 00 0F B7 87 82 00 00 00")  // in FUN_1412a9fb0: MOV word ptr [RSI + 0x80],AX
SIG(kSigSupplyRecord_1412aa01e, "0F B7 87 82 00 00 00 66 89 86 82 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,word ptr [RDI + 0x82]
SIG(kSigSupplyRecord_1412aa025, "66 89 86 82 00 00 00 0F B7 87 84 00 00 00")  // in FUN_1412a9fb0: MOV word ptr [RSI + 0x82],AX
SIG(kSigSupplyRecord_1412aa02c, "0F B7 87 84 00 00 00 66 89 86 84 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,word ptr [RDI + 0x84]
SIG(kSigSupplyRecord_1412aa033, "66 89 86 84 00 00 00 0F B6 87 86 00 00 00")  // in FUN_1412a9fb0: MOV word ptr [RSI + 0x84],AX
SIG(kSigSupplyRecord_1412aa03a, "0F B6 87 86 00 00 00 88 86 86 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,byte ptr [RDI + 0x86]
SIG(kSigSupplyRecord_1412aa041, "88 86 86 00 00 00 0F B6 87 87 00 00 00")  // in FUN_1412a9fb0: MOV byte ptr [RSI + 0x86],AL
SIG(kSigSupplyRecord_1412aa047, "0F B6 87 87 00 00 00 88 86 87 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,byte ptr [RDI + 0x87]
SIG(kSigSupplyRecord_1412aa04e, "88 86 87 00 00 00 0F B6 87 88 00 00 00")  // in FUN_1412a9fb0: MOV byte ptr [RSI + 0x87],AL
SIG(kSigSupplyRecord_1412aa054, "0F B6 87 88 00 00 00 88 86 88 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,byte ptr [RDI + 0x88]
SIG(kSigSupplyRecord_1412aa05b, "88 86 88 00 00 00 0F B6 87 89 00 00 00")  // in FUN_1412a9fb0: MOV byte ptr [RSI + 0x88],AL
SIG(kSigSupplyRecord_1412aa061, "0F B6 87 89 00 00 00 88 86 89 00 00 00")  // in FUN_1412a9fb0: MOVZX EAX,byte ptr [RDI + 0x89]
SIG(kSigSupplyRecord_1412aa068, "88 86 89 00 00 00 48 8B C6 48 8B 5C 24 40")  // in FUN_1412a9fb0: MOV byte ptr [RSI + 0x89],AL
SIG(kSigSupplyRecord_1412aa10e, "41 0F B7 86 80 00 00 00 66 89 85 80 00 00 00")  // in FUN_1412aa090: MOVZX EAX,word ptr [R14 + 0x80]
SIG(kSigSupplyRecord_1412aa116, "66 89 85 80 00 00 00 41 0F B7 86 82 00 00 00")  // in FUN_1412aa090: MOV word ptr [RBP + 0x80],AX
SIG(kSigSupplyRecord_1412aa11d, "41 0F B7 86 82 00 00 00 66 89 85 82 00 00 00")  // in FUN_1412aa090: MOVZX EAX,word ptr [R14 + 0x82]
SIG(kSigSupplyRecord_1412aa125, "66 89 85 82 00 00 00 41 0F B7 86 84 00 00 00")  // in FUN_1412aa090: MOV word ptr [RBP + 0x82],AX
SIG(kSigSupplyRecord_1412aa12c, "41 0F B7 86 84 00 00 00 66 89 85 84 00 00 00")  // in FUN_1412aa090: MOVZX EAX,word ptr [R14 + 0x84]
SIG(kSigSupplyRecord_1412aa134, "66 89 85 84 00 00 00 41 0F B6 86 86 00 00 00")  // in FUN_1412aa090: MOV word ptr [RBP + 0x84],AX
SIG(kSigSupplyRecord_1412aa13b, "41 0F B6 86 86 00 00 00 88 85 86 00 00 00")  // in FUN_1412aa090: MOVZX EAX,byte ptr [R14 + 0x86]
SIG(kSigSupplyRecord_1412aa143, "88 85 86 00 00 00 41 0F B6 86 87 00 00 00")  // in FUN_1412aa090: MOV byte ptr [RBP + 0x86],AL
SIG(kSigSupplyRecord_1412aa149, "41 0F B6 86 87 00 00 00 88 85 87 00 00 00")  // in FUN_1412aa090: MOVZX EAX,byte ptr [R14 + 0x87]
SIG(kSigSupplyRecord_1412aa151, "88 85 87 00 00 00 41 0F B6 86 88 00 00 00")  // in FUN_1412aa090: MOV byte ptr [RBP + 0x87],AL
SIG(kSigSupplyRecord_1412aa157, "41 0F B6 86 88 00 00 00 88 85 88 00 00 00")  // in FUN_1412aa090: MOVZX EAX,byte ptr [R14 + 0x88]
SIG(kSigSupplyRecord_1412aa15f, "88 85 88 00 00 00 41 0F B6 86 89 00 00 00")  // in FUN_1412aa090: MOV byte ptr [RBP + 0x88],AL
SIG(kSigSupplyRecord_1412aa165, "41 0F B6 86 89 00 00 00 88 85 89 00 00 00")  // in FUN_1412aa090: MOVZX EAX,byte ptr [R14 + 0x89]
SIG(kSigSupplyRecord_1412aa16d, "88 85 89 00 00 00 48 8B C5 48 8B 6C 24 38")  // in FUN_1412aa090: MOV byte ptr [RBP + 0x89],AL
SIG(kSigSupplyRecord_1412a2723, "66 83 B8 80 00 00 00 00 0F 86 ?? ?? ?? ??")  // in FUN_1412a2570: CMP word ptr [RAX + 0x80],0x0 cmp word [rax+0x80],0 (the connection map's record)
SIG(kSigSupplyRecord_1412a2819, "C7 45 0B FF FF FF 01 66 C7 45 0F 00 00")  // in FUN_1412a2570: MOV dword ptr [RBP + 0xb],0x1ffffff +0x88 river -1, +0x8a level 0xff, +0x8b 1 (was the dword at +0x84)
SIG(kSigSupplyRecord_1412a2820, "66 C7 45 0F 00 00 41 0F B7 D7 66 89 55 07")  // in FUN_1412a2570: MOV word ptr [RBP + 0xf],0x0 +0x8c / +0x8d = 0 (was +0x88)
SIG(kSigSupplyRecord_1412a2826, "41 0F B7 D7 66 89 55 07 66 89 7D 09")  // in FUN_1412a2570: MOVZX EDX,R15W movzx edx,r15w
SIG(kSigSupplyRecord_1412a282a, "66 89 55 07 66 89 7D 09 48 8B 46 08")  // in FUN_1412a2570: MOV word ptr [RBP + 0x7],DX from
SIG(kSigSupplyRecord_1412a282e, "66 89 7D 09 48 8B 46 08 48 8D 4E 08")  // in FUN_1412a2570: MOV word ptr [RBP + 0x9],DI to
SIG(kSigSupplyRecord_1412a2847, "0F B7 55 09 48 8D 4E 08 FF 10 48 8D 98 88 01 00 00")  // in FUN_1412a2570: MOVZX EDX,word ptr [RBP + 0x9]
SIG(kSigSupplyRecord_1412a2894, "44 0F B7 55 07 48 85 D2 7E ?? 66 90")  // in FUN_1412a2570: MOVZX R10D,word ptr [RBP + 0x7]
SIG(kSigSupplyRecord_1412a28f2, "44 0F B7 55 09 48 85 D2 7E ?? 0F 1F 40 00")  // in FUN_1412a2570: MOVZX R10D,word ptr [RBP + 0x9]
SIG(kSigSupplyRecord_141299b37, "66 83 B8 80 00 00 00 00 0F 87 ?? ?? ?? ??")  // in FUN_141299a00: CMP word ptr [RAX + 0x80],0x0 FUN_141299a00: no connection
SIG(kSigSupplyRecord_1412b02d9, "45 0F B7 11 0F 1F 00 48 8B C8 83 E1 01")  // in FUN_1412b0200: MOVZX R10D,word ptr [R9] FUN_1412b0200 (r9 = record + 0x80)
SIG(kSigSupplyRecord_1412b0304, "41 0F B7 01 41 3B 00 7C ?? 49 83 C0 04")  // in FUN_1412b0200: MOVZX EAX,word ptr [R9]
SIG(kSigSupplyRecord_1412b6810, "80 79 05 00 0F 84 ?? ?? ?? ?? 48 8B 83 80 00 00 00")  // in FUN_1412b62d0: CMP byte ptr [RCX + 0x5],0x0 FUN_1412b62d0 walks records with p = record + 0x82: +0x87 -> +0x8b
SIG(kSigSupplyRecord_1412b683f, "44 0F B7 09 0F 1F 40 00 66 0F 1F 84 00 00 00 00 00")  // in FUN_1412b62d0: MOVZX R9D,word ptr [RCX] to: [p] -> [p+2]
SIG(kSigSupplyRecord_1412b687a, "0F B7 01 41 3B 00 7C ?? 49 83 C0 04 EB ?? 4C 8D 45 D8")  // in FUN_1412b62d0: MOVZX EAX,word ptr [RCX]
SIG(kSigSupplyRecord_1412b6dc0, "41 80 7D 05 00 0F 84 ?? ?? ?? ?? 4C 8B BD 80 14 00 00")  // in FUN_1412b62d0: CMP byte ptr [R13 + 0x5],0x0
SIG(kSigSupplyRecord_1412b6df7, "45 0F B7 4D 00 0F 1F 40 00 48 8B C2")  // in FUN_1412b62d0: MOVZX R9D,word ptr [R13]
SIG(kSigSupplyRecord_1412b6e24, "41 0F B7 45 00 41 3B 00 7C ?? 49 83 C0 04")  // in FUN_1412b62d0: MOVZX EAX,word ptr [R13]
SIG(kSigSupplyRecord_1412b6e5a, "45 0F B7 45 00 41 0F B7 55 FE 48 8D 8D 80 00 00 00")  // in FUN_1412b62d0: MOVZX R8D,word ptr [R13]
SIG(kSigSupplyRecord_1412b6e5f, "41 0F B7 55 FE 48 8D 8D 80 00 00 00")  // in FUN_1412b62d0: MOVZX EDX,word ptr [R13 + -0x2] from: [p-2]
SIG(kSigSupplyRecord_1412b7244, "45 0F B7 45 00 41 0F B7 55 FE 48 8D 8D 00 01 00 00")  // in FUN_1412b62d0: MOVZX R8D,word ptr [R13]
SIG(kSigSupplyRecord_1412b7249, "41 0F B7 55 FE 48 8D 8D 00 01 00 00")  // in FUN_1412b62d0: MOVZX EDX,word ptr [R13 + -0x2]
SIG(kSigSupplyRecord_1417208c5, "44 0F B7 06 48 8D 54 24 5C 48 8B CF")  // in FUN_1417206d0: MOVZX R8D,word ptr [RSI] FUN_1417206d0 (rsi = record + 0x80)
SIG(kSigSupplyRecord_141720911, "44 0F B7 5E 02 66 66 0F 1F 84 00 00 00 00 00")  // in FUN_1417206d0: MOVZX R11D,word ptr [RSI + 0x2]
SIG(kSigSupplyRecord_141720944, "0F B7 46 02 41 3B 01 7C ?? 49 83 C1 04")  // in FUN_1417206d0: MOVZX EAX,word ptr [RSI + 0x2]
SIG(kSigSupplyRecord_14172096a, "44 0F B7 06 66 90 48 8B C2 83 E0 01")  // in FUN_1417206d0: MOVZX R8D,word ptr [RSI]
SIG(kSigSupplyRecord_141720994, "0F B7 06 41 3B 02 7C ?? 49 83 C2 04")  // in FUN_1417206d0: MOVZX EAX,word ptr [RSI]
SIG(kSigSupplyRecord_141aa2b15, "43 80 BC 2C 87 00 00 00 00 0F 84 ?? ?? ?? ??")  // in FUN_141aa2780: CMP byte ptr [R12 + R13*0x1 + 0x87],0x0 FUN_141aa2780 (railway path drawing)
SIG(kSigSupplyRecord_141aa2b39, "43 0F B7 94 2C 82 00 00 00 48 8B CF")  // in FUN_141aa2780: MOVZX EDX,word ptr [R12 + R13*0x1 + 0x82]
SIG(kSigSupplyRecord_141aa2bf8, "43 0F B7 94 2C 80 00 00 00 48 8B CF")  // in FUN_141aa2780: MOVZX EDX,word ptr [R12 + R13*0x1 + 0x80]
SIG(kSigSupplyRecord_141aa2cb8, "43 80 BC 2C 88 00 00 00 00 0F 84 ?? ?? ?? ??")  // in FUN_141aa2780: CMP byte ptr [R12 + R13*0x1 + 0x88],0x0
SIG(kSigSupplyRecord_1416da71d, "80 BF 88 00 00 00 00 74 ?? 48 8D 54 24 60")  // in FUN_1416d9700: CMP byte ptr [RDI + 0x88],0x0 FUN_1416d9700 (supply map mode tooltip)
SIG(kSigSupplyRecord_1416da737, "80 BF 89 00 00 00 00 74 ?? 48 8D 54 24 60")  // in FUN_1416d9700: CMP byte ptr [RDI + 0x89],0x0
SIG(kSigSupplyRecord_1416da751, "80 BF 87 00 00 00 00 74 ?? 48 8D 54 24 60")  // in FUN_1416d9700: CMP byte ptr [RDI + 0x87],0x0
SIG(kSigSupplyRecord_1416da862, "0F B6 87 86 00 00 00 44 3B E8 41 0F 4C C5")  // in FUN_1416d9700: MOVZX EAX,byte ptr [RDI + 0x86]
SIG(kSigSupplyRecord_1416da881, "0F B7 97 80 00 00 00 48 8D 8D 80 02 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [RDI + 0x80]
SIG(kSigSupplyRecord_1416da895, "0F B7 97 82 00 00 00 48 8D 8D 18 03 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [RDI + 0x82]
SIG(kSigSupplyRecord_1416daf92, "41 0F B7 97 80 00 00 00 48 8D 8D A0 02 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [R15 + 0x80]
SIG(kSigSupplyRecord_1416dafa7, "41 0F B7 97 82 00 00 00 48 8D 8D 98 03 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [R15 + 0x82]
SIG(kSigSupplyRecord_1416db883, "0F B7 97 80 00 00 00 48 8D 8D 20 02 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [RDI + 0x80]
SIG(kSigSupplyRecord_1416db897, "0F B7 97 82 00 00 00 48 8D 8D 00 02 00 00")  // in FUN_1416d9700: MOVZX EDX,word ptr [RDI + 0x82]
SIG(kSigSupplyRecord_1416dbd46, "45 0F B7 91 80 00 00 00 66 90 48 8B C2")  // in FUN_1416d9700: MOVZX R10D,word ptr [R9 + 0x80]
SIG(kSigSupplyRecord_1416dbd7a, "41 0F B7 81 80 00 00 00 41 3B 00 49 8D 40 04")  // in FUN_1416d9700: MOVZX EAX,word ptr [R9 + 0x80]
SIG(kSigSupplyRecord_1416dbdb5, "45 0F B7 91 82 00 00 00 0F 1F 00 48 8B C2")  // in FUN_1416d9700: MOVZX R10D,word ptr [R9 + 0x82]
SIG(kSigSupplyRecord_1416dbdea, "41 0F B7 81 82 00 00 00 41 3B 00 7D ??")  // in FUN_1416d9700: MOVZX EAX,word ptr [R9 + 0x82]
SIG(kSigSupplyRecord_1416fba80, "80 B8 89 00 00 00 00 0F 84 ?? ?? ?? ??")  // in FUN_1416fb7e0: CMP byte ptr [RAX + 0x89],0x0 FUN_1416fb7e0 (supply arrows)
SIG(kSigSupplyRecord_1416fbaaf, "66 83 BB 84 00 00 00 00 7D ?? C6 84 24 F8 00 00 00 00")  // in FUN_1416fb7e0: CMP word ptr [RBX + 0x84],0x0
SIG(kSigSupplyRecord_1416fbb07, "0F BF 83 84 00 00 00 89 47 0C 0F B7 83 80 00 00 00")  // in FUN_1416fb7e0: MOVSX EAX,word ptr [RBX + 0x84]
SIG(kSigSupplyRecord_1416fbb11, "0F B7 83 80 00 00 00 89 47 04 0F B7 83 82 00 00 00")  // in FUN_1416fb7e0: MOVZX EAX,word ptr [RBX + 0x80]
SIG(kSigSupplyRecord_1416fbb1b, "0F B7 83 82 00 00 00 89 47 08 4D 85 FF")  // in FUN_1416fb7e0: MOVZX EAX,word ptr [RBX + 0x82]
SIG(kSigSupplyLinkSlot_141aa1bfa, "0F B7 02 0F 57 C0 89 01 48 8B F9 0F 11 41 08")  // in FUN_141aa1bf0: MOVZX EAX,word ptr [RDX]
SIG(kSigSupplyLinkSlot_141aa1c56, "66 89 87 90 00 00 00 48 8B C7 C7 87 8C 00 00 00 FF FF FF 00")  // in FUN_141aa1bf0: MOV word ptr [RDI + 0x90],AX
CODE(kCodeSupplyFlow_1412a000e, "41 0F B7 56 18 41 80 0C 17 01 49 8B 06")  // in FUN_14129fe60, at supply_flow_1412a044d + -1087: MOVZX EDX,word ptr [R14 + 0x18]
CODE(kCodeSupplyFlow_1412a0032, "41 0F B7 46 18 66 89 44 24 50 41 0F B7 46 1A")  // in FUN_14129fe60, at supply_flow_1412a044d + -1051: MOVZX EAX,word ptr [R14 + 0x18]
CODE(kCodeSupplyFlow_1412a0037, "66 89 44 24 50 41 0F B7 46 1A 66 89 44 24 52")  // in FUN_14129fe60, at supply_flow_1412a044d + -1046: MOV word ptr [RSP + 0x50],AX
CODE(kCodeSupplyFlow_1412a003c, "41 0F B7 46 1A 66 89 44 24 52 41 0F B6 46 1C")  // in FUN_14129fe60, at supply_flow_1412a044d + -1041: MOVZX EAX,word ptr [R14 + 0x1a]
CODE(kCodeSupplyFlow_1412a0041, "66 89 44 24 52 41 0F B6 46 1C 88 44 24 54")  // in FUN_14129fe60, at supply_flow_1412a044d + -1036: MOV word ptr [RSP + 0x52],AX
CODE(kCodeSupplyFlow_1412a01a9, "66 44 0F C5 CE 04 41 0F B7 C1 42 F6 04 38 02")  // in FUN_14129fe60, at supply_flow_1412a044d + -676: PEXTRW R9D,XMM6,0x4 pextrw r9d,xmm6,4; movzx eax,r9w -> pextrd r9d,xmm6,2; mov eax,r9d
CODE(kCodeSupplyFlow_1412a01e6, "45 0F B7 D1 66 0F 1F 44 00 00 48 8B C2")  // in FUN_14129fe60, at supply_flow_1412a044d + -615: MOVZX R10D,R9W
CODE(kCodeSupplyFlow_1412a0214, "41 0F B7 C1 41 3B 00 7C ?? 49 83 C0 04")  // in FUN_14129fe60, at supply_flow_1412a044d + -569: MOVZX EAX,R9W
CODE(kCodeSupplyFlow_1412a0269, "45 0F B7 C1 49 8B 84 24 60 01 00 00")  // in FUN_14129fe60, at supply_flow_1412a044d + -484: MOVZX R8D,R9W
CODE(kCodeSupplyFlow_1412a0392, "41 0F B7 C9 89 8D 70 01 00 00 8B C1")  // in FUN_14129fe60, at supply_flow_1412a044d + -187: MOVZX ECX,R9W
CODE(kCodeSupplyFlow_1412a03f0, "0F B7 44 24 72 89 85 70 01 00 00 0F B7 4C 24 70 89 8D 68 01 00 00")  // in FUN_14129fe60, at supply_flow_1412a044d + -93: MOVZX EAX,word ptr [RSP + 0x72] came-from = table[P] +0x18 (P itself = the start: 0); [rbp+0x168] = P
SIG(kSigSupplyFlow_1412a044d, "0F B7 44 24 70 42 80 0C 38 02 C7 45 0C 00 00 00 00 4C 8B 64 24 70 41 0F B7 D4 8B C2 C1 E8 10 33 C2 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 4C 8B 85 58 01 00 00 41 23 80 FC 00 00 00 48 98 48 8D 0C 40 48 C1 E1 04 49 03 88 F0 00 00 00 B0 01 38 41 04 72 ?? 66 90 3B 51 08 74 ?? FE C0 48 83 C1 30 3A 41 04 76 ?? 48 8D 1D ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? 4C 8D 15 ?? ?? ?? ?? C7 45 B8 FF FF FF FF 4D 8B 86 C0 02 00 00 49 63 96 CC 02 00 00 4D 8D 1C D0 48 85 D2 7E ?? 45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 0F 1F 00")  // in FUN_14129fe60: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a0463, "41 0F B7 D4 8B C2 C1 E8 10 33 C2 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 4C 8B 85 58 01 00 00 41 23 80 FC 00 00 00 48 98 48 8D 0C 40 48 C1 E1 04 49 03 88 F0 00 00 00 B0 01 38 41 04 72 ?? 66 90 3B 51 08 74 ?? FE C0 48 83 C1 30 3A 41 04 76 ?? 48 8D 1D ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? 4C 8D 15 ?? ?? ?? ?? C7 45 B8 FF FF FF FF 4D 8B 86 C0 02 00 00 49 63 96 CC 02 00 00 4D 8D 1C D0 48 85 D2 7E ?? 45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 0F 1F 00")  // in FUN_14129fe60: MOVZX EDX,R12W
SIG(kSigSupplyFlow_1412a04f3, "45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 0F 1F 00")  // in FUN_14129fe60: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a0524, "41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 0F 1F 00")  // in FUN_14129fe60: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a05d0, "41 0F B7 85 92 00 00 00 42 F6 04 38 02 0F 85 ?? ?? ?? ?? 49 8B 4D 48 49 63 45 54 48 8D 14 81 48 3B CA 74 ?? 4D 8B 86 D0 00 00 00 0F 1F 44 00 00")  // in FUN_14129fe60: MOVZX EAX,word ptr [R13 + 0x92]
SIG(kSigSupplyFlow_1412a0636, "45 0F B7 B5 92 00 00 00 66 44 89 74 24 50")  // in FUN_14129fe60: MOVZX R14D,word ptr [R13 + 0x92]
SIG(kSigSupplyFlow_1412a063e, "66 44 89 74 24 50 66 44 89 64 24 52 48 89 44 24 38")  // in FUN_14129fe60: MOV word ptr [RSP + 0x50],R14W the template's +0x18: the came-from (r12d), was to / came-from words
SIG(kSigSupplyFlow_1412a0674, "41 0F B6 95 96 00 00 00 80 E2 1F 0F B6 4C 24 55 80 E1 E0 0A D1 44 0F B6 4C 24 75")  // in FUN_14129fe60: MOVZX EDX,byte ptr [R13 + 0x96]
SIG(kSigSupplyFlow_1412a068f, "41 80 BD 98 00 00 00 00 75 ?? 41 F6 C1 20")  // in FUN_14129fe60: CMP byte ptr [R13 + 0x98],0x0
SIG(kSigSupplyFlow_1412a06aa, "41 80 BD 99 00 00 00 00 75 ?? 41 F6 C1 40")  // in FUN_14129fe60: CMP byte ptr [R13 + 0x99],0x0
SIG(kSigSupplyFlow_1412a077e, "66 45 39 70 18 0F 92 C2 84 D2 0F 85 ?? ?? ?? ??")  // in FUN_14129fe60: CMP word ptr [R8 + 0x18],R14W the table entry's province vs the new one's (always equal): cmp eax,eax
SIG(kSigSupplyFlow_1412a090a, "45 0F B7 CC 66 90 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C2 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 48 8B C8")  // in FUN_14129fe60: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a0934, "41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 48 8B C8")  // in FUN_14129fe60: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a097e, "45 0F B7 CC 49 8B 86 30 02 00 00 46 0F B7 04 48 66 45 85 C0 78 ?? 45 0F B7 F8 EB ?? 49 8B 86 48 02 00 00 46 0F B7 3C 48 66 44 89 BD 68 01 00 00 84 C9 0F 84 ?? ?? ?? ?? 66 45 85 FF 0F 88 ?? ?? ?? ?? 48 69 CA E8 00 00 00 49 03 8E B8 00 00 00 48 8B 49 50 48 8B 1D ?? ?? ?? ?? 48 0F AF CB 49 BB 09 E1 D1 C6 11 6B F1 29 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B F2 48 C1 EE 3F 48 03 F2 48 8B 3D ?? ?? ?? ?? 48 03 F7 F6 44 24 76 01 75 ?? 66 45 85 C0 C6 85 70 01 00 00 00 79 ?? C6 85 70 01 00 00 01 48 8B 95 50 01 00 00 4C 8B AA F0 02 00 00 48 63 82 FC 02 00 00 48 8D 04 C5 00 00 00 00 49 03 C5 48 89 45 B0 4C 3B E8 0F 84 ?? ?? ?? ?? 0F 1F 00")  // in FUN_14129fe60: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a0ac8, "41 0F B7 C4 66 45 39 0C 43 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 48 B8 09 E1 D1 C6 11 6B F1 29 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 74 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00 75 ?? 45 84 C9 75 ?? 33 C0 EB ?? B0 01 41 80 E0 FE 44 0A C0 44 88 44 24 56 4C 8B 5C 24 60 4C 89 5C 24 40 0F B6 C2 32 C1 24 1F 32 C2 0C 80 88 44 24 55 41 0F B7 CE 41 0F B7 C6 48 8B 54 24 30")  // in FUN_14129fe60: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a0b2f, "66 44 89 74 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00 75 ?? 45 84 C9 75 ?? 33 C0 EB ?? B0 01 41 80 E0 FE 44 0A C0 44 88 44 24 56 4C 8B 5C 24 60 4C 89 5C 24 40 0F B6 C2 32 C1 24 1F 32 C2 0C 80 88 44 24 55 41 0F B7 CE 41 0F B7 C6 48 8B 54 24 30")  // in FUN_14129fe60: MOV word ptr [RSP + 0x50],R14W
SIG(kSigSupplyFlow_1412a0ba4, "41 0F B7 CE 41 0F B7 C6 48 8B 54 24 30")  // in FUN_14129fe60: MOVZX ECX,R14W
SIG(kSigSupplyFlow_1412a0ba8, "41 0F B7 C6 48 8B 54 24 30 44 0F B6 3C 10")  // in FUN_14129fe60: MOVZX EAX,R14W
SIG(kSigSupplyFlow_1412a0bdf, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70")  // in FUN_14129fe60: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a0c6b, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56")  // in FUN_14129fe60: MOVZX ECX,R14W
SIG(kSigSupplyFlow_1412a0c85, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 7C 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68")  // in FUN_14129fe60: MOVZX EAX,R14W
SIG(kSigSupplyFlow_1412a0cb1, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 7C 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00")  // in FUN_14129fe60: MOVZX EAX,R14W
CODE(kCodeSupplyFlow_1412a0d99, "45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4")  // in FUN_14129fe60, at supply_flow_1412a0cb1 + 232: MOVZX R15D,R14W
CODE(kCodeSupplyFlow_1412a0da3, "41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9")  // in FUN_14129fe60, at supply_flow_1412a0cb1 + 242: MOVZX EAX,R12W
CODE(kCodeSupplyFlow_1412a0e03, "66 44 89 7C 24 50 66 44 89 64 24 52")  // in FUN_14129fe60, at supply_flow_1412a0eaa + -167: MOV word ptr [RSP + 0x50],R15W
CODE(kCodeSupplyFlow_1412a0e78, "41 0F B7 CF 46 0F B6 24 29 45 0F B6 EC")  // in FUN_14129fe60, at supply_flow_1412a0eaa + -50: MOVZX ECX,R15W
SIG(kSigSupplyFlow_1412a0eaa, "0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 46 0F BF 0C 71 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a0f33, "41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: MOVZX ECX,R15W
SIG(kSigSupplyFlow_1412a0f4d, "41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: MOVZX EAX,R15W
SIG(kSigSupplyFlow_1412a0f79, "41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: MOVZX EAX,R15W
SIG(kSigSupplyFlow_1412a10a3, "44 89 6D 94 85 FF 7E 5D 4C 8B 7D 88")  // in FUN_14129fe60: MOV dword ptr [RBP + -0x6c],R13D the heap entry's +0x18 = the province
CODE(kCodeSupplyFlow_1412a138e, "41 0F B7 56 18 41 80 0C 17 01 49 8B 06")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -1087: MOVZX EDX,word ptr [R14 + 0x18]
CODE(kCodeSupplyFlow_1412a13b2, "41 0F B7 46 18 66 89 44 24 50 41 0F B7 46 1A")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -1051: MOVZX EAX,word ptr [R14 + 0x18]
CODE(kCodeSupplyFlow_1412a13b7, "66 89 44 24 50 41 0F B7 46 1A 66 89 44 24 52")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -1046: MOV word ptr [RSP + 0x50],AX
CODE(kCodeSupplyFlow_1412a13bc, "41 0F B7 46 1A 66 89 44 24 52 41 0F B6 46 1C")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -1041: MOVZX EAX,word ptr [R14 + 0x1a]
CODE(kCodeSupplyFlow_1412a13c1, "66 89 44 24 52 41 0F B6 46 1C 88 44 24 54")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -1036: MOV word ptr [RSP + 0x52],AX
CODE(kCodeSupplyFlow_1412a1529, "66 44 0F C5 CE 04 41 0F B7 C1 42 F6 04 38 02")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -676: PEXTRW R9D,XMM6,0x4
CODE(kCodeSupplyFlow_1412a1566, "45 0F B7 D1 66 0F 1F 44 00 00 48 8B C2")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -615: MOVZX R10D,R9W
CODE(kCodeSupplyFlow_1412a1594, "41 0F B7 C1 41 3B 00 7C ?? 49 83 C0 04")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -569: MOVZX EAX,R9W
CODE(kCodeSupplyFlow_1412a15e9, "45 0F B7 C1 49 8B 84 24 60 01 00 00")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -484: MOVZX R8D,R9W
CODE(kCodeSupplyFlow_1412a1712, "41 0F B7 C9 89 8D 70 01 00 00 8B C1")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -187: MOVZX ECX,R9W
CODE(kCodeSupplyFlow_1412a1770, "0F B7 44 24 72 89 85 70 01 00 00 0F B7 4C 24 70 89 8D 68 01 00 00")  // in FUN_1412a11e0, at supply_flow_1412a17cd + -93: MOVZX EAX,word ptr [RSP + 0x72]
SIG(kSigSupplyFlow_1412a17cd, "0F B7 44 24 70 42 80 0C 38 02 C7 45 0C 00 00 00 00 4C 8B 64 24 70 41 0F B7 D4 8B C2 C1 E8 10 33 C2 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 4C 8B 85 58 01 00 00 41 23 80 FC 00 00 00 48 98 48 8D 0C 40 48 C1 E1 04 49 03 88 F0 00 00 00 B0 01 38 41 04 72 ?? 66 90 3B 51 08 74 ?? FE C0 48 83 C1 30 3A 41 04 76 ?? 48 8D 1D ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? 4C 8D 15 ?? ?? ?? ?? C7 45 B8 FF FF FF FF 4D 8B 86 C0 02 00 00 49 63 96 CC 02 00 00 4D 8D 1C D0 48 85 D2 7E ?? 45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 44 0F B6 64 24 75")  // in FUN_1412a11e0: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a17e3, "41 0F B7 D4 8B C2 C1 E8 10 33 C2 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 69 C8 3B 9F 5D 04 8B C1 C1 E8 10 33 C1 4C 8B 85 58 01 00 00 41 23 80 FC 00 00 00 48 98 48 8D 0C 40 48 C1 E1 04 49 03 88 F0 00 00 00 B0 01 38 41 04 72 ?? 66 90 3B 51 08 74 ?? FE C0 48 83 C1 30 3A 41 04 76 ?? 48 8D 1D ?? ?? ?? ?? 48 8D 35 ?? ?? ?? ?? 4C 8D 15 ?? ?? ?? ?? C7 45 B8 FF FF FF FF 4D 8B 86 C0 02 00 00 49 63 96 CC 02 00 00 4D 8D 1C D0 48 85 D2 7E ?? 45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 44 0F B6 64 24 75")  // in FUN_1412a11e0: MOVZX EDX,R12W
SIG(kSigSupplyFlow_1412a1873, "45 0F B7 CC 66 0F 1F 84 00 00 00 00 00 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C3 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 44 0F B6 64 24 75")  // in FUN_1412a11e0: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a18a4, "41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 41 0F B6 90 00 01 00 00 41 8B 80 FC 00 00 00 FF C0 03 C2 48 98 48 8D 04 40 48 C1 E0 04 49 03 80 F0 00 00 00 48 3B C8 0F 84 ?? ?? ?? ?? 48 8D 59 28 48 8D 71 24 4C 8D 51 18 E9 ?? ?? ?? ?? 4C 8D 45 B8 49 63 00 85 C0 79 ?? 33 FF EB ?? 48 69 C8 E8 00 00 00 49 8B BE B8 00 00 00 48 8B 7C 39 48 4D 8B 2A 41 80 7D 04 00 75 ?? 0F 1F 00 49 81 C5 A0 00 00 00 41 80 7D 04 00 74 ?? 0F B6 0B 8B 06 FF C0 03 C1 48 98 48 8D 1C 80 48 C1 E3 05 49 03 1A 4C 3B EB 0F 84 ?? ?? ?? ?? 44 0F B6 64 24 75")  // in FUN_1412a11e0: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a1953, "41 0F B7 85 92 00 00 00 42 F6 04 38 02 0F 85 ?? ?? ?? ?? 49 8B 4D 48 49 63 45 54 48 8D 14 81 48 3B CA 74 ?? 4D 8B 86 D0 00 00 00 66 90")  // in FUN_1412a11e0: MOVZX EAX,word ptr [R13 + 0x92]
SIG(kSigSupplyFlow_1412a19b6, "41 0F B7 B5 92 00 00 00 66 89 74 24 50")  // in FUN_1412a11e0: MOVZX ESI,word ptr [R13 + 0x92]
SIG(kSigSupplyFlow_1412a19be, "66 89 74 24 50 48 8B 4C 24 70 66 89 4C 24 52")  // in FUN_1412a11e0: MOV word ptr [RSP + 0x50],SI mov rcx,[rsp+0x70]; mov [rsp+0x50],ecx (the came-from)
SIG(kSigSupplyFlow_1412a19f8, "41 0F B6 95 96 00 00 00 80 E2 1F 0F B6 4C 24 55 80 E1 E0 0A D1 41 80 BD 98 00 00 00 00")  // in FUN_1412a11e0: MOVZX EDX,byte ptr [R13 + 0x96]
SIG(kSigSupplyFlow_1412a1a0d, "41 80 BD 98 00 00 00 00 75 ?? 41 F6 C4 20")  // in FUN_1412a11e0: CMP byte ptr [R13 + 0x98],0x0
SIG(kSigSupplyFlow_1412a1a28, "41 80 BD 99 00 00 00 00 75 ?? 41 F6 C4 40")  // in FUN_1412a11e0: CMP byte ptr [R13 + 0x99],0x0
SIG(kSigSupplyFlow_1412a1b02, "66 41 39 70 18 0F 92 C2 84 D2 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: CMP word ptr [R8 + 0x18],SI
SIG(kSigSupplyFlow_1412a1caa, "45 0F B7 CC 66 90 48 8B C2 83 E0 01 48 D1 EA 48 03 C2 33 C9 45 39 0C D0 48 0F 4C C8 4D 8D 04 C8 48 85 D2 75 ?? 4D 3B C2 74 ?? 41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 4C 8D 45 BC")  // in FUN_1412a11e0: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a1cd4, "41 0F B7 C4 41 3B 00 7C ?? 49 83 C0 04 EB ?? 4C 8D 45 BC")  // in FUN_1412a11e0: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a1d09, "45 0F B7 CC 49 8B 86 30 02 00 00 46 0F B7 04 48 66 45 85 C0 78 ?? 45 0F B7 F8 EB ?? 49 8B 86 48 02 00 00 46 0F B7 3C 48 66 44 89 BD 68 01 00 00 84 C9 0F 84 ?? ?? ?? ?? 66 45 85 FF 0F 88 ?? ?? ?? ?? 48 69 CA E8 00 00 00 49 03 8E B8 00 00 00 48 8B 49 50 48 8B 1D ?? ?? ?? ?? 48 0F AF CB 49 BB 09 E1 D1 C6 11 6B F1 29 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B F2 48 C1 EE 3F 48 03 F2 48 8B 3D ?? ?? ?? ?? 48 03 F7 F6 44 24 76 01 75 ?? 66 45 85 C0 C6 85 70 01 00 00 00 79 ?? C6 85 70 01 00 00 01 48 8B 95 50 01 00 00 4C 8B AA F0 02 00 00 48 63 82 FC 02 00 00 48 8D 04 C5 00 00 00 00 49 03 C5 48 89 45 B0 4C 3B E8 0F 84 ?? ?? ?? ?? 0F 1F 84 00 00 00 00 00")  // in FUN_1412a11e0: MOVZX R9D,R12W
SIG(kSigSupplyFlow_1412a1e58, "41 0F B7 C4 66 45 39 0C 43 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 48 B8 09 E1 D1 C6 11 6B F1 29 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 74 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00 75 ?? 45 84 C9 75 ?? 33 C0 EB ?? B0 01 41 80 E0 FE 44 0A C0 44 88 44 24 56 4C 8B 5C 24 60 4C 89 5C 24 40 0F B6 C2 32 C1 24 1F 32 C2 0C 80 88 44 24 55 41 0F B7 CE 41 0F B7 C6 4C 8B 7C 24 30")  // in FUN_1412a11e0: MOVZX EAX,R12W
SIG(kSigSupplyFlow_1412a1ebf, "66 44 89 74 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00 75 ?? 45 84 C9 75 ?? 33 C0 EB ?? B0 01 41 80 E0 FE 44 0A C0 44 88 44 24 56 4C 8B 5C 24 60 4C 89 5C 24 40 0F B6 C2 32 C1 24 1F 32 C2 0C 80 88 44 24 55 41 0F B7 CE 41 0F B7 C6 4C 8B 7C 24 30")  // in FUN_1412a11e0: MOV word ptr [RSP + 0x50],R14W
SIG(kSigSupplyFlow_1412a1f34, "41 0F B7 CE 41 0F B7 C6 4C 8B 7C 24 30")  // in FUN_1412a11e0: MOVZX ECX,R14W
SIG(kSigSupplyFlow_1412a1f38, "41 0F B7 C6 4C 8B 7C 24 30 46 0F B6 3C 38")  // in FUN_1412a11e0: MOVZX EAX,R14W
SIG(kSigSupplyFlow_1412a1f6f, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70")  // in FUN_1412a11e0: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a1ffb, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56")  // in FUN_1412a11e0: MOVZX ECX,R14W
SIG(kSigSupplyFlow_1412a2015, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 7C 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68")  // in FUN_1412a11e0: MOVZX EAX,R14W
SIG(kSigSupplyFlow_1412a2041, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB 49 8B C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 C2 48 03 C7 48 3B F0 48 0F 4C C6 48 8B 0D ?? ?? ?? ?? 48 3B C1 48 0F 4F C8 48 39 4C 24 58 48 0F 4C 4C 24 58 49 2B 4A 48 44 0F B6 44 24 56 41 80 E0 FE 66 44 89 7C 24 50 66 44 89 64 24 52 48 89 4C 24 38 48 8B 54 24 68 49 03 52 48 48 89 54 24 48 0F B6 44 24 74 88 44 24 54 0F B6 54 24 75 0F B6 CA 80 E1 1F 0F B6 44 24 55 24 E0 0A C8 80 BD 70 01 00 00 00")  // in FUN_1412a11e0: MOVZX EAX,R14W
CODE(kCodeSupplyFlow_1412a2129, "45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4")  // in FUN_1412a11e0, at supply_flow_1412a2041 + 232: MOVZX R15D,R14W
CODE(kCodeSupplyFlow_1412a2133, "41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9")  // in FUN_1412a11e0, at supply_flow_1412a2041 + 242: MOVZX EAX,R12W
CODE(kCodeSupplyFlow_1412a2193, "66 44 89 7C 24 50 66 44 89 64 24 52")  // in FUN_1412a11e0, at supply_flow_1412a223a + -167: MOV word ptr [RSP + 0x50],R15W
CODE(kCodeSupplyFlow_1412a2208, "41 0F B7 CF 46 0F B6 24 29 45 0F B6 EC")  // in FUN_1412a11e0, at supply_flow_1412a223a + -50: MOVZX ECX,R15W
SIG(kSigSupplyFlow_1412a223a, "0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 46 0F BF 0C 71 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: MOVZX EAX,word ptr [RSP + 0x70]
SIG(kSigSupplyFlow_1412a22c3, "41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: MOVZX ECX,R15W
SIG(kSigSupplyFlow_1412a22dd, "41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: MOVZX EAX,R15W
SIG(kSigSupplyFlow_1412a2309, "41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: MOVZX EAX,R15W
SIG(kSigSupplyFlow_1412a2437, "44 89 6D 94 85 FF 7E 5C 4C 8B 7D 88")  // in FUN_1412a11e0: MOV dword ptr [RBP + -0x6c],R13D
SIG(kSigSupplyFlow_1412ab62d, "41 22 C1 C3 49 8B 40 08 48 3B 42 08 74 ?? 0F 9C C0 C3 41 0F B6 40 1C 3A 42 1C 75 ?? 0F B7 42 18 66 41 39 40 18 0F 92 C0 C3")  // in FUN_1412ab5b0: MOVZX EAX,word ptr [RDX + 0x18]
SIG(kSigSupplyFlow_1412ab631, "41 22 C1 C3 49 8B 40 08 48 3B 42 08 74 ?? 0F 9C C0 C3 41 0F B6 40 1C 3A 42 1C 75 ?? 0F B7 42 18 66 41 39 40 18 0F 92 C0 C3")  // in FUN_1412ab5b0: CMP word ptr [R8 + 0x18],AX
SIG(kSigSupplyFlow_1412ab6bf, "41 22 C2 C3 49 8B 40 08 48 3B 42 08 74 ?? 0F 9C C0 C3 41 0F B6 40 1C 3A 42 1C 75 ?? 0F B7 42 18 66 41 39 40 18 0F 92 C0 C3")  // in FUN_1412ab640: MOVZX EAX,word ptr [RDX + 0x18]
SIG(kSigSupplyFlow_1412ab6c3, "41 22 C2 C3 49 8B 40 08 48 3B 42 08 74 ?? 0F 9C C0 C3 41 0F B6 40 1C 3A 42 1C 75 ?? 0F B7 42 18 66 41 39 40 18 0F 92 C0 C3")  // in FUN_1412ab640: CMP word ptr [R8 + 0x18],AX
SIG(kSigSupplyFlow_1412b0738, "0F B7 42 04 48 8B 4A 48 66 89 44 24 48")  // in FUN_1412b06c0: MOVZX EAX,word ptr [RDX + 0x4]
SIG(kSigSupplyFlow_1412b0740, "66 89 44 24 48 48 8B 42 10 48 2B C1")  // in FUN_1412b06c0: MOV word ptr [RSP + 0x48],AX
SIG(kSigSupplyArea_14157e56e, "66 89 AB 28 FF FF FF 80 3D ?? ?? ?? ?? 00")  // in FUN_14157e400: MOV word ptr [RBX + -0xd8],BP
SIG(kSigSupplyArea_14157f980, "41 0F B7 10 49 81 C0 D8 00 00 00 48 8B 03")  // in FUN_14157f950: MOVZX EDX,word ptr [R8]
SIG(kSigSupplyArea_140f408ea, "0F B7 02 66 89 01 48 8B 42 08 48 89 41 08")  // in FUN_140f408d0: MOVZX EAX,word ptr [RDX]
SIG(kSigSupplyArea_140f408ed, "66 89 01 48 8B 42 08 48 89 41 08 8B 42 10")  // in FUN_140f408d0: MOV word ptr [RCX],AX
SIG(kSigSupplyArea_140f42a5a, "0F B7 46 C0 66 89 03 48 8B 46 C8 48 89 43 08 8B 46 D0 89 43 10 8B 46 D4 89 43 14 48 8D 4B 18 48 8D 56 D8 E8 ?? ?? ?? ?? 48 8D 4B 30 48 8D 56 F0 E8 ?? ?? ?? ?? 48 8B 56 F0 48 85 D2 74 ?? 89 7E FC 48 8B 0E 48 8B 01 FF 50 10 48 89 7E F0 89 7E F8 48 8B 56 D8 48 85 D2 74 ?? 89 7E E4 48 8B 4E E8 48 8B 01 FF 50 10 48 89 7E D8 89 7E E0 48 81 C6 D8 00 00 00 48 8D 46 C0 49 3B C4")  // in FUN_140f42880: MOVZX EAX,word ptr [RSI + -0x40]
SIG(kSigSupplyArea_140f42a5e, "66 89 03 48 8B 46 C8 48 89 43 08 8B 46 D0 89 43 10 8B 46 D4 89 43 14 48 8D 4B 18 48 8D 56 D8 E8 ?? ?? ?? ?? 48 8D 4B 30 48 8D 56 F0 E8 ?? ?? ?? ?? 48 8B 56 F0 48 85 D2 74 ?? 89 7E FC 48 8B 0E 48 8B 01 FF 50 10 48 89 7E F0 89 7E F8 48 8B 56 D8 48 85 D2 74 ?? 89 7E E4 48 8B 4E E8 48 8B 01 FF 50 10 48 89 7E D8 89 7E E0 48 81 C6 D8 00 00 00 48 8D 46 C0 49 3B C4")  // in FUN_140f42880: MOV word ptr [RBX],AX
SIG(kSigSupplyArea_140f42b3b, "0F B7 46 C0 66 89 03 48 8B 46 C8 48 89 43 08 8B 46 D0 89 43 10 8B 46 D4 89 43 14 48 8D 4B 18 48 8D 56 D8 E8 ?? ?? ?? ?? 48 8D 4B 30 48 8D 56 F0 E8 ?? ?? ?? ?? 48 8B 56 F0 48 85 D2 74 ?? 89 7E FC 48 8B 0E 48 8B 01 FF 50 10 48 89 7E F0 89 7E F8 48 8B 56 D8 48 85 D2 74 ?? 89 7E E4 48 8B 4E E8 48 8B 01 FF 50 10 48 89 7E D8 89 7E E0 48 81 C6 D8 00 00 00 48 8D 46 C0 49 3B C5")  // in FUN_140f42880: MOVZX EAX,word ptr [RSI + -0x40]
SIG(kSigSupplyArea_140f42b3f, "66 89 03 48 8B 46 C8 48 89 43 08 8B 46 D0 89 43 10 8B 46 D4 89 43 14 48 8D 4B 18 48 8D 56 D8 E8 ?? ?? ?? ?? 48 8D 4B 30 48 8D 56 F0 E8 ?? ?? ?? ?? 48 8B 56 F0 48 85 D2 74 ?? 89 7E FC 48 8B 0E 48 8B 01 FF 50 10 48 89 7E F0 89 7E F8 48 8B 56 D8 48 85 D2 74 ?? 89 7E E4 48 8B 4E E8 48 8B 01 FF 50 10 48 89 7E D8 89 7E E0 48 81 C6 D8 00 00 00 48 8D 46 C0 49 3B C5")  // in FUN_140f42880: MOV word ptr [RBX],AX
SIG(kSigSupplyArea_1412ae7de, "0F B7 08 48 8D 50 18 4C 69 C1 D8 00 00 00")  // in FUN_1412ae720: MOVZX ECX,word ptr [RAX]
SIG(kSigSupplyArea_140f44c19, "41 0F B7 6D 00 4C 69 F5 D8 00 00 00")  // in FUN_140f44b90: MOVZX EBP,word ptr [R13]
SIG(kSigSupplyArea_140f50c9a, "41 0F B7 36 48 69 EE D8 00 00 00 48 03 AF 38 01 00 00")  // in FUN_140f50be0: MOVZX ESI,word ptr [R14]
SIG(kSigSupplyArea_1412abb6c, "41 0F B7 55 00 4C 8D 04 89 48 8B 8C 24 A8 00 00 00")  // in FUN_1412ab950: MOVZX EDX,word ptr [R13]
SIG(kSigSupplyArea_1412abbfd, "41 0F B7 4D 00 4C 8D 04 80 8B 45 10")  // in FUN_1412ab950: MOVZX ECX,word ptr [R13]
SIG(kSigSupplyArea_14129a1bd, "45 0F B7 07 0F 10 45 00 48 8B 54 24 60")  // in FUN_14129a150: MOVZX R8D,word ptr [R15]
SIG(kSigSupplyArea_14129a236, "0F B7 12 4C 8D 0C 80 41 8B 06 45 33 F6")  // in FUN_14129a150: MOVZX EDX,word ptr [RDX]
// The land paths (NOTES.md V11): each change of tools/province_limit_paths.txt, generated by
// tools/code_sites.py; the pattern starts at the change (province_limit_paths.inc gives its length).
SIG(kSigLandPath_140e9dde6, "66 45 89 44 D5 00 48 8B D6 48 8D 4C 24 58")  // in FUN_140e9d990: MOV word ptr [R13 + RDX*0x8],R8W the start node's own id
SIG(kSigLandPath_140e9df5e, "66 41 83 39 00 76 ?? 48 85 C0 75 ??")  // in FUN_140e9d990: CMP word ptr [R9],0x0 (debug assert) the popped node is set
SIG(kSigLandPath_140e9e542, "45 0F B7 44 FD 00 66 45 85 C0 74 ??")  // in FUN_140e9d990: MOVZX R8D,word ptr [R13 + RDI*0x8] the neighbour's node: own id (visited test; pushed again when cheaper)
SIG(kSigLandPath_140e9e548, "66 45 85 C0 74 ?? 49 8B 44 FD 10 48 3B D8")  // in FUN_140e9d990: TEST R8W,R8W test r8w,r8w
SIG(kSigLandPath_140e9e621, "44 0F B7 45 98 66 45 89 44 FD 00 8B 85 B8 00 00 00")  // in FUN_140e9d990: MOVZX R8D,word ptr [RBP + -0x68] the neighbour's id (the int at rbp-0x68)
SIG(kSigLandPath_140e9e626, "66 45 89 44 FD 00 8B 85 B8 00 00 00")  // in FUN_140e9d990: MOV word ptr [R13 + RDI*0x8],R8W the neighbour's node: own id
SIG(kSigLandPath_140e9e632, "66 41 89 44 FD 02 49 89 5C FD 10 48 03 D3")  // in FUN_140e9d990: MOV word ptr [R13 + RDI*0x8 + 0x2],AX the neighbour's node: parent (eax = the popped province)
SIG(kSigLandPath_140e9ad5f, "45 0F B7 F8 3B E9 0F 85 ?? ?? ?? ??")  // in FUN_140e9ad40: MOVZX R15D,R8W movzx r15d,r8w
SIG(kSigLandPath_140e9b599, "41 0F B7 2E F3 0F 10 35 ?? ?? ?? ??")  // in FUN_140e9b530: MOVZX EBP,word ptr [R14] the goal's own id
SIG(kSigLandPath_140e9b62c, "45 0F B7 76 02 8B D5 45 85 F6 0F 84 ?? ?? ?? ??")  // in FUN_140e9b530: MOVZX R14D,word ptr [R14 + 0x2] the goal's parent
SIG(kSigLandPath_140e9b6c9, "45 0F B7 74 CF 02 45 85 F6 0F 85 ?? ?? ?? ??")  // in FUN_140e9b530: MOVZX R14D,word ptr [R15 + RCX*0x8 + 0x2] the next parent
SIG(kSigLandPath_140e9ca35, "8B 95 A4 00 00 00 4C 8D 4C 24 30 C1 E2 10 03 D0")  // in FUN_140e9c9f0: MOV EDX,dword ptr [RBP + 0xa4] .. ADD EDX,EAX: the cost cache's key (eax = the country)
SIG(kSigLandPath_140e9d590, "8B 56 08 4C 8D 4D 48 C1 E2 10 41 03 97 A4 00 00 00")  // in FUN_140e9d520: MOV EDX,dword ptr [RSI + 0x8] .. ADD EDX,dword ptr [R15 + 0xa4]: the move cache's key
// The naval distances (NOTES.md V14): each change of tools/province_limit_naval.txt, generated by
// tools/code_sites.py; the pattern starts at the change (province_limit_naval.inc gives its length).
SIG(kSigNavalNode_140ab07c0, "99 2B C2 D1 F8 41 8D 1C 00 89 5C 24 30")  // in FUN_140ab0770: CDQ; SUB EAX,EDX; SAR EAX,0x1: (N-1)N / 2 unsigned (shr eax,1)
SIG(kSigNavalNode_140ab0d4f, "D1 F8 45 8B C8 4C 8B B5 D0 02 00 00")  // in FUN_140ab0770: SAR EAX,0x1: the matrix write's index: m(m-1) / 2 unsigned
SIG(kSigNavalNode_140dd3374, "46 0F BF 14 41 44 0F BF 0C 59 45 85 D2 78 3D 45 85 C9 78 38")  // in FUN_140dd3090: FUN_140dd3090: MOVSX R10D,[RCX+R8*2]; MOVSX R9D,[RCX+RBX*2]; TEST/JS x2
SIG(kSigNavalNode_140dd33aa, "D1 F8 2B C8 49 8B 83 A8 02 00 00 03 CA 48 63 C9 0F B7 1C 48")  // in FUN_140dd3090: SAR EAX,0x1
SIG(kSigNavalNode_140ef106d, "44 0F BF 14 41 49 63 C0 44 0F BF 04 41 45 85 D2 78 49 45 85 C0 78 44")  // in FUN_140ef1040: FUN_140ef1040: MOVSX R10D,[RCX+RAX*2]; MOVSXD RAX,R8D; MOVSX R8D,[RCX+RAX*2]; TEST/JS x2
SIG(kSigNavalNode_140ef10a6, "D1 F8 2B C8 49 8B 83 A8 02 00 00 03 CA 48 63 C9 0F B7 04 48")  // in FUN_140ef1040: SAR EAX,0x1
SIG(kSigNavalNode_140f1fece, "44 0F BF 14 41 46 0F BF 04 71 45 85 D2 78 3C 45 85 C0 78 37")  // in FUN_140f1fe80: FUN_140f1fe80: MOVSX R10D,[RCX+RAX*2]; MOVSX R8D,[RCX+R14*2]; TEST/JS x2
SIG(kSigNavalNode_140f1ff03, "D1 F8 2B C8 48 8B 87 A8 02 00 00 03 CA 48 63 C9 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 3B C1 0F 8E ?? ?? ?? ??")  // in FUN_140f1fe80: SAR EAX,0x1
SIG(kSigNavalNode_140f1ff91, "44 0F BF 1C 41 46 0F BF 04 71 45 85 DB 78 3C 45 85 C0 78 37")  // in FUN_140f1fe80: FUN_140f1fe80: MOVSX R11D,[RCX+RAX*2]; MOVSX R8D,[RCX+R14*2]; TEST/JS x2
SIG(kSigNavalNode_140f1ffc6, "D1 F8 2B C8 48 8B 87 A8 02 00 00 03 CA 48 63 C9 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 3B C1 7E ??")  // in FUN_140f1fe80: SAR EAX,0x1
SIG(kSigNavalNode_1412a0bf8, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 48 45 85 C9 78 43 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF")  // in FUN_14129fe60: FUN_14129fe60: MOVSX R10D,[RCX+RAX*2]; MOVSXD RAX,R14D; MOVSX R9D,[RCX+RAX*2]; TEST/JS x2
SIG(kSigNavalNode_1412a0c2a, "44 0F B6 3C 10 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB")  // in FUN_14129fe60: SAR EAX,0x1
SIG(kSigNavalNode_1412a0ec3, "44 0F BF 14 41 46 0F BF 0C 71 45 85 D2 78 48 45 85 C9 78 43 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: FUN_14129fe60: MOVSX R10D,[RCX+RAX*2]; MOVSX R9D,[RCX+R14*2]; TEST/JS x2
SIG(kSigNavalNode_1412a0ef2, "D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 75 ??")  // in FUN_14129fe60: SAR EAX,0x1
SIG(kSigNavalNode_1412a1f88, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 48 45 85 C9 78 43 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF")  // in FUN_1412a11e0: FUN_1412a11e0 (the copy): as 1412a0bf8
SIG(kSigNavalNode_1412a1fba, "46 0F B6 3C 38 45 0F B6 E7 41 80 E4 01 74 ?? 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 0F 85 ?? ?? ?? ?? 4C 8B 5C 24 60 0F B7 44 24 70 41 3B C6 75 ?? 33 C0 EB ?? 48 8B 4D A8 48 8B 89 C0 02 00 00 44 0F BF 14 41 49 63 C6 44 0F BF 0C 41 45 85 D2 78 ?? 45 85 C9 78 ?? 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 E4 74 ?? 41 0F B7 CE 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C6 41 80 CF 01 48 8B 4C 24 30 44 88 3C 01 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C6 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? 44 0F B7 BD 68 01 00 00 4C 8B 64 24 70 48 8B 95 50 01 00 00 49 83 C5 08 4C 3B 6D B0 0F 85 ?? ?? ?? ?? 49 BB 09 E1 D1 C6 11 6B F1 29 48 8B 8A 78 02 00 00 48 89 4D B0 48 63 82 84 02 00 00 48 8D 04 81 48 89 45 D8 48 3B C8 0F 84 ?? ?? ?? ?? 4C 8B 6C 24 30 66 0F 1F 84 00 00 00 00 00 48 63 01 4C 69 D0 E8 00 00 00 4C 03 92 B8 00 00 00 4D 63 72 04 43 F6 04 2E 02 0F 85 ?? ?? ?? ?? 4C 8B 8A 30 02 00 00 47 0F B7 04 71 66 45 85 C0 78 ?? 41 0F B7 C0 EB ?? 48 8B 82 48 02 00 00 42 0F B7 04 70 66 85 C0 0F 88 ?? ?? ?? ?? 48 8B 92 60 02 00 00 0F B7 C0 49 0F BF CF 0F B7 04 42 66 39 04 4A 0F 85 ?? ?? ?? ?? 45 0F B7 FE 66 45 85 C0 78 ?? 41 0F B7 C4 66 45 39 04 41 75 ?? 45 32 C9 EB ?? 41 B1 01 49 8B 4A 50 48 0F AF CB")  // in FUN_1412a11e0: SAR EAX,0x1
SIG(kSigNavalNode_1412a2253, "44 0F BF 14 41 46 0F BF 0C 71 45 85 D2 78 48 45 85 C9 78 43 45 8B C1 45 3B D1 45 0F 4C C2 41 8B D0 41 33 D1 41 33 D2 41 8D 40 FF 41 0F AF C0 D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: FUN_1412a11e0 (the copy): as 1412a0ec3
SIG(kSigNavalNode_1412a2282, "D1 F8 41 8B C8 4C 8B 4D A8 41 0F AF 89 A0 02 00 00 2B C8 41 2B C8 03 CA 48 63 C9 49 8B 81 A8 02 00 00 0F B7 04 48 EB ?? B8 FF FF 00 00 48 69 C0 A0 86 01 00 49 03 C3 48 89 44 24 40 45 84 ED 74 ?? 41 0F B7 CF 48 C1 E1 05 48 03 4D 80 48 8D 54 24 38 E8 ?? ?? ?? ?? 84 C0 75 ?? 41 0F B7 C7 41 80 CC 01 4C 8B 6C 24 30 46 88 24 28 48 C1 E0 05 0F 10 44 24 38 48 8B 4D 80 0F 11 04 08 0F 10 4C 24 48 0F 11 4C 08 10 41 0F B7 C7 89 45 A4 48 8D 55 A4 48 8D 4D 00 E8 ?? ?? ?? ?? 48 8B 3D ?? ?? ?? ?? 48 8B 1D ?? ?? ?? ?? EB ?? 4C 8B 6C 24 30 48 8B 95 50 01 00 00 48 8B 4D B0 48 83 C1 04 48 89 4D B0 48 3B 4D D8 4C 8B 64 24 70 44 0F B7 BD 68 01 00 00 49 BB 09 E1 D1 C6 11 6B F1 29 0F 85 ?? ?? ?? ?? 48 63 45 0C 4C 8B 75 00 4D 8D 3C 86 4C 89 BD 68 01 00 00 48 8B 5D 88 44 8B 6C 24 78 4D 3B F7 0F 84 ?? ?? ?? ?? 44 8B 65 A0 90 49 63 36 48 C1 E6 05 48 03 75 80 41 8B FD 44 8D 6F 01 41 3B FC 0F 85 ?? ?? ?? ??")  // in FUN_1412a11e0: SAR EAX,0x1
// The AI searches (NOTES.md V12, V13): each change of tools/province_limit_ai.txt, generated by
// tools/code_sites.py; the pattern starts at the change (province_limit_ai.inc gives its length).
SIG(kSigAiSearch_1413989e4, "66 44 89 5D B2 66 89 4D B0 80 3D ?? ?? ?? ?? 00")  // in FUN_141398580: MOV word ptr [RBP + -0x4e],R11W; MOV word ptr [RBP + -0x50],CX: the start entry: mov [rbp-0x50],ecx; mov [rbp-0x4d],r11b (depth 0)
SIG(kSigAiSearch_1413989ff, "0F B7 C1 3B C1 74 ?? C6 85 20 02 00 00 00")  // in FUN_141398580: MOVZX EAX,CX (debug assert) the province fits the entry
SIG(kSigAiSearch_141398ba2, "44 0F B7 74 8D B0 48 8B 4D 90 48 83 C1 08")  // in FUN_141398580: MOVZX R14D,word ptr [RBP + RCX*0x4 + -0x50]: the popped province (placed code: the dword and 0xffffff)
SIG(kSigAiSearch_141398d2c, "0F B7 4C 85 B2 66 FF C1 66 83 F9 05")  // in FUN_141398580: MOVZX ECX,word ptr [RBP + RAX*0x4 + -0x4e]: the popped depth, a byte at +3
SIG(kSigAiSearch_141398d45, "66 89 4C 85 B2 66 89 5C 85 B0 80 3D ?? ?? ?? ?? 00")  // in FUN_141398580: MOV word ptr [..-0x4e],CX; MOV word ptr [..-0x50],BX: the new entry: province dword, then the depth byte
SIG(kSigAiSearch_141398d61, "0F B7 C3 3B C3 74 ?? C6 85 28 02 00 00 00")  // in FUN_141398580: MOVZX EAX,BX (debug assert) the province fits the entry
SIG(kSigAiRailGun_141560815, "66 89 5D 50 C6 45 52 03 48 C7 45 B0 00 00 00 00")  // in FUN_1415607d0: MOV word ptr [RBP + 0x50],BX; MOV byte ptr [RBP + 0x52],0x3: the start entry: province, then depth 3 at +3
SIG(kSigAiRailGun_14156092b, "0F B7 C8 8B D1 48 C1 EA 05 4C 8B 5D C8")  // in FUN_1415607d0: MOVZX ECX,AX; MOV EDX,ECX; SHR RDX,0x5: the popped province's visited bit (placed code: and 0xffffff)
SIG(kSigAiRailGun_141560953, "41 C1 E8 10 45 0F B6 C8 44 89 4D A8 45 0F B7 E2")  // in FUN_1415607d0: SHR R8D,0x10 .. MOVZX R12D,R10W: the popped depth (>> 24) and province (and 0xffffff), placed code
SIG(kSigAiRailGun_141560a9c, "44 0F B6 6D 52 41 8B C5 48 0F AF 05 ?? ?? ?? ??")  // in FUN_1415607d0: MOVZX R13D,byte ptr [RBP + 0x52]: the popped depth at +3
SIG(kSigAiRailGun_141560b44, "66 44 89 4D 58 41 8D 45 FF 88 45 5A")  // in FUN_1415607d0: MOV word ptr [RBP + 0x58],R9W .. MOV byte ptr [RBP + 0x5a],AL: the neighbour's entry: province, then depth at +3
SIG(kSigProvinceIndexRead_141c0362f, "0F B7 0C 48 3B CD 74 ?? F7 DA 45 85 DB")  // in FUN_141c032c0

// --- Ship domains (ship_domains; engine_ship_domains.cpp, NOTES.md U14) ----------------------------
// Where a built ship goes (FUN_140d72900 on 1.20: (naval deployment target, count, line, ?)): every ship
// that comes into being passes it (production lines, ships delivered as equipment, create_ship). Its
// ship branch: the target's design info (+0x28; +0x10 set for ships, else the stockpile: country by tag
// (call +14), its stockpile (+0xf68 at +29) add (call +33)); the target task force (+0xc, the handle
// lookup call +58, -0x10) and its fleet's base province (call +80), else the target's naval base
// province (+0x1c), else the default base (call +97, its province +0x10); the delivery (call +130).
// The function's start from the unwind table.
SIG(kSigShipDeployBranch, "48 8B 43 28 80 78 10 00 75 ?? 48 8D 4B 08 E8 ?? ?? ?? ?? 48 8B 53 20 44 8B C6 48 8B 88 ?? ?? ?? ?? E8 ?? ?? ?? ?? 33 C0 EB ?? 83 7B 0C 00 48 8D 4B 0C 75 ?? 83 79 04 00 74 ?? E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8D 48 F0 8B 43 1C 48 85 C9 74 ?? E8 ?? ?? ?? ?? EB ?? 8B 43 1C 85 C0 75 ?? 48 8B CB E8 ?? ?? ?? ?? 48 85 C0 74 ?? 8B 40 10 85 C0 74 ?? 4D 8B CE 4C 89 7C 24 20 44 8B C6 8B D0 48 8B CB E8")
static const size_t kSigShipDeployCountry = 14, kSigShipDeployStockpileDisp = 29, kSigShipDeployStockpileAdd = 33,
                    kSigShipDeployHandle = 58, kSigShipDeployTfBase = 80, kSigShipDeployDefault = 97, kSigShipDeployDeliver = 130;
// The default naval base (the call at +97): of the bases the country may use (country by tag ptr call +30,
// its base list call +38: +0x18 data, +0x24 count; may use call +74), the highest level (+0x18), the first
// on a tie.
CODE(kCodeShipDefaultBase, "48 89 5C 24 10 48 89 6C 24 18 56 41 56 41 57 48 83 EC 20 4C 8D 79 08 33 F6 49 8B CF 8B EE E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 48 8B 58 18 48 63 40 24 4C 8D 34 C3 49 3B DE 74 ?? 48 89 7C 24 40 48 8B 3B 49 8B D7 48 8B CF E8 ?? ?? ?? ?? 84 C0 74 ?? 8B 4F 18 3B CE 7E")
static const size_t kCodeShipBaseCountry = 30, kCodeShipBaseList = 38, kCodeShipBaseCanUse = 74;
// A naval base by its province (FUN_1411ed920, setting a line's deployment target: the country's base
// manager (call +0, the default base's list getter) and its lookup by province id (call +12)). The
// manager's list (above) holds the bases the map started with; the lookup finds bases built since.
SIG(kSigShipBaseByProvince, "E8 ?? ?? ?? ?? 8B 54 24 60 48 8B C8 E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B D0 48 8B CB E8")
static const size_t kSigShipBaseManager = 0, kSigShipBaseLookup = 12;
// The game's "may use this naval base" (FUN_140eeefe0, mode 1): the province has a naval base (call +6:
// the game's base table by province id) and its area (+0xd0) is the country's (call +53,
// FUN_1407390d0(country by tag (call +36), 0)): a base on another world never passes the second. A
// domain's own bases: a base there and the province controlled by the country.
SIG(kSigShipBaseAccess, "41 83 F9 01 75 ?? E8 ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 48 83 BB ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 48 8B CE E8 ?? ?? ?? ?? 48 8B 9B ?? ?? ?? ?? 33 D2 48 8B C8 E8")
static const size_t kSigShipBaseAccessCall = 6, kSigShipBaseAccessCountry = 36, kSigShipBaseAccessArea = 53;
// A naval line's "Deploy target" list (FUN_141e3b3c0, view): the line (view +0x5f0 at +3, then +0x4f8
// at +10), the theater entries (call +41), the fleet entries (call +58: the country's task forces from
// the fleet list), then the naval bases of the country's area (call +74, the access test's area
// function), each shown if "may use" says so. The builder's start from the unwind table.
SIG(kSigShipDeployList, "49 8B 8E ?? ?? ?? ?? 4C 8B B9 ?? ?? ?? ?? 4C 89 7C 24 ?? 41 83 BE ?? ?? ?? ?? 00 75 ?? 4C 8B CB 4C 8B C7 49 8B D7 49 8B CE E8 ?? ?? ?? ?? 4C 8B CB 4C 8B C7 49 8B D7 49 8B CE E8 ?? ?? ?? ?? 45 33 FF 45 8B EF 33 D2 48 8B CF E8")
static const size_t kSigShipDeployListView = 3, kSigShipDeployListLine = 10, kSigShipDeployListFleets = 58,
                    kSigShipDeployListArea = 74;
// In the fleet entries: the country's task forces (FUN_14071c270(country, out)): its fleets (+0x278,
// count +0x284), each fleet's task forces (call found after the head: `lea rax, [rcx+0xb8]; ret`).
CODE(kCodeShipFleetListCall, "48 8D 54 24 ?? 49 8B C8 E8")
CODE(kCodeShipFleetList, "48 89 5C 24 08 48 89 74 24 18 48 89 54 24 10 57 48 83 EC 30 48 8B F2 48 8B D9 C7 44 24 20 00 00 00 00 48 8B CA E8 ?? ?? ?? ?? C7 44 24 20 01 00 00 00 48 8B BB ?? ?? ?? ?? 48 63 83 ?? ?? ?? ?? 48 8D 1C C7 48 3B FB 74")
CODE(kCodeShipFleetTaskForces, "48 8B 0F E8")
CODE(kCodeFleetTaskForceList, "48 8D 81 ?? ?? ?? ?? C3")
// CSetNavyTheaterGroupForCommand's can-execute (slot 9): a country tag at +0x28, fleets (handles +0x38,
// count +0x44) and task forces (handles +0x50, count +0x5c; minus 0x10) for the theater. The execute
// moves whole fleets as they are and makes one new fleet of the task forces (unless they are one
// fleet's all).
// The map's tooltip of a strategic region (FUN_140e7e970(kind, out text, CStrategicRegion, flag)): the
// only reference to the convoy line of a sea zone's tooltip; its start (the unwind table's) begins
// with this prologue.
ANCHOR(kAnchorProvinceTooltipConvoy, "CONVOY_DOMINANCE_COST_REDUCTION_EXPLANATION")
CODE(kCodeProvinceTooltipStart, "48 8B C4 48 89 58 20 4C 89 40 18 48 89 50 10 55 56 57 41 54 41 55 41 56")
// In it, a sea zone's dominance lines: the region's CNavalRegionDominance (disp at +3), its dominance
// text (FUN_14108d910(dominance, out, country), call +42) and its minimum line (FUN_14108e150(dominance,
// out), call +82). Other tooltips (the zone's map icon) call the two with a zone's dominance as well.
CODE(kCodeTooltipRegionDominance, "49 8B 9F ?? ?? ?? ?? B9 ?? ?? ?? ?? 41 B8 ?? ?? ?? ?? 83 B8 ?? ?? ?? ?? 00 44 0F 4F C1 4C 03 C0 48 8D 95 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 90 48 8B D0 49 8B CE E8 ?? ?? ?? ?? 90 48 8D 8D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 95 ?? ?? ?? ?? 48 8B CB E8")
static const size_t kCodeTooltipRegionDisp = 3, kCodeTooltipRegionDominanceCall = 42, kCodeTooltipRegionMinimumCall = 82;
// The sea zone window's tooltips (CCountryNavalRegionView, an interface's slot 0: (view, element, out)):
// its strategic region at view +0x1d58 (disp at +37), read first; every tooltip of the window (the
// terrain picture, the dominance bar and its marker) is written inside it.
SIG(kSigNavalRegionViewTooltip, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 48 8D 6C 24 A9 48 81 EC B0 00 00 00 49 8B F8 48 8B D9 48 8B 89 ?? ?? ?? ?? 48 85 C9 0F 84 ?? ?? ?? ?? 48 3B 93")
static const size_t kSigNavalRegionViewRegion = 37;
// In it, the terrain picture's text written to the tooltip (an engine std::string): assign(out, text,
// length) (FUN_14012b3c0; the call at +20). Static tooltips (pdx_tooltip in the window's .gui) are
// left to the widget: the method returns 0 for them. An element's name: element +0x60 -> +0x28 (a
// C string; seen in a debug build, checked against the .gui's names before it is trusted).
CODE(kCodeNavalRegionViewAssign, "4C 8B 40 10 48 83 78 18 0F 76 03 48 8B 00 48 8B D0 48 8B CF E8")
static const size_t kCodeNavalRegionViewAssignCall = 20;
// The nearest naval base a task force may use (FUN_140dd3090(task force), 1.20.1): the country's tag
// at +0x1d8 (disp at +20), the base manager's list (only the bases the map started with), each base
// "may use" (kCodeShipDefaultBase's call, found again inside) and the shortest sea distance; returns
// the base's province object (game state +8, slot 1), null if none. The game's own choice of a home
// base for an automated fleet, and of where a task force goes back to.
SIG(kSigShipNearestBase, "40 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 58 4C 8D B9 ?? ?? ?? ?? 48 8B F9 49 8B CF 41 BC FF FF 00 00 45 33 ED E8")
static const size_t kSigShipNearestBaseTag = 20;
// A fleet's home base set (FUN_140dc38b0(fleet, CProvince*, flag), 1.20.1): every path (a task force
// put into a fleet, the reserve fleet's move, the automated base, the home base command's execute)
// ends here; it stores the province at fleet +0xd8 (`mov [rbx+0xd8], r14`, checked inside).
SIG(kSigFleetSetHomeBase, "48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 81 EC 80 00 00 00 41 0F B6 F8 4C 8B F2 48 8B D9 33 F6 89 75")
CODE(kCodeFleetSetHomeBaseStore, "4C 89 B3 D8 00 00 00")
// A task force's (or a ship's) speed in a province (FUN_140c90120(out, task force, ship, stats, fleet,
// province, flag), 1.20.1): the stats' naval speed (disp at +32; a task force's stats are its slowest
// ship's) times (1 + its speed modifiers and the province's region bonus), at least 10%; the province
// the task force's own when none is given (disp at +0x38). Its three callers: the task force's speed
// (a virtual, times NAVAL_SPEED_MODIFIER), the UI's, and the task force's stats refresh.
SIG(kSigNavalSpeed, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 48 8B 5C 24 68 49 8B F1 49 8B 81 ?? ?? ?? ?? 4D 8B D0 48 89 01")
static const size_t kSigNavalSpeedStat = 32, kSigNavalSpeedProvince = 0x38;
// May an air wing use an air base (FUN_140fe4940(CAirWing, CAirBase), 1.20.1)? Asked by the air
// transfer command's can-execute and four other callers. A base: a land one has its CState at
// +0x68, a carrier's its ship's handle at +0x60 (the base kind FUN_140fea180 reads them so). A wing's
// equipment at +0x1d8 (its designs, {CEquipmentVariant*, amount}, at +0x20 / +0x2c of that).
SIG(kSigAirWingMayUseBase, "40 53 56 57 48 83 EC 20 48 8B F9 48 8B F2 48 81 C1 ?? ?? ?? ?? 83 39 00 75 06 83 79 04 00 74 ?? E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8D 88 ?? ?? ?? ?? E8")
// May a quick-deploy plane type deploy at an air base (FUN_141f0dd80(entry, base), 1.20.1): planes in
// stock and the planes fit the base's kind (land, carrier, submarine carrier). Asked by the base's
// quick-deploy buttons (shown when yes), the plane type list's entries and their tooltip. The entry's
// equipment type at +8.
SIG(kSigAirQuickDeployFits, "48 89 74 24 10 57 48 83 EC 20 48 8B FA 48 8B F1 48 8B D1 48 8B 09 E8 ?? ?? ?? ?? 85 C0 7E ?? 48 89 5C 24 30 33 DB 48 39 5F 68 75 ?? 39 5F 60 75 09 39 5F 64 75 04 8B C3 EB 09 48 8D 4F 60 E8")
// Does an unlocked wing type need a plane design's type (FUN_140cb0a20(type, unit types), 1.20.1; the
// plane design check's "Unbuildable plane variant")? A CSubUnitDefinition's flags at +0x5a8, its need
// at +0x310 (disp at +86; the lookup call at +95), looked up by the design's type (disp at +79).
SIG(kSigSubUnitNeedsType, "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 20 48 8B 5A 20 48 8B F1 48 63 42 2C 48 8D 2C C3 48 3B DD 74 ?? 0F 1F 84 00 00 00 00 00 48 8B 3B 80 BF ?? ?? ?? ?? 00 74 ?? 48 8B 87 ?? ?? ?? ?? 48 85 86 ?? ?? ?? ?? 74 ?? 4C 8B 86 ?? ?? ?? ?? 48 8D 8F ?? ?? ?? ?? 48 8D 54 24 38 E8")
static const size_t kSigSubUnitNeedsTypeKey = 79, kSigSubUnitNeedsTypeNeed = 86, kSigSubUnitNeedsTypeLookup = 95;
// The need's lookup (FUN_1410980f0(need, out, type)): by the type's archetype (+disp at +3), found
// only when the archetype's byte +0x10 is set; the need an array of {key, amount} (16 bytes) at +8,
// its count at +0x14; the amount (+8 of the entry) out, else 0.
CODE(kCodeSubUnitNeedLookup, "4D 8B 88 ?? ?? ?? ?? 41 80 79 10 00 74 ?? 48 63 41 14 45 33 C0 85 C0 7E ?? 4C 8B 59 08 4C 8B D0 49 8B C3 33 C9 4C 39 08 74 ?? 41 FF C0 48 FF C1 48 83 C0 10 49 3B CA 7C")
// The plane type list's entry update (FUN_142049ad0(entry, base), 1.20.1; CPlaneTypeSelectionEntry):
// the base stored at +0x58 (disp8 at +32), the plane type read at +disp8 (+48); its background enabled
// when the quick-deploy check says yes.
SIG(kSigQuickDeployEntryUpdate, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 30 48 8B E9 48 89 51 58 48 83 C1 60 4C 8B F2 E8 ?? ?? ?? ?? 48 8B 4D 50 48 8B F8 4C 8B 00 49 8B 98 B0 00 00 00 E8")
static const size_t kSigQuickDeployEntryBase = 32, kSigQuickDeployEntryType = 48;
// A base's quick-deploy button update (FUN_1420c7020(button), 1.20.1; CWingQuickDeployWidget): the
// quick-deploy check (call at +33) of its plane type (+disp8 at +32) and base (+disp8 at +25), then the
// button enabled or disabled.
SIG(kSigQuickDeployButtonUpdate, "48 89 5C 24 08 57 48 83 EC 20 48 8B D9 48 83 C1 30 E8 ?? ?? ?? ?? 48 8B 53 28 48 8B F8 48 8B 4B 20 E8 ?? ?? ?? ?? 48 8B 17 48 8B CF 84 C0 74 11")
static const size_t kSigQuickDeployButtonBase = 25, kSigQuickDeployButtonType = 32, kSigQuickDeployButtonFits = 33;
// A fleet without a theater into the country's first one (FUN_1415b6f60(manager, fleet), 1.20.1; none:
// one made, FUN_1415b71f0(manager)): the theaters' count at +disp8 (+8), their list at +disp8 (+39);
// the make call at +15, the add (FUN_141659450(theater, fleet)) jumped to at +31 and +54.
SIG(kSigTheaterDefault, "40 53 48 83 EC 20 83 79 ?? 00 48 8B DA 75 15 E8 ?? ?? ?? ?? 48 8B D3 48 8B C8 48 83 C4 20 5B E9 ?? ?? ?? ?? 48 8B 41 ?? 48 8B D3 48 8B 00 48 8B C8 48 83 C4 20 5B E9")
static const size_t kSigTheaterDefaultCount = 8, kSigTheaterDefaultData = 39, kSigTheaterDefaultNew = 15,
                    kSigTheaterDefaultAdd = 31, kSigTheaterDefaultAdd2 = 54;
// The add: the fleet's theater (call +19: `mov rax, [rcx+disp32]; ret`), then the theater's fleets
// (count +disp8 at +45, list +disp8 at +53).
CODE(kCodeTheaterAdd, "48 89 5C 24 18 55 48 83 EC 20 48 8B E9 48 8B DA 48 8B CA E8 ?? ?? ?? ?? 4C 8B C0 48 85 C0 0F 84 ?? ?? ?? ?? 33 D2 48 3B C5 74 ?? 8B 48 ?? 85 C9 7E ?? 48 8B 40")
static const size_t kCodeTheaterAddGetter = 19, kCodeTheaterAddCount = 45, kCodeTheaterAddData = 53;
static const size_t kSigTheaterAddGetter = kCodeTheaterAddGetter;
CODE(kCodeFleetTheater, "48 8B 81 ?? ?? ?? ?? C3")
// The country's fleet update (FUN_1407471c0(country), 1.20.1, at setup): a fleet without a theater to
// the default (call +10), the country's theater manager at +disp32 (+6).
SIG(kSigCountryFleetUpdate, "48 8B D7 48 8B 8E ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 83 C3 08 49 3B DE 75")
static const size_t kSigCountryFleetUpdateManager = 6, kSigCountryFleetUpdateCall = 10;
// The country's daily update (FUN_1407303a0(country), 1.20.1; its profiler zone's name, lea at +0x32;
// one caller, the game's daily loop on the main thread).
ANCHOR(kAnchorCountryDaily, "country.daily")
// The map mode change (FUN_140ab9e60(dispatcher, mode, flag), 1.20.1; CMapModeDispatcher): mode 3
// asks a DLC first.
SIG(kSigMapModeSet, "40 56 41 55 41 57 48 83 EC 40 45 0F B6 E8 8B F2 4C 8B F9 83 FA 03 75 ?? B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 75")
// The map mode bar's click (FUN_141614310(bar, button), 1.20.1; CMapModesInterface): the slot's mode
// from the bar's table, the dispatcher from its getter (call +0), the change (call +16).
SIG(kSigMapBarClick, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 30 48 8B F9 48 8B DA 48 8B 89 ?? ?? ?? ?? E8 ?? ?? ?? ?? 0F B6 F0 48 8B CB 48 8B 03 FF 90 ?? ?? ?? ?? 84 C0 74 ?? 0F B6 83 ED 00 00 00")
CODE(kCodeMapBarClickSet, "E8 ?? ?? ?? ?? 8B 96 ?? ?? ?? ?? 45 33 C0 48 8B C8 E8")
static const size_t kCodeMapBarClickSetGetter = 0, kCodeMapBarClickSetCall = 17;
// The map mode bar's setup (FUN_141614ed0(bar), 1.20.1): its root window stored at +disp32 (+69), the
// first lookup (an icon's) through the root's vtable +disp32 (+79); the buttons' lookup (container,
// name, 1) through +disp8 (kCodeMapBarFind +10); windows through the first one.
SIG(kSigMapBarSetup, "40 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 F8 48 81 EC 08 01 00 00 4C 8B E9 33 FF 44 8B E7 89 7D 50 48 8B 81 ?? ?? ?? ?? 48 8B 88 ?? ?? ?? ?? 48 8B 01 49 8D 95 ?? ?? ?? ?? 45 33 C0 FF 50 60 49 89 85 ?? ?? ?? ?? 48 8B 08 4C 8B 89")
static const size_t kSigMapBarSetupRoot = 69, kSigMapBarSetupIconSlot = 79;
CODE(kCodeMapBarFind, "41 B0 01 48 8D 54 24 ?? FF 50 ??")
static const size_t kCodeMapBarFindSlot = 10;
// The naval outliner's theater rows (FUN_14191e3a0, 1.20.1): the player's theater manager (+disp32
// at +10), its list (getter call +14: `lea rax, [rcx+disp8]; ret`, {data, count at +0xc}).
SIG(kSigOutlinerTheaters, "80 7D 58 00 74 01 CC 48 8B 8B ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B 38 48 63 40 0C")
static const size_t kSigOutlinerTheatersManager = 10, kSigOutlinerTheatersList = 14;
CODE(kCodeTheaterListGetter, "48 8D 41 ?? C3")
// The map mode bar's tooltip provider (FUN_141613820(bar + 0x28, button, out), 1.20.1): a button of
// slot i (its index from the button) is the bar's +disp32 (+4) or +disp32 (+14) table entry (the
// normal and the selected button), the text from the slot's mode, +disp32 (+33).
SIG(kSigMapBarTooltip, "4C 89 44 24 18 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 48 FC FF FF 48 81 EC B8 04 00 00 4D 8B E8 48 8B DA 48 8B F9 C7 85 00 04 00 00 00 00 00 00 48 3B 91 ?? ?? ?? ?? 0F 85")
// In the bar's setup, each slot button gets the bar's click listener (its +disp32 (+18) list, +8 add)
// and the tooltip provider (bar + 0x28) through its vtable +disp32 (+44).
CODE(kCodeMapBarSetTooltip, "48 8B 06 41 8B D6 48 8B CE FF 90 ?? ?? ?? ?? 48 8D 8E ?? ?? ?? ?? 48 8B 01 49 8D 55 ?? FF 50 08 48 8B 06 48 8B 55 ?? 48 8B CE FF 90")
static const size_t kCodeMapBarSetTooltipSlot = 44;
CODE(kCodeMapBarTooltipTables, "4A 39 9C F7 ?? ?? ?? ?? 74 0E 4A 39 9C F7 ?? ?? ?? ?? 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? 42 8B 94 B7")
static const size_t kCodeMapBarTooltipButtons = 4, kCodeMapBarTooltipSelected = 14, kCodeMapBarTooltipModes = 33;
// A theater selected for the naval UI (in CSetNavyTheaterGroupForCommand's execute, 1.20.1): the in-game
// UI's global (rip-relative at +3), its selection through its vtable +disp32 (+61), the select call
// (FUN_140bc1ab0(selection, theater): the theater's handle +8 stored at selection +0x44c) at +71.
SIG(kSigTheaterSelect, "48 8B 1D ?? ?? ?? ?? 48 85 DB 74 ?? 48 8B 03 48 8B CB FF 90 A0 00 00 00 8B 08 41 8B 17 3B CA 74 ?? 85 C9 74 ?? 85 D2 74 ?? 48 8B C8 E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8B 03 48 8B CB FF 90 B8 00 00 00 49 8B D4 48 8B C8 E8")
static const size_t kSigTheaterSelectGlobal = 3, kSigTheaterSelectSlot = 61, kSigTheaterSelectCall = 71;
CODE(kCodeTheaterSelect, "40 53 48 83 EC 30 48 8B D9 48 85 D2 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00 48 8B 42 08")
// The Navy Overview's fleet rows (FUN_1417a6480, 1.20.1; CCountryMilitaryOverview): the country's
// fleets collected by the fleet list (FUN_14071c270(country, out), ship_domains' kSigShipDeployList's)
// (call at +8; out {data, ..., count at +0xc}), one row each.
SIG(kSigNavyOverviewFleets, "48 8D 54 24 40 48 8B C8 E8 ?? ?? ?? ?? 90 48 63 74 24 4C 48 8D 4C 24 30 E8")
static const size_t kSigNavyOverviewFleetsCall = 8;
// A fleet's admiral set (FUN_140dc3c20(fleet, leader), 1.20.1; the leader's handle +8 stored at the
// fleet's +0xb0, exact: another setter of the same shape has other offsets): from the set-fleet-leader and theater admiral commands, the AI and the game.
SIG(kSigFleetSetLeader, "48 89 5C 24 18 48 89 74 24 20 57 48 83 EC 30 83 B9 B0 00 00 00 00 48 8B FA 48 8B F1 75 09 83 B9 B4 00 00 00 00 74")
static const size_t kSigFleetSetLeaderField = 17;
// has_character_flag's evaluate (CCharacterFlagTrigger, vtable slot 22): the scope's character (call
// +32), its flags (call +45: `lea rax, [rcx+disp32]; ret`), the flag looked up by token (call +57:
// FUN_140d21700(flags, token): entries of 0x30 bytes at +8, the token at +8 of each, count +0x14).
CODE(kCodeCharacterFlagEval, "48 89 5C 24 08 57 48 83 EC 20 48 8B DA 4C 8B C2 48 8D 54 24 40 48 8B F9 E8 ?? ?? ?? ?? 48 8B CB E8 ?? ?? ?? ?? 48 85 C0 74 ?? 48 8B C8 E8 ?? ?? ?? ?? 8B 54 24 40 48 8B C8 E8")
static const size_t kCodeCharacterFlagEvalScope = 32, kCodeCharacterFlagEvalFlags = 45, kCodeCharacterFlagEvalLookup = 57,
                    kCharacterFlagEvalSlot = 22;
// The scope's character (FUN_14057dbb0): its handle at +0x50, resolved through the character tables.
CODE(kCodeScopeCharacter, "48 83 C1 50 83 39 00 75 09 83 79 04 00 75 03 33 C0 C3 E9")
// every_navy_leader puts each admiral (CNavyLeader) into its scope (vtable slot 26, a thunk: `mov rcx,
// r8; mov r8b, 1; jmp`, the jump at +6): the admiral's character handle +disp32 (+3) into the scope's
// +0x50 (FUN_140583e50).
static const size_t kEveryNavyLeaderScopeSlot = 26, kCodeNavyLeaderScopeThunkJump = 6;
CODE(kCodeNavyLeaderScopeThunk, "49 8B C8 41 B0 01 E9")
CODE(kCodeNavyLeaderCharacter, "48 8B 87 ?? ?? ?? ?? 48 89 43 50")
CODE(kCodeCharacterFlags, "48 8D 81 ?? ?? ?? ?? C3")
CODE(kCodeFlagLookup, "48 63 41 14 45 33 C9 85 C0 7E ?? 4C 8B 59 08")
// The leader pickers' search filter (FUN_141b647e0(picker, leader), 1.20.1): false leaves the leader
// out of the list (the fleet commander picker, the army's and others share it). The fleet commander
// picker's fleet handle at +0x1e08 (its assign handler builds CSetFleetLeaderCommand from it).
SIG(kSigLeaderPickerFilter, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 60 48 8B F2 48 8B D9 48 83 B9 ?? ?? ?? ?? 00 75 07 B0 01")
// Promoting a ship captain to admiral (CUpgradeShipCaptainCommand, execute vtable slot 10,
// FUN_1411ed320 on 1.20.1): the captain's handle +0x28, promoted in place (FUN_1414f1160(captain, 2, ..)).
CODE(kCodeUpgradeCaptain, "40 53 48 83 EC 60 48 89 74 24 58 48 8B F1 4C 89 64 24 48 48 83 C1 28")
static const size_t kUpgradeExecuteSlot = 10;
// The navy leader maker FUN_14072f880(country) (1.20.1), as the hire command's execute
// (CCreateUnitLeaderCommand, slot 10) calls it for kind 2 (the call at +11); the promotion calls it too.
CODE(kCodeHireAdmiral, "8B 46 2C 48 8B CF 83 F8 02 75 ?? E8")
static const size_t kCodeHireAdmiralMake = 11;
CODE(kCodeTheaterFleetCanExec, "83 79 28 00 7E ?? 83 79 44 00 75 ?? 83 79 5C 00 0F 95 C0 C3")
// The list's naval base entries (in the builder): an entry made (the pool's count at +3; the size at
// +14, operator new call +18, the constructor (entry, gui, window) call +44), filled with its base (the
// pool's data at +3; call +33), then sorted (up to 32: call +24; more: call +9). The pool is a CPdxArray
// at the window: data, capacity +8, count +0xc, allocator +0x10 (vtable +8 alloc(size, 8), +0x10 free).
CODE(kCodeShipListEntryNew, "45 39 AE ?? ?? ?? ?? 0F 8C ?? ?? ?? ?? B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 89 44 24 ?? 48 85 C0 74 ?? 4D 8B C6 48 8B 54 24 ?? 48 8B C8 E8")
CODE(kCodeShipListEntrySet, "49 8B 86 ?? ?? ?? ?? 48 8B 0C 03 41 FF C5 48 83 C3 08 48 89 9D ?? ?? ?? ?? 48 8B 46 18 4A 8B 14 E0 E8")
CODE(kCodeShipListSortSmall, "4C 8D 24 FE 48 83 FF 20 7F ?? 44 0F B6 85 ?? ?? ?? ?? 49 8B D4 48 8B CE E8")
CODE(kCodeShipListSortLarge, "4C 8B C7 49 8B D4 48 8B CE E8 ?? ?? ?? ?? 90 48 81 7C 24 ?? 00 02 00 00")
static const size_t kCodeShipListEntryCount = 3, kCodeShipListEntrySize = 14, kCodeShipListEntryAlloc = 18,
                    kCodeShipListEntryCtor = 44, kCodeShipListEntryData = 3, kCodeShipListEntrySetCall = 33,
                    kCodeShipListSortSmallCall = 24, kCodeShipListSortLargeCall = 9;
// CIsOnContinentTrigger's evaluate (slot 22): province -> its map province (+0x30) -> its continent
// (disp32 at +7), compared with the database's (getter call +11) entry for the trigger's token
// (lookup call +22).
CODE(kCodeContinentRead, "48 8B 40 30 48 8B 98 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 56 58 48 8B C8 E8 ?? ?? ?? ?? 48 3B D8 0F 94 C0")
static const size_t kCodeContinentDisp = 7, kCodeContinentDb = 11, kCodeContinentLookup = 22;

// --- camera_range (NOTES.md Part T; addresses 1.20) -----------------------------------------------
// The engine camera's set-up (FUN_142358c50(cam, fov, aspect, near, far)): `mov rcx, rbx; movss
// [rbx+0x1b0], xmm0 (far); movss [rbx+0x1a4], xmm4 (fov); movss [rbx+0x1a8], xmm2 (aspect); movss
// [rbx+0x1ac], xmm3 (near)`. The far plane (4000, a constant) is read back by the projection's rebuild.
SIG(kSigCameraFar, "48 8B CB F3 0F 11 83 ?? ?? 00 00 F3 0F 11 A3 ?? ?? 00 00 F3 0F 11 93 ?? ?? 00 00 F3 0F 11 9B ?? ?? 00 00 C7 83")
static const size_t kSigCameraFarDisp = 7, kSigCameraFovDisp = 15, kSigCameraAspectDisp = 23, kSigCameraNearDisp = 31;
// The map camera's constructor (FUN_1412f3690): `mov [r14+0x6d0], eax (min height); cvttss2si eax,
// [rip+CAMERA_MAX_HEIGHT]; mov word [r14+0x6d8], 0; mov [r14+0x6d4], eax (max height)`.
SIG(kSigCameraMaxHeight, "41 89 86 ?? ?? 00 00 F3 0F 2C 05 ?? ?? ?? ?? 66 41 C7 86 ?? ?? 00 00 00 00 41 89 86 ?? ?? 00 00")
static const size_t kSigCameraMaxHeightInsn = 7;

// --- spirit_views (NOTES.md U28.10; addresses 1.20.1) ------------------------------------------------
// The Officer Corps' spirit view builder FUN_141dace80(controller, ?, officer corps window, prefix):
// "<prefix>_spirit" -> the idea category type, "<prefix>_spirits_view" -> the view (controller +8), its
// "spirit_grid" (controller +0x10), an entry per idea category of that type from "<slot>_entry", added
// to the grid. Called for army, navy, air (controllers at the window +0x618/+0x658/+0x698). Function start.
SIG(kSigSpiritViewBuild, "48 8B C4 48 89 58 08 48 89 50 10 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 ?? 48 81 EC ?? ?? ?? ?? 0F 29 70 ?? 49 8B F9 49 8B F0 4C 8B F1 45 33 ED 44 89 6D ?? 49 8B D1 48 8D 4D ?? E8 ?? ?? ?? ?? C7 45 ?? 04 00 00 00")
// In the builder (r14: the controller, rsi: the window, rbx: the view): the view found by name,
// FindWindow(window, &name, true, true) (the call at +14); the grid in it, FindGridBox(view, &name, true,
// true) (the call at +14, stored at controller + disp8 at +22); the old grid's entries destroyed,
// ClearGrid(grid) (the field disp8 at +3, the call at +9).
CODE(kCodeSpiritViewFind, "41 B1 01 45 0F B6 C1 48 8D 55 ?? 48 8B CE E8 ?? ?? ?? ?? 49 89 46 08")
CODE(kCodeSpiritGridFind, "41 B1 01 45 0F B6 C1 48 8D 55 ?? 48 8B CB E8 ?? ?? ?? ?? 49 89 46 ??")
CODE(kCodeSpiritGridClear, "49 8B 4E ?? 48 85 C9 74 06 E8 ?? ?? ?? ??")
static const size_t kCodeSpiritFindCall = 14, kCodeSpiritGridField = 22, kCodeSpiritClearField = 3, kCodeSpiritClearCall = 9;
// An entry: its name is the slot's name (slot + disp8 at +3) and "_entry"; made by the entry
// constructor FUN_141dac0a0(mem, ?, name, callback, slot, idea category, controller) (the call at +58),
// then added to the controller's grid: `mov r8b, 1; mov rdx, r12; mov rcx, [r14 + disp8 (+9)]; call`.
CODE(kCodeSpiritEntryMake, "48 8D 56 ?? 4C 8D 05 ?? ?? ?? ?? 48 8D 4D ?? E8 ?? ?? ?? ?? 90 41 83 CF 02 44 89 7D ?? 4C 89 74 24 30 48 89 5C 24 28 48 89 74 24 20 4C 8D 4D ?? 4C 8B C0 48 8B 55 ?? 48 8B CF E8 ?? ?? ?? ??")
CODE(kCodeSpiritEntryAdd, "41 B0 01 49 8B D4 49 8B 4E ?? E8 ?? ?? ?? ??")
static const size_t kCodeSpiritSlotName = 3, kCodeSpiritEntryCtor = 58, kCodeSpiritAddField = 9;

// --- ship_domains: the Officer Corps' admirals and captains by domain (NOTES.md U29; addresses 1.20.1) ----
// The Officer Corps setup FUN_14179a5d0(view): the view's root (the call at +39), officer_core_view in it
// by name (FindWindow(root, &name, true, true), the call at +91; the name's length 0x11 at the end), then
// its buttons in that by name. Function start.
SIG(kSigOfficerCorpsSetup, "48 89 5C 24 08 48 89 74 24 10 55 57 41 54 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? 48 81 EC ?? ?? ?? ?? 48 8B F1 45 33 E4 E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? 48 89 4C 24 30 48 C7 44 24 38 11 00 00 00")
static const size_t kSigOfficerCorpsRootCall = 39, kSigOfficerCorpsFindWindowCall = 91;
// In the setup: FindButton(officer_core_view, &name, false, true) (the call at +14; five of them, the
// same function), and its roster windows: pointers from the view + disp32 (at +3), five of them.
CODE(kCodeOfficerCorpsFindButton, "41 B1 01 45 33 C0 48 8D 54 24 ?? 49 8B CF E8 ?? ?? ?? ?? 48 89 86 ?? ?? 00 00")
CODE(kCodeOfficerCorpsSubWindows, "48 8D 8E ?? ?? 00 00 E8 ?? ?? ?? ?? B2 01 48 8B C8 E8")
static const size_t kCodeOfficerCorpsFindButtonCall = 14, kCodeOfficerCorpsSubWindowsDisp = 3, kOfficerCorpsSubWindows = 5;
// A button's click FUN_142321e10(button, force, ?): when pressed (+0xb0 == 1) or forced, its observers
// (the observable at +0x80) get the click event, the button at +0x18 of it. Function start.
SIG(kSigButtonClick, "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D 6C 24 ?? 48 81 EC ?? ?? ?? ?? 4D 8B F8 48 8B F9 41 B6 01 83 B9 ?? ?? ?? ?? 01 74 ?? 84 D2 75 ?? 40 32 F6 EB ?? 41 0F B6 F6 E8")
// CShipCaptainWindow's items (vtable slot 9, FUN_141b5ab00(window, out list, country, ?)): every ship of
// the country (FUN_140734580), each as the ship + disp8 (at +6 of the entry shape); the list: data,
// capacity +8, count +0xc.
CODE(kCodeCaptainListStart, "48 89 5C 24 08 48 89 6C 24 18 48 89 54 24 10 56 57 41 54 41 56 41 57 48 83 EC ?? 0F 29 74 24 ?? 49 8B F0 4C 8B F2")
CODE(kCodeCaptainListEntry, "49 8B 07 48 8D 58 ?? 48 85 C0 49 0F 44 DC 49 63 46 0C 41 8B 4E 08")
static const size_t kCaptainListSlot = 9, kCodeCaptainListEntryOffset = 6;
// The captain and admiral windows' "is open" (vtable slot 5, CShipCaptainWindow FUN_141b61180 and
// CNavyLeaderWindow FUN_141b611d0): their GUI window (+0x6c0 / +0x678) shown. The buttons' handlers ask it
// before toggling the window.
CODE(kCodeRosterWindowIsOpen, "40 53 48 83 EC 20 48 8B D9 48 8B 89 ?? ?? 00 00 48 85 C9 74 ?? 48 8B 01 FF 90 ?? ?? 00 00 84 C0")
static const size_t kRosterWindowIsOpenSlot = 5;

// --- [diagnostics] distance_pairs (NOTES.md V17; addresses 1.20.1) -----------------------------------------
// FUN_140ab3de0(map, out, a, b): the distance between provinces a and b (0 if equal; their positions at
// the province objects' +0xb0, x wrapped by the map width), via FUN_1425768b0. Function start.
SIG(kSigProvinceDistance, "40 53 48 83 EC 30 48 8B DA 4C 8B D9 45 3B C1 75 10 48 C7 02 00 00 00 00 48 8B C2 48 83 C4 30 5B C3 48 89 7C 24 40 41 83 F9 01 7C 19 44 3B 89 ?? ?? 00 00")

// FUN_1412af0c0(supply, out, province, &country, memo): supply's cheapest node for a province (the record
// [supply+0x58] + [supply+0x40][province] * 0xd8, its 16-byte entries at +0x30, count +0x3c; the nodes at
// [supply+0xb8], 0xe8 bytes each, count +0xc4), via FUN_140ef0b80 per entry. Function start.
SIG(kSigSupplyCheapestNode, "44 89 44 24 18 48 89 54 24 10 41 54 41 55 41 56 41 57 48 83 EC 78 4C 8B E2 4C 8B E9 BA A0 86 01 00 48 8D 4C 24 38 4D 8B F9 E8")

// --- map_distance: the map's fixed-point square root (NOTES.md V17; addresses 1.20.1) ----------------------
// FUN_1425768b0(out, squared): the root of a squared pixel distance (an int; 0 if not positive; from 2^21
// up the root of squared >> 10, shifted left by 5), calling FUN_1425767d0 (the calls at +0x41, +0x70).
// The whole function.
SIG(kSigMapDistance, "40 53 48 83 EC 20 48 8B D9 85 D2 7F 10 48 C7 01 00 00 00 00 48 8B C1 48 83 C4 20 5B C3 F7 C2 00 00 E0 FF 74 34 8B C2 48 8D 4C 24 40 48 C1 E8 0A 48 8D 54 24 48 48 69 C0 A0 86 01 00 48 89 44 24 40 E8 ?? ?? ?? ?? 48 8B 08 48 8B C3 48 C1 E1 05 48 89 0B 48 83 C4 20 5B C3 48 63 C2 48 8B D3 48 69 C8 A0 86 01 00 48 89 4C 24 40 48 8D 4C 24 40 E8 ?? ?? ?? ?? 48 8B C3 48 83 C4 20 5B C3")
static const size_t kSigMapDistanceCalls[] = {0x41, 0x70};
// FUN_1425767d0(&x, out): values up to 10000 times 100 (the root then * 10000 / 100000), from 3e9 down by
// 100 per step (the root then * 10 per step), calling FUN_142579040 (at +0x28, +0xb1). The whole function.
SIG(kSigFixedSqrtScale, "40 57 48 83 EC 20 48 8B FA 48 8B 11 48 81 FA 10 27 00 00 7F 46 48 6B C2 64 48 8D 54 24 48 48 8D 4C 24 40 48 89 44 24 40 E8 ?? ?? ?? ?? 48 69 08 10 27 00 00 48 B8 09 E1 D1 C6 11 6B F1 29 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 D0 48 8B C7 48 89 17 48 83 C4 20 5F C3 48 89 5C 24 38 41 B9 00 5E D0 B2 33 DB 48 89 54 24 30 49 3B D1 7C 35 49 B8 09 E1 D1 C6 11 6B F1 29 0F 1F 40 00 48 69 CA E8 03 00 00 49 8B C0 FF C3 48 F7 E9 48 C1 FA 0E 48 8B C2 48 C1 E8 3F 48 03 D0 49 3B D1 7D DE 48 89 54 24 30 48 8D 54 24 40 48 8D 4C 24 30 E8 ?? ?? ?? ?? 48 8B 00 85 DB 7E 10 8B CB 90 48 8D 04 80 48 03 C0 48 83 E9 01 75 F3 48 8B 5C 24 38 48 89 07 48 8B C7 48 83 C4 20 5F C3")
static const size_t kSigFixedSqrtScaleCalls[] = {0x28, 0xb1};
// FUN_142579040(&x, out): Newton's method from x/2 (5-decimal fixed point, a 64-bit divide each step) until
// the square is within 1% of x. The whole function (src/fixed_sqrt.h follows it step for step).
SIG(kSigFixedSqrtRoot, "40 53 4C 8B 19 48 8B DA 49 83 FB 01 7F 0C 48 C7 02 00 00 00 00 48 8B C2 5B C3 48 89 6C 24 10 48 B8 FF FF FF FF FF FF FF 7F 48 89 74 24 18 48 BE 09 E1 D1 C6 11 6B F1 29 48 89 7C 24 20 BF FF FF FF FF 4C 3B D8 7D 20 49 69 CB A0 86 01 00 48 8B C6 48 F7 E9 4C 8B C2 49 C1 F8 0F 49 8B C0 48 C1 E8 3F 4C 03 C0 EB 03 4C 8B C7 49 69 CB E8 03 00 00 48 8B C6 48 BD FE FF FF FF FF FF FF 7F 48 F7 E9 4C 8B CA 49 C1 F9 0E 49 8B C1 48 C1 E8 3F 4C 03 C8 49 8B C8 4F 8D 14 00 49 0F AF C8 48 8B C6 48 F7 E9 48 8B CA 48 C1 F9 0E 48 8B C1 48 C1 E8 3F 48 03 C8 49 2B CB 4D 85 D2 74 18 48 8D 04 29 48 83 F8 FC 77 0E 48 69 C1 A0 86 01 00 48 99 49 F7 FA EB 03 48 8B C7 4C 2B C0 49 3B C9 7F 0B 49 8B D1 48 F7 DA 48 3B CA 7D 05 48 85 C0 75 A3 48 8B 7C 24 20 48 8B C3 48 8B 74 24 18 48 8B 6C 24 10 4C 89 03 5B C3")

// --- nearest_buildings: a country's table of each province's nearest building (NOTES.md V18; 1.20.1) -------
// FUN_140f24b70(table): no items (+0x24) -> FUN_140f1f5e0 (the reset); else for p = 1 .. count (+0x3c) - 1:
// table[p] (+0x30) = the first item (+0x18, province at +0x10) with distance < 0x1869e7960 and strictly
// nearer than those before, distance by FUN_140f27070 (the call at +0x94). The whole function.
SIG(kSigNearestRebuild, "40 56 48 83 EC 40 83 79 24 00 48 8B F1 75 0A 48 83 C4 40 5E E9 ?? ?? ?? ?? 4C 89 64 24 38 4C 63 61 3C 4C 89 74 24 28 41 BE 01 00 00 00 4D 3B E6 0F 8E B6 00 00 00 48 89 5C 24 58 48 B9 60 79 9E 86 01 00 00 00 48 89 6C 24 60 48 89 7C 24 68 4C 89 6C 24 30 45 33 ED 4C 89 7C 24 20 45 8B FE 90 48 8B 46 30 48 8B D9 49 8B FD 4E 89 2C F8 48 63 6E 24 48 85 ED 7E 51 66 0F 1F 84 00 00 00 00 00 48 8B 46 18 48 8D 4C 24 50 41 8B D6 4C 8B 04 F8 45 8B 40 10 E8 ?? ?? ?? ?? 48 8B 44 24 50 48 3B C3 7D 13 48 8B 4E 30 48 8B D8 48 8B 46 18 48 8B 04 F8 4A 89 04 F9 48 FF C7 48 3B FD 7C C2 48 B9 60 79 9E 86 01 00 00 00 41 FF C6 49 FF C7 4D 3B FC 7C 8D")
static const size_t kNearestRebuildDistanceCall = 0x94;
// FUN_140f27070(out, a, b): the distance of two provinces: the naval distance (FUN_140ef1040) of their sea
// nodes (+0xc8 when +0xd2 & 3) or ids, else the map distance (FUN_140ef0b80). Static map data only.
SIG(kSigNearestDistance, "48 89 5C 24 08 48 89 6C 24 18 56 57 41 56 48 83 EC 30 4C 8B 15 ?? ?? ?? ?? 4C 8B F1 48 63 EA 49 63 F8 83 FD 01 7C 16 41 3B AA 74 02 00 00 7D 0D 4D 8B 8A 68 02 00 00 49 8D 14 E9")

// --- theatre_queries: the AI theatres' naval base queries (NOTES.md V19; 1.20.1) ---------------------------
// The loop in FUN_1410ea960 (it starts 0x345 before this pattern) over a country's and its allies' naval
// base items (R15 the position, [RBP-0x61] the end; items with +0x18 > 0, province at +0x10): the query
// FUN_140d59c70(region [RSI+0x120], &tag [RBP-0x65], province, 1) is the E8 at +0x3f, then the province
// object of the answer and the check FUN_140f20210; the first that passes ends the loop.
SIG(kSigTheatreBaseLoop, "49 8D 1C C7 48 89 5D 9F 4C 3B FB 74 ?? 48 8B C3 49 8B 1F 83 7B 18 00 7E ?? 8B 5B 10 48 8D 79 08 48 8B 07 8B D3 48 8B CF FF 10 48 89 45 E7 41 B1 01 44 8B C3 48 8D 55 9B 48 8B 8E 20 01 00 00 E8 ?? ?? ?? ?? 48 8B 17 4C 8B 02 8B D0 48 8B CF 41 FF D0 48 85 C0 74 ?? 4C 8B C8 4C 8B 45 E7 BF 03 00 00 00 8B D7 48 8B 4D 6F E8 ?? ?? ?? ?? 84 C0 74 ?? 48 8B 4D A7 48 8B 45 9F 49 83 C7 08 4C 3B F8 75 ??")
static const size_t kTheatreBaseCallOffset = 0x3f;
static const size_t kTheatreBaseLoopFromStart = 0x345;
// FUN_140d59c70(region, &tag, province, flag): the province of the region (+0xb0, count +0xbc) nearest to
// `province` by naval distance among those the tag's country has an item in (flag 1). Reads only.
SIG(kSigTheatreBaseQuery, "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 EC 50 83 B9 BC 00 00 00 00 45 0F B6 E9 41 8B F8 48 8B E9 0F 84 ?? ?? ?? ?? 48 8B CA 45 33 E4 E8 ?? ?? ?? ?? 48 8B C8 E8")

// --- ai_state_resources: a state's resources summed for the AI (NOTES.md V21; 1.20.1) ---------------------
// FUN_140a26000(state, sums, tooltip, resource): for each resource type, FUN_140a20750 (the state's amount)
// and FUN_140a25d00, added into sums. ai_theatres.daily (FUN_1410e2bd0) calls it per state of an area.
SIG(kSigAiStateResourceSums, "48 89 5C 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 81 EC F0 00 00 00 4D 8B E1 4D 8B E8 48 8B E9 48 8D 4C 24 40")
// FUN_140d0f510(list, state): the state's record in a country's list (country +0x11f8; +0x710 the
// pointers, count +0x71c; record +0x80 the state), by a linear scan; null if none. A leaf; reads only.
SIG(kSigAiStateRecordFind, "48 8B 81 10 07 00 00 48 63 89 1C 07 00 00 4C 8D 04 C8 49 3B C0 74 1E 66 0F 1F 84 00 00 00 00 00 48 8B 08 48 3B 91 80 00 00 00 74 0C")
// FUN_140d0e440(record, int64* out) and FUN_140d15ef0(record, int64* out): two factors of the record's state
// (fixed point, 100000 = 1), written to *out and returned; the second through FUN_1412b9910. Read only.
SIG(kSigAiStateRecordFactorA, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 40 48 8B 99 80 00 00 00 48 8B FA 48 8B F1 E8 ?? ?? ?? ?? 48 8D 8B 20 01 00 00 48 8B 90 B0 03 00 00 E8")
SIG(kSigAiStateRecordFactorB, "48 89 5C 24 10 57 48 83 EC 20 48 8B B9 80 00 00 00 48 8B DA 48 85 FF 74 4A 48 8D 8F CC 00 00 00 E8 ?? ?? ?? ?? 48 8B C8 E8 ?? ?? ?? ?? 4C 8B C7 48 8D 54 24 30")

// --- ticks_per_frame: the tick command and its poster (NOTES.md V22; 1.20.1) -----------------------------
// FUN_140f88c10, the tick command's execute (it ignores its this): the hour FUN_1401f3670 on the game state
// (mov rbp,[0x1433e3b30], this pattern, at +0x113 from the start) unless the session's state is 0xb, then
// the multiplayer lag check (game state +0xf8 the players, count +0x104). engine_events hooks the execute
// (ev_hourly_tick); ticks_per_frame hooks the hour.
SIG(kSigTickExecuteHour, "48 8B 2D ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 88 00 00 00 48 8B C8 E8 ?? ?? ?? ?? 83 F8 0B 74 ?? 48 8B CD E8")
static const size_t kTickExecuteHourFromStart = 0x113;
static const size_t kTickExecuteStateCall = 0x1a;  // call FUN_1407774c0 (returns +0x30, the state)
static const size_t kTickExecuteHourCall = 0x27;   // call FUN_1401f3670 (the hour; hooked)
// FUN_1402068d0(game state, frame seconds): posts a tick command when due (game state +0x4bc the speed,
// +0x4c0 paused, +0x4b8 the accumulator). The speed's divisor from the table [0x1433ec500] (count
// [0x1433ec50c], mov ecx at +0x2f; mov rax at +0x46), or with no table 2.0, 0.5, 0.2, 0.1, 0.0; 0 = a tick
// every frame.
SIG(kSigTickPoster, "48 89 5C 24 10 48 89 74 24 18 57 48 83 EC 70 0F 29 74 24 60 0F 29 7C 24 50 44 0F 29 44 24 40 0F 28 F9 48 8B F1 8B 81 BC 04 00 00 45 0F 57 C0 8B 0D ?? ?? ?? ?? 33 FF 85 C9 74 ?? FF C9 85 C0 79 ?? 8B C7 48 63 C8 48 8B 05")
static const size_t kTickPosterSpeedCount = 0x2f;
static const size_t kTickPosterSpeedTable = 0x46;

// --- supply_inactive: supply's hourly update, per country (NOTES.md V20; 1.20.1) --------------------------
// FUN_140f4d4c0(supply, hourly): the tick calls it with dl = 1 (FUN_140f492c0: mov dl,1; jmp), the load,
// startup and tag changes with 0. supply +0x108: the per-country entries (8-byte pointers, count +0x114;
// entry +0x78 the country, country +0x484 its count of owned states); +0x120: the records (800 bytes each,
// count +0x12c). Each hour, in its stages: the reset of every record, then per country that owns a state
// the record's fill, the entry's rebuild, the record's build, the flow search, the merge into the provinces.
SIG(kSigSupplyHourly, "48 8B C4 88 50 10 48 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 98 48 81 EC 68 01 00 00 0F 29 70 A8 0F 29 78 98")
// FUN_1412b1160(record): the record reset (sets +0x1a8 = -1, empties its lists).
SIG(kSigSupplyRecordReset, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B D9 48 83 C1 40 E8 ?? ?? ?? ?? 48 8D 8B B8 00 00 00 E8 ?? ?? ?? ?? 33 F6")
// FUN_1412b2170(record, supply, entry) and FUN_1412b51f0(record, supply, entry): the record's fill (stages).
SIG(kSigSupplyRecordFillA, "4C 89 44 24 18 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC 88 00 00 00 0F 29 74 24 70 48 8B DA 4C 8B F1")
SIG(kSigSupplyRecordFillB, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B F1 49 8B D8 48 83 C1 40 48 8B FA E8 ?? ?? ?? ?? 4C 8B C3 48 8B D7 48 8B CE")
// FUN_1412aedb0(record, supply, entry, records) and FUN_1412babe0(record, supply, entry, records): the
// record's fill, run serially between the two stages.
SIG(kSigSupplyRecordFillC, "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 41 56 48 83 EC 20 49 8B 78 78 4D 8B F1 48 8B DA 83 7F 08 00 75 04 33 C0 EB 09")
SIG(kSigSupplyRecordFillD, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B 99 08 03 00 00 49 8B F1 48 63 B9 14 03 00 00 48 C1 E7 04 48 03 FB 48 3B DF")
// FUN_1412c1e20(entry): the entry's own rebuild; FUN_1412c1f30(entry): the record's build (arms +0x1a8).
SIG(kSigSupplyEntryRebuild, "40 57 48 83 EC 30 48 8B 41 78 48 8B F9 83 B8 84 04 00 00 00 7F 69 80 3D ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00")
SIG(kSigSupplyRecordBuild, "40 56 48 83 EC 30 48 8B 41 78 48 8B F1 83 B8 84 04 00 00 00 7F 69 80 3D ?? ?? ?? ?? 00 0F 84 ?? ?? ?? ?? 80 3D ?? ?? ?? ?? 00")
// FUN_1412c0970(record, entry): a stage between the build and the search.
SIG(kSigSupplyRecordPrepare, "48 8B C4 48 89 50 10 48 89 48 08 53 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 78 4C 8B 7A 78 48 8D 2D ?? ?? ?? ?? 8B 3D ?? ?? ?? ??")
// FUN_1412b62d0(entry, supply +0x138): after the search, from the record's supply areas (+0xb8) and the
// search's result, clears and refills the entry's +0xe8 and appends the deliveries to the record's +0x100
// (count +0x10c; FUN_1412b4d10), which FUN_1412bb870 then enters into their targets, serially. Called by its
// own stage every hour (FUN_140f441b0 / FUN_140f511e0); the record's reset empties +0x100 before it.
SIG(kSigSupplyDeliveries, "48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 4C 8B E1 48 8B 59 78 48 83 C3 08")
// FUN_1412bc170(entry, supply +0x120): per country, serially from the hourly update; for each of the
// entry's units (+0x38, 16-byte items): its convoy demand in the country's convoy pool (country +0x1200,
// FUN_141bb4c50 -> FUN_1410abf40; rationed by FUN_1410ab7a0 when the demand exceeds the convoys), and its
// entry in the list of the supply area it stands in (record +0xb8, area +0xb8, by tag).
SIG(kSigSupplyUnits, "4C 8B DC 49 89 53 10 49 89 4B 08 53 55 56 57 41 56 48 81 EC A0 00 00 00 80 3D ?? ?? ?? ?? 00 48 8B FA 4D 89 63 D0 48 8B E9 4C 8B 61 78")
// FUN_1412af910(record, supply, entry, records): the flow search job (returns unless +0x1a8 != -1).
SIG(kSigSupplyFlowJob, "4C 89 4C 24 20 4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC B8 00 00 00 49 8B D9 49 8B F8 48 8B F2 4C 8B F9 83 B9 A8 01 00 00 FF 0F 84 ?? ?? ?? ??")
// A country's flags read in FUN_140276xxx (at 0x140276ff6): a country object (the call before), then
// `mov rcx,[rax+0x230]` (+3: the country's pointer to its CScriptFlags, the same layout as the global
// flags) and the flag lookup FUN_140d21700(flags, token) (E8 at +10). Checked in game: the token of a flag
// set_country_flag set is there. (FUN_140300ac0, +0x110 through FUN_140dbf860, is a character's.)
SIG(kSigCountryFlagsUse, "8B 55 87 48 8B 88 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 85 C0 0F 84 ?? ?? ?? ?? 0F BF 40 28 66 85 C0 0F 84")
static const size_t kCountryFlagsPtrDisp = 6, kCountryFlagsLookupCall = 10;

#undef CODE
#undef SIG
#undef ANCHOR
