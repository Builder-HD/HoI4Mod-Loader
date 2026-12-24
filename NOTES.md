# NOTES: findings for hoi4_loader

Addresses below are for orientation in the named build only. Code uses the signatures in
`src/signatures.h`, never addresses.

## Executables analysed (copies only)

| File in game folder | Build string | SHA-256 | Size | PE link time (UTC) | File date |
|---|---|---|---|---|---|
| `hoi4.exe` | `v1.19.3.0.c01a` | `2d939e60d31aa15aeb70a9f6d4abd88b568b2f657990f0eeb9020e04f55221f8` | 55,778,424 | 2026-09-09 09:15 | 2026-10-10 |
| `hoi4.exe.backup` | `v1.19.2.0.a729` | `870ebf1f615262facca48a3b947775c41f0a5338f3068c40958209f5c41c65ad` | 55,680,632 | 2026-06-29 14:22 | 2026-07-10 |

**`hoi4.exe.backup` is NOT vanilla 1.19.3.** Evidence:
- Its embedded build string is `v1.19.2.0.a729`. The current exe's `v1.19.3.0.c01a` matches
  `hoi4_rev.txt` (`c01a3d507f10…`).
- It is a different compile: different PE timestamp, entry point, image size, PDB GUID
  (`3bdd6708…` vs `fc828413…`), and every section differs.
- The version resource is useless for this: it says `1.0` in both files.
- Most likely `universal-checksum-patcher.exe` saved this backup when it patched 1.19.2 in July.
  Steam's 1.19.3 update then replaced `hoi4.exe` and left the stale backup, and the patcher was
  re-run on 2026-10-10.
- It is probably an unpatched 1.19.2, but that can't be confirmed locally, and 1.19.2 isn't the
  build in use. So it was not added to `loader_config.ini` at first.
- **2026-11-12:** both 1.19.2 hashes (the table below) are now listed in `loader_config.ini`, at the
  owner's request ("nothing major changed"). The signatures and code shapes added since October
  (create_army's 1.19.4.2 shapes, add_to_army, railways, time_control, province buildings) were
  never checked on 1.19.2 or 1.19.3; on those builds each feature whose patterns do not match
  stays off (fail safe).

**What universal-checksum-patcher changes (verified 2026-10-12):**
- On 2026-10-12 22:54 the game folder's `hoi4.exe` was replaced. The file is
  `v1.19.2.0.a729`, sha256 `0de7bdfa278347209fe67c134b9b321f2beab38dd107bc5397f1ab1f6e8d0998`,
  the same size as `hoi4.exe.backup`. Only `hoi4.exe` changed; `hoi4_rev.txt` still says 1.19.3.
- It differs from `hoi4.exe.backup` by **exactly one byte**, at file offset `0x16e0fa`
  (VA `0x14016ecfa`). The backup has `85 C0 0F 94 C3` (`test eax,eax; sete bl`, after a call
  comparing a computed checksum string with a stored one). The new file has `31 C0 0F 94 C3`
  (`xor eax,eax; sete bl`): the comparison always reports "equal".
- So that file is a **checksum-patched 1.19.2**, and `hoi4.exe.backup` is the unpatched 1.19.2.
- The 1.19.3 exe carries the same patch: pattern `E8 ?? ?? ?? ?? 31 C0 0F 94 C3` matches once,
  at `0x14016f205` (call) / `0x14016f20a` (patched byte). Unpatched builds have no match for
  that pattern; the `85 C0` form appears about 30 times as ordinary code.
- **Consequence:** a patched exe differs from its vanilla build only in that byte, so every
  loader signature behaves identically on both. The vanilla 1.19.3 hash would be the 1.19.3
  copy with that byte reverted, but that is unverified until a Steam-original 1.19.3 file is
  available.

| Build | State | SHA-256 |
|---|---|---|
| 1.19.2 | unpatched (`hoi4.exe.backup`) | `870ebf1f615262facca48a3b947775c41f0a5338f3068c40958209f5c41c65ad` |
| 1.19.2 | checksum-patched (game folder 22:54 to 23:01) | `0de7bdfa278347209fe67c134b9b321f2beab38dd107bc5397f1ab1f6e8d0998` |
| 1.19.3 | checksum-patched (game folder until 22:54) | `2d939e60d31aa15aeb70a9f6d4abd88b568b2f657990f0eeb9020e04f55221f8` |
| **1.19.3** | **vanilla, from Steam "Verify integrity" at 23:01** | `7dc947be34970da1e1c787bcddbe7f62b610ff258aebf8f06aa8b348f3a031d5` |
| **1.19.4.2** | **vanilla (`v1.19.4.2.2da5`), Steam update of 2026-11-05** | `bccc62909b6a1ec2c1d5a46ef18608e4d0c7cdc89ad341b7402a23c40f7a8037` |
| **1.19.5** | **vanilla (`v1.19.5.0.7c6c`), Steam update of 2026-11-12** | `709f916afbebcfe64a26678702691aeb40945d206074c2a80de8e9d601fce148` |
| **1.20** | **vanilla (`v1.20.0.0.8873`), Steam update of 2026-11-19** | `1beb2a38fe2d747e5b7adb9b9648e350b0b851845dd228ffb87d2d2ac1b63a9f` |
| **1.20.1** | **vanilla (`v1.20.1.0.0fd1`), Steam update of 2026-11-26** | `b6eac19f0ebf966a2bf2025c0fd1baa187468e4078ad15bcfbb712a26f65e432` |

**What changed from 1.19.4.2 to 1.19.5 (compared 2026-11-13):**
- No checksum patch (`E8 ?? ?? ?? ?? 31 C0 0F 94 C3`: 0 matches), so vanilla.
- Same file size as 1.19.4.2 (56,535,160 bytes); only 9,874 bytes differ, almost all in data
  (build strings, version texts).
- `.text` has three changed spots (VA `0x14123d9ed` 2 bytes, `0x14124b944` 424 bytes,
  `0x141256ff5` 1 byte), none within 0x800 bytes of any loader signature; every function keeps
  its address. That is why every signature and code shape matches unchanged.

**What changed from 1.19.5 to 1.20 (compared 2026-11-20):**
- No checksum patch (`E8 ?? ?? ?? ?? 31 C0 0F 94 C3`: 0 matches), so vanilla.
- 56,556,664 bytes (21,504 more than 1.19.5). A real code update: of the 185 signatures and
  anchors, 183 match at a new address (shifts of a few hundred bytes to ~0x3700); 2 keep theirs.
- `tools/check_signatures.py`: 185/185 match exactly once. `tools/check_code_shapes.py`: 97/97 ok.
  No signature or shape needed a change.
- The vanilla files patched at load (`gfx/FX/standardfuncsgfx.fxh`, `gfx/FX/border.shader`,
  `interface/equipmentdesignerview.gui`, `tank_designer_view.gui`, `plane_designer_view.gui`,
  `interface/countrystateview.gui`) still carry the file date 2026-10-15, so they are unchanged
  by this update.
- **Not checked:** struct offsets the code reads outside the code shapes (e.g. table sizes such as
  the equipment stat ids, 0..77 on 1.19.5). Listed as `1.20_vanilla`.
- **In game (2026-11-21, 0.7.0-beta DLL, this config):** `Supported hoi4.exe build: 1.20_vanilla`,
  23 features active, 50 of 50 commands; new game (GER): every game-start self-check passed; at
  speed 5 to 1936.11 the engine on_actions fired (battles, focuses, captures, research, training,
  construction incl. two queued GER military factories typed right); no fault, no crash. The stat
  table size is read at runtime, so that offset is covered.

**What changed from 1.20 to 1.20.1 (compared 2026-11-27):**
- No checksum patch (`E8 ?? ?? ?? ?? 31 C0 0F 94 C3`: 0 matches), so vanilla.
- Same file size as 1.20 (56,556,664 bytes); 1,334 bytes differ in 24 runs: 393 bytes in `.rdata`
  (build and version strings), the rest outside the sections (header and signature). `.text` is
  byte-for-byte identical, so every function keeps its 1.20 address.
- `tools/check_signatures.py`: 185/185 match exactly once. `tools/check_code_shapes.py`: 97/97 ok.
  Every reported address equals the one on 1.20.
- The vanilla files patched at load still carry the file date 2026-10-15, so they are unchanged.
- Listed as `1.20.1_vanilla`; not run in game yet. With identical code, the 1.20 in-game test
  above carries over.

**Vanilla 1.19.3 verified (2026-10-12 23:01):**
- After Steam's "Verify integrity", `hoi4.exe` is `v1.19.3.0.c01a`, the same size as the
  patched 1.19.3.
- It differs from the patched 1.19.3 in **exactly one byte**: file offset `0x16e60a`
  (VA `0x14016f20a`), `0x85` vanilla vs `0x31` patched. That is the patch site identified above.
- The patch pattern `E8 ?? ?? ?? ?? 31 C0 0F 94 C3` has 0 matches in it.
- Added to `loader_config.ini` as `1.19.3_vanilla`; the patched hash stays as
  `1.19.3_checksum_patched`.

**1.19.4.2 added (2026-11-10):**
- Steam updated the game to `v1.19.4.2.2da5` ("Operation Postern") on 2026-11-05. The copy has
  no checksum patch (`E8 ?? ?? ?? ?? 31 C0 0F 94 C3`: 0 matches), so it is vanilla.
- `tools/check_signatures.py`: all 46 signatures and anchors match exactly once.
- `tools/check_code_shapes.py`: everything from before create_army passed unchanged. Three
  create_army shapes did not, and were adapted (NOTES Part G1):
  - `kCodeBorderWarSetLeader`: same instructions, other registers (army in rbx, vtable in rax);
    the register bytes are now wildcards.
  - `kCodeCharacterOwnerCheck`: `mov rdi,rax` instead of `mov rsi,rax`; wildcard.
  - `CSetArmyLeaderCommand` slot 9 (can execute) was restructured: new checks first, then the
    same two `can_change_leader` calls (the target army, then the general's current army via
    `+0x1048`). New `kCodeSetLeaderCheck1194`, searched inside the function when the old shape
    does not match at its start; its led-group field must equal is_leading_army's.
  - `set_leader` (`0x140c4b460`) and `can_change_leader` (`0x140c41310`) themselves are
    unchanged, and so are all fields read: army leader +0x88, border war +0x1b0, deploying
    +0x199/+0x19a, withdrawing +0x19b, characters +0x6a8, owner +0x68.
- After that: 31 of 31 shapes ok. The wildcarded shapes still accept the old bytes and the old
  check shape is tried first, so 1.19.3 and 1.19.2 resolve as before; they could not be
  re-run there (the copies are gone).
- Added to `loader_config.ini` as `1.19.4.2_vanilla`. A checksum-patched 1.19.4.2 is not listed
  (no copy); the loader prints its line in `loader.log` if one is used.

Tools: Ghidra 12.1.4 headless (full auto-analysis of the 1.19.3 copy, then read-only xref and
decompile scripts), a Python PE parser, and `tools/check_signatures.py`.

## How the game reads script files (1.19.3)

1. **Imports.** `KERNEL32`: `CreateFileW`, `CreateFileA`, `ReadFile`, `GetFileSize(Ex)`,
   `SetFilePointer(Ex)`, `GetFileAttributesExW`, `FindFirstFileExW`. There are no
   `CreateFileMapping`/`MapViewOfFile` imports and no CRT DLL imports (the CRT is statically
   linked). `VERSION.dll` is imported statically (`GetFileVersionInfoA`,
   `GetFileVersionInfoSizeA`, `VerQueryValueA`) and is not a KnownDLL, so a `version.dll` in the
   game folder is loaded instead of the System32 copy.
2. **PhysFS is statically linked** (strings `PHYSFS_init fail: `, `physfs\physfs.cpp`; symbol
   `PHYSFS_utf8ToUtf16` recovered by Ghidra). Its Windows backend is the only engine code that
   opens script files:

   | PhysFS function | Address (1.19.3) | What it does |
   |---|---|---|
   | `doOpen` | `0x142513a20` | UTF-8 path → `PHYSFS_utf8ToUtf16` → `CreateFileW(path, mode, FILE_SHARE_READ\|FILE_SHARE_WRITE, NULL, creation, FILE_ATTRIBUTE_NORMAL, NULL)` |
   | `__PHYSFS_platformOpenRead` | `0x142514720` | `doOpen(path, GENERIC_READ, OPEN_EXISTING)` |
   | `__PHYSFS_platformOpenWrite` | `0x142514750` | `doOpen(path, GENERIC_WRITE, CREATE_ALWAYS)` |
   | `__PHYSFS_platformOpenAppend` | `0x142514690` | `doOpen(path, GENERIC_WRITE, OPEN_ALWAYS)` + `SetFilePointer(END)` |
   | `__PHYSFS_platformFileLength` | `0x1425144b0` | `GetFileSize(handle)`, i.e. size comes from the **open handle** |
   | `__PHYSFS_platformRead` | `0x142514780` | `ReadFile` loop, stops on a short read |
   | `__PHYSFS_platformStat` | `0x1425148b0` | `GetFileAttributesExW` (+ `FindFirstFileW` for reparse points) |

3. **Script loaders.** The strings `common/scripted_triggers` and `common/scripted_effects` are
   referenced from two functions (`0x14018bb20` and `0x140147ee0` in 1.19.3), which hand the
   relative folder to the PhysFS virtual filesystem. Mod folders, DLC folders, the game folder
   and `tweakergui_assets` are all PhysFS search roots.
4. **Runtime confirmation** (2026-10-12): vanilla files such as
   `common\scripted_triggers\00_scripted_triggers.txt` and the mod stubs are all opened through
   `KernelBase!CreateFileW` with full native backslash paths.

**Conclusion:** script files go through a hookable OS API, so the file tier needs no engine
internals.

**Verified in game (v1, 2026-10-12 21:06):** the test event showed "Loader PRESENT, version 1";
`logs/error.log` had no `hoi4_loader` entries; replacements were served only for the mod's copies;
loader startup cost about 180 ms.

## Loader architecture (v2)

Startup, all inside `DllMain` of `version.dll` and before the game opens any script:

1. Forward the 17 version.dll exports to System32. Outside `hoi4.exe`, stop here.
2. Hash `hoi4.exe` (with the cache, see below) and look the hash up in `loader_config.ini`.
   A match allows the **engine tier**.
3. `MH_Initialize`, then `FeaturesInit(engineAllowed)`:
   - each feature in `g_features` (`src/features.cpp`) is either disabled (engine tier on an
     unknown build) or initialised. Init runs under SEH, so a crash leaves just that feature off.
   - Core detection registers its two virtual files.
4. `VfsStart()` generates every virtual file **once**, writes it to `%TEMP%\hoi4_loader\NN_<path>`,
   then enables the CreateFileW/A hooks in one `MH_ApplyQueued` call. Applying them one at a
   time cost about 75 ms extra, because each apply suspends all threads.

### Virtual file API (file tier)

`register_virtual_file(path_suffix, content_generator)` in `src/loader.h`:
- `path_suffix` is relative (`common/scripted_effects/foo.txt`). Either slash and any case is
  accepted. Empty components, `..`, `:` and duplicate registrations are rejected.
- The generator is a `std::string (*)()` called exactly once in `VfsStart()`. If it throws or
  its file can't be written, only that virtual file is dropped.
- An open is redirected only if **all** of these hold:
  - the path ends with the suffix on a path-component boundary;
  - it is `OPEN_EXISTING` without write access;
  - **the original file exists**.
- The existence check is required: PhysFS's `openRead` probes every search root with
  `CreateFileW`. Without the check, a phantom copy appeared in `tweakergui_assets` and the game
  loaded the effect twice (seen in the first v1 test).
- Content must be valid on every read: the game opens each stub 2 to 4 times per startup, some
  of them for the tweakergui database.
- Stub vs generated size doesn't matter: PhysFS takes the length from the open handle and
  tolerates short reads.
- Hooks: `KernelBase!CreateFileW` and `KernelBase!CreateFileA` (kernel32 as fallback).
  `CreateFileA` does **not** route through `CreateFileW` on current Windows (verified by test).

### Feature flags

The served `hoi4_loader_init`:
- sets `hoi4_loader_present` and `global.hoi4_loader_version`;
- adds `set_global_flag = hoi4_loader_plugin_<name>` for each **active** feature;
- adds `clr_global_flag = hoi4_loader_plugin_<name>` for every other known feature.

Clearing matters because global flags are saved with the game. Without it, a save made on a
supported build and loaded on an unsupported one (engine tier off) would still carry the flag.
For the same reason the test mod's stub effect clears `hoi4_loader_present`, the version
variable and the plugin flags, for when the save is loaded with no loader at all. The trigger
`hoi4_loader_present` is never saved, so it is always current.

### Hash cache

`%LOCALAPPDATA%\hoi4_loader\hash_cache.ini` (UTF-16, so any path works) has one section per
exe path, with `size`, `mtime` (FILETIME as an integer) and `sha256`. The hash is reused only if
path, size and last-write time all match and the stored value is 64 hex digits. `loader.log`
states "from hash cache" or "computed ... cache not used: <reason>". Rehash cost: about 140 ms.
Caveat: a tool that rewrites hoi4.exe but preserves both size and timestamp would fool the cache.
Delete the file to force a rehash.

## Byte signatures

`??` = wildcard (rel32 call targets, RIP-relative displacements). Signatures used by the loader
live in `src/signatures.h`. Run `python tools/check_signatures.py <copies...>` to verify them; it
applies the loader's rule (exactly one match in `.text`).

**Used by the loader (engine tier, `engine_probe`):**

| Signature | 1.19.3 vanilla | 1.19.3 checksum-patched | 1.19.2 (`hoi4.exe.backup`) |
|---|---|---|---|
| `kSigPhysfsDoOpen` | 1 match, `0x142513a20` | 1 match, `0x142513a20` | 1 match, `0x1424fea50` |
| `kSigPhysfsOpenRead` (its `E8` at +15 calls doOpen) | 1 match, `0x142514720` | 1 match, `0x142514720` | 1 match, `0x1424ff750` |

Both match uniquely in all three builds, even though the code moved by about 0x15000 between
1.19.2 and 1.19.3. That is good evidence the patterns survive a patch release. Vanilla and
patched builds of one version differ in a single checksum-compare byte, so they always give
identical results.

**Reference only (not used by the loader), checked on 1.19.3:**

| Target | Signature | Matches |
|---|---|---|
| `CreateFileW` call inside `doOpen` | `48 C7 44 24 30 00 00 00 00 45 33 C9 C7 44 24 28 80 00 00 00 41 B8 03 00 00 00 41 8B D7 44 89 74 24 20 48 8B CE FF 15 ?? ?? ?? ??` | 1 (also 1 in 1.19.2) |
| `__PHYSFS_platformFileLength` | `40 53 48 83 EC 20 48 8D 54 24 30 C7 44 24 30 00 00 00 00 FF 15 ?? ?? ?? ?? 8B D8 83 F8 FF 75 ?? FF 15` | 1 (also 1 in 1.19.2) |
| `__PHYSFS_platformRead` | `48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 30 45 33 FF 49 8B D8 48 8B EA 4C 8B F1 41 8B F7 4D 85 C0 74 ?? 41 BC FF FF FF FF` | 2 (read, plus the same-layout `0x142514ba0`, probably `platformWrite`) |

To find the script loaders, search `.rdata` for `common/scripted_triggers\0` /
`common/scripted_effects\0` and follow the `LEA` xrefs.

The runtime scanner (`src/sigscan.cpp`) anchors on a fixed byte inside the pattern that is
uncommon in x64 code, rather than the first byte (usually `0x48`/`0x40`), so `memchr` stops
less often. The scan time is logged per signature.

### Adding a new build

1. Get the exe: Steam "Verify integrity of game files" restores the vanilla one. Do not run the
   checksum patcher before copying it.
2. Copy it outside the game folder.
3. Run `python tools/check_signatures.py <copy>`. Every signature must match exactly once.
4. Add `<version>_vanilla = <sha256>` to `loader_config.ini`. If you also use the checksum
   patcher, add its output as `<version>_checksum_patched`: it differs from vanilla in only the
   one patched byte.

## Script findings (in-game tests)

- `set_global_variable` does **not** exist in HOI4 ("Unknown effect-type"). Use
  `set_variable = { global.x = 1 }` (the vanilla pattern).
- `on_startup` effects run with **no scope**, and scripted effects need one ("Invalid Scope ...
  provided: None"). Call `hoi4_loader_init` inside e.g. `every_country = { limit = { is_ai = no } ... }`.
- **`on_startup` does NOT run when a save is loaded**, only on a new game, matching the HOI4
  wiki. Test on 2026-10-12: the save `loader_test_A` was loaded straight from the main menu; the
  test mod's `on_startup` `log` lines never appeared in `logs/game.log`, and no event fired.
  (An earlier test seemed to show otherwise, but that session had started a new game before
  loading, so it was unreliable.)
- Consequence: global flags and variables in a save keep the values from the session that saved
  them. A save made with the engine tier active still carries `hoi4_loader_plugin_*` after it is
  loaded on a build where that feature is disabled. Mitigations:
  - **File tier (now):** also call `hoi4_loader_init` from `on_weekly` (country scope, limited to
    human players). Flags are then correct within at most 7 in-game days of loading a save.
  - **Engine tier (Part B):** an after-load hook that refreshes them immediately on supported
    builds.
  - The trigger `hoi4_loader_present` is never stale: it is read from script, not saved.
- **Verified in game (2026-10-12, 22:09 session, engine tier disabled):**
  - Loaded `loader_test_A` (saved with the engine tier active): the console event right away
    showed "Engine tier: active" (stale).
  - After 7 in-game days, the weekly refresh made it show "disabled".
  - A new game afterwards: "disabled", and `game.log` contains `hoi4_loader_test: on_startup
    fired` only for the new game, not for the load.

  (The `Something went wrong with the Conflict Risk stuff` line in `game.log` comes from vanilla
  `NORDIC_scripted_effects.txt`, not the loader.)

## What will likely break on game updates

| Change | Effect | Fix |
|---|---|---|
| Any new hoi4.exe (patch, hotfix, checksum patcher, Steam verify) | Hash unknown: file tier keeps working, engine tier off, new hash in the log | Run `tools/check_signatures.py` on a copy, test, add the hash |
| A signature stops matching exactly once | That feature logs "matched N time(s)" and stays inactive; its flag is cleared | Re-derive the pattern (Ghidra), update `src/signatures.h` |
| Engine stops using PhysFS / switches to memory-mapped or async (`ReadFileEx`, IOCP, `NtCreateFile` directly) file I/O | Stubs no longer replaced, event shows "NOT present" | Re-check imports; hook the new API (or `NtCreateFile`) |
| Engine adds a binary script cache or reads mods from an archive (`.zip`) | Stub content never opened from disk | Would need a hook inside PhysFS (signatures above) |
| Script effect/trigger syntax changes | `error.log` entries for `hoi4_loader_detect.txt` | Update the generators in `src/features.cpp` |
| `tweakergui_assets` or another root gets a real copy of a virtual file | That copy is replaced too | Harmless (identical content) |
| A Windows update changes how CreateFileA/W chain internally | Covered: both entry points are hooked separately | n/a |

Not affected by game updates: the version.dll export list (17 exports, forwarded with
signature-agnostic `jmp` stubs), and the Documents path (read from the registry, so OneDrive
redirection works).

## Testing done outside the game

`tests/run_smoke.sh` runs two stand-in `hoi4.exe` builds that import version.dll, so the proxy
loads exactly as in the game. `smoke/sig` embeds the two PhysFS signature byte sequences in its
own `.text`; `smoke/nosig` does not.

Every scenario checks:
- the proxy's load location and version.dll forwarding;
- that the trigger is served via `CreateFileW`, `CreateFileA` (forward slashes) and CRT
  `_wfopen` (mixed case);
- the effect's flag lines;
- that unrelated files, write-opens and nonexistent probe paths are untouched;
- the expected `loader.log` lines.

| # | Scenario | Expected |
|---|---|---|
| 1 | listed hash + signatures | engine_probe active, flag **set**; cache miss "no entry" |
| 2 | same again | "from hash cache" |
| 3 | exe touched | rehash, "last-write time changed" |
| 4 | corrupt cache entry | rehash, "entry is corrupt" |
| 5 | unlisted hash | file tier only, flag **cleared**, disabled-features summary, `my_build = <hash>` |
| 6 | no ini | same as 5, plus "not found" warning |
| 7 | listed hash, no signatures | "matched 0 time(s)", feature "FAILED, left inactive", flag cleared |
| 8 | exe size changed | rehash, "size changed", engine tier off |

All pass as of 2026-10-12. SHA-256 was cross-checked against `sha256sum` (58 MB in 157 ms).

---

# Part B: strategic region names

## B1 findings (1.19.3 checksum-patched copy; addresses are for orientation only)

Method: Ghidra headless on the 1.19.3 copy (string xrefs, RTTI vtables, decompilation),
plus byte-level checks on the 1.19.2 copy. RTTI class names (`.?AV...@@`) survive in the
binary, which made the classes easy to identify.

### 1. Where strategic regions live and where the name is

- **Loading.** `FUN_140a65010` loads `map/` + `strategicregions` (plus `map/colors.txt` and
  `map/weatherpositions.txt`) into the strategic-region database (singleton getter
  `FUN_140163c30`, instance pointer `DAT_14332f080`).
- **Two objects per region:**
  - `CStrategicRegionTemplate` (vtable `0x1429dbe50`): static data from the file. Its read
    function (vtable slot 4) maps save token `0xb` (`id`) to `+0xa0` and `0x1b` (`name`) to the
    strings at `+0x40` and `+0x20`. So `template+0x20` holds `"STRATEGICREGION_<id>"`, the
    localisation key. Province lists etc. follow.
  - `CStrategicRegion` (vtable `0x14296d558`, second interface at `+8`): live game state.
    `+0x30` points to its template, `+0x60` is the id. **`+0x38` is a string (0x20-byte MSVC
    `std::string`, length at `+0x48`) holding an optional name override.**
- **The override is built in and saved natively.** `CStrategicRegion` write (slot 2) emits
  token `0x1b` (`name`) with `+0x38` **only when it is non-empty**; read (slot 4) restores it.
  Vanilla script never writes it (no effect references it), so vanilla saves never contain it.
  It is the region equivalent of the state override that `set_state_name` writes at
  `CState+0x38`.

### 2. How the UI gets the name: one getter, looked up every time

`FUN_140e23410` is effectively `CStrategicRegion::GetNameKey()`:

```c
const std::string* GetNameKey(CStrategicRegion* r) {
    if (r->customName.size /* +0x48 */ == 0)
        return &r->template /* +0x30 */ ->nameKey /* +0x20 */;
    return &r->customName /* +0x38 */;
}
```

- **Correction (in-game test 2026-10-13):** callers display its result **as text**. Returning
  a localisation key showed the raw key in the UI. The template's name string at `+0x20` is
  therefore most likely already the localised name; the read function fills both `+0x40` (key)
  and `+0x20`. The loader now logs the engine's own result for region 42 to confirm. It is
  looked up each time (the region panel update `FUN_1417369d0` copies it into the widget
  text); there are no cached copies in game state.
- **99 call sites in 60+ functions**, including the air mission tooltip
  (`COMMAND_POWER_TOOLTIP_AIR_MISSION`, `LOCATION`), army air mission panel, air wing states,
  naval invasion, blockade, port strike and naval battle titles, task force activity, mines
  effects, radar tooltip, faction theater map mode, the region info panel, map-mode tooltips,
  trigger tooltips (`TRIGGER_STRAT_REGION_ID`), and the localisation object system (`EV_*`
  table, i.e. scripted loc `GetName`).
- An instruction scan for inlined copies (`cmp [r+0x48],0` with `lea [r+0x38]` and
  `mov [r+0x30]` nearby) found only one other region copy, in a debug message
  ("Province ... added twice to strategic area"). So **hooking or relying on this one function
  covers every UI location**.
- **Map labels are cached**: `FUN_140b59200(mapNames, labelType)` builds the map text labels
  (it calls `GetNameKey`) for label types 0/2/3/6 at interface creation (`FUN_140b554b0`,
  called from the in-game interface setup that loads `interface/main.gui`). Single-type
  rebuild entry points exist (`FUN_140b58430`, `FUN_140b58440`). `set_state_name`'s execute
  also marks map text dirty: `*(u16*)(DAT_14333cfb8 + 0x81) = 0x101` via `FUN_140e139c0`, and
  pushes a UI refresh command (0xd8-byte record) on the in-game interface handler
  (`DAT_14332f698`, vtable +0xb8). Refreshing region labels after a rename is therefore feasible.

### 3. How script effects are registered and executed

- **Names to type ids.** Every effect and trigger name is a compile-time token. For example,
  `FUN_1424c4b70(descriptor, 0x37a4, "set_state_name")` sits in the giant static initialiser
  `FUN_1400831c0`. Known ids: `set_state_name` 0x37a4, `set_province_name` 0x37a3,
  `set_global_flag` 0x2739.
- **Registry.** `_EffectEntries` is a `std::map<int token, CEffectEntryBase*>` at
  `DAT_143330000`. Each effect has a small static registration function, e.g. `FUN_140017260`:
  `entry = new CEffectEntry<CSetStateNameEffect>{ vtable, "set_state_name = <string> - ..." };
  FUN_1405415a0(registry, 0x37a4, entry)`. It asserts the token is not registered yet.
  `entry->vtable[1]` is the factory (`new` effect object).
- **`CEffect` interface** (25 virtual slots, vtable `0x1427d4990`). Slot 3 is the generic
  reader: it iterates a `{ ... }` block and calls slot 4 per key. Slot 4 handles one block
  item, slot 6 a single value (`effect = value`), slot 7 builds the tooltip, slot 13 executes.
- **`CSetStateNameEffect`** (vtable `0x1427501d8`, object 0x78 bytes):
  - slot 6 stores the value at `+0x58` (std::string);
  - slot 7 builds tooltip `EFFECT_SET_STATE_NAME` / `EFFECT_RESET_STATE_NAME`;
  - slot 13 gets the scope state from the global gamestate (`DAT_14332f260`; states at `+0x2c8`,
    count `+0x2d4`), copies the string into `state+0x38`, and triggers the map/UI refresh above.
- **`CRenameProvinceEffect`** (`set_province_name = { id = <province> name = <string> }`, any
  scope; vtable `0x142773728`; object 0x80 bytes; registered as token 0x37a3 by
  `FUN_14001dec0`). It overrides only 4 slots:
  - 0: destructor;
  - 4: block item; `id` (token 0xb) goes to an int at `+0x58`, `name` (token 0x1b) to a
    std::string at `+0x60`, anything else is a parse error;
  - 7: tooltip;
  - 13: execute; `province = gamestate->provinces.Get(id)`, then `province+0x40 = name`.

  **This is an almost exact template for `set_strategic_region_name = { region = .. name = .. }`.**
- Script scopes: `STRATEGIC_REGION` is a real scope (documented triggers/effects), but there is
  no region name effect or trigger in vanilla.
- **No scripted-effect parameters in HOI4.** Vanilla never uses `$PARAM$` in scripted
  effects, and neither the shipped docs nor the exe show argument support (the `$X$` syntax
  exists only in localisation). Scripted effects are invoked as `name = yes`.
  The closest tool is `meta_effect = { text = { ... [X] ... } X = "..." }`, which builds and
  runs script text at runtime. So **the requested syntax `set_strategic_region_name = {
  region = 42 name = KEY }` is only possible as a native (engine-registered) effect.**

### 4. Global flags, and the after-load / after-new-game hook point

- **Storage.** `CSetGlobalFlagEffect::Execute` (vtable slot 13, `FUN_140362930`) resolves the
  flag name to a token (`FUN_141393330`; dynamic names via `FUN_1424bb460`, string to token)
  and calls `FUN_140cbfea0(*(gamestate+0x258), token, value, days)`. The global flag container
  is `*(gamestate+0x258)`: a flat array (`data +8`, count `+0x14`) of 0x30-byte entries with
  `+8` token, `+0x18` set date (copied from `gamestate+0x468`), `+0x28` value, `+0x2a` days.
  `FUN_140cbf6d0` is get-or-create (linear search by token). Enumeration is a simple loop.
  Token to string: `FUN_1424ca600(out, token)`.
- **Hook point for load and new game.** `FUN_140dd9b20` (in-game idler, `ingameidler.cpp`) runs
  when the game is entered, for **both** a new game and a loaded save. It fires `on_startup`
  only `if (!FUN_1401e2930(gamestate))`, where `FUN_1401e2930` returns the byte
  `gamestate+0xa34`, i.e. **"loaded from save"**. This explains the in-game observation that
  `on_startup` does not run on load. Hooking `FUN_140dd9b20` and running code after the
  original returns gives one callback for both cases, with the new/loaded distinction.

### Signature status (checked on 1.19.3 patched and 1.19.2)

| Function | Pattern | 1.19.3 (vanilla and patched) | 1.19.2 |
|---|---|---|---|
| `CStrategicRegion::GetNameKey` | `48 83 79 48 00 75 09 48 8B 41 30 48 83 C0 20 C3 48 8D 41 38 C3` (whole function) | 1 match, `0x140e23410` | 1 match, `0x140e0eb10` |
| `CGameState::IsLoadedFromSave` | `0F B6 81 34 0A 00 00 C3` | 1 match, `0x1401e2930` | 1 match, `0x1401e24b0` |

The `CState` equivalent of GetNameKey has a different body (`... 74 05 48 8D 41 38 C3 ...`),
so the region pattern stays unique. The remaining signatures (game-entered function, gamestate
pointer, flag container functions, effect registry) will be derived and checked on both builds
in B3, on vanilla 1.19.3, patched 1.19.3 and 1.19.2.

Vtables can also be found at runtime from RTTI names (`.?AVCRenameProvinceEffect@@` → type
descriptor → complete object locator → vtable). That is more robust than byte patterns for the
effect classes; `rtti.py` in the analysis scratchpad implements it offline.

## B2: options for `set_strategic_region_name`

Requirements: rename and reset at runtime; show everywhere; survive save/load; cosmetic only;
with no loader or on an unsupported build the original name shows. Every option below uses
the engine's own `GetNameKey` path, so every UI location from B1 picks the name up.

### Option 1: native effects

Register `set_strategic_region_name` and `reset_strategic_region_name` in `_EffectEntries`.
The effect class would be a clone of `CRenameProvinceEffect`'s vtable with three slots
replaced: block item (accept `region` and `name`), tooltip, and execute.

- **Pro:** the exact requested syntax; runs wherever effects run (decisions, events, focuses,
  `meta_effect`); validation at execution time; can show a proper tooltip.
- **Pro:** much less reverse engineering than feared, thanks to the `CRenameProvinceEffect`
  template.
- **Con:** new engine surface: create a token for the new names, insert into the registry after
  hoi4.exe's static initialisers ran but before scripts are parsed, clone vtables, implement a
  tooltip. The most fragile option on updates (vtable layout, registry type, token API).
- **Con, important:** without the loader, or on an unsupported build (engine tier off), every
  use is an **"Unknown effect" parse error**. The line is dropped and the rest of the block
  still runs, but `error.log` gets spammed and mods cannot ship this safely to non-loader
  users. A mitigation would need a new VFS feature (mod-supplied "overlay" files served only
  when the engine feature is active).
- **Con, multiplayer:** game state written by the effect would differ between clients with
  and without it. The loader also changes the files the game reads, so a mixed lobby should
  already fail the checksum, but this is a reason to keep the effect's state change identical
  everywhere.

### Option 2: flag protocol + engine watcher (no new effects)

Names are expressed as plain global flags, set by normal script:

```
set_global_flag = hoi4_srn_42_MY_LOC_KEY   # rename region 42
set_global_flag = hoi4_srn_42_reset        # back to the original name
```

The loader enumerates `hoi4_srn_<id>_<key>` flags. For each region, the most recently set one
wins (entry set date, and live ordering from a set/clear hook). It answers `GetNameKey` from
that table. Updates come from:
- the game-entered hook, on load and new game;
- a hook on the global flag set/clear path, for immediate updates (this also covers flags set
  by `meta_effect`, which runs the same effect classes).

After an update it refreshes the map labels and open panels. The loader can serve readable
wrappers through the VFS, e.g. per-region `hoi4_srn_reset_42 = yes`.

- **Pro:** script stays vanilla. No parse errors without the loader, and a save with these
  flags loads anywhere; without the loader or on an unsupported build the flags are inert, so
  the original names show.
- **Pro:** persistence comes free: flags are saved with the game. Load the save with the loader
  again and the names come back.
- **Pro:** no effect registry, vtable cloning, parser or tooltip work; smallest engine surface.
- **Pro:** deterministic. Flags are set by identical script on every client, and the name
  lookup is local and cosmetic, so it cannot desync.
- **Con:** not the requested syntax. A dynamic key needs `meta_effect`. The decision tooltip
  shows "Set global flag hoi4_srn_42_..." unless the modder hides it with
  `hidden_effect` + `custom_effect_tooltip`.
- **Con:** no script-time validation; invalid ids or keys are reported in `loader.log`.
- **Con:** flags accumulate (one per key ever used per region; bounded by the mod's key set).
  Timed flags (`days =`) are not supported.

### Option 3: native effect that writes the engine's own override (`region+0x38`)

The smallest possible implementation: the engine saves and loads the field itself.

- **Con, disqualifying:** the vanilla engine reads `name` back from the save. A save loaded
  without the loader, or on an unsupported build, **keeps showing the custom name**, or the raw
  key if the mod's localisation is missing. That violates the requirement, and the save cannot
  be cleaned without the loader. Rejected; listed for completeness.

### Recommendation: Option 2 as the core, with Option 1's syntax added on top

1. **First, Option 2 (core):**
   - the flag protocol;
   - the `GetNameKey` hook, which never writes `region+0x38`, so saves stay vanilla;
   - the game-entered lifecycle callback (also used to refresh `hoi4_loader_plugin_*` flags
     immediately after loading);
   - the flag set/clear hook;
   - map label refresh.

   It meets every requirement, including the no-loader and unsupported-build cases. It is
   multiplayer-safe and has the smallest, most update-resistant engine footprint.
2. **Then, optionally, Option 1 as thin syntax sugar:** native
   `set_strategic_region_name = { region = 42 name = KEY }` and
   `reset_strategic_region_name = { region = 42 }` whose execute **only sets the corresponding
   `hoi4_srn_*` flag** (via the engine's flag container), so storage and behaviour stay
   identical to the core. Mods that must also run without the loader keep using the flag
   protocol; mods that require the loader get the nice syntax. The test mod would exercise
   both.

The core is the part that has to be right; the native effect is a front-end that can be added,
or dropped after an update, without touching persistence.

### Flag names built from localisation keys (if the flag approach is used)

- **Characters.** Across all 148,611 vanilla localisation keys the character set is
  `[A-Za-z0-9_]` plus `.` (24,203 keys, e.g. `political.14.a.tt`) and `-` (67 keys, e.g.
  `ETH_italo-ethiopian_empire_decisions`).
  - `.` already appears in vanilla flag names (`news.157_fired`, `SOV_soviet.48_trotsky`), so it
    is safe.
  - `-` never appears in a vanilla flag name. Its handling by the script lexer is unverified
    (risk: parsed as a separator or sign).
  - Spaces, quotes, `:`, `@`, `[`, `]`, `$`, `=` and `#` do not occur in keys, and some of them
    are special in script.

  **Result (B3, in game):** `[A-Za-z0-9_.-]` is accepted. `-` works in the effect argument and
  in `has_global_flag`.
- **Length.** Vanilla keys are up to 111 characters (99th percentile 54); vanilla flag names
  reach 68. No engine limit was found: flags are interned tokens backed by strings, and binary
  saves store strings with a 16-bit length. **Result (B3):** the loader caps keys at 100
  characters (flags at 112). A 112-character flag is verified through script parsing and
  `set`/`has_global_flag`; save/load with it is still open (see B3 results). The cap stays.
- **Parsing.** The flag carries `<id>` then `_` then `<key>`. The id is all digits, so the first
  `_` after the prefix is unambiguous even when the key contains `_`. The reserved key `reset`
  means "original name". A key equal to `reset` would be unusable, which is acceptable.

### Behaviour without the loader or on an unsupported build

- **Options 1 and 2 (anything that never writes `region+0x38`):** the engine sees no
  override, `GetNameKey` returns `STRATEGICREGION_<id>`, and the original name shows
  everywhere. The `hoi4_srn_*` flags stay in the save, unused. Loading the same save later
  with the loader on a supported build brings the names back. With Option 1 alone, script
  using the effect also logs "Unknown effect" parse errors in that setup.
- **Option 3:** the custom name persists in the save and keeps showing. This is why it is
  rejected.
- **Missing localisation key (planned for B3):** the loader will check the key against the
  game's localisation before using it. If it is missing, the region keeps its original name
  and `loader.log` says why, so the UI never shows a raw key. The localisation lookup function
  still has to be located; the panel code shows the call path (`FUN_14011e010`) to start from.
  *(Superseded in B3: located; see below.)*
- **Invalid region id:** ignored with a log line.

## B3: implementation (option 2 approved: flag core plus native syntax)

Approved 2026-10-12. Design as recommended in B2: the flags are the only storage, and the
native effects only manage them.

### Additional engine findings used by B3

- **Region by id:** `gamestate->regions[id]`, array at `gamestate+0x2e0`, count `+0x2ec`,
  valid `1 <= id < count` (`FUN_1413a7770`, used by naval triggers: "Region ID had an unexpected
  value"). The offsets are read from the signature at runtime.
- **Tokens:**
  - `FUN_1424bb460(int* out, {const char*, size_t}*)` interns a string, creating dynamic tokens.
    It asserts "lexer is synchronized initialized".
  - `FUN_1424bc260(int token)` returns the token's `const std::string*` from the lexer table
    (locked).
  - The lexer becomes ready at the end of `FUN_140176f30`, which writes the ready byte; it is
    called only indirectly. `FUN_1424cc9e0`/`FUN_1424ca600` are just int-to-string, not
    token lookups.
- **Flags:**
  - `FUN_140cbfea0(flags, token, value, days)` sets; `FUN_140cbfe60(flags, token)` clears (both
    called from the effects' Execute).
  - A flag entry (`CScriptFlag`, 0x30 bytes) holds the token at `+8`, the set date at `+0x18`
    (corrected in the D3 follow-up; `+0x20` is the date's secondary vtable, which the save
    reader calls for token `0x284a`), the value at `+0x28` and the days at `+0x2a`.
- **Localisation:** `FUN_142245e60(std::string* out, const char* key, 0, 0)` is `Localize()`
  (`localize.cpp`). `FUN_14011e010` is only a std::string copy; widgets localise keys themselves.
- **Effect registry:** each registration stub is
  `entry = new CEffectEntry<T>{vtable, help}; Register(_EffectEntries, token, entry)`. The loader
  finds the `set_province_name` stub through its help string and reads, from fixed offsets
  checked by opcode, the registry global, the entry vtable, the token and the `Register` function.

### How it is wired

| Piece | Mechanism |
|---|---|
| `engine.cpp` | Resolves the 14 signatures, the anchor and RTTI vtables (`.?AVCEffect@@`, `.?AVCSetGlobalFlagEffect@@`, `.?AVCClearGlobalFlagEffect@@`, `.?AVCRenameProvinceEffect@@`). Groups fail independently. |
| `lifecycle` feature | Hooks the lexer sync (registers native effects and tokens right after it, before scripts using them are parsed) and "game entered" (callbacks get `loadedFromSave`). After a loaded save it sets `hoi4_loader_present` and sets or clears every `hoi4_loader_plugin_*` flag immediately. |
| Display | `CStrategicRegion::GetNameKey` is hooked. If the region (id = `template+0xa0`) has an entry in a lock-free table of atomic pointers, that entry is returned; otherwise the original runs. Entries hold the key's **localised text** (`Localize()` once per key, cached), because callers display the result as is. Strings in the table are never freed (readers on other threads). A language change at runtime keeps the old text until the next rename. |
| Self-check | On every game entered: `RegionTemplateId(regions[i]) == i` for all regions, else the feature deactivates itself and clears its flag. |
| Flags to names | Rescan on game entered, after every `set_global_flag` / `clr_global_flag` Execute (hooked via RTTI vtable slot 13) and after the native effects. The latest set date wins, ties go to the larger key; the key must exist in localisation. Changes set the map manager's names-dirty flag (`+0x81 = 0x101`), as `set_state_name` does. |
| Native effects | Tokens `set_strategic_region_name`/`reset_strategic_region_name` are registered with entries whose factory calls `set_province_name`'s factory and then swaps in a cloned vtable (slot `[-1]` keeps the RTTI locator). Slot 4 maps `region` to `id`; slot 7 returns an empty tooltip; slot 13 runs set or reset under SEH. Before cloning, slots 4/7/13 are checked to be real overrides of `CEffect`. |
| Kill switch | `[features] region_names = 0` (or `lifecycle = 0`) in `loader_config.ini`. |

### In-game test results (2026-10-13, vanilla 1.19.3, loaded save)

Verified:
- **Native effects:** registered in time. The lexer-sync callback ran at +2.5 s, before any
  script, and `error.log` had no "Unknown effect". Rename A/B and reset work.
- **Flag protocol:** decision C works.
- **Task forces** show the new name.
- **Persistence:** name B survived save, game restart and load. The game-entered (loaded save)
  rescan restored it, and the plugin flags were refreshed immediately.
- **Missing key:** detected (`Localize()` returned the key or nothing); the region keeps its
  name and `loader.log` has an error line.
- **Invalid region 9999:** refused with a log line, no crash.
- **Self-check:** passed with 304 regions.

Found and fixed: the UI displayed the raw key (see B1 #2 correction). The table now holds
localised text.

Re-test after the fix (2026-10-13, new game and loaded save):
- **Real names** ("Loader Test Sea A") everywhere checked, with no raw key.
- **Engine behaviour confirmed:** `engine name of region 42: "Bay of Biscay"`, so `GetNameKey`
  returns display text.
- **Map labels** in air and naval map modes update after a rename. The names-dirty flag is
  enough; no label rebuild call is needed.
- **Air wings and task forces** show the new name.
- **Effect tooltip:** the native effect adds no visible line. The odd tooltip text that showed
  up was the test decision's own description, which contained `{` (HOI4 localisation treats `{`
  as markup and swallowed `{ r`). The descriptions were reworded.

Dash and long-key test (2026-10-13 19:47 session, new game; checked from `loader.log`,
`logs/error.log` and the save folder):
- **`-` in keys works:** `HOI4_LOADER_TEST-REGION-NAME-DASH` renamed region 42 to "Loader Test
  Sea Dash-Key".
- **The 100-character key (112-character flag) works.** Long names are cut off in labels and
  tooltips exactly like vanilla's long sea zone names.
- **Script parsing is verified for both:** the decisions file
  (`set_strategic_region_name = { ... name = <key> }`) and the scripted localisation
  (`has_global_flag = hoi4_srn_42_<key>`) were parsed at startup with no `error.log` entries.
- **Save/load is NOT verified for these two flags.** That session never loaded a save, and no
  save made after the renames exists. Save/load is verified for the shorter keys (A, B).

Still open:
1. **Save/load with the dash and 112-character flags:** take one of the two decisions, save,
   restart, load, and expect `region 42 -> <key>` after `game entered (loaded save)`.
2. **Unchecked UI places:** the region panel/tooltip and naval mission screens were not
   explicitly reported. They use the same `GetNameKey` path as the places that work.

Not covered: `modify_global_flag`, flags with `days =` expiring, and console flag commands do not
trigger a rescan. The next game-entered or flag effect picks the change up.

---

# Part C: native effect and trigger API

## C1 findings: triggers (vanilla 1.19.3 copy; structure verified on patched 1.19.3 and 1.19.2)

Addresses are 1.19.3 for orientation. All anchors and RTTI classes below exist in all three
builds with identical vtable slot counts.

### Registration

- **Registry.** Triggers have their own registry, a `std::map<int token, CTriggerEntryBase*>` at
  `DAT_143330050` (created lazily by `FUN_14054cea0`), next to the effects' `DAT_143330000`. The
  documentation generator (`FUN_140299ad0`) dumps both.
- **Stub.** There are 595 trigger registration stubs, all the same shape as the effect stubs
  except for a 0x18-byte entry:
  `entry = new CTriggerEntry<T>{ vtable, help, byte flag }; FUN_140550970(registry, token, entry)`.
  The byte at `+0x10` is 1 in 584 stubs and 0 in 11 (e.g. a conscription-ratio trigger); its
  meaning is unknown and new entries use 1.
- **Anchor.** `has_global_flag`'s stub (token 0x2bf1) references its unique help text
  ("has global flag been set.Check flag val date set and days since set.\nExample: ..."), so it
  can serve as the trigger-registry anchor exactly like `set_province_name` does for effects.
- **Entry vtables.** `CTriggerEntry<T>` has slot 0 = destructor and slot 1 = factory, like
  `CEffectEntry<T>`.
- **Map layout.** Both registries are MSVC `std::map`. A node is
  `{left, parent, right, color, isnil @+0x19, key int @+0x20, value @+0x28}`, read in
  `FUN_1405415a0`. A lookup can therefore be done read-only by walking the tree, which is how a
  "name already exists" check can work.
- **Register function.** It overwrites an existing key; only debug builds assert. So refusing
  duplicates is the loader's job.

### `CTrigger` interface (23 slots; vtable `.?AVCTrigger@@`)

| Slot | Role (evidence) |
|---|---|
| 0 | destructor |
| 3 | checked evaluate: scope check, then slot 22 (`FUN_14054d0b0` prints ": Invalid Scope, supported: ... provided: ...") |
| 4 | read single value (`trigger = value`). The base handles scope targets first (`THIS` 0x29c3, `ROOT` 0x2c94, `PREV` 0x2c95, `FROM` 0x298f, `event_target:`...) and records them as flags in `+0x24`. |
| 5 | read clause. Base `FUN_14054fd00`: block loop, calls slot 6 per key and slot 7 to validate ("Non-assign trigger is not enclosed..."). Single-value triggers override it to call slot 4 ("Not a valid value"). |
| 6 | read one block item `(this, parser, keyToken, ctx)`; the base rejects unknown keys |
| 14 | **supported scopes mask** (pure virtual), e.g. 0 = any (`always`), 2 = State, 4 = Country |
| 15 | scopes that a scope-target value may point at (pure virtual), e.g. `0x5fc` |
| 18 | dependency hook per scope type (base no-op) |
| 21 | **tooltip** `std::string* (this, std::string* out, ctx, bool negated)` (pure virtual). E.g. `always`: picks `TRIGGER_ALWAYS_TRUE/FALSE` by `negated`, localises, formats with the scope (`FUN_1410e48a0(out, ctx, text)`), appends `\n`. |
| 22 | **evaluate** `bool (this, CEventScope*)` (pure virtual) |
| 23 | numeric triggers only: `GetValue(scope)`, compared in slot 22 |

The effect side, for comparison: slot 3 reads the clause (the base loops over a block and calls
slot 4 per key; single-value effects call slot 6), slot 7 is the tooltip, slot 13 executes and
**slot 19 is the supported-scopes mask** (e.g. `set_state_name` returns 2).

### Templates to clone

- **Single value:** `CAlwaysTrigger` (`always = yes`). The object is 0x60 bytes and its only own
  field is a bool at `+0x58`. Slots: 4 reads a bool via `FUN_1424c5640(value, bool*)`, 22 returns
  it, 21 is the tooltip. Integers are read the same way with `FUN_1424c5220(value, int*)`
  (`num_of_factories`).
- **Block with named parameters:** any trigger can be given the base slot 5 (block loop) and a
  custom slot 6. The parser reads typed values through `FUN_1424c08d0(parser, int*)` (int),
  `FUN_1424c0ab0(parser, std::string*, 0)` (string) and `FUN_1424c2060(parser)` (unexpected key);
  `has_global_flag` (0xb0-byte object) is the vanilla example of a block trigger. Effects:
  `CRenameProvinceEffect` (0x80 bytes, block, any scope) as already used in B3.
- **Spare room in the object:** each template's private area starts at `+0x58`. A generic
  command keeps a pointer to its own parsed-argument record there; every slot that touches that
  area is replaced.

### Comparison operators

- **Value triggers with comparison** (`num_of_factories > 50`) share one base:
  - slot 5 reads the operator token from the parser (`parser+0x78`: 0x1d3 = `>`, 0x1d4 = `<`; any
    other token logs "Not a valid compare token in trigger" and falls back to equality), then
    calls slot 4;
  - slot 4 stores an int (`+0x60`) or a variable/script value (`+0x68`, flag `+0x70`);
  - slot 22 compares `GetValue(scope)` (slot 23) with it using the operator at `+0x58`.

  **A clone of `CNumOfFactoriesTrigger` with slots 14, 21 and 23 replaced gets `>`, `<`, `=` and
  variable arguments for free.** Effort: small.
- **Operators inside blocks** (`has_global_flag = { value < 5 }`): the block item handler would
  read `parser+0x78` per key and store the operator per parameter. Feasible, but a separate step.

### Scopes

`CEventScope` (persistent; written by `FUN_14053bda0`) holds one current scope plus links. The
scope type is a bitmask computed from which field is set (`FUN_140537d90`); names come from the
table at `0x1427d4500`:

| Mask | Scope | Field |
|---|---|---|
| 0x2 | State | `+0xa8` int state id |
| 0x4 | Country | `+0x08` int tag index |
| 0x8 | Character | `+0x50` 8-byte id |
| 0x10 | Combatant | `+0x60` pointer (not saved) |
| 0x20 | Ace | `+0x68` id |
| 0x40 | StrategicRegion | `+0x48` `CStrategicRegion*` (confirmed by `add_region_efficiency`) |
| 0x80 | Operation | `+0x58` id |
| 0x100 | Unit | `+0x70` id |
| 0x200 | Military Industrial Organisation | `+0x78` id |
| 0x400 | Purchase Contract | `+0x80` id |
| 0x800 | Raid Instance | `+0x88` id |
| 0x1000 | Special Project | `+0x90` id |
| 0x2000 | Faction | `+0x98` id |

`ROOT`, `FROM` and `PREV` are `CEventScope*` at `+0x18`, `+0x20` and `+0x28` (pointing to the
scope itself when unset). Effects (slot 13) and triggers (slot 22) receive the `CEventScope*`
directly. The state, country and region fields are plain reads; the 8-byte ids need lookups.

### Tooltips

- **Triggers:** slot 21's text appears in requirement lists (decisions, focuses) and gets the
  ✓/✗ marking from the engine. The `negated` argument tells the trigger it sits under `NOT`.
- **Building text:** `Localize(key)` gives an engine-owned `std::string`. Arbitrary text
  can be built in engine memory with the engine's `std::string::assign(ptr, len)`
  (`FUN_14011d970`, used by `Localize` itself), so the engine can free it later. The B3 effects
  avoid this by returning an empty string; triggers need real text.
- **Effects:** slot 7, same signature without `negated`.

### Why triggers are riskier than effects

1. **Volume.** Triggers run for every AI country, every visible decision or focus tooltip and
   every frame a tooltip is open. A slow `evaluate` costs game speed for everyone.
2. **Concurrency.** AI evaluation runs on worker threads; the engine's
   `_ThreadForbidCount`/gamestate asserts exist because of it. `evaluate` must be thread-safe
   and lock-free, and must not allocate or log on the normal path.
3. **Determinism.** AI choices follow trigger results, so a trigger that reads anything but game
   state desyncs multiplayer.
4. **Without the loader the semantics invert.** An unknown *effect* is dropped, so nothing
   happens, which is safe. An unknown *trigger* is also dropped, so the condition disappears and
   the surrounding `visible`/`available`/`limit` becomes **true**. Mods must guard native triggers
   with the feature flag in the same block (e.g.
   `has_global_flag = hoi4_loader_plugin_region_names`).
5. **Tooltips allocate.** That is acceptable in UI code, but the tooltip callback must still be
   bounded and must never touch game-state locks.

## C2: API design (approved 2026-10-13)

Decisions:
- design approved as below;
- no comparison operators in v1 (numeric `name > 5` triggers are the next step);
- the `id` alias is dropped (only `region`);
- a generic tooltip line for triggers without a tooltip callback;
- **addition: per-feature guard triggers**, see C3.

### Shape

```cpp
// src/native_script.h (internal API for plugins)
enum class ParamType { Int, Bool, Key };   // Key = identifier-like string (loc keys, names)
enum class Form { Value, Block };          // name = <value>   |   name = { key = value ... }
struct ParamSpec { const char* name; ParamType type; bool required; };

struct Args {                               // typed, in schema order; filled at parse time
    bool has(int i) const; int i(int i) const; bool b(int i) const; const char* key(int i) const;
};
struct Scope {                              // read-only view of the engine's CEventScope
    uint32_t types() const;                 // ScopeMask bits that are set
    int stateId() const; int countryTag() const; int strategicRegionId() const;
    Scope root() const; Scope from() const; Scope prev() const;   // invalid view if unset
};
struct TooltipText { void add(const char* utf8); };   // builds the engine-owned tooltip string

struct NativeEffect {
    const char* name; const char* help; Form form; std::vector<ParamSpec> params;
    uint32_t scopes;                        // ScopeMask, 0 = any
    void (*execute)(const Args&, const Scope&);
    void (*tooltip)(const Args&, const Scope&, TooltipText&);           // optional
};
struct NativeTrigger {
    const char* name; const char* help; Form form; std::vector<ParamSpec> params;
    uint32_t scopes;
    bool (*evaluate)(const Args&, const Scope&);                     // hot path
    void (*tooltip)(const Args&, const Scope&, bool negated, TooltipText&);  // optional
};
bool register_native_effect(const NativeEffect&);    // call from the feature's init
bool register_native_trigger(const NativeTrigger&);
```

### Behaviour

- **When.** Plugins call `register_*` from their feature init (in `DllMain`). Calls are validated
  immediately (schema: name and parameter names `[a-z0-9_]+`, no duplicate parameter, `Value`
  form has exactly one parameter, callbacks present) and queued. The engine registration
  happens in the `lifecycle` lexer-ready callback. Any call after that window is refused with a
  log line. Commands therefore exist only while their feature is active.
- **No clobbering.** At registration the name's token is looked up read-only in the engine
  registry (tree walk) and in the loader's own list. If either has it, that command is refused
  and logged. The plugin's other commands still register, and the feature is told so it can log
  or deactivate.
- **Engine binding** (one place, `native_script_engine.cpp`), per command:
  - Clone the template vtable, keeping the RTTI locator at `[-1]`:
    `CRenameProvinceEffect` for effects, `CAlwaysTrigger` for triggers.
  - Replace these slots:
    - **effects:** block 3 (base loop) / 4 (item), value 3 / 6, 7 (tooltip), 13 (execute),
      19 (scopes);
    - **triggers:** block 5 (base loop) / 6 (item), value 5 / 4, 14 (scopes), 15 (`0`),
      21 (tooltip), 22 (evaluate).
  - The factory calls the template's factory, then sets our vtable and an argument-record
    pointer at `+0x58`.
  - Entries are `{vtable, help}` for effects and `{vtable, help, 1}` for triggers.
- **Parsing.**
  - The item handler maps key token to parameter and reads it with the engine's readers (int,
    bool, string), so type errors are reported by the engine with file and line.
  - Unknown keys go to the base handler (engine error).
  - A missing required parameter is logged once per command and marks the record invalid.
  - Records are allocated at parse time and never freed: they are bounded by script size, and
    the engine may copy or keep objects longer than expected.
- **Callbacks.**
  - Every callback runs under SEH; an exception logs once per command (atomic flag).
  - Effects do nothing on an invalid record or an exception. Triggers return `false`, and the
    engine applies `NOT` itself. So a failing trigger inside `NOT = { ... }` counts as true;
    the docs (now MODDING.md) say so.
  - `evaluate` gets lock-free, allocation-free access to `Args` and `Scope` (plain reads).
- **Tooltips.**
  - `TooltipText` assembles UTF-8 text and hands it to the engine through `std::string::assign`
    (engine allocator); a trailing `\n` is added as vanilla does.
  - Triggers without a tooltip get a generic line (`<name>: <param>=<value> ...`).
  - Effects without a tooltip show nothing, as now.
- **Generated docs.** After registration, `loader_script_docs.md` next to `loader.log` lists, per
  command: kind, feature, status (registered or refused with reason), scopes (names from the
  engine table), form, parameters (name, type, required) and help.
- **Scope safety.**
  - `Scope` only reads the three plain fields (state, country, region id via the template) and
    the `ROOT`/`FROM`/`PREV` links, each guarded by the type mask.
  - The other scope types (ids that need engine lookups) are exposed only as "type present" in
    v1.

### Deliberate v1 limits

- **No comparison operators.** Proposed next step: a `NumericTrigger` kind on the
  `CNumOfFactoriesTrigger` template (`name > 5`, `< 5`, `= 5`, variables) with
  `int (*value)(const Args&, const Scope&)`.
- **Scope targets as values are not offered** (`name = ROOT` style).
- **The `id` alias goes away.** `set_strategic_region_name` currently also accepts `id = 42` (a
  side effect of the `set_province_name` clone). After the move to the API only `region` is
  accepted.

### Testability (C5)

The registration logic splits into an engine-free core and the engine binding:
- **Engine-free core:** schema validation, the registration window state machine, conflict
  checks against an abstract registry, and the documentation writer.
- **Engine binding:** vtable cloning and the engine reader calls.

The smoke tests link the core directly with a fake registry and check:
- valid and invalid schemas;
- duplicate and vanilla names refused;
- calls before and after the window refused;
- the exact docs file content.

The engine binding is covered by the in-game test plan.

## C3-C5: implementation

### Files

| File | Content |
|---|---|
| `src/native_script.h` | Public plugin API (`ParamSpec`, `Args`, `Scope`, `TooltipText`, `NativeEffect`, `NativeTrigger`, `register_native_*`, `NativeFeatureComplete`) and the internal core/binding contract (`Command`, `ParsedCommand`, `NativeBackend`). |
| `src/native_script.cpp` | Engine-free core: schema checks, window, loader-side duplicates, finalize (engine-name conflict, token interning, bind), typed `NativeSetArg`, `NativeValidate`, SEH-wrapped `NativeExecute` / `NativeEvaluate` / `NativeTooltip`, docs writer. |
| `src/native_script_engine.cpp` | Binding: vtable clones, generic slots, entries and factories, `Scope` accessors, `NativeScriptRegisterWithEngine()` (lexer-ready). |
| `src/engine.cpp` | Trigger registry from the `has_global_flag` anchor; `MapHasKey` (read-only `std::map` walk) for both registries; `ParserReadString`, `ParserUnexpected`, `ConstructEngineString`; RTTI vtables of the templates. |
| `src/vfs.cpp` | Lazy virtual files (generated on the first served read, under an SRW lock). |
| `src/features.cpp` | Guard triggers per feature; native registration queued at lexer-ready after the features' own callbacks. |

### Binding details

| | Effect (template `CRenameProvinceEffect`, 0x80) | Trigger (template `CAlwaysTrigger`, 0x60) |
|---|---|---|
| Clause reader | block: `CEffect` slot 3; value: `CSetStateNameEffect` slot 3 | block: `CTrigger` slot 5; value: `CAlwaysTrigger` slot 5 |
| Per-key / value | slot 4 / slot 6 | slot 6 / slot 4 |
| Validate | slot 5 | slot 7 |
| Tooltip | slot 7 (empty without callback) | slot 21 (+`\n`; generic line without callback) |
| Run | slot 13 execute | slot 22 evaluate |
| Scopes | slot 19 | slot 14 (slot 15 = 0) |
| Entry | `{vtable, help, cmd, objVt}` | `{vtable, help, 1, cmd, objVt}` |

- **Records:** objects come from the template's factory; the binding swaps in its vtable and
  stores a `ParsedCommand*` at `+0x58`, the template's private area, used only by replaced slots.
- **Values are read as text:** `ParserReadString` for block items, the parser value struct
  (`+8` text, `+0x14` length) for single values. The core converts the text: the engine's int
  readers have 11 and 4 identical copies, so they can't be signatures, while the text reader is
  unique.
- **Unknown block keys:** they go to `ParserUnexpected` (the engine's "Unexpected token" with
  file/line, which skips the value). They are **not** passed to the base per-key slot: `CEffect`
  is itself an effect container, and its slot 4 would parse the key as a nested effect.
- **Leaks, deliberate and bounded by script size:** parse-time allocations (records and engine
  strings over 15 characters from `ParserReadString`) are never freed.
- **Engine-owned strings:** tooltip strings are built with the engine's own string
  construction, so the engine frees them with its allocator.

### Guard triggers (approved addition)

- **What is served:** for every feature, `common/scripted_triggers/hoi4_loader_feature_<name>.txt`
  is a lazy virtual file:
  - `always = yes` iff the feature is active **and** `NativeFeatureComplete` (every native
    command of the feature registered; true for features without any);
  - otherwise `always = no`, with the reason as a comment, also logged as
    `Guard trigger hoi4_loader_feature_<name> = ...`.
- **Ordering:** in-game logs so far show the lexer-ready callback at about +2.5 s and the first
  script file read at about +6 s. A guard file read before registration would get `no` (fail
  closed) and log "read BEFORE native registration ran".
- **Runtime deactivation:** a feature deactivated later in the session (e.g. a `region_names`
  self-check failure) keeps its served guard value for that session. Its native triggers then
  evaluate false anyway (the name table is disabled).

### Behaviour changes in region_names

- **Native commands are declarations now:** `set_` and `reset_strategic_region_name` are schemas
  through the API. Behaviour is unchanged except that only `region` is accepted (`id` is gone).
- **New trigger** `strategic_region_has_custom_name = { region = N }`: a lock-free check of the
  display table (false while the self-check hasn't passed). The tooltip names the region as it
  currently shows.

### Out-of-game tests

`tests/native_script_test.cpp`: 64 checks on the core with a fake backend, all passing. The
stand-in exe checks the guard files: `engine_probe` = yes or no by tier, `region_names` = no.

### To verify in game

1. **Registration:** `loader.log` shows the trigger registry, the three region commands
   registered, and the docs file written.
2. **Regression:** the region effects behave as before.
3. **Requirement tooltips:** the trigger's tooltip in decision requirements (`available`, plus
   `NOT`) looks right.
4. **Parse errors:** unknown or invalid parameters produce engine errors with file and line,
   not crashes.
5. **No loader:** the guard keeps guarded decisions hidden immediately after loading a save
   made with the loader, while the "UNGUARDED" decision shows up.
6. **Docs file:** `loader_script_docs.md` content.

### In-game results (2026-10-13, vanilla 1.19.3)

- **Registration:** at lexer-ready (+2.6 s after load) `loader.log` showed 3 of 3 commands
  registered and the docs file written. The first guard-file read came at +6.1 s and was served
  `yes`, so the ordering holds with about 3.5 s of margin.
- **Trigger and tooltips:**
  - `strategic_region_has_custom_name` flips correctly with rename and reset, in `visible` and
    in `available`;
  - the negated requirement line, read while renamed, was "Strategic region Loader Test Sea A
    (42) does NOT have a custom name";
  - the effects work as before after the migration;
  - after a save load, `region 42 -> HOI4_LOADER_TEST_REGION_NAME_A` came back through the
    rescan.
- **Without the loader** (`version.dll` removed, save made with the loader loaded):
  - the region shows "Bay of Biscay";
  - the guarded decision is hidden immediately;
  - the UNGUARDED decision (plugin flag as guard) is visible, which confirms the stale-flag
    hazard;
  - the status event showed trigger no, guard no, plugin flag stale "active";
  - `error.log` has only the expected `Unknown trigger-type` / `Unknown effect-type` lines
    (`trigger.cpp:568/700`, `effect.cpp:358/445`).
  - The `remotefile.cpp:238 Failed allocate data buffer` lines appear without the loader too, so
    they are unrelated to it.
- **Test-mod fix from this run:** the flag-protocol decision used the saved
  `hoi4_loader_present` flag, which was stale without the loader. It now uses the
  `hoi4_loader_present = yes` trigger. The status decision is always visible.
- **Follow-up run (2026-10-13), all passed:**
  - `error.log` with the loader has no test-mod errors;
  - `loader_script_docs.md` lists all three commands as registered;
  - the dash-key and long-key names survive save and load.
  The dash/long save/load item from Part B step 0 is closed by this run.

# Part D: on_game_loaded

## D1: findings (1.19.3 in Ghidra; addresses are from that build and given for orientation only)

### How on_actions are defined: a dynamic, name-keyed database, not a hardcoded list

- **The database:** `COnActionDataBase` (RTTI name, a `TGameItemDatabase`; 0x150 bytes,
  created by `FUN_140a75a40`, the global instance is `DAT_14332efa0`).
  - **Lookup table** at `+0x28`: 0x28-byte entries `{std::string name, int hash}`, count at
    `+0x34`. The hash is a case-insensitive FNV-1a (`FUN_140bc96d0`).
  - **Object table** at `+0x40`: `COnActionList*`, count at `+0x4c`. `[0]` is a
    `TNullObject<COnActionList>`.
  - **Lookup by name:** `FUN_140a792b0(db, const std::string&)` → `FUN_140a75940` compares the
    hash, then `_stricmp`. An unknown name returns the null object.
- **Loading:** `FUN_140a79930` lists every file under `common/on_actions` (vanilla and mods)
  and calls `FUN_140a760d0(db, parser)` for each. Inside `on_actions = { ... }` every key is
  looked up by name. If it is not found, a **new `COnActionList` (0xd8 bytes) is created for
  any key** and appended to both tables. Only the prefixes `on_daily_` / `on_weekly_` /
  `on_monthly_` get extra handling (tag-specific lists, with "%s is not a valid tag of
  on_daily").
  - There is **no whitelist and no error for an unknown key** (`FUN_140625b10`, called per key,
    is only a debug filename-portability check).
- **Merging:** the block is parsed into the existing list when the name exists, otherwise into
  the new one (`list->vtable[3](list, parser)`). So every file and mod that writes
  `on_startup = { ... }` adds to the same list. A new key such as `on_game_loaded` merges
  exactly the same way: the first file creates the list, later files add to it.
- **Consequence:** `on_game_loaded = { effect = { ... } }` in a mod is already parsed into a
  real on_action today, **with or without the loader**. Vanilla simply never fires it. The
  loader only has to fire it; nothing needs registering.

### How the engine fires an on_action (from on_startup)

In the game-entered function `FUN_140dd9b20` (`ingameidler.cpp`), only when
`!IsLoadedFromSave`:

```
seed  = SyncedRandom("ingameidler.cpp", 0x1546)          // FUN_142233fa0 (random.cpp, the OOS-checked game RNG)
CEventScope scope(seed & 0x7fffffff)                     // FUN_140534fe0 (0xb0 bytes), dtor FUN_140535820
list  = OnActionDb_Find(db, std::string("on_startup"))   // FUN_140a792b0
OnAction_Fire(db, list, &scope, 0)                       // FUN_140a79ba0
```

- **`OnAction_Fire`**: does nothing if the game state is being deleted (`gamestate+0xa3a`).
  Otherwise it fires:
  - the list's `events` (`+0x60`, count `+0x6c`), with a scope check per event ("On action event
    X has the wrong scope");
  - one of its `random_events` (`FUN_140a79410`);
  - its `effect` block (`list+0x78`, vtable slot 12, called with the scope).
- **The "game has started" check** (`gamestate+0xa39`) is a debug-build assertion only.
- **Scope:**
  - `on_startup` gets a scope with **no ROOT/FROM** (only the random seed), so country events
    and country effects fail there.
  - Earlier in the same function, for new games the engine itself builds a **country scope for
    the local player** (`FUN_14053a610(scope, &gamestate+0x520 (player tag; +0x524 when 0), 1)`).
    That is exactly what `on_game_loaded` needs.

### Load paths and flags

- **`CCurrentGameState::Load`** (`FUN_1401e2ac0`, logs `CCurrentGameState::Load_START/END`) is
  the only code that sets `gamestate+0xa34` ("loaded from save") = 1. The new-game init
  (`FUN_1401e0610`) and the constructor clear it.
- **Callers of Load:**
  - the file loader dispatch `FUN_140da04f0` (two variants: `FUN_140d9f9c0`, `FUN_140d9ff80`);
  - the stream loader `FUN_141999f00`, which keeps the local player's country and is used by the
    lobby's "File transfer in gamesetup done." path and by `HotJoinGame` (`ingamempcommands.cpp`).
- **Main menu load, Continue, loading from the in-game menu and ironman** all go through the
  file loader, then the in-game idler entry `FUN_140ddc350` → `FUN_140dd9b20`. That is where the
  lifecycle hook already sees "game entered (loaded save)".
  - **Ironman** is `gamestate+0xc0 & 1` and makes no difference for firing.
  - Loading again from the in-game menu is expected to re-enter the idler; the D3 test plan
    checks it.
- **The engine's own session classification** (`playsession_start` telemetry, `FUN_14021ba20`):
  - new/load = `IsLoadedFromSave`;
  - `game_type` = multiplayer if the session's server object (`session+0x58`) is a
    `CNetworkServer` or `CProxyServer`, ironman if `gamestate+0xc0 & 1`, else normal;
  - `hot_join` = `session+0x73e`.
- **Server classes (RTTI):**
  - `CDummyServer`: local, single player;
  - `CNetworkServer`: multiplayer host;
  - `CProxyServer`: multiplayer client;
  - `CDedicatedServer`.
  - The session (`CSession`, `session.cpp`) comes from the idler's vtable slot 17 (`+0x88`) or
    from `(*DAT_14332f698)->vtable[17]`.

### Multiplayer

- **Hot join:** `CSession::bIsHotjoin` (`+0x73e`) is set when the joining client enters
  `HOTJOIN_ASKING_FOR_JOIN` (`FUN_142251120`; also `FUN_142252520(session, bool)`).
  - The joiner loads the host's **current** game state through the stream loader, then enters
    the game. So the game-entered function runs **on the joiner only**, with "loaded from save"
    set.
  - Host and other clients keep running; they don't re-enter.
  - Anything the loader does to game state at that point happens on one machine: an **OOS
    desync**.
- **Session-wide load:** the host loads the save from file; clients receive it by the lobby
  file transfer and load it through `Load` as well. All machines then enter the game before
  the first tick. In principle a local trigger fires on every machine at the same point
  (`on_startup` relies on the same pattern for new games). But:
  - **Not verified statically:** whether a multiplayer **new** game also transfers the state
    to clients (then clients would see "loaded" while the host sees "new"), and which machines
    re-enter after an OOS **resync**.
  - The scope seed uses the synced RNG, so any machine that fires when the others don't also
    shifts the RNG stream.
- **Engine command path:**
  - Lockstep execution is done with `CCommand` subclasses (745 RTTI names), e.g.
    `CSelectEventOptionCommand`, `CExecuteButtonCommand`, and `CPostHotJoinCommand` /
    `CReadyAfterHotJoinCommand` for hot join.
  - There is **no generic "run effect / fire on_action" command**. Adding one means a new
    command class registered in the engine's command factory with matching IDs on all machines.
- **Existing loader code with the same hazard:** `lifecycle`'s "refresh plugin flags after
  load" also writes game state in the game-entered callback. In a hot join it runs on the joiner
  only. It writes the same values the host already has, because all players must run the same
  loader build and features: the served files are part of the checksum. So in practice it
  changes nothing, but it should get the same hot-join guard.

### Without the loader

- **No error expected:** the key is accepted (see above), so `error.log` should say nothing
  about `on_game_loaded`; the list just never fires. To be confirmed in game (D3 test plan).

## D2: options (approved 2026-10-13: Option 1, see "D2 decisions")

### Option 1 (recommended): real on_action, fired by the loader (single player in v1)

- **What the loader does:** after the game-entered callbacks (flag refresh, region rescan),
  when the save was loaded, the loader looks up `on_game_loaded` in the engine's on_action
  database and fires it exactly as the engine fires `on_startup`: synced-RNG seed, engine
  fire function. No registration and no parser hook, because the engine already builds the list
  from every mod's files.
- **Scope:** ROOT = the local player's country (the engine's own player-scope construction),
  so `country_event`, `log`, `set_country_flag` etc. work directly. In observer mode (no
  player country) there is no ROOT, like `on_startup`.
- **When it fires:** only when **all** of these hold, otherwise it logs why and skips:
  - "loaded from save";
  - the server object is a `CDummyServer` (single player);
  - `bIsHotjoin` is 0.
  The test is the engine's own multiplayer/hot-join classification, read through RTTI and
  instruction-derived offsets.
- **Multiplayer: v1 never fires,** with the log line "on_game_loaded not fired: multiplayer
  (host|client, hotjoin=N)". That's safe in every MP case, including hot join and resync. The
  log line also gives the data for a v2.
- **Without the loader:** silent, expected no `error.log` line. The on_action exists but never
  fires.
- **Game update:** about 8 signatures and offsets:
  - DB global, find, fire;
  - scope ctor/dtor and set-country;
  - synced RNG;
  - session getter, server offset, hot-join offset.
  These are ordinary engine functions with distinctive bodies and string anchors
  (`onaction.cpp`, `ingameidler.cpp`). Any miss: the feature stays off, logged, and the guard
  says `no`.
- **Guard:** `hoi4_loader_feature_game_loaded`. Mods normally don't need it (an unfired
  on_action is harmless); it's useful for UI ("migrations supported"). In MP it still says
  `yes`, because it is served before the session type is known; MODDING.md documents that the
  on_action never fires in MP in v1.
- **Docs:** `loader_script_docs.md` gets an "On actions" section.

### Option 2: scripted effects `hoi4_loader_on_game_loaded_*`, run by name

The loader enumerates the scripted-effect database, sorts the names and runs each with the
player scope.
- **Pro:** independent of the on_action database.
- **Con:** needs scripted-effect enumeration and execution (more reverse engineering than
  Option 1). It's not the requested syntax, and mods must invent unique names.
- **Same MP problem and same SP-only gate.** Without the loader it is silent too.
- **Verdict:** strictly worse than Option 1 now that on_action keys are known to be dynamic.
  Keep it only as a fallback if a future build hardcodes on_actions.

### Option 3 (later, multiplayer): lockstep via a network command

Only the host decides, sends a custom `CCommand`, and every machine runs it in the same tick.
A hot joiner receives the post-command state.
- **Pro:** the only design that is MP-safe by construction.
- **Con:** a custom command class plus registration in the engine's command factory (IDs,
  serialization, replay on hot join). That's the largest and riskiest piece of reverse
  engineering so far. **Not proposed for v1.**

### Option 1b (possible v2, needs an MP test first)

Also fire in multiplayer when the whole session loads together: every machine "loaded",
`bIsHotjoin` = 0, before the first tick. It needs evidence that host and clients agree in
every case: lobby load, new game, resync. The v1 log line in MP (the optional MP step of the D3
plan) gathers it.

### Also proposed

Apply the same hot-join guard to `lifecycle`'s flag refresh: skip it on a hot-join client.

## D2 decisions (2026-10-13)

1. **Option 1, single player only in v1:** approved.
2. **Scope, permanent and forward-compatible with a multiplayer version:**
   - once per human-controlled country, in alphabetical tag order, ROOT = that country;
   - in single player that is just the player's country;
   - with no human-controlled country (observer), once without scope, like `on_startup`.
3. **Hot-join guard on the plugin-flag refresh:** same rule as `on_game_loaded`.
   - **The region rescan stays unguarded,** because it only reads game state. It reads the
     `hoi4_srn` flags and writes the loader's own display table (`g_names`), which the
     `GetNameKey` hook serves. Nothing it writes is game state, saved, or compared between
     machines (the OOS checksum covers game state), so running it on one machine cannot
     desync.
4. **Guard semantics:** documenting is enough. `hoi4_loader_feature_game_loaded` means
   "supported", not "fired". MODDING.md recommends idempotent migrations run from `on_game_loaded`
   AND a fallback (`on_weekly`), and warns against using the guard to skip the fallback.

## D3: implementation

### Signatures (all unique on vanilla 1.19.3, patched 1.19.3 and 1.19.2, identical extracted values)

| Signature | Where | Yields |
|---|---|---|
| `kSigPlayerScope` | game-entered, new-game player scope | `CEventScope` ctor, set-country, dtor; player tag `+0x520` (imm and disp must agree) |
| `kSigOnStartupSeed` | game-entered, before `on_startup` | `SyncedRandom(file, line)`; ctor cross-checked against `kSigPlayerScope` |
| `kSigOnStartupFire` | game-entered, `on_startup` fire | `COnActionDataBase*` global, `Find`, `Fire`; literal checked to be `"on_startup"` |
| `kSigSessionHotjoin` | `playsession_start` telemetry | idler session getter (vtable `+0x88`), `bIsHotjoin` `+0x73e` |
| `kSigSessionServer` | same | session getter (cross-checked), server `+0x58` |

**Server classes:** the vtables of `CDummyServer`, `CNetworkServer`, `CProxyServer` and
`CDedicatedServer` are found by RTTI name. A server whose vtable matches none of them is
logged with its RTTI name if readable, and counts as "not single player".

### Code

- **`Engine::QuerySession(idler)`:** session → server vtable and `bIsHotjoin`, read under SEH.
- **`Engine::OnActionDefined(name)`:** compares `Find(name)` with `Find("hoi4_loader_nx")`
  (the null object). So there's no hardcoded "is null" offset.
- **`Engine::FireOnAction(name, tag)`** does what the engine does for `on_startup`:
  - seed from the synced RNG (file string "hoi4_loader on_game_loaded");
  - `CEventScope(seed & 0x7fffffff)` in a 0x400-byte buffer (engine size 0xb0);
  - `SetCountry(scope, &tag, true)` if `tag > 0`;
  - `Fire(db, list, scope, false)`, then the destructor;
  - all under SEH; a fault deactivates the feature.
- **lifecycle:**
  - queries the session on every game entry and logs it, e.g. "session: CDummyServer, single
    player";
  - adds `OnGameEnteredLate` (runs after all `OnGameEntered` callbacks: region rescan, flag
    refresh);
  - adds `SessionAllowsLocalWrites`: true only inside a game-entered callback, with a known
    session, single player, no hot join. An unknown session counts as multiplayer (fail
    closed).
- **`plugin_game_loaded.cpp`:** on a loaded save, if `SessionAllowsLocalWrites` and the
  on_action is defined, it fires once with ROOT = the player's country, or once without scope
  when observing. Every skip is logged with its reason.
  - **v1 human countries = the local player:** single player has at most one human country.
    A multiplayer version would collect every human country and sort them by tag at that
    point.
- **Docs:** `document_on_action` adds an "On actions" section to `loader_script_docs.md`.

### Tests

- `native_script_test`: on_actions docs section, 66 checks.
- Smoke runs: `game_loaded` "DISABLED, requires lifecycle" on the stand-in exe; guard file
  served `no`.

### Still to verify in game

- **Fires once** per load path: main menu, in-game load, Continue, ironman.
- **Order:** after the flag refresh.
- **Scope:** ROOT is the player's country.
- **Session:** the class logged in single player is `CDummyServer`.
- **No error** for the on_action without the loader.
- **The weekly fallback** migrates alone (`[features] game_loaded = 0`).
- **Optional multiplayer run:** the logged session classes on host and client, and that
  nothing fires.

### In-game results (2026-10-13, vanilla 1.19.3, single player)

- **Steps 1-6 pass:**
  - on a loaded save it fires right after loading ("fired 1"), and a second load shows 2;
  - it never fires on a new game (`on_game_loaded: new game, not fired`);
  - ironman behaves the same.
- **Session and order:** the session logs as `CDummyServer, single player`. The `loader.log`
  order is right: region rescan, plugin flag refresh, then `on_game_loaded fired`.
- **Step 7 (migration through `on_game_loaded`):** works as expected.
- **Still open:**
  - **step 8:** the fallback on its own, with the kill switch;
  - **step 9:** without the loader (no `error.log` line expected for `on_game_loaded`);
  - **step 10:** multiplayer, including hot join: logged session classes, nothing fired, no
    OOS.

### Follow-up fixes after the D3 test

- **region_names change detection:** it used to rescan (and log) on every `set_global_flag` /
  `clr_global_flag` effect, five times per week from `hoi4_loader_init` alone.
  - It now hooks the engine's flag set/clear functions (`kSigFlagSet` / `kSigFlagClear`,
    already resolved) instead of the two effect `Execute` slots, so the resolved token is
    available.
  - It rescans only for the global flag container and a token whose engine string starts with
    `hoi4_srn_`: a prefix `strncmp`, no allocation.
  - Rescans are logged only when they change something.
  - Once per game entered it logs "since the last game entry: N global flag change(s) ignored
    (not hoi4_srn_), M rescan(s) without change".
  - The native effects edit flags under a thread-local "own edit" marker and rescan once
    afterwards.
  - Coverage: everything that reaches the two engine functions. That's the same effects as
    before plus anything else that calls them.
- **on_game_loaded log line:** it names the tag (`ROOT = FRA`), via `kSigCountryTagName`, the
  engine's tag → string function used by the telemetry `nation` field. It matches once on
  vanilla 1.19.3, patched 1.19.3 and 1.19.2.

### Bug found in the D3 log: the flag's set date was read from the wrong offset

- **Where the date really is:** `CScriptFlag` = `{ vtable, token @+8, CGameDate @+0x10 (date int
  @+0x18; secondary vtable @+0x20, which the save reader calls for token 0x284a), short value
  @+0x28, short days @+0x2a }`.
  - Get-or-create (`FUN_140cbf6d0`) writes the current date to `+0x18` on every set.
  - `CGameDate`'s secondary `Read` (this = `+0x20`) stores at `this-8` = `+0x18`.
- **The bug:** the loader read `+0x20`, the low half of a vtable pointer, identical for every
  flag. So "most recently set flag wins" was really "alphabetically larger key wins". It's
  fixed (`kFlagEntryDate = 0x18`). It only matters when a region has several `hoi4_srn` flags.

### Open: a region name disappears about a week after loading

- **What the log shows:** in the D3 log, region 42 showed name A after two loads of the same
  save (22:18:59, 22:20:22). Both times it went back to its original name at the first weekly
  flag burst (22:19:59, 22:20:59), with no reset and no `clr_global_flag` of the flag.
- **The only engine removal path found besides clear effects: `flag_manager.daily`**
  (`FUN_140cbfa90`). Every day it decrements `days` for each flag with `days > 0` and removes
  the flag when the count reaches 0.
  - The loader always sets `days = 0`.
  - The save writer writes `days` only when > 0; the save reader reads it into `+0x2a`.
- **Unconfirmed explanation:** a flag loaded from the save ends up with a small positive
  `days` (e.g. load copies a flag object whose `days` was not initialised).
- **Diagnostics added:** on every game entry `loader.log` lists each `hoi4_srn` flag with its
  value, `days` (marked EXPIRES if > 0) and set date.
- **Consequence of the new change detection:** an engine-side removal is no longer noticed at
  the next unrelated flag change, only at the next `hoi4_srn` change or game entry. The display
  keeps the name until then. The re-check below decides the real fix.
- **Second observation (2026-10-14, re-check run accidentally still on the old DLL, build
  `a0d36d00…`):**
  - **When it happened:** after loading the name-A save (19:28:20), the name survived the first
    two weekly flag bursts (19:28:58, 19:29:03). It reverted at the third (19:29:51), again with
    no reset and no `clr_global_flag`.
  - **What that suggests:** the flag vanishes a varying number of days after a load (within a
    week in the D3 log, two to three weeks here). That fits an uninitialised `days` better than
    a fixed timer. Still unconfirmed: the flag dump needs the new DLL.
  - **Same run, date-offset bug:** "Rename to C via flags" clears only the A and B flags, so the
    long-key flag stayed. The old DLL then logged "region 42 has 2 hoi4_srn flags; using
    '…VERY_LONG…'": the alphabetically larger key, not the newer C. That matches the
    `kFlagEntryDate` bug fixed in `17c75ef`. With the fix, C must win.

### Re-check with `17c75ef` (2026-10-14, DLL `a0ac28dd…`)

- **Steps 1-4 pass:**
  - **Startup:** `country_tag_name` resolves; the hooks are `flag_set` / `flag_clear`.
  - **No noise:** no rescan lines during play. Entry summaries "15 ignored, 1 rescan without
    change" and "29 ignored, 3 without change" (the entry rescan plus the two `hoi4_srn` clears
    of the C decision).
  - **Renames:** A, B, reset, dash, long and C each log one change. C now wins over the
    remaining long-key flag ("has 2 hoi4_srn flags; using '…_C'"), so the date fix is confirmed
    in game.
  - **Tag:** `on_game_loaded fired: ROOT = FRA`.
- **Step 5, first half:** the name-A save loads with `hoi4_srn_42_…_A: value 1, days 0, set date
  60759371`.
  - `days 0` means the flag has no expiry countdown, so the expiry hypothesis is ruled out for
    this save.
  - Still open: whether the flag survives four weeks of play (status event, then save and
    reload).
- **Step 5, second half: passes.**
  - **What was tested:** from the loaded name-A save, the game ran 3 March to 10 April (5+
    weekly flag bursts, 39 non-`hoi4_srn` flag changes ignored). The map kept "Loader Test Sea A"
    throughout. The game was then saved and reloaded.
  - **Result:** the reload lists the same flag unchanged (`value 1, days 0, set date 60759371`).
    The flag was never removed.
- **Conclusion on the disappearing name:** it does not reproduce with `17c75ef`, so it is
  closed. The flag itself survived; what reverted was the old build's display.
  - **Where it came from:** the old build re-read the global flags after every
    `set_global_flag` / `clr_global_flag` effect `Execute`. Twice it found no `hoi4_srn` flag
    there and reset the name, although the flag existed: the same set date survives in the
    save.
  - **Exact cause:** not identified. One unverified explanation is that those `Execute` calls
    ran while another thread was changing the flag container. The irregular 19:29:51 burst (5
    sets spread over 120 ms) would fit.
  - **Residual risk in the new build:** it still rescans inside the flag set/clear hook, but
    only for `hoi4_srn_` flags. A wrong read could only follow a mod's own region-name change.
    The next change or game entry corrects it.
  - **Superseded:** the rescan is now deferred to the main thread (see "Threading model"
    below), so no hook reads the container any more.

---

# Threading model (the loader's platform rules)

This section holds for every hook into game state, not only `region_names`.

**Method:** Ghidra on the 1.19.3 copy. Evidence came from:
- profiler zone names (`country.daily_parallel`, `flag_manager.daily`, ...);
- RTTI and the template names of the TBB `start_for<...>` vtables;
- the engine's own debug assertions (`ThreadIsMainThread()`, `_ThreadForbidCount`);
- cross-references to the flag functions.

Addresses are 1.19.3. The new signature is checked on all three builds.

## Threads

- **Main thread:**
  - `main` (`FUN_140126e50`) registers it as "Main Thread": `FUN_1424d3fb0` sets a per-thread
    flag, and `ThreadIsMainThread()` (`FUN_1424d3f90`) reads it.
  - It then runs `CApplication::Run` (`FUN_14222e7e0`): `while (!quit) { ...;
    DoFrame(app, true); }`.
- **TBB worker threads:** `tbb.dll`'s task scheduler, used through `PdxParallelFor` /
  `PdxParallelForContainer` (`tbb::parallel_for` with an auto partitioner). The calling thread
  waits for each loop to finish.
- **Others, seen in strings but not traced:** the audio update thread (`AudioUpdateThread`), the
  XInput haptic thread, and threaded loading (`threadedload`) while the databases load.

## One frame: `CApplication::DoFrame(app, bool topLevel)` (`FUN_14222eeb0`)

In order:
1. The main-thread assertion.
2. The synced RNG is switched to "forbidden" for the frame.
3. Events are pumped.
4. The current idler's `Update` runs (`app+0x38`, vtable `+0x20`).
5. If an idler switch is pending, it happens (this is where "game entered", `FUN_140dd9b20`,
   runs).
6. Frame pacing.

**In game**, `CInGameIdler` runs `CSession::Update` (`FUN_142252d00`, `session.cpp`). It executes
the queued commands (vtable `+0x50`, with `session+0x73c` set while one executes): player input,
network commands, and `CHourlyTickCommand::Execute` (`FUN_140f06bf0`, RTTI). That calls
`CGameState::Update` (`FUN_1401dd370`):

| Part | Function |
|---|---|
| hourly | `FUN_1401df400` |
| daily, `gamestate.daily` | `FUN_1401d4810` |
| weekly, `gamestate.weekly` | `FUN_1401f2430` |
| monthly | `FUN_1401e34f0` |
| yearly | `gamestate.yearly` |

**Nested frames:**
- During long ticks the tick functions call `DoFrame(app, false)` themselves: 60+ call sites,
  for example every 5 countries in the daily and weekly country loops and between phases. This
  is gated on `gamestate+0x4c0` and a global switch, and keeps the UI responsive.
- So UI code, and any loader hook into UI functions, can run **on the main thread in the middle
  of a tick**, between two countries. These calls never overlap a parallel section, because
  they are made from the serial code.
- Only `CApplication::Run` calls `DoFrame` with `true`. This is verified on 1.19.3 and 1.19.2
  (`B2 01 48 8B CB E8 <DoFrame>`).

## What runs where

| Work | Thread | Evidence |
|---|---|---|
| `on_weekly`: per country, `CCountry::WeeklyUpdate` `FUN_140718ca0` fires the list cached at `db+0x98` | main, serial loop over countries | `FUN_1401f2430` |
| Country daily on_actions (e.g. `on_border_war_lost`), country flag expiry: `country.daily` `FUN_1406e76a0` | main, serial loop | `FUN_1401d4810`, after `country.daily_parallel` |
| Global flag expiry: `flag_manager.daily` on `gamestate+0x258` | main, serial | `FUN_1401d4810` |
| `on_startup`, `on_game_loaded` (loader) | main, in "game entered" | Part D |
| Commands: decisions, player actions, MP | main, `CSession::Update` | |
| Script effects and triggers called from all of the above | main | |
| `state.daily_parallel` (`CStateDailyUpdateThreaded`), `daily.strategic_region_update`, `country.daily_parallel`, a per-country member update, `CUpdateDiplomacyFirstPass`/`SecondPass`, `country.post_daily_parallel` (`CCountryPostDailyUpdateThreaded`), `hourly_parallel`, weekly career profiles | TBB workers; main waits | `start_for<...>` vtables in `FUN_1401d4810`, `FUN_1401f2430`, `FUN_1401d85a0` |

**Who writes flags.** Callers of `FlagSet` / `FlagClear`:
- the `Execute` slot (13) of the 15 `Set*/Modify*/Clear*FlagEffect` classes: global, country,
  state, character, industrial organisation, project;
- three console commands.

The loader on the save is `CFlagManager::Read`, which creates entries directly. Nothing else
calls them.

## Guards the engine has (and does not have)

- **No lock on flags.** `CFlagManager` holds a `CPdxArray` of 0x30-byte `CScriptFlag` entries:
  pointer `+8`, capacity `+0x10`, count `+0x14`, allocator `+0x18`.
  - Set is a linear search, then an append.
  - Growth allocates a new buffer and moves the entries while **count is temporarily 0**, then
    frees the old buffer.
  - Clear erases in place.
  - So a reader on another thread can see count 0, shifted entries or freed memory.
  - The same pattern (`CPdxArray`, no lock) holds for game state generally.
- **The checks are debug-only.**
  - Gamestate accessors assert `_ThreadForbidCount == 0 && "Current thread is forbidden to
    access gamestate"` (TLS `+0x10`).
  - Many functions assert `ThreadIsMainThread()`: "Should not be called in a thread", "You are
    not allowed to do this here", "Refreshing abilities from non-serialcontext, OOS may occur!".
  - All of these are gated on the assertion switch `DAT_1435e1b52`. In this release build
    nothing writes the forbid counter: the only TLS `+0x10` writer found is profiler code. **The
    engine enforces nothing at runtime; the convention is the protection.**
- **Synced RNG:** it is switched to forbidden around every parallel section and in each frame
  (`FUN_1422345b0`, `CRandom::IsForbidden()`), and `"ChangeGameStateSeed == false ||
  ThreadIsMainThread()"`.
- **Some subsystems have their own `SRWLock`** (e.g. `DAT_14332f6a0+0xa18`, taken at the end of
  the daily and weekly update). Flags have none.

## Rules for the loader

1. **Game state is written only on the main thread, in serial code.** Flags in particular are
   written only from effects, the console and save loading.
2. **A hook into an engine function may run on any thread:**
   - a TBB worker, for anything reachable from the parallel sections (state, country and
     diplomacy updates, AI helpers, map and UI helpers);
   - a loading thread;
   - the main thread in the middle of a tick (nested frames).

   **Don't read game state in a hook.** Record what you saw with an atomic and defer the work.
3. **Safe point: the start of a top-level frame.** That is the outermost `DoFrame` on the main
   thread, before the frame's commands and tick. No tick, no parallel section and no nested
   frame is running there.
   - `lifecycle` hooks it (`kSigAppDoFrame`) and offers `OnMainThreadFrame` (every frame) and
     `RunOnMainThread` (one-shot, from any thread).
   - It runs in the main menu too.
4. **"Game entered" runs on the main thread, outside the tick** (an idler switch inside a
   frame). Its callbacks may read and write game state. `loader.log` now warns if one ever runs
   on another thread.
5. **Native effects run where effects run (main thread). Native triggers may be evaluated on any
   thread**, as vanilla triggers are: atomics only, no locks, no allocation.
6. **Lexer-ready:** no game exists yet. `loader.log` now records its thread and whether it is the
   main thread.

## Not proven statically (runtime checks added)

- **That no TBB task body executes script effects.** The calls are virtual, so the call graph is
  incomplete. Every on_action, event and command entry point found is serial.
  - **Runtime check:** the flag hooks count every flag set/clear (any container) made off the main
    thread. Each game entry logs it as "N flag change(s) off the main thread". 0 is expected.
- **Which threads call `GetNameKey`** (map labels may be built on workers): the `region_names`
  detour reads only atomics, so it is safe either way.
- **The old disappearing name:** no explanation has been confirmed. If the counter ever shows
  off-main flag writes, the cause is found. Either way, the deferred design no longer reads the
  container from a hook.

## Implementation: deferred rescan and main-thread queue (2026-10-14)

- **`kSigAppDoFrame`:** `DoFrame`'s prologue. Unique on vanilla 1.19.3 (`0x14222eeb0`), patched
  1.19.3 and 1.19.2 (`0x142219f70`).
- **`lifecycle`:**
  - **Frame detour:** at nesting depth 0 it records the main thread on the first frame, then runs
    `RunMainThreadWork`: the frame callbacks, then the queued tasks, which are swapped out under a
    mutex and run outside it, each under SEH.
  - **API:** `OnMainThreadFrame`, `RunOnMainThread`, `IsMainThread`, `MainThreadQueueAvailable`.
  - **The frame hook is optional:** without it, lifecycle callbacks still work and features
    needing the queue stay off.
  - **New log lines:** "Lifecycle: main thread N (first frame); lexer callbacks ran on ...",
    and the lexer thread id.
- **`region_names`:**
  - **Hooks:** `flag_set` / `flag_clear` only compare the container pointer (cached on game
    entry), compare the token prefix, and OR a reason bit into `g_dirty`. They also count calls
    made off the main thread.
  - **`OnFrame`:** exchanges `g_dirty`; if any bit is set it rescans and logs the combined reason
    (e.g. "hoi4_srn flag set, set_strategic_region_name").
  - **Native effects:** they still edit flags inline (main thread), then only mark dirty.
  - **Game entry still rescans synchronously,** which keeps the order rescan → plugin flag
    refresh → `on_game_loaded`.
  - **It now requires the main-thread queue.**
  - **`strategic_region_has_custom_name`** reflects the display, so right after a rename in the
    same effect block it answers for the old name. Its help text and MODDING.md say so.
- **Docs:** a new section, "Threads and hooks (for plugin authors)", now in DEVELOPING.md.

## In-game results (2026-10-14, vanilla 1.19.3, DLL `de1d0118…`)

- **Startup:** `app_do_frame` resolves to `+0x222eeb0` and its hook is queued.
- **Threads:** in three runs, "Lifecycle: main thread N (first frame); lexer callbacks ran on
  the main thread". So lexer-ready runs on the main thread too.
- **Renames:** A, B, reset and C each give one rescan line, written ~16 ms (one frame) after the
  effect's own line. The C decision gives a single `rescan (hoi4_srn flag set, hoi4_srn flag
  cleared): 1 change(s)`.
- **Entry summaries so far:** "0 flag change(s) off the main thread". These are only the first
  entries of fresh sessions, so they cover no play time yet. A count over weeks of play is
  still open.
- **No "game entered off the main thread" warning.**
- **The D3 step 8 and 9 attempts did not test what they should have:**
  - **Step 8:** `loader_config.ini` was unchanged (last modified 2026-10-13), so `game_loaded`
    stayed active. The log has `on_game_loaded fired: ROOT = FRA`, and the "immediate"
    migration was `on_game_loaded`'s.
  - **Step 9:** the loader was still loaded (`loader.log` 22:36, pid 46308; `version.dll` in the
    game folder untouched since 21:17). `game.log`: "save migrated to data version 2 by
    on_game_loaded".
  - **Steps 8 and 9 stay open.** One positive result: a version-1 save loaded with the loader was
    migrated by `on_game_loaded` right on load.

### D3 step 8 passes (2026-10-15, kill switch `game_loaded = 0`)

- **Startup:** `loader.log` has "Feature game_loaded (engine tier): DISABLED in
  loader_config.ini [features]", and the guard is served as "no".
- **Load:** `old_save` loads with no `on_game_loaded` and no event.
- **Status event:** data version 1, migration pending, guard no.
- **Fallback:** within the first week, "Save Migrated … by the on_weekly fallback". `game.log`
  has `save migrated to data version 2 by the on_weekly fallback` (loaded twice, both times the
  same).
- **Bonus threading data:** the second load in the same session summarised 17 flag changes made
  during play, with 0 off the main thread.

### D3 step 9 passes (2026-10-15, without the loader: `version.dll` renamed)

- **The loader did not run:** `loader.log` is unchanged since the 19:17 run.
- **`old_save` loads normally.** `game.log` has `save migrated to data version 2 by the
  on_weekly fallback` within the first week.
- **`error.log` has no line about `on_game_loaded`.** An `on_actions` key nobody fires is
  silently accepted, as D1 predicted.
- **Expected errors:** `Unknown trigger-type` / `Unknown effect-type` for the three native region
  commands (the test mod's decisions and scripted localisation) are the documented cost of
  native commands without the loader.
  - The user's verdict: acceptable. A mod that uses native commands requires the loader.
  - Mods that must run without it use the flag protocol (MODDING.md).
- **Remaining `error.log` lines:** they are unrelated (mod descriptors, vanilla graphics, the
  lobby `remotefile.cpp` exception) and appear with the loader too.
- **Afterwards:** `version.dll` was restored, and the kill switch stays commented out.
- **D3 status:** steps 1-9 pass. Only step 10 (multiplayer and hot join) is open; it needs a
  second player.

---

# Part E: numeric data triggers

## E1: findings (vanilla 1.19.3 copy in Ghidra; addresses for orientation only)

Sources:
- `documentation/triggers_documentation.md` and `dynamic_variables_documentation.md`;
- the vanilla trigger classes found by RTTI (slot 22 = evaluate, slot 23 = value);
- the UI code that shows the same numbers.

Nothing below has been checked on 1.19.2 or the patched build yet; E2 does that per signature.

### Engine number format (all values)

- **Fixed point:** game values, script variables and value triggers use `CFixedPoint`, an
  **`int64` scaled by 100000** (1.0 = 100000).
  - Evidence: variables are converted with `/ 100000` (`FUN_1413a1cd0`); strength and
    organisation ratios are computed as `cur * 100000 / max` and clamped to `[0, 100000]`.
  - Integer arithmetic only, so it's **deterministic on every machine**. The loader computes in
    `int64` the same way and never uses floats.
- **Two vanilla numeric trigger bases:**
  - **`CIntTrigger`** (e.g. `CNumOfFactoriesTrigger`): slot 22 `FUN_1413a1cd0` compares
    `int GetValue(scope)` (slot 23) with an int or a variable (`/100000`). Operators: `>`
    (token 0x1d3), `<` (0x1d4), `=` (equality).
  - **`CValueTrigger`** (e.g. `CHasUnitStrengthTrigger`, `has_stability`): slot 22 `FUN_1413a2180`
    compares a `CFixedPoint` (slot 23 writes it). The right side is a script value or variable,
    evaluated with `FUN_140544c90`. Operators: `<` means less; **`>` and `=` both mean
    "greater than"**, which is vanilla's quirk. An optional 0..1 range check is slot 25.
- **Block triggers with operators exist in vanilla.** Examples: `divisions_in_state = { state = 5
  size > 3 }`, `army_manpower_in_state = { amount < var }`.
  - The block-item reader (slot 6, e.g. `FUN_140439320`) takes the operator from `parser+0x78`
    when it reads the compare key and stores it next to the value: `size` → op `+0x13c`, value
    `+0x138` via `FUN_1424c08d0` (int).
  - Variable-capable parameters are read into a script-value holder (its vtable `+0x18` reads)
    and evaluated with `FUN_140544c20` (int) or `FUN_140544c90` (fixed).

### Data locations found

| Data | Where | Cost per evaluation |
|---|---|---|
| Strategic region by id | `gamestate+0x2e0[id]`, count `+0x2ec` (already used by `region_names`) | O(1) |
| State by id | `gamestate+0x2c8[id]`, count `+0x2d4` | O(1) |
| Provinces of a state / strategic region | `obj+0x18` array, count `obj+0x24` (both, from `divisions_in_state` and `ships_in_area`) | O(provinces) |
| Land units (divisions) in a province | `province+0x110`, count `+0x11c`; owner tag at `unit+0x1d8` | O(units there) |
| Naval units (fleets/task forces) in a province | `province+0xf8`, count `+0x104`; ships of a unit via `FUN_140d6eeb0(unit)` → array, count `+0xc` | O(units × ships) |
| Combats in a province | `province+0x170`, count `+0x17c` (added by `FUN_140e797f0`) | O(combats there) |
| All combats | `CCombatManager` embedded at `gamestate+0x260`: array `+0x268`, count `+0x274`. `CLandCombat` (0xd8) and `CNavalCombat` (0x128) | O(all combats) |
| Country's divisions | `country+0x290`, count `+0x29c` (the `army.daily` loop) | O(divisions) |
| Division strength / organisation ratio | `CArmy` vtable slot 34 / 39 (`FUN_140c87920` / `FUN_140c82b60`): `cur*100000/max` via virtual getters `+0xf8/+0x108`, `+0x120/+0x130` | 4 virtual calls |
| At war (A, B) | `country(A)+0xf88` → `+8[tagIndex(B)]` → `+0x2e8` war, and `war+0x49 == 0` (from `has_war_with`, `FUN_1403d9c40`) | O(1) |
| Air power per country per region | `gamestate+0x690` air system → `+0x30[tagIndex]` country air → `+0xe0[region+0x60]`, entries of 0xa0 bytes; `[0]` = our power, `[1]` = enemy power (`FUN_140c54e30`) | O(1) |
| Naval dominance per region | `region+0xe8` → array `+0x40` of 0x50-byte entries (country tag at `+0`, dominance `int64` at `+0x20`), count `+0x4c`; friendly vs enemy summed in `FUN_141003f50` (`has_naval_control`) | O(countries present) |
| Military production | `country+0xf68` production object: `+0x2b8` military factories (fixed), `+0x2d8`/`+0x2f0` subtracted for "available" (`num_of_available_military_factories`) | O(1) |
| Production lines | `CMilitaryProductionLine` (RTTI): country `+0x20`, equipment `+0x88` (→ `+0x3f0` type, archetype `+0x4d8`). **Line list location and the factories field are not pinned down yet** (save tokens of the line writer `0x35c9`, `0x2e42`, ... to match in E2) | O(lines) |

**Air superiority as shown in the region panel** (`FUN_141880500`, `AIR_SUPERIORITY_BAR_TOOLTIP`):
- **Formula:** `pct = our * 100000 / (our + enemy)`, clamped to `0..100000`, and 0 if both are 0.
  The country is the player (`gamestate+0x520`).
- **It is simulation state:** the same array is read by land combat (`FUN_1412af7c0`), unit
  speed (`FUN_140c7fdb0`), raids and AI, so it must match on every machine. It's recomputed by
  the air manager (`airmanager.daily` and hourly).
- **Open question:** whether it's valid right after loading a save, before the first update.
  An E2 test point.

**Naval dominance** (1.13+ "Naval Dominance" with a "Control ratio" in the UI):
- **Formula:** `has_naval_control` sums friendly (allied) and enemy (at war) dominance in the
  region and compares the ratio with a define.
- **Proposed value:** `friendly / (friendly + enemy)` as 0..1, the "control ratio". E2 must check
  it against the UI.
- **Synced:** dominance moves day by day toward a target, so it's simulation state.

### Per wanted trigger

1. **Air superiority (region, country).**
   - Vanilla has nothing (no strategic-region triggers apart from `hidden_trigger` /
     `meta_trigger`).
   - Feasible: O(1) read; synced (used by combat).
2. **Naval dominance (sea region, country).**
   - Vanilla only has the yes/no `has_naval_control` / `has_enemy_naval_control`.
   - Feasible: a small loop; synced.
3. **Active battles (state / strategic region / involving country).**
   - Vanilla has nothing at country or region level (only combatant-scope triggers inside a
     battle).
   - State and region: loop over provinces, read the combat count. Cheap.
   - Country: loop over all combats and check both sides. That's O(combats), and the side
     layout is still to be found in E2.
   - Synced: combats are game state.
4. **Units present.** Vanilla partly covers this, own units only:
   - `divisions_in_state` (state; owner = scope country or the same tag group via
     `FUN_140bb52f0`);
   - `ships_in_area` (sea region, own);
   - `num_planes_stationed_in_regions` (regions, own planes by base);
   - country variables `num_armies_in_state@id`, `num_ships`, `num_deployed_planes`.

   What's missing: strategic-region divisions, and the `any` / `enemy` owner filters.
   - Divisions and ships: loop over the region's or state's provinces → units → owner check
     (plus the at-war check for `enemy`).
   - Planes: `own` loops over the country's air wings, as vanilla does. `enemy` / `any` would
     either read counts from the 0xa0-byte air entry (if it has them, which E2 checks; the UI
     shows "active fighters/bombers/CAS" per side) or fall back to looping over every
     country's wings, which is too expensive.
5. **Average strength / organisation.**
   - Vanilla has unit-scope `unit_strength` / `unit_organization` (0..1) only.
   - Country: loop over all divisions with 4 virtual calls each, 100-1000+ divisions. **The
     most expensive item**; it must not sit in AI-evaluated blocks.
   - State: divisions in the state's provinces. Cheap.
6. **Factories assigned to an equipment type or archetype.**
   - Vanilla has only totals (`num_of_military_factories`, `num_of_available_military_factories`).
   - Loop over the country's production lines (tens). Cheap once the list is found (E2).
   - Synced: production is game state.
7. **Resource deficit: drop it, vanilla has it.**
   - Variable `resource@steel` = "surplus resources in country".
   - The trigger `has_resources_in_country = { resource = steel amount < 0 }` (the balance).
   - The components are there too: `resource_produced@`, `resource_imported@`,
     `resource_exported@`, `resource_consumed@`.
   - So deficit = `-resource@X`: needed = consumed + exported, available = produced + imported.

### Variables (`set_variable = { x = ... }`)

- **How vanilla auto-generates them:** game variables are per-scope maps of
  `std::function<CFixedPoint(scope, int target, CScopedVariable*)>`
  (`NCountryGameVariableInitialization`, map at `DAT_143330ce0`). The "auto generated using the
  trigger with same name" ones are added by
  `CCountry/CState/CUnitLeader/CGameState::AddTriggerDynamicVariable(name, CValueTrigger* or
  CIntTrigger*, desc)` (`FUN_1406d2a20` etc.).
- **The dispatcher:** a value trigger's **vtable slot 18** (`FUN_1413aafb0` for `CValueTrigger`,
  `FUN_1413aae70` for `CIntTrigger`) calls the right `AddTriggerDynamicVariable` for each scope
  bit of its slot 14 mask.
- **Consequence:** a native numeric trigger cloned from these bases can register itself as a
  variable by calling its own slot 18 once, on a prototype object the loader keeps forever. Who
  calls slot 18 in vanilla, and when, is still open; E2 makes sure the loader's call comes after
  the engine's map exists.
- **Limits:**
  - **Scopes:** variables exist for country, state, unit leader and global scope only, not
    strategic regions. So `air_superiority` can't be a region-scope variable.
  - **Parameters:** a trigger-backed variable has no arguments, so it works only when every
    parameter defaults from scope, e.g. `avg_division_strength` in country scope.
- **Variables with a target** (`x = air_superiority@42`) would need the loader's own
  `std::function` in the engine's map. That relies on MSVC STL binary compatibility and the
  engine's map insert, so it's riskier. Proposed for later, not v1.

### API proposal

1. **Numeric value triggers** (`register_native_numeric_trigger`):
   - **Value:** `int64 value(const Args&, const Scope&)` in fixed point. The kind is `Int` (a
     count) or `Ratio` (0..1).
   - **Templates:** the int kind clones a `CIntTrigger` (`CNumOfFactoriesTrigger`); the ratio
     kind a `CValueTrigger`, with the 0..1 range check (slot 25) kept.
   - **Value form:** `air_superiority > 0.6` when the scope supplies every parameter. Operators,
     variables on the right (`> var`) and **variable registration (slot 18) come from the
     engine**.
   - **Ratios are 0..1 like vanilla** (`has_stability < 0.6`). The tooltip shows percent.
2. **Block form with a comparison:**
   - Example: `air_superiority = { region = 42 value > 0.6 }`.
   - **Reading:** the loader's block-item reader stores `parser+0x78` (the operator) when it
     reads the designated compare key (`value`, or `count` for counts). The right side goes
     into an engine script-value holder (variable-capable, like vanilla's `state =` holder);
     E2 finds its constructor and vtable in a vanilla block trigger.
   - **Evaluation:** compute the value, resolve the right side with `FUN_140544c20/90`, compare.
     The compare semantics are copied from the base (int: `=` `<` `>`; ratio: `<` and `>`,
     with `=` meaning `>` as in vanilla, documented).
3. **Parameter defaults from scope** (general; also for existing commands):
   - `ParamSpec` gains `from_scope`: `StrategicRegion`, `State`, `Country`, or `RootCountry`.
   - **Parse time:** a parameter that is missing but has a scope default isn't an error.
   - **Evaluate time:** a missing value comes from the current scope (or ROOT for
     `RootCountry`). If the scope doesn't provide it, the trigger is false and one line is
     logged (no allocation on the hot path: a per-command flag).
   - **Existing command:** `set_strategic_region_name = { name = KEY }` inside a strategic
     region scope.
   - **Which country:** in a strategic-region scope, data triggers use **ROOT** if it is a
     country, else the scope's country if any.
4. **Tooltips:**
   - Ratio, e.g. "Air superiority over Bay of Biscay (42) above 60% (currently 64%)".
   - Count, e.g. "Battles in Normandy (state 15): more than 2 (currently 3)".
   - Built in the tooltip callback (allocation is fine there). The current value comes from
     the same evaluator.

### Thread rule (refining DEVELOPING.md "Threads and hooks")

The current rule is "native triggers may only read atomics". Data triggers must read game state.

**Proposed rule:**
- `evaluate` may **read** game state. It's safe because all game-state writes happen serially on
  the main thread (NOTES "Threading model"), and the engine's own triggers read the same data
  from AI worker threads.
- **No** writes, no caching across calls, no allocation, no logging (except one flag-guarded
  line), and no locks.
- **Never call an engine function that:**
  - asserts or needs the main thread (synced RNG `FUN_142233fa0`, anything in the tick,
    `DoFrame`);
  - allocates;
  - logs on its normal path. Several vanilla getters log on bad input, e.g. "Region ID had an
    unexpected value". Validate ids before calling them.
- **Loops must be bounded** by the data, with no recursion over scopes.

**Getters found safe so far** (pure reads, no asserts in release, no allocation):
- `FUN_140bb48f0` (tag → country), `FUN_140bb5490` (tag → index), `FUN_140bb52f0` (tag
  group compare);
- `FUN_1406f9600` (country air), `FUN_140c54e30` (air region entry);
- `FUN_141003f50` (naval control: reads, plus a define via `FUN_14143c720`, to be checked);
- `FUN_140d6eeb0` (ships of a naval unit);
- `CArmy` slots 34/39 and the getters they call (to be checked in E2 for allocation);
- `FUN_140c7e7c0` / `FUN_140b9f5c0` (unit → template → type);
- direct reads of the arrays in the table above.

The release asserts are compiled out, so "asserts" here means behaviour, not the check.

### Feature split (one guard per group; a broken signature disables only its group)

| Feature | Triggers | Depends on |
|---|---|---|
| `region_control` | `air_superiority`, `naval_dominance` | air system, air entry, region naval object, at-war / ally checks |
| `military_counts` | `battles_count`, `divisions_count`, `ships_count`, `planes_count` | state/region province lists, province unit/combat arrays, combat manager, at-war check |
| `army_condition` | `avg_division_strength`, `avg_division_organisation` | country division list, `CArmy` slots 34/39 (RTTI) |
| `production_data` | `factories_assigned` | production lines (to be found) |

Each feature requires `lifecycle` (native registration) and the new numeric API. Before it
reports "supported", each one also runs a self-check: array sizes against the region and state
counts, values in range.

## E1 decisions (2026-10-15)

1. **Ratios are 0..1** like vanilla; tooltips show percent.
2. **Operators copy vanilla:** for ratios `=` behaves like `>`; for counts `=` is equality. This
   is documented in MODDING.md and the generated docs.
3. **The country-wide averages ship anyway.** Their cost is measured (time per evaluation and per
   in-game day at speed 5, with the test mod using them in `ai_will_do`), then documented from
   the numbers. No caching across calls.
4. **Planes take `owner = own` only** if that is all the region data supports. The `owner`
   parameter exists now and other values are refused with a parse error, so they can be added
   later without a syntax change.
5. **API, thread rule and feature split:** approved.
6. **Two documentation additions:** "missing scope value is false, true under NOT", both next to
   the guard rules and in each docs entry. Resource deficits stay with vanilla (MODDING.md).

## E2: implementation (2026-10-15)

### API (`native_script.*`, commit `2e845bf`)

- **`register_native_numeric_trigger`:**
  - **Kinds:** `Count` (int) and `Ratio` (fixed 1e5).
  - **Value form:** `name > x`, allowed when every parameter can come from scope.
  - **Block form:** `name = { ... <compareKey> > x }`.
  - **Right side:** a number or a variable.
  - **Tooltip:** "<subject> above 60% (currently 64%)".
- **Engine binding:**
  - **Clones:**
    - `Count` clones `CNumOfFactoriesTrigger` (`CIntTrigger`; 0x138 bytes).
    - `Ratio` clones `CHasStabilityTrigger` (`CValueTrigger`; 0x130 bytes, range-checked 0..1).
  - **Objects:** they are built by the template's own operator new and constructor (decoded from
    `CTriggerEntry<T>::Create`), in a block 0x148 bytes long. The record pointer sits at `+0x138`.
    The engine allocator is plain `HeapAlloc`/`HeapFree` and ignores the size on free.
  - **Our slots:**
    - 5: read clause. A block value (type 3 at `parser+0xc0`) goes to the base block loop;
      otherwise the operator comes from `parser+0x78` and the value is read by the template's
      slot 4.
    - 6: block item. The compare key stores the operator at `+0x58` and reads the value into the
      template's `CScopedVariable` (`+0x60` ratio, `+0x68` count with flag `+0x70`) through its
      vtable slot 3.
    - 7 validate, 14 scopes, 15 targets, 21 tooltip.
    - 22 evaluate: our value, the right side through `ScriptValueEval`, our compare with the
      engine's semantics.
    - 23 GetValue.
  - **Game variable:** the template's slot 18 is called once on a prototype when every
    parameter comes from scope and the scopes include country or state.
- **Parameters:**
  - `ParamSpec::fromScope` (strategic region, state, country, ROOT country);
  - `Country` (tag or THIS/ROOT/FROM/PREV);
  - `Choice`;
  - `Token` (interned at parse time).
- **Arguments are resolved per use** into a stack array (8 parameters at most), so there is no
  allocation on the hot path.
- **Timing:** optional QueryPerformanceCounter counters per numeric trigger
  (`[diagnostics] trigger_timing = 1`, summary every 10 in-game days, date from `kSigGameDate`).
- **Code shapes:** `CODE(...)` in `signatures.h` are patterns checked with `SigMatchAt` at
  RTTI-found addresses. `tools/check_code_shapes.py` checks them offline.
- **`region_names`:** `region` may be left out inside a strategic region scope.

### Features

| Feature | Commit | Engine data (all unique / ok on vanilla 1.19.3, patched 1.19.3, 1.19.2) |
|---|---|---|
| `region_control` | `d08675f` | air bar call site (`TagToCountry`, `CountryAir`, `AirRegionEntry`), `has_naval_control` (region `+0xe8`), naval sums loop (entries, friendly check, diplomacy `+0xf88`, war `+0x2e8`) |
| `military_counts` | `4fb296f` | state array (`+0x2c8`/`+0x2d4`), `divisions_in_state` unit loop (provinces `+0x18`/`+0x24`, land units `+0x110`/`+0x11c`, owner `+0x1d8`), `ships_in_area` (naval units `+0xf8`/`+0x104`, ships getter), province combats (`+0x170`/`+0x17c`), unit combats (`+0x1a8`/`+0x1b4`), planes stationed (air wings `+0x58`/`+0x64`, wing region, plane count), "army.daily" divisions (`+0x290`/`+0x29c`) |
| `army_condition` | `7315370` | `CArmy` vtable (RTTI) slots 34/39 = strength/organisation ratio (code shape); only objects with that vtable count |
| `production_data` | `ef8e129` | equipment lookup by token (`has_equipment`'s resolver), "production.daily_serial" lines (`+0x58`/`+0x64`), factories `+0x48` (the "non productive line" check), country production `+0xf68` (`num_of_available_military_factories`), line equipment `+0x88` → type `+0x3f0` → archetype `+0x4d8` |

**Semantics chosen:**
- **`battles_count`:** combats listed in the provinces of the state or region (land and naval),
  or the distinct combats of a country's divisions (`involving`; land battles of its divisions).
- **`divisions_count` / `ships_count` owner `own`:** same country by the engine's tag-index test
  (as vanilla `divisions_in_state`).
- **Owner `enemy`:** at war (a war not ended).
- **`planes_count`:** a country's planes **stationed** (air base) in the region, as vanilla
  `num_planes_stationed_in_regions` counts them. `owner = own` only: the per-region air entry
  holds power, not plane counts per country (not proven), and looping over every country's
  wings is too expensive.
- **The averages:** the mean of each division's ratio.
- **`factories_assigned`:** military lines' factories plus naval lines' dockyards (naval lines
  only if their slot 11 reads the same equipment field). An equipment type or archetype matches
  the line's type or its archetype.
- **Self-checks** on every game entry (main thread, SEH) read the player's data. A fault
  deactivates the feature, and its triggers then return false.

### Tests

- **Core (`native_script_test`, 113 checks):**
  - choice and country parsing;
  - scope defaults (region from scope, ROOT country, FROM, fallback to the country scope);
  - the missing default (false, logged once);
  - compare semantics (ratio `=` means `>`, count `=` equality, strict `<`/`>`);
  - formatting, tooltips (negated, unknown right side, unavailable value);
  - value-form refusal with required parameters, a missing compare key, timing counters;
  - docs text.
- **Not testable out of game:** operator parsing itself (engine parser). It's covered by the
  in-game plan.

### In-game test plan (E2)

**Setup:**
- `version.dll` and `loader_config.ini` with `[diagnostics] trigger_timing = 1`; the test mod
  enabled.
- Places: state 16 = Ile de France, regions 19 Northern France, 18 Channel, 42 Bay of Biscay.

1. **Startup log:** signatures `air_superiority_ui`, `naval_control_eval`, `naval_sums`,
   `state_array`, `state_land_units`, `ships_in_area`, `province_add_combat`, `unit_add_combat`,
   `planes_stationed`, `equipment_lookup`, `production_line_factories`, `game_date`; anchors
   `army.daily`, `production.daily_serial`.
   - "Numeric triggers: count template 312 bytes, ratio template 304 bytes ...".
   - Three "Data triggers: ..." layout lines.
   - The four features active; the numeric triggers "registered", three of them "also a game
     variable"; "Diagnostics: numeric trigger timing ON".
2. **`loader_script_docs.md`** lists the 9 new triggers with usage, the value semantics and the
   NOT caveat.
3. **New game as France (1936).** On game entry, four self-check lines pass: region_control,
   military_counts, army_condition, production_data.
4. **Values against the game UI** (hover the status decisions' requirements):
   - **air_superiority:** put fighters on an air superiority mission over Northern France. The
     region panel's air superiority bar and `air_superiority = { region = 19 ... }` must agree
     (at peace: 100% with own planes active, 0% without).
   - **naval_dominance:** a fleet patrolling the Bay of Biscay; compare with the region's naval
     dominance "Control ratio".
   - **divisions_count:** the division counters in Ile de France (state 16) and Northern France
     (19) on the map.
   - **ships_count:** ships of the fleets in the Bay of Biscay / Channel.
   - **planes_count:** the planes based in Northern France (air base tooltips).
   - **avg_division_strength / avg_division_organisation:** the army overview / division bars
     (whole army, and Ile de France).
   - **factories_assigned:** the production screen (all lines; infantry equipment lines; light
     hull lines in dockyards). `no_such_equipment` always shows "currently unavailable".
5. **At war** (1939 bookmark as France after the declaration on Germany, or any war):
   - owner = enemy counts on the front;
   - battles_count (state, region, involving ROOT) while attacking;
   - air superiority and naval dominance below 100% where the enemy is active.
6. **Comparisons:**
   - "> 50%" and "< 50%" flip as air superiority changes;
   - "= 50%" is available exactly when "> 50%" is;
   - "Divisions = 0" means equal;
   - the threshold decisions (LOW/HIGH) flip the variable-based decisions.
7. **Caveats:**
   - "NOT air superiority without a region" is available, and `loader.log` notes the missing
     region once;
   - "Planes with a reserved owner": `loader.log` says `'owner' expects one of own, got 'enemy'`
     once, and the decision is never available.
8. **Variables:** "Data triggers as variables" opens event 5 with the same numbers as the
   status tooltips and the UI.
9. **Cost:** run 60+ in-game days at speed 5 (the AI probe decision makes every AI country
   evaluate the triggers).
   - Send the "Trigger timing" lines (per trigger: evaluations, ns each, ms per day; the total).
   - Note whether speed 5 feels slower than with `[features]` switching the four features off.
10. **Without the loader:** the data decisions are hidden; `error.log` has "Unknown
    trigger" for the new triggers (the documented cost).

### In-game results (2026-10-15, vanilla 1.19.3)

- **Step 1, first run (DLL `74b750e7`):**
  - **Three features failed to start:** military_counts, army_condition and production_data
    ("data 0"). `HaveCountries()` required a running game.
  - **The lexer-ready callback crashed** (access violation) after the two region effects. The
    docs file was not rewritten and the guards said "read BEFORE native registration ran".
  - **Fix (`b5c34c2`):** HaveCountries no longer needs a game; every command now binds under its
    own SEH guard and a crash logs module+offset.
  - **Root cause of the crash:** not identified. It did not recur in the next two starts.
- **Step 1, second run (DLL `f8f05a99`):**
  - **Passes:**
    - every signature and anchor resolves;
    - the four data features are active and all 12 commands register;
    - avg_division_strength, avg_division_organisation and factories_assigned are also game
      variables;
    - all six guards are yes;
    - the docs list the 9 data triggers (both forms, value semantics, the NOT caveat), and the
      region commands show `region` as "optional: from the strategic region scope".
  - **Found:** the `=` operator token came from `Intern("=")`, which created a new dynamic token
    (`0x4e60`) the parser never uses, so `= x` comparisons would have been refused.
- **Fix:** `=` is looked up by name among the static tokens, and `>` / `<` (from the template
  code) are checked by name too. **Third run: `'>' 0x1d3, '<' 0x1d4, '=' 0x1`, 12 of 12
  registered.** The game was launched directly by Claude for steps 1-2 (main menu only).
- **Steps 3-4, first pass (DLL `5fa51532`, new FRA 1936 game, user):**
  - **Correct:** region control (0% in peacetime is vanilla; > 50% unlocks the decision once
    fighters win the region), divisions (4 in state 16; `= 0` and `< 3` false), ships, planes
    (348 in Northern France), organisation 100%, the `owner = enemy` parse error.
  - **Strength was wrong:** 100% where the UI shows 50%. CArmy slot 34 is the manpower ratio
    only; the UI ("Strength", CURRENT_STRENGTH / UNIT_AVERAGE_STR) calls slot 35 = slot 34 x
    equipment ratio (+0x468). Now reads slot 35 (kCodeArmyFightingStrength). **Second pass: 50%
    in state 16, 59.9% army-wide.**
  - **Production was wrong:** 21 against the UI's 6 military + 11 dockyards in use. The
    production line dump showed equipment matching is fine (variant -> type -> archetype resolve
    to the right names), but line+0x48 is the amount still to build (-1 = unlimited, so military
    lines were skipped; the submarine lines' 3/2/2 orders made up the extra). The assigned
    factories are line+0x18 + line+0x1c, written by Production::SetLineFactories
    (0x140e611b0, kSigLineAssignFactories); the rest of the requested count (+0xe8) is queued.
    Sums per kind: production+0x2d8 (military) and +0x338 (dockyards).
  - **Test mod:** the HOI4 loc parser drops "{" plus the next two characters; descriptions now use
    parentheses. fighter_equipment no longer exists in 1.19 (it correctly showed "unavailable");
    the test now uses small_plane_airframe.
- **Steps 3-9, second pass (DLL `67f8e6b8`, new FRA 1936 game, user):**
  - **Production:** 17 in total (6 military + 11 dockyards, as the Factories panel shows),
    infantry_equipment / infantry_equipment_1 2 each, small_plane_airframe 0, ship_hull_light 4,
    no_such_equipment unavailable. The line dump matches the history file (the submarine lines
    beyond the 11 dockyards get 0).
  - **Comparisons and variables:** LOW and HIGH flip decisions 12 and 17 as predicted. Decisions 7
    and 15 stay as predicted, and the tooltips show the variable's current value. Decision 18's
    event shows 59.9% / 100% / 17.
  - **Caveats:** the "NOT without a region" decision is available and logged once. The
    `owner = enemy` parse error is logged once at load and the decision is never available.
  - **Cost (step 9), 60 in-game days at speed 5, AI probe on:** steady windows of 10 days take
    6.2-7.1 s of real time. All numeric triggers together cost 1.73-1.78 ms per in-game day, about
    0.3% of the day.
    - Per evaluation: air_superiority 310 ns, naval_dominance 200 ns, battles_count 430 ns,
      divisions_count 770-830 ns, avg_division_strength 1.48-1.54 µs (FRA, whole army),
      avg_division_organisation 770-860 ns, factories_assigned 715-745 ns.
    - About 580 evaluations per day of each probe trigger.
    - The first window (9.9 ms/day, 56k air_superiority evaluations) was the paused testing phase:
      hovered tooltips re-evaluate every frame. That is not a gameplay cost.
    - **Decision: no caching.** MODDING.md "Cost" now gives these numbers.
  - **Open:**
    - step 5 (at war: enemy counts, battles, air/naval below 100%);
    - step 10 (without the loader);
    - D3 step 10 (multiplayer).

### E3. Battles in an area, unit filters, literal tags (2026-10-16)

**User report (step 5, at war):** battles in France counted. A battle located in Northern France
whose attackers stand in Western Germany did not count for Western Germany.

- **battles_count in an area:**
  - Each battle counts once if it is located in the area's provinces (province +0x170) or a
    division standing in the area fights in it (unit combat list +0x1a8).
  - Deduplication uses a fixed 1024-entry stack buffer; there is no allocation.
  - `location = only` gives the old behaviour.
  - `involving` keeps counting per division.
- **Unit filters** (divisions_count, ships_count): `owner = <country>/any`, `enemy_of = <country>`
  and `allied_with = <country>`, combined with AND.
  - `allied_with` uses the IsFriendly relation test (FUN_140d25410, from kSigNavalSums), the one
    naval control uses. The country itself is excluded.
  - Without IsFriendly the parameter is reserved.
- **planes_count:** `owner = <country>` (default ROOT, else the country scope). `any`, `enemy_of`
  and `allied_with` give clear parse errors. The new `reserved` ParamSpec flag gives "'enemy_of' is
  not supported by planes_count yet".
- **Literal tags never worked.** EngineBackend did not implement CountryTag, so `GER` was refused
  at parse time. Earlier tests used only ROOT. Now kSigCountryTagFromText
  (CCountryTag-from-text, FUN_140bb4640; unique on all 3 builds) gives:
  - the static tag database global;
  - its lookup FUN_14071bc80(db, const std::string*), a hash-map read that returns -1 if unknown
    and works while scripts are parsed.

  The military_counts self-check round-trips the player's tag (name -> tag -> same country).
- **Docs and params:** a Country param with choices "any" accepts `any` (kCountryAny stays
  unresolved). Usage lines skip reserved params.

**In-game test plan (DLL `42a6c3f6`; the test mod is synced):**
1. **Startup:**
   - `country_tag_from_text` resolves and 12 of 12 commands register.
   - `loader.log` has exactly two parse errors from the test mod: `'enemy_of' is not supported
     by planes_count yet` and `'owner' does not accept any in planes_count; …`.
   - No error for GER / ENG.
2. **Any new game:** the military_counts self-check line ends with "tag text FRA -> same
   country".
3. **1939 bookmark as France, after 3 September**, with an attack running from the Saar border
   into Germany (or a German attack into France). "Battles: located vs. fought from":
   - Western Germany (7) default >= Western Germany located only.
   - A battle located in Northern France whose German attackers stand in Western Germany counts
     in both region 7 (default) and region 19, but not in region 7 with `location = only`.
   - "Battles involving GER" > 0.
4. **"Unit filters":**
   - divisions of GER in region 7 > 0 (tooltip "Divisions of GER in Western Germany (7)");
   - at war with FRA: the same number, as long as only Germany has troops there;
   - GER and at war with FRA: the same;
   - divisions allied with FRA in Northern France: the British BEF once it lands (0 before);
   - all divisions in Northern France: own + allied + enemy;
   - British ships in the North Sea (16): > 0;
   - allied ships in the Channel (18): British ships there;
   - German planes based in Western Germany: compare with the air wings in the region view.
5. **"State scope form":** with France's divisions in Ile de France, all three lines are met
   without a `state` parameter. The tooltip shows the state block.
6. **Old decisions with the new syntax:** "Military counts: status" (divisions of FRA / at war
   with FRA in Northern France) and "French divisions in Ile de France > count variable" behave
   as before.
7. **Parse-error decisions:** "Planes with a reserved parameter" and "Planes with owner = any" are
   never available.

**In-game results (2026-10-17, vanilla 1.19.3, DLL `42a6c3f6`, 1939 France): all steps pass.**
- **Startup:**
  - 12 of 12 commands registered.
  - `loader.log` has exactly the two planes_count parse errors.
  - `error.log` has only the two matching InitPostRead lines (test data decisions, lines 141 and
    201).
  - No error for GER / ENG.
- **Game entry:** every self-check passed: "tag text FRA -> same country"; FRA 115 divisions at
  63.1% average strength; 16 factories/dockyards on lines.
- **Peacetime values:**
  - air/naval 0% (no missions);
  - 4 divisions in Ile de France, 76 French divisions in Northern France;
  - 537 French planes in Northern France, 868 German planes in Western Germany;
  - 16 lines, 2 on infantry_equipment (archetype = type 1);
  - 6 dockyards on ship_hull_light, 0 small airframes;
  - no_such_equipment unavailable.
- **At war: France attacks from Northern France into Western Germany (the mirror of step 3).**
  - **Battles:**
    - Western Germany 1 (default) / 1 (located);
    - Northern France 1 (default, fought from) / 0 (located);
    - FRA involved 1, GER involved 20 (Poland).
  - **Unit filters:**
    - GER = at war with FRA = both = 18 in Western Germany;
    - allied with FRA in Northern France 0 (no BEF yet);
    - all divisions in Northern France 90 = French 90;
    - ENG ships in the North Sea 17;
    - allied ships in the Channel 153, FRA's own 0, so the country itself is excluded as
      documented.
  - **State scope form:** greyed once the 4 divisions left Ile de France, as predicted.
- **Timing (one 10-day window, includes hovering, so not a gameplay figure):**

  | Trigger | ns per evaluation |
  |---|---|
  | air_superiority | 600 |
  | naval_dominance | 370 |
  | battles_count | 1402 |
  | divisions_count | 1000 |
  | ships_count | 390 |
  | planes_count | 2184 |
  | avg_division_strength | 5206 |
  | avg_division_organisation | 1489 |
  | factories_assigned | 1344 |

  - All numeric triggers: 14.4 ms per in-game day.
- **Not covered by this report:**
  - the threshold switch (LOW / HIGH) flipping the variable decisions;
  - the "Data triggers as variables" event values.

  Both are unchanged code paths from E2.

## Part F: strategic region scope (investigation)

Investigation only, nothing implemented. Addresses are from vanilla 1.19.3 (`hoi4_copy.exe`). The
scope-mask scan and the setter signature were also checked on patched 1.19.3 and on 1.19.2.

### F1. Does vanilla script ever enter a strategic region scope?

**No.** STRATEGIC_REGION is a real scope type (mask `0x40`; the mask→name builder
`FUN_141480d30` prints "STRATEGIC_REGION" for bit 0x40). However, no script command creates
one.

- **Who declares 0x40.** A scan of the scope-mask slot of every registered command (439
  `CEffectEntry<>` and 519 `CTriggerEntry<>`; effect slot 19, trigger slot 14; all constant
  `mov eax,imm; ret`) finds only:
  - `add_region_efficiency` (`CAddRegionEfficiency`, mask exactly 0x40);
  - `hidden_trigger`, `meta_trigger` (0x3ffe = every scope);
  - the unregistered generic classes `CContextTrigger` and `CScriptedEffect` (0x3ffe).

  The result is the same on 1.19.3 vanilla, patched 1.19.3 and 1.19.2. The game's own
  `documentation/*_documentation.md` agrees: the "STRATEGIC_REGION" sections list only these
  commands.
- **Any-scope commands.** 74 triggers and 79 effects have mask 0 ("any"): variables, global flags,
  event targets, `if`/`else`, the any_/all_ country and state iterators, and so on. Those work
  inside a region scope too. So do our own region-aware data triggers, which already default
  `region` from the scope (`Scope::strategicRegionId`, CEventScope `+0x48`).
- **No vanilla script uses it.** `add_region_efficiency` appears in no file under `common/`,
  `events/` or `history/`, and nothing in the scripts enters a region scope.
- **Closest vanilla tool.** `any_state_in = { strategic_region = 42 ... }` iterates the *states*
  of a region in state scope.
- **Engine side.** `CEventScope::SetStrategicRegion(scope, CStrategicRegion*, bool clear)` =
  `FUN_14053b670`. It calls the clear routine `FUN_14053bd00` when `clear` is set, then writes
  `+0x48`. Its 34 call sites are all C++:
  - the event-target resolver `FUN_14147de40`, but only when it copies an existing scope
    (THIS/ROOT/FROM/PREV or a saved event target, `FUN_1401dbc30`);
  - saved-scope loading (`FUN_140539530`, save key token 0x2eee: region id → gamestate
    `+0x2e0[id]`) and saving (`FUN_14053a750`: region → saved `+0x20`);
  - unit leader abilities (`CTriggerAbilityCommand` slots 9 and 10);
  - command power UI (`FUN_1406ee8f0`) and one large UI routine (`FUN_141d1c2a0`);
  - **12 script collection template instantiations** (strings "Collection operator %s doesn't
    support … strategic_region"). Collections support region elements internally, but no
    collection input or operator produces them. The documented inputs are `game:all_countries`,
    `all_possible_countries`, `all_states`, `scope`, `constant` and named collections.

  So a region scope, once created, survives `PREV`/`ROOT`/`FROM`, saved event targets and
  savegames. Script just has no way to create one.

### F2. Prefix scopes (`mio:`, `sp:`): can we add `region:42`?

The prefixes are **hard-coded if-chains, not a table.** The relevant code:

| Where | What |
|---|---|
| `FUN_140546530` (scopedvariable.cpp, 9 KB) | `CScopedVariable` parse (value positions): `strncmp`/`StartsWith` chain `var:`, `temp_var:`, `token:`, `mtth:`, `mio:`, `sp:`, `constant:`, `event_target`, `global_event_target` |
| `FUN_14147db70` → `FUN_14147fe10` (eventtarget.cpp, 2.5 KB) | scope-key parse (`GER = {`, `16 = {`, `var:x = {`, `event_target:x`, dotted chains `a.b`) into a 0x148-byte target link (`+0x0` key token, `+0x48` prefix token, `+0x4c` value token, `+0x50` next link) |
| `FUN_1414807f0` | prefix validation: `FUN_1424be210` splits `prefix:value`, then token 0x4d37 (`mio`) / 0x4d38 (`sp`) are looked up in their databases ("does not match any MIO in database") |
| `FUN_14147fb80` | target → resulting scope mask (hard-coded token cases: 0x4d37→0x200, 0x4d38→0x1000, 0x2996/0x2a7d→0x2000, `capital_scope` 0x29fe→2, …) |
| `FUN_14147de40` (7.5 KB) | target → CEventScope at runtime (same hard-coded cases; then `SetMio`/`SetSpecialProject`/`SetFaction`/… setters) |
| `FUN_1413a5ad0` (7 KB) | the tooltip header for `X = { }` (TRIGGER_OWNER, "State ", TRIGGER_CAPITAL, …); **has no region case** |

`region:42` would need **4–5 detours** on large engine functions (parse validation, mask, resolve,
tooltip header, and the CScopedVariable parse if it should also work in value positions). Each
detour would need a byte signature and would handle our prefix token before falling through to
the original.

- **Feasibility:** feasible.
- **Update risk:** these functions grow every time Paradox adds a scope type (sp: and factions
  were recent additions). They run on worker threads during AI evaluation.
- **Data structure:** there is no registry to insert into.

### F3. Scope changers to clone

All generic `X = { … }` scope changes are **`CContextTrigger` / `CContextEffect`**. The trigger
factory `FUN_140550030` (and the effect factory `FUN_140540ee0`) builds one when a block key is
not a registered command.

| | `CContextTrigger` (0x60, vt 0x1429b84c0) | `CContextEffect` (0x68, vt 0x1429b6608) |
|---|---|---|
| base | `CAndTrigger` (children `CPdxArray<CTrigger*>` at +0x8, count +0x14) | `CEffect` list (same layout) |
| target | `+0x58` → 0x148-byte target link | `+0x58`, flag `+0x60` |
| scope switch | slot 3 `FUN_1413a41c0`: `FUN_14147de40(target, &stackScope, cur)`; if valid (`+0xac`) → `FUN_14054d0b0(this, &stackScope)` (base `CTrigger::Evaluate`: scope check "Invalid Scope, supported:", then slot 22 = `CAndTrigger::Evaluate` `FUN_14054ab30`); dtor `FUN_140535820` | slot 12 `FUN_141393830`: same, then base `FUN_14053d9e0` (→ slot 13 = children loop `FUN_14053e130`) |
| tooltip | slot 11 `FUN_1413a2730`: resolve scope, header `FUN_1413a5ad0`, children `FUN_14054c580(this,out,newScope,0,indent,depth+1,…)` evaluated **in the new scope** (✓/✗ per child), joined with ":" | slots 7–10 |
| scope mask | slot 14 → 0x3ffe | — |

The iterator templates are generic and **driven by vtable slots**:

- **`any_state` = `CAnyStateTrigger`**
  - `CTargetTrigger<CAnyStateTrigger, CState, 2, 0>`; 0x148 bytes, vt 0x1427b02c8; factory
    `CTriggerEntry<>` slot 1 `FUN_140467ea0`.
  - Slot 22 `FUN_140463a90` evaluates:
    1. stack CEventScope `FUN_140534f00`, with ROOT/FROM copied and PREV = parent;
    2. `count` = CScopedVariable `+0x78` via `FUN_140544c90`;
    3. loop over the gamestate states `+0x2c8/+0x2d4`;
    4. per state: slot 26 filter, slot 25 `SetScope` (`FUN_140473e10` → `SetState`), then
       `CAndTrigger::Evaluate`;
    5. true once `count` states match.
  - Slot 23 = header loc key ("TRIGGER_ANY_STATE_STARTS").
  - Slot 6 item handler `FUN_140473280`: `tooltip` (0x92) → `+0x58`, `count` (0x29ea) → `+0x78`,
    anything else → the trigger factory.
  - Slot 11 tooltip `FUN_1403e0480`: `TARGET_TRIGGER_COUNT_PREFIX` when count > 1, the header
    from slot 23 (or the custom `tooltip` key), then the children at depth+1 (indented).
- **`random_state` = `CRandomStateEffect`** (0x108 bytes, vt 0x14276d618)
  - Slot 13 `FUN_1402f4520`: clear the candidate array (`+0xd0`, count `+0xdc`) → slot 25
    collect → slot 27 pick → slot 26 `SetScope` → children (`FUN_14053e130`).
  - Slot 25 `FUN_1403383f0`: loop over all states (optionally the `prioritize` list
    `+0xf0/+0xfc` first); evaluate the embedded `limit` trigger at `+0x78` per state.
  - Slot 27 `FUN_1402f7510`: **synced random from the scope's own RNG**: seed `+0x10`, counter
    `+0xc` incremented, hash, `% n`. Deterministic, so multiplayer-safe.
  - Slot 28: the state name for `display_individual_scopes`.
- **`every_state` = `CEveryStateEffect`** (0xf0 bytes): same slot layout (25 collect, 26
  `SetScope`, 27, 28).
- **Children's parse-time scope:** `CAndTrigger` ReadClause (slot 5 `FUN_14054fd00`) passes the
  scope mask it receives to every child item. A clone's slot 5 can pass 0x40, so children are
  validated against region scope ("Invalid scope type for trigger" on the factory's slot 16
  check).

**Engine pieces a native implementation needs:**

| Piece | Where it comes from | New signature? |
|---|---|---|
| `SetStrategicRegion` `FUN_14053b670` | `48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9 45 84 C0 74 14 E8 ?? ?? ?? ?? 48 89 7B 48 …`, unique on all 3 builds (or the CODE call in `CTriggerAbilityCommand` slot 9/10) | 1 |
| CEventScope(parent) ctor `FUN_140534f00` | the first call in `CAnyStateTrigger` slot 22, via RTTI + CODE | RTTI |
| `CTrigger::Evaluate` base `FUN_14054d0b0` | `CAndTrigger` slot 3 | RTTI |
| `CAndTrigger` ReadClause | slot 5 | RTTI |
| `CAndTrigger::Evaluate` | slot 22 | RTTI |
| `CEffect` base execute | slot 12 | RTTI |
| children loop | slot 13 | RTTI |
| CEventScope dtor `FUN_140535820` | already resolved by the loader | — |
| region array | gamestate `+0x2e0/+0x2ec`, already resolved by the loader | — |

### F4. Options

| Option | Script syntax | Effort | New engine hooks / sigs | Crash risk | MP desync risk | Update fragility | Nested-block tooltip |
|---|---|---|---|---|---|---|---|
| **A. Prefix scope** `region:42 = { }` | vanilla-style, chainable, works in triggers and effects | 4–6 days | 4–5 **detours** on big parse/resolve/tooltip functions + byte sigs | medium (detours in hot paths, worker threads) | low (deterministic) | **high**: each new scope type changes those functions | Header needs a detour of `FUN_1413a5ad0` (no region case); without it the header is empty. Children are shown evaluated (✓/✗) like `GER = { }`. |
| **B. Native scope changers** (recommended) | `strategic_region = { region = 42 … }` (trigger and effect; `region` optional from scope); `any_strategic_region = { count = 2 tooltip = key … }`; `every_strategic_region` / `random_strategic_region = { limit = { … } random_select_amount / display_individual_scopes … }` | 3–4 days | **no detours**; 1 byte sig (SetStrategicRegion) + RTTI/CODE for the rest; our own objects only (vtable clones like the existing native commands) | low (the engine only calls our slots; SEH around ours) | low: random picks use the scope's synced RNG; iteration in region id order | low–medium: template slot numbers (22–28) are CODE-checked on each build | `strategic_region`: our own slot 11 prints "<region name>:" and then the children evaluated in the region scope (✓/✗), like `GER = { }`. `any_strategic_region`: **vanilla tooltip code** (count prefix, custom `tooltip`, indented children) with our header key `HOI4_LOADER_ANY_STRATEGIC_REGION_STARTS` (needs a loc entry; virtual yml or the mod). every/random: vanilla effect tooltip with our header key; `display_individual_scopes` uses our slot 28 (region name). |
| C. Global event targets per region (created by the loader at game start) | `event_target:hoi4_region_42 = { }` | 2 days | writes into the gamestate's event-target map | medium | medium (must be created identically on every machine; saved into savegames) | medium | vanilla, but the header shows the event-target name |
| D. Collection input `game:all_strategic_regions` | `every_collection_element = { collection = game:all_strategic_regions … }` | 4+ days (collections internals not yet mapped) | detour of the hard-coded input parser | medium | low | high | vanilla collection tooltips (name from the collection) |

**Without the loader** (all options): `strategic_region = {…}` or `region:42 = {…}` is an unknown
trigger or effect, or an invalid event target. error.log logs it and the block is dropped. A
dropped trigger block means the surrounding condition becomes **true**, so the existing guard
rule (`hoi4_loader_feature_<x> = yes` in the same AND block) applies unchanged.

**Recommendation: B.** It fits the loader's existing native-command model: guard trigger,
generated docs, the self-check and fail-safe. It needs no detours, reuses the vanilla iterator
skeletons (count/tooltip/limit/random/display_individual_scopes) by replacing only the
iterate/set-scope/name slots, and is multiplayer-safe by construction. Our region-aware triggers
(`air_superiority`, `naval_dominance`, `divisions_count`, `battles_count`, `planes_count`) and
`set_strategic_region_name` then work without a `region` parameter inside these blocks.

**Limitations:**
- `prioritize` (a list of state ids in `random_state`) has no region meaning and should be
  rejected with a parse error.
- Only any-scope vanilla commands (and ours) are valid inside the block.

Option A can follow later if the nicer syntax becomes important.

### F5. Implementation: option B (2026-10-17)

Approved as option B; option A stays a possible later upgrade. Feature `region_scope`
(`src/plugin_region_scope.cpp`), guard `hoi4_loader_feature_region_scope`:

- `strategic_region = { region = 42 ... }`, as a trigger and as an effect.
- `any_strategic_region`, `every_strategic_region`, `random_strategic_region`.
- `strategic_region_id = <int>`, `is_sea_region = yes/no`, `region_has_state = <state id>`, all
  with scope mask 0x40 only.

No vanilla trigger reads the region in scope: the game's documentation lists only
`hidden_trigger` and `meta_trigger` for STRATEGIC_REGION. Vanilla's `region` trigger is a
**state** trigger ("check state's strategic area id").

**API** (`native_script.h`):
- `register_native_scope_block`: the block's own parameters, plus a `target` callback that picks
  the scope (`ScopeTarget { type, id }`, only StrategicRegion supported).
- `register_native_iterator`: Any / Every / Random over every object of one scope type.
- Both go through the same registry as the other native commands: name conflicts, docs
  (`- Children run in:`, `- Keys (as the game's state iterator):`), guard trigger and status.

**Binding** (`src/native_scope_engine.cpp`; engine pieces in `src/engine_scope.cpp`):

| Command | Object | Replaced slots |
|---|---|---|
| `strategic_region` trigger | `CAlwaysTrigger` clone, `ParsedCommand*` at +0x58 (as the generic triggers) | 5 = `CTrigger` block loop; 6 = parameter, else `CTrigger` slot 6 (child factory) with mask 0x40; 11 / 12 = tooltips; 21 = `CAndTrigger`'s empty line; 22 = evaluate (child scope, `CAndTrigger::Evaluate` on its own children) |
| `strategic_region` effect | `CRenameProvinceEffect` clone, `ParsedCommand*` at +0x58 | 3 = `CEffect` block loop; 4 = parameter, else `CEffect` slot 4 with mask 0x40; 7 = `CEffect`'s empty line; 8 / 10 = tooltips; 13 = children loop (`CEffect` slot 13) in the child scope |
| `any_strategic_region` | built by `CTriggerEntry<CAnyStateTrigger>`, vtable swapped | 6 = vanilla keys to the vanilla handler, others to the child factory with mask 0x40; 22 = loop over regions in id order (`count` from +0x78, as vanilla); 23 = header text |
| `every_strategic_region` | built by `CEffectEntry<CEveryStateEffect>` | 4 = item (`limit` read with mask 0x40); 10 = per-region tooltip; 25 = collect into the candidate list; 26 = `SetStrategicRegion`; 27 = highlighted region name |
| `random_strategic_region` | built by `CEffectEntry<CRandomStateEffect>` | 4 = item (`prioritize` rejected); 25; 26; 28 = region name. Slot 27 (the synced-RNG pick) stays vanilla. |

- **Iterator data:** each iterator clone keeps an `IteratorInfo*` one slot past the template's
  last slot, so the shared slot functions find their command without a lookup table.
- **Kept vanilla:** execute, tooltips, `random_select_amount` trimming and the pick all stay
  vanilla. They reach the elements only through slots 25–28, which were checked in the
  decompilation.
- **every_state slot 10 (`FUN_14036c840`):** the one vanilla slot that reads an element as a
  state directly (`SetState(elem+0x58)`), so it is replaced.
- **Child scopes, built as the vanilla iterators build them:**
  - CEventScope copy constructor `FUN_140534f00(child, parent)`. It copies all fields, including
    the scope's synced RNG seed and counter (+0xc).
  - Then ROOT/FROM = the parent's, and PREV = the parent.
  - Then `SetStrategicRegion(child, region, clear = true)`, which clears the copied
    state/country/etc.
  - Destroyed with the CEventScope destructor.
  - One child scope per evaluation; the region is re-set per element, as `any_state` re-sets the
    state.
- **Item handlers.** The vanilla handler's compare chain is decoded at startup:
  - The pattern is `cmp r8d,<key>` / `je|jne` ... `mov r9d,2` / `jmp <child factory>`.
  - The decoder yields the keys the vanilla handler reads itself; the `limit` key's handler is
    recognised by its code (`kCodeTargetEffectLimit`).
  - Our handler sends those keys to the vanilla handler, reads `limit` into the embedded trigger
    at +0x78 with mask 0x40 (a second `limit` goes to vanilla for its "Multiple limits" error),
    and sends every other key to the child factory with mask 0x40.
  - The same keys on all three builds:

    | Template | Keys |
    |---|---|
    | any_state | 0x92 (`tooltip`), 0x29ea (`count`) |
    | every_state | 0x92, 0x2a0a (`limit`), 0x3b8b, 0x3fff, 0x4bed |
    | random_state | 0x3640 (`prioritize`), 0x92, 0x2a0a, 0x3b8b |

  - `loader_script_docs.md` names them via the token table.
- **Rejecting `prioritize`.** The key named `prioritize` among random_state's keys is rejected
  with the engine's "unexpected token" (file and line, value skipped) and one loader.log line.
  The rest of the block works.
- **Tooltip temporaries.** Strings the engine returns are freed with the engine's
  `operator delete`, taken from `CEveryStateEffect`'s scalar deleting destructor, using MSVC's
  `_Tidy_deallocate` rule. The engine's own string destructor exists twice (identical copies,
  0x14011ebd0 and 0x140a0cf30), so it cannot be a unique signature.
- **Tooltip formats:**
  - Trigger slot 11, the formatter form: "<region>:" as one requirement line, marked by the
    whole block (the base slot 3 in the outer scope), then the children through `CTrigger`
    slot 11 at indent + 1 in the region scope. This is the shape of `CContextTrigger`'s slot 11.
  - Trigger slot 12, the text form: 3 spaces per indent level, the `TRIGGER_(UN)FULLFILLED_PREFIX`
    rule of `FUN_1403e0940`, "<region>:\n", then the children through `CTrigger` slot 12.
  - Effect slots 8 / 10: "<indent><region>:" then the children through `CEffect` slot 8 / 10 at
    indent + 1.
- **any_ header text (request item 2).**
  - **Options weighed:**
    - a stub loc file in the stub pack, served through the VFS: needs a yml per language and
      depends on the load order;
    - text the loader provides itself.
  - **Chosen: the loader provides the text.** Slot 23 returns the localisation of
    `HOI4_LOADER_ANY_STRATEGIC_REGION_STARTS` if a mod defines it, else "Any strategic region".
    It is looked up once per session, at the first tooltip. No file, works in every language, and
    a mod can still translate it.
  - every_ and random_ need no key: vanilla builds their headers from the element names
    (slots 27 / 28).
- **`is_sea_region`.**
  - **Source:** the region's sea-province share (fixed point at `region+0xa0`, written with
    +0x98 and +0xa8 in `FUN_140e23bb0`). The game's own region console command tests it for
    "Selected region has no sea province" (`kSigRegionSeaShare`).
  - **Checked offline:** the map files give 98 of 304 regions with sea provinces, and the
    self-check logs the engine's count.
  - **Not usable:** the region's naval object (+0xe8) is created for every region in the
    `CStrategicRegion` constructor, so it says nothing about sea.
- **`region_has_state`:** a pointer compare between the state's and the region's province
  lists. `RegionOfState` (used without `region` in a state scope) is the region holding the
  state's first province. State 16 lies wholly in region 19.
- **Fail safe:**
  - `HaveScopeBlocks()` needs every piece; otherwise the feature does not start.
  - Engine calls that run children (evaluate, execute, collect) run under SEH. A fault logs once
    and turns all scope blocks and iterators off (false / nothing) for the session.
  - The self-check on game entry checks every region's id and sea flag and state 1's region; a
    failure deactivates the feature.

**New signatures and shapes:**

| Name | What | Checked |
|---|---|---|
| `kSigScopeSetRegion` (SIG) | `SetStrategicRegion` | unique on vanilla 1.19.3, patched 1.19.3, 1.19.2 |
| `kSigRegionSeaShare` (SIG) | the sea share offset | unique on all three |
| `kCodeAnyStateEvaluate` (CODE) | any_state slot 22: copy constructor call; it must also call the known scope destructor and `scriptValueEval` | all three |
| `kCodeTargetEffectExecute` (CODE) | every/random slot 13: candidate count +0xdc, collect = slot 25 | all three |
| `kCodeTargetEffectLimit` (CODE) | the `limit` handler: limit trigger at +0x78 | all three |
| `kCodeScalarDeletingDtor` (CODE) | every_state slot 0: `operator delete` | all three |

`tools/check_code_shapes.py` decodes the key chains the same way. `tools/check_signatures.py`
also passes on all three builds.

**Tests:** `native_script_test` covers:
- registration rules: duplicates, scope type, missing target or header;
- target resolution: explicit, from the scope, none, a crash, the wrong type;
- the docs lines.

All pass. The engine side is not testable offline beyond the shape checks.

### F6. In-game test plan (part 3)

Install the DLL and sync the test mod, start a 1939 game as France, and keep
`trigger_timing = 1` on.

1. **Startup (`loader.log`):**
   - `region_scope: scope copy ..., any_state keys 2, every_state keys 5 (limit 0x2a0a), random_state keys 4 (limit 0x2a0a)`.
   - `registered` for `strategic_region` (trigger and effect), the three iterators and the three
     identity triggers.
   - `loader_script_docs.md` lists the iterators' keys by name.
   - `error.log`: one unexpected-token error for `prioritize` in
     `hoi4_loader_test_region_scope_decisions.txt`, and no other error from that file.
2. **Game entry:** `region_scope: self-check passed (304 strategic regions, 98 sea; state 1 lies in ... (169))`.
3. **Hover "Region scope: strategic_region and identity triggers":**
   - "Northern France:" with three ticked lines;
   - "Bay of Biscay:" with two;
   - the state form;
   - the NOT line.
4. **Hover "Region scope: data triggers inside":** the data trigger lines name Northern France
   (19) and show current values.
5. **Hover "Region scope: any_strategic_region":**
   - the header is "Any strategic region";
   - the count lines read "At least 98 of" / "99";
   - the custom tooltip line;
   - all ticked.
6. **"Region scope: rename the Bay of Biscay to A":** the tooltip shows "Bay of Biscay:" with the
   rename line. Take it: the map shows "Loader Test Sea A" and the description shows "Ran: 1".
7. **every_strategic_region decisions:**
   - "count the sea regions with our air superiority above 50 percent" lists the regions (none in
     peacetime).
   - "3 random sea regions" shows "Last count: 3" after taking it.
   - "rename ... to B" renames the Bay of Biscay.
8. **random_strategic_region:**
   - The tooltip names one of the North Sea, Channel or Bay of Biscay, and taking it renames that
     one to C.
   - The prioritize decision shows "Ran: 1".
   - Then "reset all renamed regions".
9. **Cost:** after 10 in-game days, the timing block lists `any_strategic_region` and
   `air_superiority` (AI probe plus hovering), with evaluations and ns each.

**In-game results (2026-10-17, vanilla 1.19.3, 1939 France)**

- **First run (DLL `f8745ca8`): the lexer-ready callback crashed** in the trigger name-conflict
  check, so every native command was off.
  - **Cause:** the check walked the trigger registry object as a std::map. The map is at +0x18
    (an array and allocator come first), so the walk had always read unrelated heap memory. It
    returned "not present" by luck until the heap layout changed.
  - **Fix `e38b986`:**
    - the offset is now read from the trigger Register (`kCodeTriggerRegisterMap`, +0x18 on
      all three builds);
    - the lookup checks the map's shape, runs under SEH, and refuses the name on failure.
- **Second run (DLL `ec5d1a53`): startup, self-check and cost pass.**
  - **Startup:**
    - `map +0x18`;
    - 20 of 20 commands registered;
    - the iterator keys as expected (2 / 5 / 4, limit 0x2a0a);
    - every guard is yes.
  - **Errors:** `error.log` has only the `prioritize` unexpected-token error from the region
    scope decisions (plus the two known planes errors). `loader.log` has the prioritize line
    once.
  - **Self-check:** "304 strategic regions, 98 sea; state 1 lies in Tyrrhenian Sea (169)".
    Region 169 is a mixed region: Corsica's land provinces plus sea.
  - **Timing:**

    | Window | `strategic_region` | `any_strategic_region` | air_superiority | Numeric triggers only |
    |---|---|---|---|---|
    | 1, peacetime with hovering | 4319 evaluations, 1721 ns | 4059 evaluations, 26882 ns (10.9 ms/day) | 149412 evaluations, 130 ns | 5.2 ms/day |
    | 2, war from 3 September | 45 evaluations | 918 evaluations, 49369 ns (4.5 ms/day) | | 2.0 ms/day |

    - That is about 90–160 ns per region visited.
    - The "all numeric triggers" total excludes scope blocks and iterators, as designed.
  - **Not related to the loader:** the AI's "invalid command: unlock_trait_command" spam (851
    lines in the run before part 3 too) and the AI's order_* commands at war.
  - **Steps 3–8 pass (user report):**
    - **Identity:** "Northern France:" (id 19, land, holds state 16); "Bay of Biscay:" (sea,
      not state 16); "Ile de France: Northern France:" (the game puts a single child on its
      parent's line); NOT Western Germany is sea, shown as "Is a land region".
    - **Data inside:** "Northern France (19)" with current values, no region parameter.
    - **any_strategic_region:** the header "Any strategic region", "At least 98 of", and the
      custom tooltip. All results are right.
    - **Effects:**
      - "Bay of Biscay:" and the random pick's "(North Sea):" headers;
      - random_select_amount 3 lists 3 sea regions, Last count 3;
      - prioritize Ran: 1;
      - every_ with the air limit: Last count 0 in peacetime.
      - Renames A, B and C show on the map, and the reset restores every name.
  - **Tooltip findings:**
    - **NOT around `any_strategic_region = { count = 99 ... }`** reads "At least 99 of Any
      strategic region: Is a land region". That is vanilla's any_state rendering (slots 11/12
      kept): the localisation has no "none of" text.
    - **Guards:** each guard shows an "Always true" line (the generated `always = yes`).
    - **Empty effect headers:** set/reset_strategic_region_name have no tooltip line (Part B),
      and global variable effects show nothing, so a block holding only those prints an empty
      header.
    - **Data trigger under an iterator's header:** it has no region, so it shows its raw name
      and "(currently unavailable)", e.g. "air_superiority above 50% (currently
      unavailable)".

### F7. Tooltip fixes (2026-10-17, approved: all four)

1. **Rename effect lines.**
   - **Text:** set/reset_strategic_region_name now show "$OLDNAME|Y$ is renamed to $NAME|Y$." /
     "$NAME|Y$ gets its original name back." (vanilla's province wording).
   - **Keys:** `HOI4_LOADER_SET_STRATEGIC_REGION_NAME` and
     `HOI4_LOADER_RESET_STRATEGIC_REGION_NAME`, with English used when no mod defines them.
   - **Placeholders through the engine.** A text written as `$X$` cannot be filled in after
     `Localize()`, because the localiser resolves `$X$` itself and localises an unknown name as
     a key. So the loader passes real arguments:
     - `Localize(out, key, CPdxLocalizeKeyValuePair*, n)`;
     - the pair stride is 0x68: type @0 (1 = std::string value), `const char*` name @8,
       std::string name @0x10, std::string value @0x30;
     - the matching is in FUN_142248c20 and the formatting (`|Y`) in FUN_1422479f0.
   - **Self-test on first use:** `EFFECT_RESET_PROVINCE_NAME` with NAME = a probe string must
     contain the probe. Otherwise the loader logs once and uses English only.
   - **English fallback:** the loader fills the placeholders itself and wraps `|Y`/`|H` values
     in the game's colour codes (0x11).
   - **API:** `LocText`, `native_localize`, `native_localize_key`, and `NativeEffect::texts`
     (listed in the docs; the any_strategic_region header key is listed too).
   - **Layout:** the effect's own line (slot 7) needs no indent or newline. CEffect slot 8
     (FUN_14053f090) prefixes 3 spaces per level and puts a newline between lines.
2. **Hidden guards.**
   - The served `hoi4_loader_feature_<name>` and `hoi4_loader_present` are now
     `hidden_trigger = { always = yes|no }`. `hidden_trigger` is valid in every scope, the
     results are unchanged, and there is no "Always true" line any more.
   - MODDING.md shows `custom_trigger_tooltip` around the guard for mods that want a visible
     "Requires hoi4_loader" line.
   - Stubs keep `always = no`. Inside the `custom_trigger_tooltip` the stub's line is not shown
     either.
3. **Data trigger lines without their scope object.**
   - **How tooltips resolve now:** they resolve parameters "partially". A scope default the scope
     lacks stays absent, with no log line (the evaluation still logs it once).
   - **Numeric triggers:** the subject leaves the part out, and the line drops "(currently ...)".
     Example: "Air superiority of FRA above 50%" under any_strategic_region's header, instead of
     "air_superiority above 50% (currently unavailable)".
   - **Subjects that read the scope themselves** (divisions/ships/battles/planes areas) call
     `TooltipText::markScopeMissing()`.
   - **Other trigger tooltips** also run with absent parameters:
     `strategic_region_has_custom_name` shows "Has a custom name".
   - **Side effect:** test decision 8 (NOT air_superiority outside a region) now reads
     "NOT: Air superiority of FRA above 0%".
   - **Unchanged:** "(currently unavailable)" remains for values that do not exist (unknown
     region id etc.).
4. **Docs note on NOT around a counted any_.**
   - MODDING.md explains vanilla's wording and recommends `tooltip = <key>`.
   - The test decision "any_strategic_region" adds that form and vanilla's
     `NOT = { any_state = { count = 2000 is_coastal = yes } }` for comparison.

**In-game test plan (F7):**
1. **Startup:**
   - 20 of 20 registered;
   - `loader_script_docs.md` lists "Tooltip texts" for set/reset_strategic_region_name and
     any_strategic_region;
   - the guard files under `%TEMP%\hoi4_loader` read `hidden_trigger = { always = yes }`.
2. **Decisions hover:**
   - **No "Always true" lines** anywhere.
   - **"strategic_region and identity triggers"** starts with "Requires hoi4_loader (strategic
     region scopes)", ticked.
   - **"a sea region with our air superiority above 50 percent":** the line under the header
     reads "Air superiority of FRA above 50%" (no "currently").
   - **"any_strategic_region":**
     - "Fewer than 99 sea regions", ticked;
     - vanilla's "At least 2000 of Any state:" with "Is not coastal" (the same wording as ours).
   - **Data test "NOT air superiority without a region":** "NOT: Air superiority of FRA above
     0%".
3. **Effects:**
   - "rename the Bay of Biscay to A": "Bay of Biscay is renamed to Loader Test Sea A." with
     both names highlighted;
   - the random C rename names the picked region the same way;
   - "reset all renamed regions": "... gets its original name back." per renamed region;
   - `loader.log` has no "localisation with arguments failed its self-test" line.

**In-game results (F7, 2026-10-18; decisions 23, 27, 31, 33 reported):**
- **loader.log:** 20 of 20 registered; no self-test failure line.
- **23 (identity):** "Requires hoi4_loader (strategic region scopes)" ticked first; no "Always
  true" line.
- **27 (rename to A):** "Bay of Biscay: Bay of Biscay is renamed to Loader Test Sea A."
- **31 (random C):** "(North Sea): North Sea is renamed to Loader Test Sea C (flag protocol)."
- **33 (reset all):** "(Loader Test Sea C (flag protocol), Loader Test Sea A): Loader Test Sea C
  (flag protocol) gets its original name back."
  - Only one line, naming only the first region. An every_ block builds its child lines once,
    for its first matching scope (vanilla every_state does the same).
  - My test plan expected one line per region. That was wrong.
- **8 (NOT air superiority without a region):** "NOT: Air superiority of FRA above 0%", ticked.
- **25 (any_strategic_region):** every line ticked.
  - Under NOT the game negates the children, so "At least 99 of Any strategic region:" and the
    custom header "Fewer than 99 sea regions:" both list "Is a land region".
  - Vanilla shows "At least 2000 of Any state:" with "Is not coastal." the same way, which
    confirms the MODDING.md note: the wording comes from the engine, and `tooltip = <key>` is the
    fix for the header.
- **26 (air superiority above 50%, peace, not available):** "Any strategic region:", "Is a sea
  region", "Air superiority of FRA above 50%". No "(currently ...)".
- **"Always true":** none in any decision.

### F8. Rename lines inside a region scope (2026-10-18)

- **Problem:**
  - Inside a region scope the header names the region already, so 27 names it twice.
  - Under every_strategic_region, 33 names only the first region.
- **Vanilla's model:**
  - States: `EFFECT_SET_STATE_NAME` "Changes name to $NAME|Y$." and `EFFECT_RESET_STATE_NAME`
    "Gets its original name back." These do not name the state (the scope header does).
  - Provinces (given by id): `EFFECT_SET_PROVINCE_NAME` / `EFFECT_RESET_PROVINCE_NAME`, which
    name it.
- **Fix:**
  - `ArgValue::fromScope` / `Args::fromScope(i)` are set when ResolveArgs fills a parameter from
    the scope.
  - With `region` from the scope, set/reset use the state wording, under the new keys
    `HOI4_LOADER_SET_STRATEGIC_REGION_NAME_IN_SCOPE` and
    `HOI4_LOADER_RESET_STRATEGIC_REGION_NAME_IN_SCOPE`.
  - With `region` written, they keep the province wording.
- **Expected:**
  - 27: "Bay of Biscay: Changes name to Loader Test Sea A.";
  - 31: "(North Sea): Changes name to Loader Test Sea C (flag protocol).";
  - 33: "(Loader Test Sea C (flag protocol), Loader Test Sea A): Gets its original name back.";
  - the every_ rename (B): the header, then "Changes name to Loader Test Sea B.".

**In-game results (F8, 2026-10-18): all as expected.**
- **27:** "Bay of Biscay: Changes name to Loader Test Sea A."
- **30 (every_ rename to B):** "Loader Test Sea A: Changes name to Loader Test Sea B." With a
  single match the header shows the name without parentheses.
- **31:** "(English Channel): Changes name to Loader Test Sea C (flag protocol)."
- **33:** "(Loader Test Sea C (flag protocol), Loader Test Sea A): Gets its original name back."

### F9. Does random_strategic_region's tooltip name the region that is picked? (2026-10-18)

**Answer:** yes, for a decision, unless the candidate list or the draws before it differ between
hover and execution. Both paths make the same draw from a scope seeded the same way. Read from
1.19.3 (the code is vanilla; the loader replaces only the candidate collection, slot 25).

**The draw: `CRandomStateEffect` slot 27 `FUN_1402f7510(effect, scope)`.**
- `h = hash(scope+0x10 (seed) + scope+0xc (counter) * -0x4ad685b3)`, then
  `scope+0xc += 1`, and the result is `candidates[(h & 0x7fffffff) % n]`.
- `candidates` is our slot 25's list, filled in region id order with the regions that meet
  `limit`.
- It reads no global RNG and no date. The result depends only on the scope's seed, its counter
  and the list.

**Both paths call it with the scope they were given:**
- Execute is slot 13, `FUN_1402f4520(effect, scope)`: collect, then `slot27(scope)`, then
  `SetScope` on a copy, then the children.
- Tooltip is slot 8, `FUN_1402f4ff0(effect, out, scope, depth)`: collect, then
  `slot27(scope)`. The header shows that pick, through slot 28, and the children's lines are
  built in a copy set to that pick.

**The decision builds both scopes the same way:**
- **Tooltip of `complete_effect`:** `FUN_14072aa30(decision, out, country)`.
  1. `CEventScope()` (`FUN_140535110`: seed 0x5ea6ba9e, counter 1).
  2. `SetCountry`.
  3. `FUN_140735d00(decision, scope, 0)`.
  4. `decision+0x408` slot 8 (the tooltip).
- **Execution (`CSelectDecisionCommand` → `FUN_1407357f0` → `FUN_140727ae0(decision, country)`):**
  1. `CEventScope()`.
  2. `SetCountry`.
  3. `FUN_140735d00(decision, scope, 0)`.
  4. `decision+0x408` slot 12 (execute, which reaches slot 13).
- **`FUN_140735d00(decision, scope, target)` sets the seed:**
  - `x = gamestate+0x720 + decision+0x140 + record+0x10 + target`;
  - `scope+0x10 = H1(x)`, `scope+0xc = H2(x)`, the same hashes as the seeded `CEventScope`
    constructor; FROM is seeded from it too.
  - `gamestate+0x720` is one synced random number drawn in `CInGameIdler::InitData`
    (`FUN_1401e1120`, `gamestate.cpp:0x980`). It is the campaign's seed, not the date.
  - `decision+0x140` is the decision's id.
  - `record` is the country's entry for this decision and target (`FUN_14072dda0`, list at
    country+0x148), or 0 if there is none. Taking the decision updates it only after the
    effects ran.
  - Targeted decisions pass their target (`FUN_140728720`, the same pattern).

**What follows:**
- Within one campaign, a decision shows and picks the same region as long as its candidate
  list is the same.
  - That holds across days and while the game runs: the command executes a tick later, but the
    seed has no date in it.
  - Different campaigns pick differently. F7 picked the North Sea and F8 the English Channel
    with the same three candidates.
- **The pick changes legitimately when:**
  - the `limit` result changes;
  - the decision's record changes after it was taken (a later hover may then show another
    region, and that is again the one taken).
- **The tooltip and execution can disagree when:**
  1. the candidate list changes between hover and execution, e.g. a `limit` with a data
     trigger whose value moves during that tick;
  2. an earlier effect in the same block draws from the scope's counter only when it executes,
     not when its tooltip is built. Each draw advances the counter, so the later pick shifts.
     The same holds for vanilla `random_state`.

**In-game check (F9):** "Release 0.5.0-beta: install test from the zip", session 1 step 4.

### Step 10 passes: without the loader (2026-10-18, current feature set)

- **Setup:**
  - Diagnostics are off in the installed `loader_config.ini`.
  - **Phase A, with the loader (DLL `2e0bb12b`):** new game, region 42 renamed to A, save, quit.
  - `version.dll` was then renamed to `version.dll.off`.
- **The loader did not run:** `loader.log` is unchanged since 11:17:40 (phase A).
- **The save loads.**
  - The Bay of Biscay shows its original name.
  - "Region Name Check":
    - stored flag name: Loader Test Sea A;
    - native trigger: no;
    - guard: no;
    - plugin flag: active (stale from the save).
  - After the first weekly refresh the plugin flag is cleared and the "unguarded" demo decision
    disappears, as designed.
- **Decision categories:** "data" and "AI cost" are hidden (`hoi4_loader_present` stub). The test
  category shows only the unguarded decisions.
- **`error.log`:** only the documented cost.
  - "Unknown trigger-type" / "Unknown effect-type" for every native command, in:
    - the three decision files;
    - the scripted localisation (`strategic_region_has_custom_name`).
  - The commands inside a dropped `strategic_region` block (`strategic_region_id`,
    `is_sea_region`, `region_has_state`, the data triggers) get no line of their own: the
    engine drops the whole block.
  - No line for `hoi4_loader_feature_*`, `hoi4_loader_present` or `hoi4_loader_init` (the stubs
    are served from disk).
  - Everything else is unrelated and appears with the loader too: mod descriptors, vanilla
    entities, the lobby `remotefile.cpp` exception.
- **Found while preparing (`ec2621e`):**
  - The test mod's stub `hoi4_loader_init` cleared only 4 of the 9 plugin flags. Now it clears
    all of them.
  - `run_smoke.sh` checks the stub and the feature table (now in MODDING.md) against `src/features.cpp`.
- **Afterwards:** `version.dll` was restored (`2e0bb12b`).
- **Open:** D3 step 10, multiplayer and hot join. It needs a second player.

## Release 0.5.0-beta: install test from the zip (2026-10-18)

The test uses only the zip's contents on a clean setup. Files are relative to the unpacked
`hoi4_loader-v0.5\`; "the ini" is `loader_config.ini` in the game folder.

**Setup:**
1. Quit the game.
2. Unpack `release\hoi4_loader-v0.5.zip`.
3. Copy `game\version.dll` and `game\loader_config.ini` into the game folder.
4. Delete `Documents\...\mod\hoi4_loader_test\` and `hoi4_loader_test.mod`, then copy the
   zip's `mod\` contents there.
5. Delete `%TEMP%\hoi4_loader\` and `%LOCALAPPDATA%\hoi4_loader\`.
6. Enable HOI4 Loader Test in the launcher.

**Session 1 (as shipped):**
1. **`loader.log`:**
   - the first line is `hoi4_loader 0.5.0-beta (script version 3)`;
   - `Supported hoi4.exe build: 1.19.3_...`;
   - `20 of 20 command(s) registered`;
   - `Loader ready ... hoi4_loader_version = 3, engine tier enabled`;
   - no `Signature report` line.
2. **New game, France 1939:** no "hoi4_loader Features Missing" event. The status event shows
   loader version 3.
3. **Decisions:** both categories are there, and hovering behaves as in F7/F8.
4. **F9, the random pick:**
   1. Hover "rename one of North Sea, Channel, Bay of Biscay to C" and note the region in the
      header.
   2. Take it while the game runs: that region is renamed.
   3. Take "reset all renamed regions".
   4. Hover C again and note the region; take it again. The renamed region is the one the
      tooltip named.
5. Save as `v05_ok` and quit.

**Session 2 (ini: add `[diagnostics]` `signature_scan = 1`):**
- `loader.log` says `Signature report ([diagnostics] signature_scan = 1)`, then `44/44
  signatures and anchors` and `17/17 code shapes`.
- It has no `FAILS` or `NOT CHECKED` line, and the engine tier is enabled.
- The main menu is enough; quit.

**Session 3 (ini: remove `signature_scan`, add `[features]` `region_scope = 0`):**
- Load `v05_ok`. Right after loading, the warning event shows: region scopes missing, region
  control data available.
- Don't save; quit.

**Session 4 (ini: remove `region_scope = 0`; put `;` before both `[supported_hashes]` lines):**
1. **`loader.log`:**
   - `Unknown hoi4.exe build`;
   - `44/44` and `17/17`;
   - the "To report this game version" list;
   - `engine tier disabled`.
2. **Load `v05_ok`:**
   - the data category is hidden;
   - within 7 in-game days the warning event shows both features missing;
   - the game runs normally.
3. Don't save; quit.

**Session 5 (copy `game\loader_config.ini` from the zip again):** the log is as in session 1.

**Results (2026-10-18, vanilla 1.19.3): all five sessions pass.** The installed files are the
zip's: `version.dll` sha256 `f5485f06…`, and the ini is identical to the release ini.
- **Session 1:**
  - **Startup:** `0.5.0-beta (script version 3)`, `1.19.3_vanilla`, 20 of 20 registered,
    engine tier enabled.
  - **New game:** no warning event.
  - **F9:** the random pick matched the tooltip each time, including the second pick after the
    reset.
- **Session 2 (`signature_scan = 1`):**
  - `44/44 signatures and anchors`, `17/17 code shapes`, no FAILS or NOT CHECKED lines;
  - report 0.47 s; engine tier enabled.
  - An inline comment after the value (`signature_scan = 1 ; …`) still reads as 1:
    `GetPrivateProfileInt` takes the leading number.
- **Session 3 (`region_scope = 0`):**
  - the log says `DISABLED in loader_config.ini [features]` and guard `= no`;
  - after loading `v05_ok`, `on_game_loaded fired: ROOT = FRA`;
  - the warning event showed region scopes missing and region control data available.
- **Session 4 (both hashes commented out):**
  - **Log:** `Unknown hoi4.exe build (checked 0 hash(es))`, `44/44`, `17/17`, no fault, the
    reporting list, engine tier disabled.
  - **In game:** with `v05_ok`, the data category is hidden and the weekly check shows the
    warning event. The game ran normally.
  - **`error.log`:** only the known lobby `remotefile.cpp` lines.
- **Session 5 (the release ini again):** the log is as in session 1.
- **Still open:** multiplayer (D3 step 10).

## Part G: create an army under a chosen general (investigation, G1)

Investigation only, nothing implemented. Branch `feature/create-army`. Addresses are from vanilla
1.19.3 (`hoi4_copy.exe`) and only for orientation; an implementation finds everything through
RTTI and code shapes and is checked on all three builds first.

### G1.1 What vanilla covers

`documentation/effects_documentation.md` and `triggers_documentation.md`, 1.19.3:

| Need | Vanilla | Notes |
|---|---|---|
| Spawn divisions | `create_unit = { division = "<OOB text>" owner = TAG prioritize_location = <prov> allow_spawning_on_enemy_provs = no country_score = { … } count = N id = N divisional_commander_xp = N }` | `division` holds `division_template`, `start_experience_factor`, `start_equipment_factor`, `name`; no army, no general |
| Spawn from an OOB file | `load_oob = "ENG_1936"` (country) | OOB files have no army or general keys: `officer = { … }` in a division is its divisional commander, `army = { … }` only appears inside `portraits` |
| Create or recruit generals | `create_corps_commander`, `create_field_marshal`, `recruit_character`, `promote_leader`, `add_corps_commander_role`, `add_field_marshal_role` | |
| Move armies | `teleport_armies` (state scope) | moves existing units, no regrouping |
| Iterate divisions / leaders | `every_country_division`, `random_country_division`, `every_state_division`, `every_army_leader`, … | division scope exists (scope bit 0x100, NOTES "Scopes") |
| Read leader state | `is_corps_commander`, `is_field_marshal`, `is_leading_army`, `is_leading_army_group`, `is_army_leader`, `is_general_captured` | |
| Army from divisions + general | **none for script.** `start_border_war` does it internally (G1.2) but only for the units already in the border state and a leader it picks by `leader_score` | |

So vanilla cannot put given divisions under a given general. That part is missing.

### G1.2 Engine structures

**Naming.** The UI's "army" is a `COrdersGroup` (source `ordersgroup.cpp`). An army group is the
same base class with the `IsArmyGroup` flag. A division is a `CArmy` (the `CUnit` handle
sub-object sits at `+0x10`). The general is a `CUnitLeader` role of a `CCharacter`.

**Reference handles.** Game objects are addressed by 8-byte handles `{type, index}`; the object's
own handle is at `obj+8`. `FUN_14221f310(&handle)` resolves one (per-type hash tables;
`DAT_14333d528` is the null handle). New armies take type `0x35` and the next index from the
global counter `DAT_143087260`.

**Per-country army manager (called X below):**
- From a country: `X = **(country+0x168)` (as `start_border_war` does). From a division:
  `X = unit+0x2a0` (`FUN_140bf9660`, as the UI does). From an army: `army+0x40`.
- `X+0x48` tag; `+0x68` divisions (count `+0x74`); `+0x80` armies; `+0x98` army groups;
  `+0xb0` all groups; `+0xc8` theatres (count `+0xd4`).

**Army (`COrdersGroup`, 0x230 bytes; army group 0x250):**

| Offset | Meaning |
|---|---|
| `+0x39` | is army group |
| `+0x3c` | country tag |
| `+0x40` | X |
| `+0x50` / `+0x5c` | member list (division member sub-objects) / count |
| `+0x68` | deployed army HQ (non-null while deployed) |
| `+0x88` | leader (`CUnitLeader*`) |
| `+0x160` | name string |
| `+0x180` | theatre (`FUN_140befc20`, asserts it is set) |
| `+0x199` / `+0x19a` / `+0x19b` | HQ deploying / deploying / withdrawing (leader change refused) |
| `+0x1b0` | border war object (non-null while the army is in one; G1.3) |
| `+0x1b8` | parent army group |
| `+0x230` / `+0x23c` | child armies (army groups only) |

**Division:** army at `unit+0xc0`, member sub-object at `unit+0xb8`, tag at `unit+0x1d8`,
handle at `unit+0x18`, X at `unit+0x2a0`. The country's division list is `country+0x290`
(Part E).

**Leader:** role type at `leader+0xe7c` (0 field marshal, 1 corps commander, ≥ 2 navy; "army
leader" is `< 2`); tag at `leader+0x120`; name at `leader+0x40`; handle of the army or army group
it leads at `leader+0x1048`; vtable `+0xe8` is "captured" (`is_general_captured`).
**Character:** `FUN_1406b4eb0(gamestate+0x6a8, token)` finds it by token (`recruit_character`,
"Unknown character %s"); owner tag at `character+0x68` (< 1 = not recruited); army leader role
`FUN_140f9f9c0(character)` (`+0xa8`, else handle `+0xc8`). A character scope holds the handle at
`scope+0x50`; `FUN_140535e00(scope)` gives its army leader role.

**UI commands (lockstep `CCommand`s).** Slot 9 = can execute, slot 10 = execute, slot 11 = type
id, slot 13 = clone. The game-state work in each execute:

| UI action | Command | Inner function (what the loader would call) |
|---|---|---|
| Create army from selected divisions | `COrderGroupCommand` | `FUN_140bebf30(&theatre, &X, &unitHandles, keepEmpty)` → new army; then `FUN_140beab30(parent, army, -1)` if a parent army group was given |
| Assign general | `CSetArmyLeaderCommand` (id 0x3051) | `FUN_140bf5a20(army, leader, 1)`; before it `FUN_140bebaa0(army, 0)` = can change leader |
| Create army group | `CArmyGroupCommand` | `FUN_140ef0fc0(X, armies, 0, 0)` |
| Add army to army group | `CAssignToArmyGroupCommand` | `FUN_140beab30(group, army, index)` (owner check first) |
| Delete army | `CDeleteOrderGroupCommand` | `FUN_140f009e0(X, army, 1)` |

- **`FUN_140bebf30` (create army)** does all the bookkeeping:
  - creates the army with `FUN_140ef1180(X, …)`, which puts it into X's lists and, with no
    theatre given, into X's last theatre (or a new one; `FUN_140eecf20`);
  - for each handle: skips units of another tag, asserts against railway guns, and moves the unit
    in (`FUN_140befcb0`: out of its old army, into the member list, `unit+0xc0` = army);
  - deletes the new army again if it stayed empty (unless `keepEmpty`);
  - deletes each old army the units left if that one is now empty (`FUN_140ef16f0`).
- **`FUN_140bf5a20` (set leader)** stores `army+0x88` and, with the last argument 1, calls
  `FUN_140c267a0(leader, army, 1)`. That detaches the leader from the army it led before (which
  keeps its divisions and has no general) and sets `leader+0x1048`.
- **`CSetArmyLeaderCommand` execute adds, around that call:**
  - the command power charge: `FUN_140c15140(leader)` computes the assignment cost (country
    modifier 0x249 for army leaders, "UNIT_LEADER_ASSIGNMENT_COST_HEADER") and `FUN_1406cfe60`
    applies it to `country+0x1f0`;
  - an AI bookkeeping reset (`FUN_141950d70` on `country+0xf88` → `+0x290` → `+0x9f8`);
  - HQ handling;
  - UI refreshes through `DAT_14332f698`, which an effect must not call.
- **Vanilla precedent: `start_border_war` (`FUN_140335500`) does the same from an effect:**
  1. `FUN_140bebf30(null theatre, &X, &units, 0)`;
  2. `FUN_140bf5a20(army, leader, 1)`;
  3. the leader's vtable slot 25.

  It does no command power charge and no UI call. The loader would follow exactly this sequence.

**`create_unit` (`CCreateUnitEffect`, execute = slot 13, `FUN_140352140`):**
- **Location:** chosen per division by `FUN_14036aa00`, honouring `prioritize_location`,
  `allow_spawning_on_enemy_provs` and `country_score`. The choice uses the scope's synced random
  numbers (the same hash as NOTES F9). On failure it logs "pBestLocation was not found
  [reason] %s".
- **Creation:** a new `CArmy` (0x688 bytes); the `division` string is parsed into it at execute
  time ("error reading army data"); then it is registered (`FUN_1406d2ca0`, `FUN_140bb9220`).
- **Return value:** none. The new units are not returned. A before/after comparison of the
  country's division list (or X's) identifies them; whether they are appended at the end is still
  to be confirmed.

### G1.3 Rules the game enforces

- **Division caps are soft:**
  - `NMilitary.CORPS_COMMANDER_DIVISIONS_CAP = 24`, `FIELD_MARSHAL_DIVISIONS_CAP = 24` and
    `FIELD_MARSHAL_ARMIES_CAP = 5` (0 = unlimited, < 0 = blocked);
  - going over is allowed. "Commanding too many divisions will reduce all positive Commander
    Trait and Skill modifiers" (`LEADING_TOO_MANY_DIVISIONS_DESC`; armies:
    `ARMY_AMOUNT_PENALTY`);
  - `GARRISON_ORDER_ARMY_CAP_FACTOR = 3.0` raises the cap for garrison orders.
- **Leader change refused** (`FUN_140bebaa0`) while the army's HQ is deploying
  (`CANNOT_CHANGE_LEADER_DEPLOYING`, `+0x199` or `+0x19a`) or withdrawing (`…_WITHDRAWING`,
  `+0x19b`), and with `CANNOT_CHANGE_LEADER_WAR` when `army+0x1b0` is set and the army has a
  leader. Order in the function: war, deploying, withdrawing; army groups always may.
- **`army+0x1b0` is the army's border war** (identified 2026-10-22, vanilla 1.19.3 copy; the
  function's layout is the same on 1.19.3 checksum-patched and 1.19.2):
  - **Every reader the game has gives it a border-war meaning.** Besides `FUN_140bebaa0`
    ("Army is in a border war"):
    - the unit move check `FUN_140bfa300` refuses with `UNIT_BORDER_WAR` ("$STATE$ is in a border
      war.") when the unit's army (`unit+0xc0`) has `+0x1b0` set;
    - `start_border_war` (`FUN_140335500`), choosing divisions for a new border war, skips units
      whose army has a `+0x1b0` object, unless that object's byte `+0x52` is set.
  - **What it points to:** an object with two sides (`+0x28`, `+0x30`). Each side holds an army
    handle at `+0x4e8` and a value at `+0x4f0`. `FUN_140bef440` (the army's commander skill)
    takes that value from the side matching the army instead of from its general;
    `FUN_140beb770` derives a ratio from it for the UI.
  - **Lifetime:** the army constructor (`FUN_140be9c10`) sets it to 0.
  - **Not found:** the store that sets it. No direct write exists in the army code or in
    `start_border_war`. It is likely a small generic setter: there are several `+0x1b0` /
    `+0x1b8` pair setters, such as `FUN_14126c7f0`. The in-game test 15 (G2) confirmed it
    end-to-end (2026-11-10, 1.19.4.2): an army in a vanilla border war is refused as "in a border
    war".
  - `create_army` reads these fields only to name the refusal (G2); the refusal itself is
    `FUN_140bebaa0`.
- **Leader eligibility:** the UI lists the country's army leaders. The engine checks for:
  - an army leader: `leader+0xe7c < 2`; a field marshal can lead a single army (the AI avoids
    it, `ARMY_LEADER_ASSIGN_FIELD_MARSHAL_TO_ARMY = -500`);
  - the same country;
  - not captured.

  A general who already leads an army is moved, and his old army keeps its divisions without a
  general.
- **Command power:** recruiting costs `NPolitics.ARMY_LEADER_COST = 5` × leaders of that type
  (max 80). Assigning through the UI costs the 0x249 modifier value; `start_border_war` charges
  nothing.
- **Units:** same tag as the army (asserted), no railway guns (asserted). `create_army` would add
  only divisions it spawned for the leader's country.
- **Location:** everything `create_unit` does: own provinces first, then friendly ones, enemy
  only with `allow_spawning_on_enemy_provs`.

### G1.4 Behaviour

- **AI countries reorganise armies.**
  - `ai_front.cpp` (`FUN_14106c700`, `FUN_14106cdf0`) reassigns divisions to armies per front
    ("Front %s: reassigned %i units to army %i") and creates and edits army groups.
  - AI leader assignment (`ARMY_LEADER_ASSIGN_*` defines) can swap generals.
  - No per-army lock flag was found. For an AI country a spawned army is a starting arrangement
    the AI may reshape.
- **Player armies** are not touched by that code. To check in game.
- **Multiplayer.**
  - Every call is game-state code that vanilla's own `start_border_war` effect already runs on
    all machines. Spawning uses the scope's synced random numbers. New army ids come from the
    shared counter, so they stay identical when every machine executes the same effects in the
    same order (lockstep).
  - The loader must skip the UI refreshes that `CSetArmyLeaderCommand` makes.
- **Saves:** armies, their members and their leader are the same objects the UI creates, so the
  game saves them. To check in game (save, reload, army and general still there).

### G1.5 Proposal (option A approved 2026-10-18)

**Approved:** option A, with the decisions G2 lists: no command power, refuse a busy general
unless `reassign = yes`, and only `leader` / `name` / `reassign` / `country` / `create_unit`
inside. C (`add_to_army`) follows as a separate step; B was dropped; D comes later. The
proposal as made:

See the report in the conversation of 2026-10-18: options A (block with vanilla `create_unit`
children), B (`division = { template count }` sugar), C (`add_to_army` in division scope),
D (army group / field marshal), feature and guard `create_army`.

### G2: implementation and in-game tests (2026-10-18/19)

Implemented as option A (`create_army` block with vanilla `create_unit` children; decisions:
no command power, refuse a busy general unless `reassign = yes`, only `leader` / `name` /
`reassign` / `country` / `create_unit` inside). Engine access: `src/engine_army.cpp`, resolved as
in G1.2; signatures and code shapes checked on 1.19.3 vanilla and checksum-patched and on 1.19.2.

**First in-game run: nothing spawned (fixed).**
- **Cause:** vanilla `create_unit` needs a **state** scope. Its execute reads the state at
  `scope+0xa8` and spawns in that state's provinces; without one it logs "invalid scope state"
  (`FUN_140352140`). Vanilla always uses it as `37 = { create_unit = { ... owner = ROOT } }` or
  in `capital_scope`.
- **The G1 proposal was wrong here:** it put `create_army` in country scope, so the children ran
  without a state, and the division list comparison correctly found nothing.
- **Its tooltip (slot 7, `FUN_14037dba0` -> `FUN_14036af20`) needs the state too.** It logged
  the same error every frame while hovered.
- **Fix:** `create_army` is used in a state scope like `create_unit`. Its children run there; the
  army's country is the new `country` parameter, ROOT by default.

**Tests 1-10 (Germany): all as expected.**
- Armies A (6, Frankfurt), B (30 over Brandenburg, soft cap shown), C (two `create_unit` blocks,
  field marshal) and the reassign case.
- Every failure case: busy, unknown, unrecruited, admiral, French general, army group, no
  divisions, key not allowed inside. Each showed a red preview line where expected, spawned
  nothing, wrote a loader.log line and did not crash.

**Preview:** the red line reflects the moment of hovering. A decision that recruits the general
earlier in the same effect block previews red but works (seen in the Italy test). Vanilla
`create_unit` adds its own line ("Create 10 Italian unit in Lazio").

**AI (test 11, Italy, 1936):**
- **Creation worked:** the army existed with 10 divisions under the test general.
- **The general was moved at once** to guard the Ethiopian front.
- **The divisions stayed together** for a while, and the AI added others to that army.
- **After about a month** everything was split into the AI's own armies: mostly 1-4 divisions,
  plus a few of 10-22.
- **Later regrouping** followed its theatre changes: 3 theatres by May, then Europe and Africa,
  then 6 after the Ethiopian war (October 1936).
- **Conclusion:** for AI countries the army is a starting arrangement only; no vanilla lock
  exists (G1.4). MODDING.md says so.

**Test 12, save and reload: character lookup failed (fixed).**
- **Symptom:** after loading a save, every `create_army` said "there is no such character", even
  for General A, who existed and led Army A.
- **Cause:** recruit_character's lookup (`FUN_1406b4eb0(gamestate+0x6a8, token)`) found nothing
  after a load. The armies themselves survived the save with their names, divisions and generals.
- **Fix:** the general is now looked up among the army country's own characters, as
  `has_character` does:
  - `CHasCharacterTrigger` slot 22 calls its target resolver (+0x38), which falls back to
    `FUN_1405434d0`;
  - that function calls `FUN_1406cf250(country)` (the country's characters), then
    `FUN_1410eb910(characters, token, true)`;
  - code shapes `kCodeHasCharacterEval` and `kCodeCountryCharacterLookup` match on all four exe
    copies.
- **The global table** is only asked when that lookup fails, to say why (not recruited / another
  country). After a load it may not know either, and the reason then reads "not a character of
  this country".

**Test 12 again, with the fix: passed.**
- After loading, the previews read correctly, and reassign worked twice: General A moved to a
  new army A2, then on to the next one.
- A field marshal could be taken from his army with `reassign = yes`.
- After a second load everything still worked.
- The two failure tests stay available, which is intended (the decisions repeat) and does
  nothing:
  - "create_unit creates nothing": a normal preview (the general is fine, and the template is
    only checked when `create_unit` runs). When taken, nothing spawns, loader.log says so and
    error.log has `create_unit`'s own reason.
  - "a key that is not allowed inside": the use is invalid, but its preview still showed the
    vanilla `create_unit` line. Now an invalid use shows no preview lines at all (checked in game:
    the decision has no effect tooltip).

**Test 13, without the loader (2026-10-22, `version.dll` renamed): passed.**
- The same save loads; the "HOI4 Loader: Armies" category is hidden (the detect stub clears the
  guard trigger), and the armies made by `create_army` stay as they were.
- error.log: `create_army` is an unknown effect once per use (13 uses, 13 errors), the 5
  `recruit_character` warnings, the unknown native commands of the other test decisions, and the
  known lobby `remotefile.cpp:238` lines. Nothing else new.

**Test 14, captured: passed.**
- No war is needed: vanilla `capture_by` (character scope, as the game's own debug decisions use
  it) and `release_from_captivity`. The test mod has "France captures General B", "fail, General B
  is captured" and "release General B".
- With General B captured, every `create_army` naming General B shows "Loader Test General B cannot
  lead a new army: captured. Nothing is created." in red (checked on decision B).
- **Found while testing:** a refused `create_army` still showed the vanilla `create_unit` lines
  under the red line ("Create 30 German unit in Brandenburg"), although nothing is created.
  Now the tooltip callback can call `TooltipText::hideChildren()`, and `create_army` does when the
  general is refused: only the red line shows. Checked in game: refused decisions (captured,
  already leads an army) show only the red line; reassign still shows its `create_unit` line;
  after the release, decision B shows its normal lines again.

**Still open:** multiplayer (G3). Test 15 passed (below).

**Refusal while the general's army can't change leader** (checked for the PR, 2026-10-22):
`ReadLeader` calls the engine's own check `FUN_140bebaa0(army, nullptr)` (found through
`kCodeSetLeaderCheck`) on the army the general leads now; it does not read `+0x199` / `+0x19b`
itself. The game's assign-general command (`CSetArmyLeaderCommand` can-execute,
`FUN_14184efb0`) runs that check on both armies:
- **The general's current army** (`leader+0x1048`): the same call as the loader.
- **The target army:** for a new army it always passes. The war case needs a leader at `+0x88`,
  `+0x199` / `+0x19a` / `+0x19b` are not set, and the HQ check after it (`FUN_140bf2020`) needs a
  leader and a deployed HQ.

So `create_army` refuses exactly where the button would: HQ deploying, HQ withdrawing, and the
army in a border war (`army+0x1b0`, G1.3).

**Reason text per case (fix before the merge, 2026-10-22).** The red line used to say "deploying
or withdrawing" for all three. Now, after `FUN_140bebaa0` refuses, `WhyNot` reads the same fields
in the function's order, only to choose the message:
- **Offsets:** taken from the function's own code (`kCodeCanChangeStart` / `Deploying` /
  `Withdrawing`). They are cross-checked against the army group flag and the leader field found
  elsewhere, and are the same on all three builds.
- **If they are not found,** the generic reason is used and `create_army` still works.

| Key | English | Vanilla text it follows |
|---|---|---|
| `HOI4_LOADER_CREATE_ARMY_DEPLOYING` | their army $ARMY$ is currently being deployed | `CANNOT_CHANGE_LEADER_DEPLOYING` "$NAME$ is currently being deployed" |
| `HOI4_LOADER_CREATE_ARMY_WITHDRAWING` | their army $ARMY$ is currently being withdrawn | `CANNOT_CHANGE_LEADER_WITHDRAWING` "$NAME$ is currently being withdrawn" |
| `HOI4_LOADER_CREATE_ARMY_BORDER_WAR` | their army $ARMY$ is in a border war | `CANNOT_CHANGE_LEADER_WAR` "Army is in a border war" |
| `HOI4_LOADER_CREATE_ARMY_CANNOT_LEAVE` | their army $ARMY$ cannot change its general now | (fallback: fields not found) |

**Test 15, border war (passed 2026-11-10 on 1.19.4.2).** The test mod's "border war from Saxony, led by General
B" runs vanilla `start_border_war` (65 into 69) with a `leader_score` that picks General B. Then:
- check that the border war army's general is General B;
- hover "fail, General B's army is in a border war": the red line should end "their army <name>
  is in a border war. Nothing is created.";
- take it: nothing spawns, and loader.log has the same reason;
- "end the border war" cancels it.

If another general is picked, the test is inconclusive; note who.

**Result:** the border war ran with General B; it actually stopped the units ("the border war
stops actually stuff"). loader.log: `cannot lead a new army: their army "Army 3" is in a border
war; nothing created`. `loader_script_docs.md` lists `_DEPLOYING`, `_WITHDRAWING` and
`_BORDER_WAR`.

**1.19.4.2 in game (2026-11-10, DLL `62adfc741d48`):** `Supported hoi4.exe build:
1.19.4.2_vanilla`; all 10 features active, no errors; every feature self-check passed; create_army
resolved the same fields as on 1.19.3 (`leader change refused on: border war +0x1b0, deploying
+0x199 / +0x19a, withdrawing +0x19b`). Checked by the tester: army creation (30 divisions under
General B), reassign, the refusals, the region rename.

### G3: multiplayer test plan (open)

**Blocks the next published release (zip), not the merge of `feature/create-army`.** Nothing in
the loader has been tested in multiplayer yet (README). One session also covers D3 step 10.

**Setup:**
- Two players on the same game build (the same `hoi4.exe` build line in both `loader.log`s) and
  the same `version.dll` (compare its SHA-256), both with `hoi4_loader_test` enabled.
- The host plays Germany, the client Italy. New game, 1936.
- After each step, compare on both machines:
  - the army's name, its division count, its general, and the province of its divisions;
  - the `create_army (...)` line in both `loader.log`s (every machine runs the effect, so the
    lines must be identical);
  - no out-of-sync warning in game.

**Steps:**
1. **Session classes (D3 step 10, part 1).** Host `loader.log`: "Lifecycle: game entered (...;
   session: CNetworkServer, multiplayer)". Client: the same with `CProxyServer`.
2. **The host takes a decision.** "Armies: prepare", then "Armies: A (6 divisions at Frankfurt)".
   Loader Test Army A has 6 divisions at Frankfurt under General A on both machines.
3. **The client takes a decision.** "Armies: prepare Italy (AI test)", then "Armies: give Italy
   an army (AI test)". Loader Test AI Army has 10 divisions in Lazio under General AI on both.
   Italy is human here, so the AI does not rearrange it.
4. **`reassign = yes`.** The host takes "Armies: reassign General A". Army A2 (2 divisions) is
   under General A, and Army A keeps 6 divisions without a general, on both machines.
5. **A refused case.** The host takes "Armies: fail, general already leads an army". Nothing
   spawns on either machine, and both `loader.log`s have the same refusal line.
6. **Hot join** (`DAT_143087260`, the army handle counter, G1.2):
   - the client leaves;
   - the host takes "Armies: C (two provinces, field marshal)" and keeps the game running;
   - the client hot-joins at once;
   - check: joiner's `loader.log` has "..., HOT JOIN" in the game-entered line, and Army C is
     the same on both;
   - then the host takes "Armies: B (30 divisions, spread)". B must be the same on both, with no
     OOS, for at least a week of game time;
   - give Army B and Army C a move order on the host and watch them move on the client. A
     counter that differs would give different army handles, and orders would go astray or
     cause an OOS.
7. **Save and reload in multiplayer:**
   - the host saves, and both quit to the menu;
   - the host loads that save in a multiplayer game, and the client joins;
   - every army from steps 2-6 is unchanged on both machines;
   - the host takes "Armies: reassign General A" once more; it must be the same on both, with no
     OOS.
8. **on_game_loaded (D3 step 10, part 2).** After step 7, both `loader.log`s have "on_game_loaded
   NOT fired: ... (this version fires in single player only)" and no "on_game_loaded fired". On
   the hot join (step 6) it must not fire either.

**Pass:** steps 1-8 as described, no OOS, no crash. Then MODDING.md's "Not tested in
multiplayer yet" for `create_army` and the README's multiplayer note can be updated.

## Part G4: `add_to_army` (option C, investigation)

Branch `feature/add-to-army` (from `main` after the merge of #1). Investigation only, nothing
implemented. Addresses are from vanilla **1.19.4.2** (`hoi4_11942_copy.exe`) and only for
orientation. The 1.19.3 and 1.19.2 copies are no longer on disk (Steam replaced the exe), so the
new code shapes can't be checked on them yet (G4.5).

Option C as proposed on 2026-10-18: `add_to_army = { leader = <character> }` in division scope
(e.g. inside `every_country_division`). The division joins the army that general leads; a new
army is formed if the general leads none.

### G4.1 How the game moves a division into an existing army

**The UI action** ("assign the selected divisions to this army"; texts `CONFIRMASSIGNUNITS`,
`CONFIRMASSIGNUNITS_DISBAND_ARMY_DESC` "After the unit assignment $TO_REMOVE$ will be
disbanded", `COMMAND_GROUP_CANT_REASSIGN`) is **`COrderAssignCommand`** (vtable `0x142a84ce0`).
- `CMergeArmiesCommand` is not it: in this engine a `CArmy` is a division, and that command
  merges divisions.
- `COrderGroupCommand` only ever creates a new army (create_army, `FUN_140c417a0`).

**`COrderAssignCommand` execute (slot 10, `FUN_1418d4220`):**
- target group at `cmd+0x40`; unit handles at `cmd+0x28` (count `+0x34`); flag `+0x4c` = also
  assign the units to the target's front orders;
- a target army group spreads the units over its armies; a target army takes them all;
- per unit: resolve it, check its tag (`unit+0x1d8`) against the group's (`+0x3c`, or
  `FUN_140c085f0`), remember its old army (`unit+0xc0`), then call
  **`FUN_140c45630(target, unit, 1, 1)`**; with the flag, also the front order assignment;
- at the end, **`FUN_140f70840(oldArmy)`** for every old army.

**Can-execute (slot 9, `FUN_1418de970`)** refuses only:
- "#~ invalid unit reference" (a handle that does not resolve);
- **"#~ order group is involved in a border war"**: the unit's current army has `+0x1b0` set
  (the same field as G1.3);
- "#~ invalid order group reference".

It does not check the target army for a border war, deploying or withdrawing.

**The move, `FUN_140c45630(army, unit, skipIfMember, flag)`** (`COrdersGroup` code):
- asserts `IsArmyGroup() == false` and the tag match ("Very important, please slap programmer
  if that happenes");
- with `skipIfMember`, a unit already in the member list (`army+0x50`, count `+0x5c`; entries
  are `unit+0xb8`) only refreshes the army;
- otherwise:
  - `FUN_140c4cc70(oldArmy, unit, flag)` ("COrdersGroup::UngroupMember") takes it out of its
    old army and refreshes that army;
  - appends `unit+0xb8` to the members, sets `unit+0xc0 = army`, and notifies the member
    sub-object (its vtable slot 0);
  - sets the army's dirty bytes `+0x19e` / `+0x19f`, recomputes the army (`FUN_140c411c0`,
    `FUN_140c40eb0`, `FUN_140c49660`) and refreshes its general if it has one
    (`FUN_140c77be0`).

**The cleanup, `FUN_140f70840(army)`:**
- does nothing unless the army has no members left (`+0x5c == 0`);
- then it removes the army from its manager (`army+0x40`; lists `+0x80` and `+0xb0`,
  `FUN_140f7f4d0`) and deletes it (vtable slot 0). This is the "will be disbanded" of the UI
  text.

**All callers of the move pass `(..., 1, 1)`** (bytes `41 B1 01 45 0F B6 C1` before each call):

| Caller | What |
|---|---|
| `FUN_140c417a0` | create_army (the loader's `CreateArmy`); cleanup `FUN_140f70840` per old army |
| `FUN_1418d4220` | `COrderAssignCommand` execute; the same cleanup |
| `FUN_14074b170` | OOB loading: empty army (`FUN_140f702d0`), move each unit in, then set_leader (`FUN_140c4b460`, which `create_army` uses) |
| `FUN_1411cb9e0`, `FUN_1415bdb80`, `FUN_14164d920` | not examined (AI or other game code) |

So "move into an existing army, then delete the old army if it is empty" is the sequence the
game itself uses from three places. Two of them are game-state code without any UI.

### G4.2 Division scope

- The scope's unit handle is at `CEventScope+0x70` (NOTES "Scopes", mask 0x100).
- Vanilla division-scope effects read it through a getter. `destroy_unit`
  (`CDestroyUnitEffect` slot 13) calls `FUN_14057cba0(scope)`: if `scope+0x70` is set,
  `resolve(scope+0x70) - 0x10`, else null. That is exactly the loader's resolver
  (`FUN_142284870`) and `kUnitRef` (0x10).
- A unit scope could in principle hold a non-land unit. The loader already resolves the `CArmy`
  vtable (`engine_data.cpp`, RTTI `.?AVCArmy@@`), so "is a land division" is an exact check.

### G4.3 How the loader would find them

- **Move and cleanup:** inside create_army (already resolved as `g_createArmy`):
  - the call after `41 B1 01 45 0F B6 C1 49 8B D4 4C 8B 74 24 ?? 49 8B CE E8` is the move;
  - the call in the "old armies" loop after it is the cleanup;
  - cross-check: `COrderAssignCommand` slot 10 calls the same two functions.
- **Division getter:** the first call in `CDestroyUnitEffect` slot 13. Its body
  `48 83 EC 28 48 83 C1 70 83 39 00 75 06 83 79 04 00 74 ?? E8 ...` gives `+0x70` and must call
  the resolver.
- **Border war field:** already resolved (`g_borderWar`, from can_change_leader). The
  can-execute above reads the same `+0x1b0` (cross-check).

### G4.4 Proposal

```
every_country_division = {
    limit = { ... }                      # vanilla division triggers
    add_to_army = {
        leader = GER_erwin_rommel        # character id (required)
        name = "1. Panzerarmee"          # optional: only used if a new army is formed
    }
}
```

**Behaviour.**
- **The division joins the army its general leads**, through the game's own move (G4.1). If its
  old army is left empty, that army is deleted, as the UI does ("will be disbanded"). Its
  general, if it had one, then leads nothing.
- **General leads no army:** a new army is formed from this division (create_army's
  `CreateArmy` plus set_leader, as now), named `name` if given. The next divisions of the same
  `every_country_division` then join it.
- **Already in that army:** nothing to do, no log line.
- **Front orders:** the division gets none of the army's front or other orders (the UI's `+0x4c`
  option is off). It joins the army without orders. To check in game.
- **Command power:** none (the UI charges none for this either).

**The general** must meet the same conditions as for `create_army`:
- an army leader (general or field marshal);
- recruited by the **division's owner**;
- not captured;
- not leading an army group.

**Refusals.** Nothing happens to that division; `loader.log` gets one line, and the tooltip shows
a red line.

| Case | Reason |
|---|---|
| The scope is not a land division | "not a division" |
| The general is unknown, not recruited, serves another country, is not an army leader, is captured, or leads an army group | as for `create_army` |
| The division's current army is in a border war | "its army $ARMY$ is in a border war" (the UI's own refusal) |
| **Proposed, stricter than the UI:** the general's army is in a border war | "their army $ARMY$ is in a border war" |

The last row is a choice. The UI lets divisions join an army that is in a border war. I'd refuse
it, so that a script can't change the strength of a running border war.

**Tooltip:**
- "Joins the army of **Erwin Rommel**.";
- "Forms a new army under **Erwin Rommel**." when the general leads none at hover time;
- otherwise the red line.

Inside `every_country_division`, vanilla shows the child lines once.

**Feature and guard:** a feature of its own, `add_to_army` (engine tier, needs `create_army`'s
engine part), with the guard `hoi4_loader_feature_add_to_army` and a stub. It is then off on its
own if its extra code shapes are not found, while `create_army` keeps working.

**Effort and risk:** about 2 days. The risk is low: it only calls functions the game already
calls from game-state code (create_army, OOB loading), and uses the UI's own refusal.

**AI:** as for `create_army` (G2, test 11). The AI regroups its own armies, so for AI countries
the result is only a starting arrangement. Player armies are not touched.

**Multiplayer:** it is an effect, run by every machine in the same order; the move and the
cleanup are deterministic game-state code; there is no UI call. The G3 session covers it with one
more step.

### G4.5 Decisions and implementation (2026-11-11)

**Approved** as proposed in G4.4:
- the stricter rule: a division may not join a general's army that is in a border war;
- a feature of its own, `add_to_army` (needs `create_army`), guard
  `hoi4_loader_feature_add_to_army`, with a stub;
- `name` is only used when a new army is formed; no front orders; an emptied old army is
  disbanded as the UI does.

**Implemented** (branch `feature/add-to-army`, rebased onto `main` after #2 and #5):
- **Engine** (`engine_army.cpp`, `ResolveJoin`, resolved after create_army's pieces):
  - the move and the cleanup from create_army (`kCodeCreateArmyMove`, `kCodeCreateArmyCleanup`),
    cross-checked: `COrderAssignCommand` slot 10 calls both;
  - inside the move: the unit's tag (`kCodeArmyMoveTag`, must equal the division owner offset
    from `kSigStateLandUnits`), the army's member list and count (`kCodeArmyMoveMembers`), the
    unit's army field read, compared and set at the same offset (`kCodeArmyMoveUnitArmy`); the
    count must equal the cleanup's (`kCodeArmyCleanup`) and list + 0xc;
  - the division getter from `CDestroyUnitEffect` slot 13 (`kCodeScopeDivision`): scope `+0x70`
    (the field `Scope::types` reads), the loader's resolver, `-0x10` (`kUnitRef`);
  - the CArmy vtable (RTTI), so only land divisions are accepted; and the border war field from
    can_change_leader (`g_borderWar`), now required.
  - On 1.19.4.2: move 0x140c45630, cleanup 0x140f70840, getter 0x14057cba0; division army
    `+0xc0`, member entry `+0xb8`, army tag `+0x3c`, members `+0x50` (count `+0x5c`).
- **`JoinArmy`** checks what the move only asserts (not an army group, same tag), skips a
  division already in the army, calls `move(army, division, 1, 1)`, checks the division's army
  field, then `cleanup(old)` (deletes the old army only if it has no members left).
- **Plugin** (`plugin_create_army.cpp`, shares create_army's general check): the general's check
  with "already leads an army" allowed; then the division's army in a border war ("its army ...")
  and the general's army in a border war ("their army ..."). A general without an army: create_army's
  `CreateArmy` with this one division, then the name and set_leader.
- **Self-check on game entry:** every division of the player's country that has an army is in that
  army's member list, and the army carries the country's tag. Otherwise `add_to_army` is switched
  off for the session (`create_army` stays).
- **Logging:** the same line for many divisions (an `every_country_division` with an unavailable
  general) is logged once, then "(the previous line N more time(s))".
- **Test mod:** vanilla has no division trigger for a template name (`has_template` is a country
  trigger; error.log: "has_template: Invalid Scope, supported: Country, provided: Unit"), so the
  Join decisions pick any of the country's divisions. Found in the first game test, where every
  `limit` was false and no Join decision did anything.
- `tools/check_code_shapes.py` (`check_add_to_army`): all ok on 1.19.4.2. Smoke test, unit
  tests, signature check and stub check pass. No new signatures (the count stays 84).

### G4.6 In-game test (passed 2026-11-11)

Germany 1936, test mod, single player. Take "Armies: prepare", then Army A, B and C, then
"Join: prepare" (recruits Loader Test General C). After each step, look at the army list (the
divisions and armies on the left) and `loader.log`.

1. **Load:** `loader.log` has the `add_to_army: move ..., cleanup ..., division getter ...` line
   and, on game entry, "add_to_army: self-check passed".
2. **New army:** "Join: one division forms Army J under General C". Tooltip "Forms the army Loader
   Test Army J under Loader Test General C." Then one division is in a new army "Loader Test Army
   J" led by General C (a random German division; if it was in an army, that army has one
   division fewer).
3. **Join:** "Join: three divisions join General C". Tooltip "Joins the army of Loader Test General
   C." Army J then has 4 divisions (fewer if a picked division was already in it: nothing happens
   for that one).
4. **Old army disbanded:** "Join: Nassau's divisions join General B". Every division in Nassau
   (Army A's, and Army A2's if "reassign General A" was taken) is in General
   B's army; Army A is gone from the list; `loader.log` says "...was disbanded" for its last
   division. Its general, if it had one, then leads no army.
5. **Failures** (the division stays; red tooltip line; one log line each): unknown character, an
   admiral, a French general; after "Armies: France captures General B", "Join: fail, General B
   is captured"; then "Armies: release General B".
6. **Border war:** "Armies: border war from Saxony, led by General B", then:
   - "Join: fail, General B's army is in a border war": the division joins General C, then the
     second line is refused ("their army ... is in a border war");
   - "Join: every division to General C during the border war": divisions of the border war
     army stay ("its army ... is in a border war", logged once and counted), the others join;
   - "Armies: end the border war".
7. **Orders:** a division that joined an army with front orders has none of them (expected; the
   UI's "also assign orders" option is not used).
8. **Save/load:** save after step 4, load: the armies are as before; the self-check passes.
9. **Without the loader** (`version.dll` renamed): the save loads with the same armies;
   `error.log` has "Unknown effect" for `add_to_army` when parsing the test mod; the Join decisions
   are hidden.

**Result (2026-11-11, 1.19.4.2, single player):** after the test mod fix in G4.5 (no
`has_template` in division scope), "everything works as expected" in the in-game test.

### G4.7 Open

- **Older builds:** the new code shapes must be checked on 1.19.3 (vanilla and checksum-patched)
  and 1.19.2. That needs copies of those exes (Steam's beta branch selector). Until then the
  feature stays off on those builds unless its shapes match (fail safe), like everything else.
- **Multiplayer:** G3 gets one more step: an `every_country_division` with `add_to_army` from a
  decision, then compare the armies on both machines (no OOS).

# Part H: railways (`downgrade_railway`)

## H1 findings (1.19.4.2 `v1.19.4.2.2da5` in Ghidra 12.2; addresses for orientation only)

Static analysis only; nothing here was observed at runtime yet.

### Storage

- `CRailwayManager` at gamestate+0x3e0 (constructed in the gamestate setup 0x140202a40, right after
  `CSupplySystem` at gamestate+0x3d8). Its `CProvinceRailwayInfo*` array (+0x08, size +0x14) is
  indexed by province id and sized to the gamestate's province count (+0x2bc).
- `CProvinceRailwayInfo` (0x70 bytes, created on demand by 0x140f05530):
  - +0x08 the map province (neighbours at +0x70, stride 0x30, id at +8, count +0x7c; the
    engine's `NeighborIndex(province, id)` 0x1414a6290 searches them);
  - +0x18 a `rail_way` building (created on first use) that mirrors the railway level;
  - +0x20 `_RailwayLevelsToNeighbors`, int per neighbour index;
  - +0x38 sorted `{ int neighbour, int level }` pairs, count +0x44, only levels > 0
    (the loader 0x140f07ed0 skips 0 when reading a save);
  - +0x50 `RailwaysInConstruction`, sorted 16-byte `{ neighbour, pad, int64 progress }`.
- Every railway is stored on both ends; every engine path updates both.

### Engine functions: all raise only

- `SetRailway(info, neighbour, level)` 0x140f08540: asserts `Level > 0`, stores
  max(current, level) clamped to `NSupply::MAX_RAILWAY_LEVEL`, updates the pair and sets the mirror
  building's level (`CBuilding::SetLevel` 0x141163f20) to the new level.
- `AddRailwayLevel(info, neighbour, delta, clearConstruction)` 0x140f055b0; the path variants
  0x140f05780 (`build_railway`, CBuildRailwayEffect slot 13 0x1403663e0) and 0x140f08840 (loading
  `map/railways.txt`) both end with `gamestate->supply->vtable[3](province)` per path province.
- `CSupplySystem` slot 3 (0x140f46c80): looks the province up and marks it and its railway
  neighbours dirty (0x140f41950 / 0x140f41ae0). The supply system keeps its own per-province
  `has_rail` / `province_dirty_railway` state (its OOS checksum 0x140f42ad0 lists them), so this
  call is required after any change.
- `remove_building` (CRemoveBuildingEffect slot 13 0x140327740) calls `SetLevel(level - 1)` on the
  mirror building only: the levels and pairs keep the railway, which is why it changes nothing.

### Construction (for a later queued dismantle)

- `CBuildRailwayCommand` execute (slot 10, 0x1411dc890): `from = min(level on the path)`; nothing
  if the target is not above it; else `CreateRailwayLine(country+0xf68, path, from, to, flag)`
  0x140ed1780 (allocates a 0xb0-byte `CRailwayProductionLine`, base level +0x78, target +0x7c,
  path +0x88 / count +0x94).
- Daily progress: `CRailwayProductionLine` slot 24 (0x141a944c0) works the first link below the
  target through `AddConstructionProgress` (0x140f059d0, cost `((level+1) * per_level_extra_cost +
  base_cost) * 100000`), carries overflow to the next link, completes the line when none is left.
- `CChangeRailwayConstructionLeveLCommand` (slot 10 0x1411df7d0 -> 0x141a93ce0) clamps the target
  to `[base, MAX]`; that is the UI's "already at current level".

## H2: `downgrade_railway`

- **Path:** breadth first over links with level > 0, neighbours in the pair order, so the path
  with the fewest links is the same on every machine. The search uses per-thread work arrays
  (grown once, reset by a generation stamp), so the trigger `has_railway_between` can run it from
  AI threads without allocating; `min_level` only skips links below that level.
- **All routes:** `all_routes = yes` repeats "find the shortest route, remove it completely" until
  none is left (each round removes at least one link), then refreshes supply and graphics once.
- **Lowering one end:** `levels[NeighborIndex]` = new level; the pair updated, or erased (memmove,
  count - 1) at 0; the mirror building set to the highest remaining level of that province (so
  `has_railway_level` follows). Construction progress (+0x50) is left alone.
- **Refresh:** `CSupplySystem` slot 3 once per affected province, as `build_railway` does.
- **Resolution** (7 signatures, engine_railway.cpp): offsets are read from the instructions and
  cross-checked between sites (gamestate global in two places, the supply offset from the setup
  and from the refresh, each SetRailway field read and written, the three SetRailway parts in one
  function, the neighbour lookup called there). The manager, supply system and info objects are
  checked against their RTTI vtables before every use.
- **Self-check** on game entry: every stored pair must match the level array and its other end
  (up to 2000 links); otherwise the feature deactivates.

### To verify in game

1. A 1936 save: "lower by one level" on Brandenburg (6521) to West Prussia (6282) shows the
   railway one level thinner in the logistics map mode; `loader.log` says 3 links lowered.
2. "Remove it": the railway disappears; supply in the area changes as it would without it.
3. Save and load: the change persists and the self-check passes.
4. `has_railway_connection` (the decisions' `available`) turns false after removal.
5. "Rebuild": vanilla `build_railway` restores it.
6. The signatures on 1.19.3 (`tools/check_signatures.py` on both listed builds).

### In-game results (2026-11-09, 1.19.4.2 as a local test entry in `loader_config.ini`)

- **Startup:** every railway field resolved to the H1 offsets; `downgrade_railway` registered;
  self-check passed (2001 links consistent on both ends).
- **Effect:** "lower by one" lowered the 3 links of 6521-6282 each use; "remove it" took the
  railway off the map (Berlin to Stettin); "no path" changed nothing and logged it; after a
  removal or rebuild the shortest remaining railway can have more links (4 once), as designed.
- **Save and load:** the removed railway stays removed after loading.
- **Not yet checked:** supply values before and after, `has_railway_connection` turning false,
  multiplayer, and 1.19.3 (item 6).

## H3: `queue_railway_dismantle` (construction queue)

### Findings (1.19.4.2)

- **Create:** `CreateRailwayLine(country->construction (+0xf68), CPdxArray<int>* path, from, to,
  insert)` 0x140ed1780 allocates the line, `Init` (0x141a960e0) copies the path to +0x88 (count
  +0x94) and stores base +0x78 and target +0x7c without any clamp, then appends it to the
  construction's line list (+0x70, count +0x7c). `insert` 0, 2 and 3 reorder the queue
  (0x140ee2b30); 1 leaves it at the end.
- **Save:** the line writes path, base (0x2c86), target (0x6b), current link +0xa0 (0x2f22),
  remaining cost +0xa8 (0x3b1e) and the cancelled flag +0x80 (0x28e5); loading reads them back
  unclamped (slot 4 0x141a96040).
- **Per day** (`production.daily_serial`, 0x140ed8390): for each construction line, slot 24 (daily
  step, 0x141a944c0), then slot 25 (finished, 0x141a958c0); a finished line is deleted.
  - Slot 24 resets +0xa0, checks the path (`PathUsable(tag*, first, last)` 0x14157bca0, else
    jmp slot 27 = cancel, which sets +0x80), then for each link: `ProvinceUsable(tag*, next)`
    0x14157bf10; the first link below the target gets the day's output (slot 14 reads +0x30)
    through `AddConstructionProgress`. It ends with slot 10 (0x141a96160): progress recompute
    (0x141a961b0), then the output bookkeeping.
  - Slot 25: cancelled, or every link at the target.
- **Progress** (0x141a961b0): remaining +0xa8 = cost still to build minus progress in the
  railway infos' +0x50 entries; done +0x38 = total +0x28 - remaining; then slot 17 (+0x88)
  (line, levels still to build) stores that count at +0x48 (the level command removes a line
  whose +0x48 < 1) and refreshes the UI.
- **Cost of a level:** `Cost(int64* out, level, country->tag holder (+0x2a8))` 0x140f05f90 =
  `(level * per_level_extra_cost + base_cost) * 100000` plus the holder's railway cost modifier.

### Design

- **Marker:** target < base. Vanilla never creates it (the build command needs target > the
  path's lowest level; `SetTarget` clamps to >= base) and it survives save/load as is.
- **Hooks** (MinHook): slot 24 (start found by signature, checked == vtable slot 24), the progress
  recompute (signature), slot 25 (vtable slot, code shape). Lines without the marker go to the
  originals.
- **Daily step:** the engine's own path and province checks (cancel if they fail); the first link
  above the target is "current"; `remaining` (+0xa8, saved) minus today's output; while the
  remaining work is no more than the levels after the next one cost, lower that link one level
  (`DowngradeRailway`). Then slot 10, as the engine does.
- **Cost:** a level costs `Cost(level) / 3`.
- **Progress:** remaining as above (reset to the cost still left when it is 0 or more than that:
  a new line, or levels changed by something else), total = max(total, remaining) (the total is
  not saved), done = total - remaining, slot 17 with the levels still to do, then the line's speed
  as the engine sets it: `LinkSpeed(line, &speed, province, next, 0)` (0x141a93d10) for the link
  being dismantled, stored by `SetSpeed` (0x140ff2830, asserts "vSpeed >= 0_fixed") at +0x30.
  - **Bug found in game (first build):** the hook replaced the whole recompute and never set the
    speed, so +0x30 stayed 0: factories were assigned (15/15) but the tooltip said "Never" and
    nothing progressed. +0x30 is the line's daily progress, not a plain output field.
- **Finished:** cancelled, or no link above the target.

### Queue wording

- The railway entry's tooltip builder `(item, element, out)` 0x141de2200 looks the line up with
  `LookupLine(item+8)` 0x142284870 and, for a line with base level > 0, localises
  `RAILWAY_UPGRADE_TOOLTIP` with RAILWAY_NAME, START_LEVEL (base) and TARGET_LEVEL (target) through
  `Localize` 0x1422aeab0 (base 0: `RAILWAY_CONSTUCTION_TOOLTIP`).
- The loader hooks the builder (thread-local "dismantle entry" flag while it runs) and `Localize`
  (with the flag set, `RAILWAY_UPGRADE_TOOLTIP` -> `HOI4_LOADER_RAILWAY_DISMANTLE_TOOLTIP` if the
  localisation has it). Everything else passes through.
- The entry's update (0x141ded950, `LookupLine(item+0xb50)`) sets the title with
  `SetText(item->+0x2178, std::string* temp copy)` 0x142347db0 (copies it to element+0x110), then the
  progress bar, the +/- buttons (vtable +0x298 enable / +0x2a0 disable) and `scorched_icon` (found
  by name through root vtable +0x88; +0x78 show, +0x80 hide with flag 0x10 at +0x75).
- Marker: while the update runs for a railway line, SetText on that title element gets the text
  with `£decrease_texticon£ ` (vanilla's 13x12 red down triangle; dismantle lines) or
  `£increase_texticon£ ` (green up triangle; the engine's lines) in front; a mod's
  `HOI4_LOADER_RAILWAY_DISMANTLE_PREFIX` / `_BUILD_PREFIX` replaces them.

### Map badges (`CRailwayMapIcon`, `railway_map_icon` in mapicons.gui)

- One per railway segment; fields: province objects +0x610 / +0x618, segment path +0x620
  (CPdxArray<int>), current level +0x63c, construction target +0x640, cooldown +0x644, elements
  text +0x658, bg +0x660, cooldown +0x668, under_construction +0x670 (found by name in 0x141993230).
- Left click 0x141992860: `Clickable(icon)` 0x141992220 (player may build here), modifier keys
  from the input object (gamestate UI +0x508, vtable +0x28/+0x30/+0x38; Shift = to the maximum,
  the others pick the queue position), then a synced command posted with 0x1422c4250: new
  `CBuildRailwayCommand` (0x1411cd870) or `CChangeRailwayConstructionLeveLCommand` (0x1411cdba0)
  for the existing line (`FindRailwayLine(path, tag)` 0x14157d360, path equal or reversed).
  Right click 0x141992b10 lowers a pending upgrade.
- Update 0x141992ce0: text = `Colorize(out, 'W' or 'O', level text)` 0x140245cf0 (writes the
  engine's colour code: byte 0x11 then the letter) -> `SetText` (takes the string and frees it).
- Loader: update hook replaces the text with a red X while Alt+Shift is held (and the player
  may build there and the segment has a railway); click hook with Alt+Shift held calls the plugin,
  which defers `QueueOrDeepenRailwayDismantle` to the next safe point (single player only). First
  Shift alone; changed after play testing, since vanilla's Shift+click (to the maximum) is still
  wanted in the same view. The click's modifiers (input vtable): +0x28 Shift (to the maximum),
  +0x38 Ctrl (queue position 0, first), +0x30 Alt (1, last), neither 2 (default); matched to keys
  by vanilla's `INSERT_CONSTRUCTION` text ("Ctrl+Click ... beginning", "Alt+Click ... end") and
  the check order. Alt+Shift with Ctrl up was picked as costing the least.
  - **Bug found in game (first build):** the X showed but clicks did nothing: the single-player
    test used `SessionAllowsLocalWrites`, which only answers inside a game-entered callback. Clicks
    now use `CurrentSessionSinglePlayer` (the session as classified when the game was entered).

### After the PR #2 review (2026-11-10)

- **When `railways` is switched off** (its self-check on game entry fails): the plugin calls
  `Engine::DisableRailways()` and deactivates `railway_queue` as well. From then on, for the rest
  of the session:
  - `downgrade_railway`, `queue_railway_dismantle` and Alt+Shift+click change nothing;
  - the badges are vanilla again (no cross, the click goes to vanilla);
  - a dismantle entry already in the queue **pauses**: its daily step and progress update do
    nothing and its finished check says no. So the engine neither runs it as an ordinary
    railway line nor removes it, and it stays in the queue and in saves for a later session
    where the feature works. `loader.log` says so once.
  - A later game entry in the same session does not switch it back on.
- **Thread of the daily step:** the first daily step of each session logs its thread and whether
  it is the main thread (`railway_queue: daily step on thread N (the main thread)`). Statically
  it runs from the production manager's serial daily update (`production.daily_serial`,
  0x140ed8390), which the main thread runs. The graphics rebuild that `DowngradeRailway` ends with
  now checks `IsMainThread()`: off the main thread it is deferred to the next safe point (logged
  once). Without the frame hook (no main-thread test) it runs where it is called, as before.
- **Fixed numbers now read from code:**
  - the output getter's vtable slot: the daily step calls it as `call [vtable+0x70]`
    (`kSigRailLineDailyOutput`, 0x141a94822; slot 14);
  - the badge text's flags byte and the mask that clears its hidden flag: the and-instruction in
    `kSigRailIconText` (`and byte [rcx+0x75],0xEF`), checked to clear exactly one bit.
- **Badge cross:** while Alt+Shift is held, the badge shows vanilla's removal cross
  (`GFX_cancel_conversion_button`, the sprite of the state view's cross) as a text icon. The red
  X stays as the fallback when the icon delimiter cannot be read.
- **`queue_railway_dismantle` where the country may not dismantle:** it still queues (the daily
  step cancels the entry, as before), but `loader.log` now says so when the effect runs. The
  effect's tooltip adds a red line (`HOI4_LOADER_QUEUE_RAILWAY_DISMANTLE_NOT_ALLOWED`). The test
  is the daily step's own: the game rules, or without the relation tests the build permission.
- **1.19.3:** no 1.19.3 copy is available here (only the current 1.19.4.2 `hoi4.exe`, and the
  1.19.4.2 copy analysed in Ghidra). So the railway signatures are unchecked on 1.19.3. A false
  match there would show as a failed cross-check or self-check, and the features would then stay
  off. That is not proven until `tools/check_signatures.py` and `tools/check_code_shapes.py` run
  on a 1.19.3 copy.

### To verify in game (review)

1. **A save with a dismantle entry, loaded without the loader** (`version.dll` renamed): what
   happens to the entry. Is it removed at once, and cleanly? Is there a notification? Is
   anything new in `logs\error.log`? Then once more with the loader and
   `railway_queue = 0` in `loader_config.ini` (the hooks are not installed, so the same as
   vanilla).
   *Tested 2026-11-10 without `version.dll`: the save loads fine and the dismantle entry is gone
   from the queue. Not yet checked: a notification, `error.log`, and the `railway_queue = 0`
   run.*
2. **`loader.log`:** the daily step's thread line says "the main thread".
3. **The badge:** the cross shows while Alt+Shift is held and fits the badge.
4. **Disallowed path:** `queue_railway_dismantle` on a path through another country's province
   gives the log line and the red tooltip line; the entry is cancelled on its first day.

## H4: crash after removing a railway (fixed)

- **Seen:** save, load, a dismantle step took link 9238-9294 to level 0, and one second later the
  game crashed: access violation reading 0 in the generic mesh draw (0x1422e7544, `mov rsi,
  [rsi+rcx*8]` with rsi = 0 and a non-zero count) under the map renderer (0x14130dd50, from the
  in-game render 0x140e4a140). Before the save, links taking provinces to no railway (9375, 526)
  had not crashed.
- **Railway graphics** (object at ui->vtable[0x80]()->+0x58->+0x5ce0): a hash table of pieces per
  province (+0x38, count +0x40); moving trains (+0xa8, count +0xb4; per frame in 0x14164a980,
  pathing in 0x141647440 "Found no valid TargetNodeIndex"); an entity table at +0x90.
  - The supply update hands changed provinces to 0x14164b150: a province with railways gets its
    piece rebuilt (0x141647150), one with none has it cleared (0x141cf7440: frees the piece's
    arrays only, nothing else).
  - Nothing removes the trains or entities that use a cleared piece: vanilla never removes a
    railway. A train on the removed railway is the likely culprit (trains run after loading,
    which fits the timing).
- **Fix:** after every `DowngradeRailway` that changed a link, the loader runs what the supply
  system's after-load refresh (0x140f46dc0) runs: `Clear(gfx)` 0x141647350 (pieces, trains via
  0x1416473d0, entities via 0x141647230) then `Rebuild(gfx)` 0x14164af50 (a piece for every province
  with a railway). Synchronous on the main thread, so no frame draws the stale state. Trains respawn
  by themselves.

### In-game results (2026-11-09, 1.19.4.2)

- First build: factories were assigned but nothing progressed (speed never set; see above).
- Fixed build: the entry progressed and lowered 6521-11444, 11444-3312, 3312-6282 in order, down
  to 0 with `levels = 5`. Logged costs per level 186.667 (level 3), 143.333 (2), 100 (1): a third
  of 560, 430 and 300. Progress about 126-142 per day.

### To verify in game

1. "Queue dismantling one level" adds an entry at the end of the construction queue; factories
   are assigned and the progress bar moves.
2. Each link loses a level when its share is paid; the entry disappears when all are done.
3. With equal factories it takes about a third of the time building that level takes.
4. Save and load mid-way: the entry, its progress and the railway are as before.
5. Cancel mid-way: the entry goes, the levels lowered so far stay lowered.
6. How the entry's text and level look in the queue.

## H5: who may dismantle where (game rules)

- Relations, as the vanilla triggers evaluate them:
  - `is_subject_of` (0x1403fa270): country = TagToCountry(tag) 0x140c07bf0, diplomacy country+0xf88,
    relation = diplomacy->+8[TagIndex(other) 0x140c08790], `IsSubject(relation)` 0x140d87160
    (relation+0x288 = the subject agreement, type 0x30d1, overlord tag at +0x10).
  - `is_in_faction_with` (0x1403f90f0): diplomacy+0x2d8 = faction, same faction = same pointer.
  - province controller: gamestate+8 is the province table (vtable[0](id)), controller tag at
    province+0x188 (CBuildRailwayCommand compares it with the command's country).
- The loader's check: every province of the path controlled by the country (the engine's "same
  country" test) or, per global flag, by a faction member / subject / overlord. It replaces the
  engine's build permission (`Clickable`, `PathUsable`/`ProvinceUsable`) for the X, the click and a
  dismantle line's daily step; without these signatures the build permission stays.
- Game rules can't be read from C++ here without more work; a mod sets the flags from
  `has_game_rule` at `on_startup` (rules are fixed per game, flags are saved).

## H6: segments merge under a queued line (2026-11-11)

**Bug report (game test, video):** an upgrade was queued on Jiangxi – Ganzhou, and a dismantle on
the railway joining it (Jiangxi – Kukong). Once the dismantle finished, the junction was gone, the
badge read "Nanchang to Ganzhou" (the two segments as one), its brown target number was gone,
and the upgrade entry stayed in the queue.

**Findings (1.19.4.2, Ghidra):**
- A railway line never looks at segments. Daily step (slot 24, 0x141a944c0): `PathUsable` on the
  first and last province only, then per link of its own path, the first link below the target gets
  the progress. Finished (slot 25, 0x141a958c0) and the progress recompute (0x141a961b0) also go
  link by link. So a merge does not stop the work: the line still raises its own stretch.
- The badge copies level (+0x63c), target (+0x640), cooldown (+0x644) and its path from an engine
  segment record (`SetFromSegment` 0x141993470, called from the map icon refresh 0x141322820). The
  update (0x141992ce0) only reads them: "level -> target" in orange plus `under_construction`
  while target > level.
- The click (0x141992860) looks for a line with `FindRailwayLine(path, tag)` (0x14157d360): the
  same path, or its reverse, only. If there is none, it posts a new `CBuildRailwayCommand` for the
  whole segment (target max(level, target) + 1). It is the only caller.
- So after a merge the queued line matches no segment: no brown number, and a click would queue a
  second line overlapping the first. A newly built railway that splits a segment with a queued
  line probably gives vanilla the same mismatch (not tested).

**Decision (user, 2026-11-11):** the line keeps its own stretch, and the loader fixes the badge.

**Implementation (`engine_railway.cpp`):**
- "Covers part of a segment" = the line shares at least one link with the segment's path (in
  either direction). That covers merges and splits.
- Badge update hook: if the engine's target is not above the level, look for the player's first
  upgrade line (queue order) sharing a link. If its target is above the level, write it to +0x640
  for the duration of the original update, then restore the engine's value. Main thread only
  (skipped elsewhere), and a fault is logged once while the badge stays vanilla.
- `FindRailwayLine` hook: vanilla's lookup first; without a match, the same overlap search. The
  click then posts vanilla's change-level command for that line (+1, Shift to the maximum)
  instead of a new overlapping line.
- Alt+Shift dismantle: the exact entry first, else a dismantle entry sharing a link (unless it is
  already going to 0), which then goes one level deeper on its own stretch.
- Signatures: `kSigRailIconLevels` (the two reads in the update, checked to lie within 0x200 bytes
  of its start). `kSigRailLineList` now starts at `FindRailwayLine` itself, and the click must
  contain a call to it. Without either, only exact segment lines show (logged).
- Not covered: right-click on the badge (lower a pending upgrade, `FindRailwayLine` variant
  0x14157e170) still needs an exact path. Our dismantle entries show no target on the badge,
  exact or not (vanilla shows none for target < level).

### Game tests and the mixed-level segment (2026-11-12)

- **First test:** after the merge the badge kept the queued target (the overlay worked), but the
  entry then left the queue. With logging of every engine railway line (path levels, cancelled
  flag, how it ends), the next run showed it was **not** voided: "Henan" (base 1, target 4, links
  7085-10098-7656-4066-10364) raised every link 1 → 4, then finished normally. Xuzhou – Henan
  (7025-7085, target 2) did the same.
- **The real problem:** a merged segment has links at different levels, and its badge shows the
  **lowest** link (a white 2 on a segment mostly at 4). Vanilla never has mixed segments, since an
  upgrade always covers a whole segment. Also, the overlay showed the first overlapping line it
  found (target 2) rather than the highest (4).
- **Decision (user):** split segments where the level changes, as vanilla would show them.

### Finding the segment builder: a runtime watchpoint

- Static passes ruled out the AI railway planner (0x14157c780, 0x14157efa0, 0x141392fa0: they
  walk construction lines too), the supply node update (0x140f48e50) and the icon factory.
- A temporary build hooked the badge's SetFromSegment (0x141993470), put hardware data
  breakpoints (DR0/DR1, every thread) on the record a badge was set from, and logged the writing
  code from a vectored handler. On the main thread, at every icon refresh: a record constructor
  (0x1416f5220) zeroes it, **0x1416fd92c** writes the level, 0x1401b164e copies the path; return
  addresses 0x1416fd90b → 0x141701608. The watchpoint code was removed afterwards.

### The builder (1.19.4.2)

- `BuildRailwaySegments` 0x1416fcc50, 11 arguments, called from the map icon update 0x141700cc0
  (when its inputs change, else every 0.25 s; main thread). The second argument is the supply
  system's per-province array (`gamestate+0x3d8` → +0x10: data, count at +0xc, 0x20-byte entries).
- It is a priority-queue walk from node to node: it extends a path through provinces that are not
  nodes, keeps the lowest link level seen, and emits a record (path, level, target, cooldown) at
  each node, keyed in the badge table by the path's middle province.
- **Node** (0x1416fd50e): the province's supply entry has byte +0x14 or +0x15 set, word +0x12
  non-zero, or bit 0 of +0x18 (supply flags), **or** it has three or more railway links.

### The split

- Hook on the builder: if any province has exactly two railway links at different levels, the
  builder gets a **copy** of the supply array with the node byte (+0x15, read from the node test)
  set for those provinces, so its walk ends a segment there. The supply system's own array is
  never written. The copy is about 0x20 bytes per province, rebuilt per call (cheap at 4 calls a
  second); without level changes the builder runs on the original array.
- Resolution: `kSigRailSegmentBuilder` (function start) and `kSigRailSegmentNodeTest`, which must
  lie inside the builder, read the second argument's home slot (`[rbp+0x188]` with
  `rbp = entry rsp - 0x178`, i.e. the rdx home at +0x10) and step 0x20-byte entries. Otherwise
  badges are not split (logged).
- Effect: each stretch gets its own badge with its true level. A line queued on one stretch
  matches that badge exactly again, so vanilla's brown target, click and right-click work as
  before; the overlay and the click fallback from above only matter when a line still spans
  more than one stretch.
- The overlay now shows the **highest** target among the player's upgrade lines sharing a link.

### To verify in game

1. Queue an upgrade on one segment and a dismantle on a railway joining it at a junction. Once
   the dismantle is done, the two stretches keep separate badges while their levels differ, each
   with its own queued target.
2. When the upgrade finishes, its stretch's badge shows the new level; once both stretches have
   the same level they merge into one badge.
3. A click on the merged badge raises the existing entry's target (no second entry); Shift+click
   to the maximum.
4. Alt+Shift+click on a merged badge with a dismantle entry on part of it deepens that entry.
5. `loader.log`: "level +0x63c, target +0x640; lines covering part of a segment are shown and
   changed" and "segments split where the level changes (supply entry flag +0x15)".
6. Supply in the area is unchanged by the split (only the badges change).
   - **Result (2026-11-12):** passed for items 1, 2 and 5: after the dismantle and the upgrade, the
     upgraded stretch has its own badge at 4 next to the level-1 stretch; the log is clean.
   - **Result (2026-11-14, 1.19.5, China):** passed for every item.

## H7: segments being dismantled on the badge (requested 2026-11-12)

The user asked for the same indication as a pending upgrade (orange target number, "Currently
upgrading ... to level N") when a segment is being dismantled.

### Findings (1.19.4.2)

- **Badge number** (update 0x141992ce0): in the construction map mode it shows max(level, target)
  in orange ('O') while target > level, and the under-construction mark (`icon+0x670`, shown by
  clearing bit 0x10 at +0x75 and calling vtable +0x78, as the text).
- **Tooltip** (0x141992570, the icon's second vtable slot 0, `this` = icon+0x80): first the engine's
  segment text (0x1416f92a0, from the segment record: "Railway Connection Level N", the names,
  "Currently upgrading ... to level N", throughput) into `out`, then the click hints into
  `out+0x20`: `AppendNewline` (0x1401e1510: a `\n` unless empty or already there), Localize
  `RAILWAY_UPGRADE` while target < MAX, `RAILWAY_CANCEL_UPGRADE` while level < target, appended with
  0x14012b330 (`append(str, chars, len)`). It returns false off a segment.
- **Colour codes:** Colorize (0x140245cf0) writes byte 0x11, the letter, the text, then 0x11 '!'.
- **Vanilla clicks on a dismantle entry:** the left click finds a line with exactly the segment's
  path (`FindRailwayLine`), the right click a line with that path or at least two provinces in
  common (0x14157e170). Both then post `CChangeRailwayConstructionLeveLCommand`, which clamps the
  target to [base, MAX]: a dismantle entry (target < base) ends at target = base, is no longer a
  dismantle line, and the engine starts **rebuilding** the links already taken down. Since the H6
  split, dismantle entries match their badges exactly more often, so this became easy to hit.

### Implementation

- **Number:** after the update, on a badge whose number is showing (not hidden by a cooldown), if
  the player has a dismantle entry for exactly that path or sharing a link with it, and its target
  is below the badge's level: the text becomes the target, Colorize 'R', and the mark is shown.
  Under Alt+Shift the cross still replaces it.
- **Tooltip hook:** after vanilla, on such a segment: a newline and "Currently dismantling
  §YRailway Connection§! to level §Y$LEVEL$§!" appended to the main text, and the hints replaced
  with dismantle hints (click / right click one level less, Shift+click stop, Alt+Shift+click one
  more). Keys `HOI4_LOADER_RAILWAY_DISMANTLING` and `HOI4_LOADER_RAILWAY_DISMANTLE_HINTS`, else
  built-in English with the 0x11 colour codes.
- **Clicks:** on such a segment, the left click (without Alt+Shift) and the right click go to the
  plugin instead of vanilla, deferred to the next safe point (single player only, as Alt+Shift):
  `LessenRailwayDismantle` raises the entry's target by one and takes that level's cost off the
  remaining work; it cancels the entry (the cancel slot; the queue drops it at the next daily
  update) with Shift, or when nothing would be left to dismantle. Cancelled entries no longer
  count for badges, overlays or clicks.
- **Signatures:** `kSigRailIconHammer` (checked to lie in the update and to use the text's flags,
  mask and show slot), `kSigRailBadgeTooltip` (its target offset gives `this` → icon),
  `kSigRailIconRightClick` (the same Clickable and path offset as the left click). Each part is
  optional and logged.

### Dismantling to 0: the badge disappeared (game test, 2026-11-12)

- **Seen:** a level-1 segment queued for removal had no badge at all, while its neighbours kept
  theirs.
- **Cause:** the segment builder gives a record the lowest link target, so a dismantle entry going
  to 0 gives target 0. The map icon refresh (0x141322820) creates a badge only for a record with
  target ≥ 1 (in the construction map mode, `+0x3f0 == 0x11`) or a non-zero +0x24. Vanilla never has
  a target below 1, so the segment simply had no badge.
- **Record layout** (emitted at 0x1416fd8e8): the badge table is the builder's seventh argument
  (map icon object +0x30), a Robin Hood hash table (insert 0x1416f5630: entries +0x8, 0x28 bytes,
  probe length byte +4 with 0 = empty, mask +0x14, probe limit byte +0x18). Entry +0x10 is a
  CPdxArray of 0x30-byte records (count +0x1c): key (middle province) +0x18, level +0x1c, target
  +0x20, +0x24 as `SetFromSegment` copies it to the badge's +0x644.
- **Fix:** after the builder (the same hook as the H6 split), every record with level ≥ 1 and target
  < 1 gets its level as the target, so the refresh keeps the badge. The number hook then shows the
  **current level** in red with the mark (a red 0 would say nothing). The tooltip says "to level 0".
- **Signatures:** `kSigRailSegmentRecord` (inside the builder; its table home slot must be the
  seventh argument's, +0x38 from entry rsp) and `kShapeRailSegmentTableInsert`, matched at that
  call's target, since the template's insert exists nine times. Optional; logged when missing.

### To verify in game

1. Queue a dismantle on a segment: its badge shows the target level in red with the hammer mark,
   in the construction view. A level-1 segment (or any dismantle to 0) keeps its badge with the
   current level in red until the railway is gone.
2. The tooltip: "Currently dismantling Railway Connection to level N" and the three hint lines,
   in colour.
3. Click (and right click) on that badge: the entry goes one level up (the queue shows less work);
   at the last level it is cancelled and leaves the queue the next day. Shift+click cancels it at
   once. No rebuild entry appears.
4. Alt+Shift+click still deepens the entry; on segments without a dismantle entry clicks stay
   vanilla.
5. `loader.log`: "dismantling shown (mark +0x670, tooltip yes), right click changes the dismantle
   entry".
   - **Result (2026-11-14, 1.19.5, China):** passed for every item. The log showed one bug: an
     Alt+Shift+click right after a Shift+click cancel logged "one level deeper", because
     `QueueOrDeepenRailwayDismantle` still found the cancelled entry (it stays in the list until the
     next daily update). It now skips cancelled entries, as `LessenRailwayDismantle` does.

## H8: vanilla railway UI unless a mod opts in (requested 2026-11-25)

The owner wants vanilla railway behaviour unless a mod actively switches dismantling on, as
`equipment_conversion` does (its flags). Every railway hook sorted by what a player sees:

- **Changes vanilla things** (visible with no dismantling at all), now behind the global flag
  `hoi4_loader_railway_dismantling`:
  1. Alt+Shift on the badges (cross, click): `IconUpdateDetour`, `IconClickDetour`; the right click
     ignores Alt+Shift without the flag.
  2. The green marker on build entries: `EntryUpdateDetour` returns to the engine for a build line.
  3. Badges split where the level changes (H6): `SplitAndBuild` passes the engine's array.
  4. Lines covering part of a segment (H6): `PartialTarget` and `FindLineDetour` return the
     engine's answer.
  5. The `attention_area` hover outline (M7): `TooltipDetour` does not call the handler.
- **Only acts on dismantle entries**, which only a mod creates, so it stays on: the line hooks
  (daily step, progress, finished), the dismantle tooltip and red marker, the badge of a segment
  being dismantled (H7) with its click and right click, and `KeepRemovalBadges`. The badge hints
  drop the Alt+Shift line without the flag.
- **The switch:** `Engine::SetRailwayDismantleUi`, a volatile bool written on the main thread.
  Hooks stay installed so the flag can change mid-game; while off each detour costs one load. The
  plugin reads the flag at game entry (off during `OnGameEntering`, so a previous game's choice
  never leaks into the next), and in single player every 30 frames, like `equipment_conversion`.
  Multiplayer: game entry only. The UI parts are local to one machine, but a partial-line click
  posts a synced command, so the flag should not differ between machines at click time.
- **Test mod:** `hoi4_loader_test_railway_on_actions.txt` sets the flag at `on_startup`; decisions
  "vanilla railway UI" / "loader railway UI" clear and set it.
- **In-game test plan:**
  1. New game with the test mod: `loader.log` has no "not set" line; Alt+Shift shows crosses, build
     entries have the green marker.
  2. "Railway test: vanilla railway UI": within a second, Alt+Shift shows nothing and
     Alt+Shift+click upgrades to the maximum (vanilla); build entries lose the marker; a queued
     dismantle entry keeps its red marker, tooltip and badge, and a click on that badge still
     dismantles one level less.
  3. "Railway test: loader railway UI": everything is back.
  4. Without the test mod (and without the rules mod): the log says the flag is not set; everything
     in 2.

# Part I: province building removal (supply hubs first)

The railway work (Part H) carried over to province buildings. It started with supply hubs and
widened to every building in the state view's province row: a removal cross as vanilla shows on
state buildings (I4), single player. I0 to I3 are the findings and decisions on the way there.

## I0: what vanilla already does (to test first, no loader code)

Unlike a railway, a hub is a plain province building (`map/supply_nodes.txt`, `supply_node` in
`map/buildings.txt`), and vanilla has `remove_building = { type = supply_node level = 1 province =
N }`. For `rail_way` that only lowered the mirror building (H1). Whether it is enough for a hub is
the first question, because it decides how much engine work is needed:

1. **`remove_building` on a hub:** does the hub leave the supply system (map icon gone, no supply
   flow from it, `num_of_supply_nodes` one lower, units around it lose supply), or does only the
   building level change?
2. **`damage_building` on a hub:** does a damaged hub stop supplying until repaired? If so, the
   engine already has a "hub off" state the loader could reuse.
3. **Save and load** after each: is the result the same after loading?
4. **Rebuild:** does `add_building_construction` with `instant_build` restore it cleanly?

The test mod's category "HOI4 Loader: Province buildings"
(`hoi4_loader_test_province_building_decisions.txt`) runs these on Berlin (6521, state 64) and West
Prussia (6282, state 63), both hubs in 1936, and logs the hub count to `logs/game.log`.

## I1 findings (1.19.4.2 `v1.19.4.2.2da5`, the H1 Ghidra project; addresses for orientation only)

Static analysis only. The analysed copy has the same SHA-256 as the game folder's hoi4.exe
(`bccc6290…`).

### A hub is the province building, and the supply system follows it

- **Storage:** no separate hub object. Loading `map/supply_nodes.txt` (0x140f386f0) looks up each
  province (`gamestate+8` vtable[1](id)), takes its building of the supply_node type
  (`FUN_140332260()+0x3a0`) from the province's building list (+400) and calls
  `CBuilding::SetLevel(building, level, 0)` (0x141163f20). A hub is that building's level.
- **Supply cache:** `CSupplySystem` (gamestate+0x3d8) keeps a 0x20-byte entry per province (+0x10,
  count +0x1c). The OOS checksum (0x140f42ad0) names its fields: +0x10 `controller_index`, +0x14
  `supply_node_level`, +0x15 `naval_base_level`, +0x18 bits `has_temp_node` / `has_rail` /
  `province_dirty` / `province_dirty_railway`. Per country (0x78-byte entries at +0x40) it keeps
  sorted province lists: +0x40 the country's hubs, +0x28 its naval bases.
- **Refill** (0x140f48e50, per province): walks the province's buildings; type token 0x4cbe
  (supply_node) gives `min(level +0x40, 1)` or the building's +0x42 if higher; 0x31f6 is the naval
  base. When the value changes, the province is added to or removed from the controller's hub
  list. The update (0x140f49f10) runs this only for provinces on the dirty lists (+0x58, +0x70);
  the after-load refresh (0x140f46dc0 -> 0x140f45d20) runs it for every province.
- **Building changes reach it:** `SetLevel` with its notify argument set (and gamestate+0xa39 set)
  calls the supply system's building-changed handler (0x140f46b50 -> 0x140f44ef0). For a province
  building of type 0x4cbe whose +0x42 differs from the cached `supply_node_level`, it marks the
  province and its railway neighbours dirty (0x140f41950), the same marking railways get from
  `CSupplySystem` slot 3.
- **`remove_building`** (CRemoveBuildingEffect slot 13, 0x140327740) calls
  `SetLevel(level - 1, notify = 1)` once per level. So, unlike `rail_way` (H1), vanilla
  `remove_building = { type = supply_node level = 1 province = N }` should take the hub out of the
  supply system at the next supply update. I0 still has to confirm it in game, including the
  map icon and a save/load.
- Building listeners: `SetLevel` also calls the per-type `CBuildingListener` list (0x1412055e0,
  vtable +0x18 (building, old level)) and the country/state hooks (0x14074c4c0, 0x140a261b0,
  0x140bbb6a0, 0x140ab7f40). Which of them update the hub's map icon is not checked.

### Vanilla building removal in the state view (for the GUI)

- The state view's building slot (`countrystateview.gui`, ~line 580) has a `remove` button
  (`GFX_cancel_conversion_button`, the cross) that removes one level. The slot code (0x141e42720)
  handles state buildings (state+0x120) and province buildings (province+400) alike. Its tooltip is
  `BUILDING_SLOT_REMOVE_BUILDING_LEVEL` ("Remove the building."), or the construction / conversion
  variants.
- Permission (0x140a25c50): in wartime a removal cooldown applies
  (`BUILDING_SLOT_REMOVE_COOLDOWN`, the **state's** last removal date at state+0x870); otherwise
  allowed.
- The button is not chosen per building type. The slot (0x141e44b50 hover, 0x141e44c60 show,
  0x141e47400 update/hide) shows `remove` only while the slot is hovered (+0x40), enables it when
  the viewer owns the state and the cooldown check (0x140a25c50) passes, and hides it
  otherwise. The slots are filled by the state view update (0x1417e5000, `state_building_entries` /
  `state_shared_slot_building_entries`).
- The ownership test in the show (0x141e44d69): the player's tag from gamestate +0x520 (or +0x524),
  the state's owner tag at state+0xcc turned into the country (0x140c07bf0), then 0x140748490
  (country, player tag): the same tag, or the same tag group (0x140c08790), else 0x140748500.
  Without it the cross is not shown at all. The loader reads +0xcc from there
  (`kSigStateOwnerCheck`, checked: the view's state field is the tooltip's +0x608).
- **So:** a building that has a slot in the state view should already get the cross. If the hub
  has none, it is because the hub is not listed in the state view, not because the cross is
  denied. Which buildings are listed (0x1417e5000 onwards) is not checked yet.

### Why the hub has no cross (screenshots 2026-11-10)

- The state view shows the hub in the province row at the bottom (`province_building_entries`,
  entries `province_building_entry`), next to naval base and bunkers. The cross the player sees on
  dockyards is in the shared slot row (`state_shared_slot_building_entry`).
- `countrystateview.gui` defines `remove` only in `state_shared_slot_building_entry`. And only
  `CStateSharedSlotBuildingItem::Setup` (0x141e41360) binds it: lambda_1 the picture, lambda_2
  (`_Do_call` 0x141e47cb0) the cross. `CProvinceBuildingItem` (vtable 0x142aeec50, 19 slots) binds
  none, so a `remove` button added to the entry by a mod would do nothing.
- The cross's click opens `CConfirmRemoveBuildingLevel` (0x1190 bytes) with the state id, the
  building type (+0x2e0) and a mode (0 remove a level, 1 a construction level, 3 a conversion).
  Confirming posts `CRemoveBuildingLevelCommand` (vtable 0x142a10dc8; execute slot 10,
  0x1411e2bb0): state id +0x28, building type +0x2c, flags +0x30 / +0x31 (construction /
  conversion). Execute looks the building up in the **state's** list only (state+0x120,
  0x141202610), then `SetLevel(level - 1, notify = 1)` or a construction-queue change. It has no
  province id, so it cannot remove a province building.
- **So the loader is needed:** vanilla has no UI path that removes a province building.

### Still to find

Mirroring H1 and H3:

- **Storage:** where the supply system keeps its hubs (`CSupplySystem` at gamestate+0x3d8, H1)
  and how a hub relates to the `supply_node` building: an object per hub, a flag per province, or
  derived from the building level each recompute.
- **Removal path:** what vanilla does when a hub's province is lost or the building is destroyed,
  and whether `CSupplySystem` slot 3 (the per-province refresh railways already call) also
  rebuilds hubs, or a full recompute is needed.
- **Graphics:** the hub's map entity; whether removing it can leave a stale pointer, as the
  railway graphics did (H4).
- **Construction:** the province building production line class for `supply_node`
  (`CBuildingProductionLine`, vtable 0x1429f8268, 28 slots; not the railway line), its daily step, finished check, cost (`supply_node` `base_cost` in
  `common/buildings`) and save fields, to see whether the H3 marker idea (target below base)
  carries over.
- **Map UI:** the hub badge or construction click in the logistics view, for an Alt+Shift
  dismantle like railways.

## I2: proposed script side (for approval after I0/I1)

**Superseded** by the decisions below and I4: no new script commands (vanilla `remove_building`
already updates supply), no queue, and the scope widened to all province buildings. Kept for the
record:

- `remove_supply_hub = { province = 6521 }`: removes the hub at once, with the supply system and
  graphics refreshed. Any scope. If I0 shows `remove_building` already does everything, this
  becomes a thin wrapper or is dropped, and only the queue below needs the engine.
- `has_supply_hub = { province = 6521 }`: trigger, the same data the effect uses.
- `queue_supply_hub_dismantle = { province = 6521 }`: country scope, a construction queue entry
  that removes the hub when paid. Cost: a share of building one, default 30%, from a global flag
  `hoi4_loader_supply_hub_dismantle_cost_<percent>`, like railways.
- Where the player may dismantle: own provinces, plus faction members / subjects / overlord per
  global flags, sharing the railway game rules or with their own. One feature per tier, as with
  railways: `supply_hubs` (effect and trigger), `supply_hub_queue` (needs `supply_hubs`).

### Scope widened (2026-11-10): all province buildings

Instead of hubs only: a removal cross for **every province building** in the state view's province
row (supply hub, naval base, bunker, coastal bunker, and so on), since they share
`CProvinceBuildingItem`. Hubs stay the main case (the supply system follows, I1). The other types
are to be checked one by one for engine state outside the building, as rail_way had.

Proposed shape (for approval):
- **Mod side:** a `remove` button (`GFX_cancel_conversion_button`) added to
  `province_building_entry` in a companion mod's `countrystateview.gui`. Without the loader it
  stays hidden or inert.
- **Loader feature `province_building_removal`:** hook `CProvinceBuildingItem`'s setup (bind the
  button) and update (show it on hover when the viewer controls the province and the building has
  a level, using the vanilla permission and cooldown check 0x140a25c50 and the same tooltip key
  `BUILDING_SLOT_REMOVE_BUILDING_LEVEL`). A click removes one level instantly:
  `SetLevel(level - 1, notify = 1)` on the province's building, at the next main-thread safe
  point.
- **Multiplayer:** the click is UI on one machine. **Decided (2026-11-10):** single player only
  in v1, as with railway badge clicks. An MP version needs a synced command carrying the province id. Options to find: a
  vanilla command that can carry it, or a script effect run through one.
- **Script side** (optional, same feature): `remove_province_building = { province = N type =
  supply_node }` is just vanilla `remove_building`, so no new effect is needed unless I0 shows a
  gap.

## I3: the province row's item (`CProvinceBuildingItem`), for the hooks

- **Construction:** `CProvinceBuildingItem(gui, stateView)` 0x141e40dd0 (called from the state
  view's province row fill 0x1417e1f10). It loads `province_building_entry` (0x1423434a0),
  sets the vtables (0x142aeec50 / 0x142aeecf0), builds a `CLegacyButtonObserverGlue` (0x141e40290)
  with one handler, `FUN_141e45310` (the picture's left click: opens building), and registers it
  on the child `building_picture` (window vtable +0x68 finds a button by name; observer list at
  button+0x80). Destructor: vtable slot 0, 0x141e41a20. Tooltip: second vtable slot 0, 0x141e41e80.
- **Fields:** +0x10 the entry window, +0x20 the state view (+0x600 the selected province, +0x608 the
  state), +0x28 the building type (+0x2e0 type index, +0x2e4 picture frame, +700 > 0 for province
  buildings). The province's building of that type: `FUN_141202610(province+400, type)`.
- **Update:** 0x141e462a0 (from the province row update 0x1417e44b0). It sets the picture frame,
  enables the picture when the province may build it (0x141201580; enable vtable +0x298, disable
  +0x2a0, state +0x218), writes the level text (`CAPACITY`) and the damage bar.
- **How the shared slot binds its cross:** `FUN_142359ed0(CButtonWrapper* out (0x5d8 bytes),
  button, std::function<void()>* click, std::function<void()>* other)` builds a `CButtonWrapper`
  (its own `CButtonObserverGlue`) on the button. The functions are MSVC `std::function`s (impl
  pointer at qword 7, `_Copy` called through it), so the loader can pass its own.

Hook plan (feature `province_building_removal`, single player):
1. **Bind:** hook the constructor. After the original, if the entry window has a child `remove`
   (only when the companion mod's .gui adds it), build a `CButtonWrapper` for it in loader-owned
   memory with `FUN_142359ed0` and a click function that remembers the item. Free it in the
   destructor hook (0x141e41a20) before the original runs.
2. **Show:** hook the update. After the original, show `remove` when the province has a level of
   that building, the viewer controls the province, and the vanilla permission and cooldown check
   (0x140a25c50) passes; otherwise hide it. Vanilla shows its cross only on hover. v1 shows it
   always and adds hover once the hover handler is mapped (the shared slot's is 0x141e44b50).
3. **Tooltip:** hook the tooltip (0x141e41e80). For the `remove` element, return
   `BUILDING_SLOT_REMOVE_BUILDING_LEVEL`, or the cooldown text 0x140a25c50 writes.
4. **Click:** single player only (as `railway_queue`'s badge clicks), deferred with
   `RunOnMainThread`: look up the province's building again, then `SetLevel(level - 1, notify = 1)`
   (0x141163f20), exactly as `remove_building` does. Vanilla's dockyard cross asks for confirmation
   (`CConfirmRemoveBuildingLevel`). Its dialog only carries a state and a type, so v1 removes
   without asking. (Since built: the confirmation dialog, I4.)
- **Signatures to make:** the constructor, destructor, update, tooltip, `FUN_142359ed0`,
  `FUN_141202610`, `SetLevel` (railways may already resolve it), the permission check 0x140a25c50;
  RTTI check on the `CProvinceBuildingItem` vtable before each use.
- **Risks:** the `std::function` ABI shared with the game (MSVC STL; checked at bind time by
  reading back the impl pointer); the window's find-by-name logging when `remove` is missing (find
  how vtable +0x68 behaves on a missing name before calling it, or use the non-logging lookup);
  building types with engine state outside the building (check each type in game: supply hub,
  naval base, bunker, coastal bunker, others in `common/buildings`).

### GUI (requested 2026-11-10)

A cross next to the supply hub icon, as vanilla shows next to removable buildings such as fuel
depots in the state view's building slots: the same `remove` button
(`GFX_cancel_conversion_button`) and the same click behaviour. Preferred path, given I1: make the
engine's own slot logic offer `remove` for the hub instead of drawing a new element. The vanilla
removal (and its wartime cooldown) then applies, and `SetLevel` keeps supply in step. A hook is
only needed where vanilla hides the button for the hub (to find). If the dismantle should go
through the construction queue instead of being instant, the click is redirected to
`queue_supply_hub_dismantle`. Optionally the same cross on the logistics map's hub badge
(`CSupplyNodeMapIcon`, `supply_node_map_icon`), with Alt+Shift as for railways.

**Decided (2026-11-10):** the cross removes the hub instantly, as vanilla does for the other
buildings (vanilla removal, wartime cooldown included). No construction queue entry for the cross.

Open decisions: own game rules or the railway ones; whether the capital's hub may be dismantled;
whether a hub's connecting railway should be left alone (assumed: yes). With the scope widened
and vanilla's rules applied (I4), none of these needed an answer for v1: the cross follows
vanilla's removal (controller, cooldown) and leaves railways alone.

## I4: implementation (2026-11-10)

Built as planned in I3, with these changes found while building it:

- **No companion mod: a file patch.** The virtual file API got `register_file_patch(suffix,
  patcher)`. On the first read of each existing file with that suffix (vanilla's and every mod's
  copy separately), the patcher gets the bytes and returns the patched content; the copy is written
  to `%TEMP%\hoi4_loader\patchNN_MM_<path>` and served instead. `gui_patch.cpp` adds the `remove`
  button (x 42, y 34: the shared slot's offset from its picture) before the closing brace of
  `province_building_entry`. A file that already has `remove` there, or no such entry, is left as
  it is. The patch is registered only if the feature's hooks were queued.
- **Bind in the update, not the constructor.** The first update of an item looks the button up
  without logging: `Lookup(window+0x12a0, name)` (0x142331d90), which returns null for a missing
  name. The finder at window vtable +0x68 logs "Could not find" only with its flag set, and with
  the flag clear it returns a shared placeholder, not null. Items whose window has no `remove`
  (patch not applied) are remembered and left alone. So the constructor needs no hook.
- **Hooks:** update (`kSigPbUpdate`), tooltip (`kSigPbTooltip`), destructor (item vtable slot 0,
  shape `kCodePbDtor`; its second `lea` is the tooltip sub-object's vtable, whose slot 0 must be
  the tooltip signature's address).
- **Button wrapper:** `CButtonWrapper` constructor (`kSigButtonWrapperCtor`, checked against the
  RTTI vtable it stores) into loader-owned 16-aligned storage. The size (0x5d8) comes from the
  distance between the two wrapper members in `CStateSharedSlotBuildingItem`'s destructor
  (`kSigSharedSlotDtor`, which also yields the wrapper destructor 0x14235a680). The wrapper copies
  the passed `std::function` and clears the caller's (`_Delete_this`, then impl = null), so the
  loader's copy is not destroyed twice. `static_assert` on the 64-byte layout.
  - **ABI assumption:** the loader's `std::function<void()>` is handed to the game's code as is. That
    holds only while the loader and the game use the same MSVC STL layout: 64 bytes, the impl
    pointer in the last qword, and `_Copy` / `_Delete_this` as the impl's virtual functions. Only
    the size is checked (`static_assert`). Both are built with MSVC, but a change of the STL's
    `std::function` (a new ABI generation) would break this without a compile error.
- **Show:** the cross shows when the province has a level, the local player's country owns the
  state (owner tag state+0xcc, `kSigStateOwnerCheck`: vanilla's shared slot condition) and controls
  the province (the controller offset `kSigRailController` gives), and the session is single
  player. Before the PR #3 review only control was checked, so the cross showed in occupied enemy
  provinces. It is enabled when vanilla's permission check (`kSigRemovePermission`, 0x140a25c50)
  passes, greyed out during the wartime cooldown. Element calls: hide vtable +0x80 then hidden bit
  0x10 at +0x75, show clears it then +0x78 (`kSigGuiHideShow`, from the shared slot's cross);
  IsEnabled +0x218, Enable +0x298, Disable +0x2a0 (`kCodePbUpdateEnable`, searched inside the
  update: the custom icon item has the same code, so it is not unique as a signature).
  Always visible, not hover-only like vanilla's.
- **Tooltip:** `BUILDING_SLOT_REMOVE_BUILDING_LEVEL`, or the cooldown text the permission check
  writes.
- **Cooldown start (new finding):** vanilla's `CRemoveBuildingLevelCommand` stamps today
  (gamestate +0x468) into the state's last removal date (+0x870) before it removes the level
  (0x1411e2e77, `kSigRemoveCooldownStamp`). The loader's removal does the same, so the wartime
  cooldown applies to province buildings as to state buildings.
- **Click:** deferred to the next safe point (single player). It carries the province, the type
  and the state, not the item, and a generation number that changes on every game start or load.
  There the building is looked up again, and level, owner, controller and permission are checked
  again.
  Then come the stamp and `SetLevel(level - 1, notify = 1)` (`kSigRemoveBuildingLoop`, cross-checked
  with the railway code's SetLevel).
- **UI refresh (found in the first game test):** the level dropped at the click, but the state view
  showed it only once the game ticked. Vanilla's command ends by posting event 0 to the UI target
  `ui->vtable[0xb8]()` (`kSigRemoveUiRefresh`, 0x1411e2ead; the same UI global, slot and post
  function as the railway construction view refresh, which posts 0x11). The loader's removal now
  does the same.
- **Signatures:** 12 new and 1 anchor, 7 code shapes, all unique on 1.19.4.2 (then 90 in total;
  after the rebase onto `time_control` and the PR #3 owner check, 13 signatures and 1 anchor of
  98).
  A static dry run of every resolver cross-check on the analysed copy passes: item window +0x10,
  type +0x28, tooltip sub-object +0x18 (view +0x8), view province +0x600 / state +0x608, buildings
  +0x190, level +0x40, button map +0x12a0, wrapper 0x5d8 bytes.

### Confirmation dialog (requested after the first game test, 2026-11-10)

- **Vanilla's dialog:** `CConfirmRemoveBuildingLevel` (0x1190 bytes; vtables 0x142b15440 /
  0x142b154d8 / 0x142b15500).
  - The shared slot cross's click (0x141e47cb0) allocates it with the engine's allocator
    (0x1425a01dc). It constructs it with `(ui, state id (state+0x58), building type index
    (type+0x2e0), mode)` (0x141fe6290: fields +0x1180 / +0x1184 / +0x1188; mode 0 remove a level, 1
    a construction level, 2 / 3 conversions, each with its own title and text keys
    `CONFIRM_REMOVE_BUILDING_LEVEL_TITLE` / `_DESC` and so on).
  - It is handed to the dialog manager `view+0x5f0->+0x4f8` with `Open` (0x140b95180), and the
    dialog frees itself when closed (slot 0, delete with size 0x1190).
- **Its slots:**
  - Slot 1 (0x141fe6bf0) is the "still valid" check. It looks the building up in the **state's**
    list (state+0x120) and fails for a province building, so the dialog would close at once.
  - Slot 16 (0x141fe6380) is OK. It posts `CRemoveBuildingLevelCommand` for the state building
    (or the construction / conversion variants).
- **The loader:**
  - The province cross opens the same dialog in mode 0, from the same pieces
    (`kSigConfirmRemoveOpen`: allocator, size, constructor, manager offsets, ui global, field
    offsets; the view is the item's +0x20, the same object the shared slot item keeps at +0x38).
    It remembers the dialog with its province, building type and state.
  - Three hooks, all three or none: slot 1, slot 16 and slot 0 (the destructor, which forgets the
    dialog). For the loader's dialogs, slot 1 answers whether the removal could still happen: the
    province still has a level, the player controls it, and the cooldown allows it. Slot 16 hands
    the removal to the plugin (deferred, single player) and closes. Every other dialog goes
    straight to vanilla.
  - Checks: the constructor's shape and the vtable it stores against RTTI; the three slots' shapes;
    the destructor's vtable; slots 1 and 16 read the state id field the constructor writes
    (`kCodeConfirmCtor` / `Dtor` / `Valid` / `Accept` / `ReadState`). If anything is missing, the
    cross removes without asking, as before. Faults in the hooks fall under the fail-safe below; a
    fault in the check answers "not valid", which closes the dialog.

### The PR #2 review points, applied here (2026-11-10)

The railway review (H3, "After the PR #2 review") asked the same questions of this feature:

- **Fail-safe:** the loader's part of each hook (update, tooltip, click, removal) runs under SEH.
  A fault is logged once and switches the feature off for the session (the engine side's
  `g_enabled`, and the plugin clears the feature's flag). After that, every cross hides on its
  entry's next update (bound or not: see "After the PR #3 review"), nothing new is bound, clicks
  and removals do nothing, and the tooltip is vanilla's. The destructor hook keeps freeing the button bindings, so
  closing the state view stays safe. There is no game-entry self-check like railways' because the
  feature keeps no data of its own to check. Instead, before any read, the item's vtable is
  compared with `CProvinceBuildingItem`'s (RTTI), and the window's with `CContainerWindow`'s.
- **Threads:** the update, tooltip, destructor and click run in the UI on the main thread. The
  first call logs its thread (`province_building_removal: first entry update on thread N (the
  main thread)`). A call from any other thread leaves the entry as vanilla made it. The removal
  itself is deferred to the next main-thread safe point.
- **Fixed numbers:** every offset, slot and flag comes from the signatures and code shapes listed
  in I4. The only constants are the button's name (`remove`), its position in the patched GUI
  file, and a 0x40-byte margin on the button wrapper's storage beyond the size the shared slot
  item implies.
- **Saves:** the feature saves nothing of its own. A removal changes only what vanilla's removal
  changes: the building level and the state's last removal date. So a save made with it loads
  the same without the loader. The patched GUI file is not part of any save.
- **Global hooks:** the GUI patch runs inside the virtual file API's `CreateFileW`/`CreateFileA`
  hooks (DEVELOPING.md, "Threads and hooks"). The three item hooks are specific to
  `CProvinceBuildingItem` and touch nothing else.
- **1.19.3:** unchecked, as for railways (no copy here). A false match would fail one of the
  resolver's cross-checks, and the feature would then stay off.

### After the PR #3 review (2026-11-11)

- **Crosses after a fault:** the switched-off branch of the update hid only buttons bound before
  the fault. The patched file is still served, and a buttonType is visible by default, so a state
  view opened after the fault showed working-looking crosses that did nothing. Now, while off, the
  update looks the entry's `remove` button up (the same non-logging lookup, no binding) and hides
  it.
- **Ownership:** the cross, the dialog's validity check and the removal require that the player
  owns the state (vanilla's condition, `kSigStateOwnerCheck`, see "Vanilla building removal in the
  state view") as well as controls the province. Before, an occupied enemy province's naval base,
  bunkers and hub could be removed.
- **Partial init:** the three item hooks are queued all or none. If a later one fails, the ones
  already queued are taken out (`HookUnqueue`, MinHook `MH_RemoveHook` before the queue is
  applied). The same happens if the file patch cannot be registered. The dialog's three hooks are
  handled the same way, independently (without them the cross removes without asking).
  `DisableProvinceBuildingRemoval` (never called) became `UnhookProvinceBuildingRemoval`.
- **`CreateFileA` paths:** the file patch widened each byte of an ANSI path. It now converts with
  `MultiByteToWideChar(CP_ACP)`, as CreateFileA does, so a path with non-ASCII characters in a
  non-Western code page is read and patched (before, it failed safe: the original was served).
- **VFS caching:** each patched copy is made once per session (DEVELOPING.md says so).
- **Docs:** the "at once" in MODDING.md, the state's (not the country's) removal date at +0x870,
  the `std::function` ABI assumption (I4).
- **Code shape checker:** `tools/check_code_shapes.py` reads the province and dialog offsets from
  `signatures.h` instead of repeating them.

### To verify in game

1. `loader.log`: `Province buildings: ...` with the values above, the feature active, and
   `File patch 'interface\countrystateview.gui': ... -> ...` on the first state view.
2. A state with a supply hub: the province row's hub shows the cross (bottom right of the entry);
   its tooltip says "Remove the building."; provinces without the building show none.
3. Click: the hub level drops to 0 and the entry updates; the logistics map mode shows no hub
   there and supply around it changes as with the I0 probe; `loader.log` says one level removed.
4. Naval base (level 3 to 2 per click), bunker, coastal bunker: one level per click, no crash,
   save and load keep it.
5. At war: after one removal the cross is greyed out and its tooltip gives the cooldown date
   (vanilla's dockyard cross does the same in that state).
6. **Ownership:** an occupied enemy province (the player controls it, the enemy owns the state):
   no cross. A province of the player's own state that the enemy occupies: no cross. The player's
   own, controlled provinces: the cross as before.
   *Tested 2026-11-11 after the PR #3 review fixes: as described.*
7. Multiplayer: no cross.
8. A UI mod that replaces countrystateview.gui: its copy is patched (`loader.log` names its path).
   *Tested 2026-11-11 with KaiserreduX (Workshop 2076426030, a heavily changed 258 KB copy): the
   cross shows and removes as in vanilla. The patch also applies offline (`gui_patch_test <file>`)
   to The Road to 56, The Great War Redux and The Fire Rises.*
9. Destroying the state view (close, reopen, switch states quickly): no crash (the destructor
   hook frees the wrapper first).
10. **Confirmation:** the cross opens "Remove Building"; Cancel leaves the level; OK removes one
    level; with two crosses clicked in a row only the confirmed one goes; a building lost while
    the dialog is open closes it (or OK does nothing).
    *Tested 2026-11-10: the dialog opens from the province row, Cancel and OK behave as described.*
11. **After a fault** (not reproducible on purpose; check by reading `loader.log` if one ever
    happens): state views opened afterwards show no cross.
# Part J: equipment conversion (`equipment_conversion`)

Built on `feature/equipment-conversion` (PR #4, closed in review: a gameplay change belongs in a
mod), reworked as opt-in tools on `feature/equipment-conversion-tools`, rebased on `main` after
#2 and #5 (J6). J1-J5 describe the first version; J6 says what changed.

The goal: a production line's **Convert from Stockpile** takes equipment of any earlier
generation (`infantry_equipment_0` / `_1` into `_2`, older chassis, airframes and hulls), for
every archetype and mod, instead of only the pairs `can_convert_from` names.

## J1 findings (1.19.4.2 `v1.19.4.2.2da5`, the H1 Ghidra project; addresses for orientation only)

Static analysis only.

### The convert-from list (one per equipment type)

- `CEquipmentType` fields: +0x18 name; +0x538 archetype (an archetype points to itself); +0x540
  parent (`parent =`; a root points to itself); +0x424 generation depth (parent hops, computed in
  the per-type post-load 0x140cf2110); +0x5b6 "derived" byte (then +0x548 is the base whose key
  +0x478 is used).
- **+0x4f0 convert-from list:** `CEquipmentType const*` array, capacity +0x4f8, count +0x4fc,
  allocator +0x500 (vtable +8 alloc(size, align 8), +0x10 free). The type's destructor
  (0x140a3bfa0) frees it with that allocator.
- **Built once per type at database load** by `BuildConvertFromList(type, database)` 0x140cf2490,
  called at the end of the post-load:
  1. count = 0; seed with the equal range of database+0x128 (types sorted by base key, count
     +0x134; 0x140a42e50) for the type's base key, minus the type itself: its own variants and
     types sharing its base;
  2. append each `can_convert_from` token (+0x508, stride 0x20, count +0x514), resolved with
     0x140a434d0. Errors name " in can_convert_from list for type " (unique string).
- So vanilla has no conversion between generations unless `can_convert_from` names it
  (`infantry_equipment_2` has none; light tank artillery lists the light tanks).

### Who reads it

- `CanConvert(targetDesign, sourceDesign)` 0x140c2cb00: same design root (design +0x3f8 parent
  design, walked to the top), else the target type's list contains the source design's type
  (design +0x3f0). Callers: the line source rebuild 0x1419bd150, naval refits 0x140de0270 /
  0x140ed14a0 ("Trying to refit a ship to equipment type that it cannot convert to."), the
  production UI 0x141811740 and 0x141e97a30.
- Five design-flag helpers (0x140c34e60, 0x140c38190, 0x140c38280, 0x140c383a0, 0x140c38530;
  design +0x427 / +0x428) read the list directly. They mark designs that can be converted to or
  from something (designer and stockpile markers). They follow the list without a hook; with
  naval pairs refused (J2) they can still mark a hull as convertible. Cosmetic, to look at in game.

### The production line

- Line +0x88 target design, +0xec "Convert from Stockpile" (saved), +0x70 sources (count +0x7c,
  0x28-byte entries made by 0x141ac2810, each with a per-organisation cost cache).
- **Sources are rebuilt** from the country's stockpile (country +0xf68 production, +0x200) by
  0x1419c2c30 -> 0x1419bd150, one `CanConvert(line target, stock design)` per stockpile entry,
  then sorted. They are not saved.
- The line's unit cost while converting: 0x1419c2ea0, the first source's cached cost.
- Tooltip: 0x1419c2fd0 (`PRODUCTION_LINE_CONVERT_*`), one entry per source 0x141ac3390.

### The cost

- `ConversionCost(sourceDesign, out cost, targetDesign, organisation, out breakdown[8])`
  0x140c29eb0, the only reader of the `NProduction` `BASE_LAND/NAVAL_EQUIPMENT_CONVERSION_IC_COST_FACTOR`
  and `MIN_*_EQUIPMENT_CONVERSION_RESOURCE_COST_FACTOR` defines. Module differences; the source's
  chassis IC (type +0x3b0) times BASE_LAND (minus the organisation's bonus) or BASE_NAVAL (naval:
  the unit-type mask 0x80004003c1 of `IsNaval`); upgrade differences; modifiers; then resources.
  out+0 is the IC (fixed point); breakdown entries 0, 2, 4, 6 are IC parts the tooltip shows (each
  added with +=), 1, 3, 5, 7 modifier percentages.
- Callers: production lines (0x141ac29b0 via the source cache), the tooltip, the UI and the AI's
  production planning (0x141143610, 0x141144830, 0x1411485e0).

## J2 design (decided with the user, 2026-11-11)

- **Engine tier, no generated script.** One list hook covers every reader. A generated
  `can_convert_from` patch would have to rewrite every equipment file of every mod.
- **Pairs:** after `BuildConvertFromList`, every type's `parent` chain within its archetype is
  appended where the list lacks it. The index where the loader's entries start is recorded per
  type, so "the loader added this pair" is known later.
- **Cost:** the game's cost times factor^(g-1), g = generations back (`GenerationsBack`, along the
  parent chain). One generation back: the game's cost. Applied to the IC and the breakdown's IC
  parts; resources stay the game's.
- **Pairs the game already allows** (the user's addition): the game's cost by default; a rule
  makes the factor apply to them as well. They are never refused.
- **Who:** every country, AI included (the list is global per type).
- **Naval:** first decided "no naval"; then (the user, "immersion breaking") a rule, off by
  default. The rules are only known in a game, after the lists are built, so naval pairs are
  added like the others and `CanConvert` refuses them while the rule is off.
- **Rules** (first version; superseded by J6 and J7): game rules in a rules-only mod set global
  flags at `on_startup` (railways' way, H5), read at game entry and daily. Now the tools are
  opt-in flags a mod sets (J6), read at game entry, and in single player also every 30 frames;
  in multiplayer at game entry only (J7). The hooks read only atomics.

## J3 implementation

- **Hooks** (MinHook; DEVELOPING.md "Global hooks"):
  - `BuildConvertFromList`: after the original, append (the list's own allocator; grows exactly to
    the new count) and record.
  - `CanConvert`: after the original, if it said yes for a pair the loader added and the design
    roots differ (the engine's other reason), refuse while the feature is off, the "off" rule is
    set, or the target is naval and the naval rule is not.
  - `ConversionCost`: snapshot the breakdown, run the original, scale for g >= 2.
- **Resolution** (5 SIG + 1 ANCHOR, engine_conversion.cpp; `tools/check_code_shapes.py`
  `check_equipment_conversion`):
  - list, capacity, count and allocator from the builder's grow code (`kCodeConvListGrow`), each
    read twice there and the count again from the prologue; the alloc and free vtable slots from
    the same code; the anchor's lea must lie inside the builder; the type name from the lea right
    after it;
  - `CanConvert`'s list test (`kCodeCanConvertList`) must use the same list and count; its design ->
    type offset must equal production_data's (`EquipmentTypeOffset`) and the cost function's;
  - parent from the post-load, read twice; depth from its store (`kCodePostLoadDepth`); the
    post-load must call the builder;
  - `IsNaval` by its mask (four sibling tests share all code before it); its archetype offset read
    twice and checked against production_data's.
- **Fail-safe:** SEH around the loader's part of each hook. On a fault: logged once, the feature
  switched off (vanilla behaviour: the loader's pairs refused, costs unchanged), deactivated on
  the main thread. Self-check on game entry: every recorded list still holds the loader's entries,
  and each is an earlier generation of its type; otherwise off.
- **Threads:** no graphics. The first `CanConvert` with the loader's pairs and the first cost call
  log their thread; static analysis says both run on the main thread (production daily, UI) and on
  AI planning threads. They read only type data fixed after load, the loader's table (written only
  during the database load, under an SRW lock) and atomics.
- **Saves:** nothing is saved by the loader; sources are rebuilt from the stockpile. Expected: a
  save loaded without the loader converts only what the game allows (to check in game).
- **1.19.3:** unchecked (no 1.19.3 copy here); a false match would fail a cross-check and the
  feature would stay off.
- `tools/check_signatures.py` and `tools/check_code_shapes.py`: all ok on the 1.19.4.2 copy
  (SHA-256 `bccc6290…`, same as the game folder's). Smoke test: the signature total grew by 6 here (J5 and the rebases: J7).

### To verify in game (1.19.4.2, single player, Germany 1936, decisions "HOI4 Loader: Equipment Conversion")

1. `loader.log` at startup: "Equipment conversion: list +0x4f0 ...", `equipment_conversion`
   active; on game entry "N lists built, M types extended, K pairs added (L naval)" and
   "self-check passed".
2. "Conversion: prepare", then **decommission** Infantry Equipment 0 and I (production view, the
   variant's "Decommission": the stockpile walk uses the country's own designs only when they are
   decommissioned, J5). An Infantry Equipment II line with Convert from Stockpile: the tooltip lists
   Infantry Equipment I (the game's cost) and Infantry Equipment 0 (75% of the game's cost); the
   line consumes both and produces Infantry Equipment II.
3. Tanks: a Panzer II chassis design converts Panzer I designs.
4. The rules mod: factor 50% shows 50% for two generations back; "blocked" removes the extra
   sources; naval allowed lets an older hull's ships refit into a newer hull, blocked refuses it.
5. Save, load: the same. Load that save **without** the loader: no error, the extra sources are
   gone, the line goes on (converting what the game allows, or producing).
6. `loader.log` thread lines; no "fault" line.

## J4 investigation: choosing which sources a line converts (the user's request)

Vanilla converts **every** stockpiled design that `CanConvert` accepts. A small airframe line
(say a fighter design) therefore also eats CAS and naval bomber designs of the same airframe: they
are designs of the same type, so not even a generation question. The user asked for a button to
enable or disable conversion per kind of source.

Findings so far:
- The line entry (`production_military_line_entry`, countryproductionlineview.gui ~line 1720) has
  one `convert` button (`GFX_production_line_convert`), the line's +0xec toggle. The sources are
  shown only in its tooltip ("Order of conversion"); there is no list UI to put checkboxes in.
- The per-line rebuild 0x1419c2c30(line, tag) is the place to filter: it knows the line, and after
  the original the loader can drop sources (line +0x70 / +0x7c) it should not use. The cost then
  follows (the line uses its first source).
- Saved state: the loader may not add fields to a line. Choices are country flags (saved with the
  game, harmless without the loader) or per-session state.
- A button needs a .gui change: the virtual file patch `register_file_patch` from Part I4 (PR #3),
  not on `main` yet.
- Clicks are UI on one machine: single player first, as railway badges and the building cross.

Options to decide:
- **A, one button, a mode per line:** next to `convert`, cycling "all sources" / "same role only"
  (the source design's role equals the line's: fighter only from fighters) / maybe "same type
  only" (no generation conversion). Small UI; the role field of a design is still to be found.
- **B, a list per line:** a popup listing the stockpiled sources with a checkbox each. Full
  control; a new window and a dynamic list, much more UI work.

**Decided (2026-11-11): A.**

### J5: the role mode (built)

Findings:
- **Role:** a design's unit-type bits at design +0x408 (`FUN_140c29730` builds them from the type
  and its modules: module +0x78 `add_equipment_type` bits, +0x88 removed bits, the `type_override`
  slot when set). `ConversionCost` tests the same field against the naval mask; that instruction
  gives the offset (`kCodeConvCostChassis`).
- **The line UI item** `CProductionLineMilitaryItem` (constructor 0x141dd3be0): `convert` is
  item +0x3880, its observer glue item +0x27e0 calls 0x141de8e30, which posts the toggle command
  (0x1411d16c0) for the line at item +0x3878 (toggle byte line +0xec).
- **The convert tooltip** 0x1419c2fd0(line, ?, std::string* out) writes into `out` with the game's
  `std::string::append` (0x14012b330).
- **Rebuild:** 0x1419c2c30(line, const int* tag) is reached from the line's vtable (its update
  0x1419c4750 and another slot 0x1419c4f90); not checked how often it runs.

Design (A without a new GUI element, so no file patch is needed on `main`):
- **Shift+click on `convert`** (single player; GetAsyncKeyState at the click): toggles "same role
  only" for (player country, the line's equipment type) at the next safe point, instead of
  vanilla's toggle. Stored as the global flag `hoi4_loader_conversion_role_<TAG>_<type>`; the rule
  reading rebuilds the table from these flags. In multiplayer Shift+click is swallowed and logged.
- **Filter:** the rebuild hook sets a thread-local context (target design, its role) when the
  line's type is in the mode; `CanConvert` then refuses a source whose role differs. Nothing is
  freed or edited in the line: the engine just builds fewer sources.
- **Tooltip:** the mode line is appended (localisation keys `HOI4_LOADER_CONVERSION_MODE_ALL` /
  `_ROLE`, else English).
- **Resolution:** 3 SIG + 1 ANCHOR (signatures now 56). The rebuild's target, type, parent and
  count offsets must match the list and `CanConvert`; one of its calls must reach `CanConvert`;
  the tooltip reads the same target offset and contains the header anchor; the click reads the
  item's line twice. Without them the role mode stays off and the rest works.
- A dedicated button (option A as first described) can follow once the file patch from Part I4
  is on `main`.

**The stockpile walk's own rule** (0x1419bd150, after `CanConvert` says yes): a design whose byte
+0x424 is 0 is skipped if its owner (+0x1c) is the country, or a friendly country (0x140c085f0).
So **the country's own designs convert only when decommissioned** (the production view's
"Decommission", `PRODUCTION_VARIANT_OBSOLETE_NO`: "marking it as outdated equipment"), foreign
ones when captured from a non-friendly country. +0x424 is read as "decommissioned" from that, not
checked in game yet.

**Left-out list (2026-11-11, the user's request):** HoI4 text has no strikethrough, so in "same
role only" mode the convert tooltip gets a greyed section "Not converted (another role):" with
one line per design the mode left out.
- `CanConvert`, refusing a source for role during a rebuild, records it (at most 48, no
  duplicates) if the stockpile walk would have used it (its rule above, `kCodeStockpileSkip`:
  the byte, owner and friendly test read from that code). After the rebuild the list is stored
  per line with its target design.
- The tooltip names them with the game's `DesignName(design, std::string*)` 0x140c30510, the
  function the "Order of conversion" entry uses (`kCodeConvVariantName`, the same call before and
  after `kAnchorConvertOrderEntry`'s lea), freed with the engine's delete (needs the scope block
  pieces). Colours via the rules mod's `HOI4_LOADER_CONVERSION_LEFT_OUT` / `_ENTRY` ($VARIANT$,
  formatted by `Localize`); without them plain text.
- Signatures 57 (+1 ANCHOR).

To verify in game:
1. A fighter line on a small airframe, with **decommissioned** fighter and CAS designs of that
   airframe in the stockpile and Convert from Stockpile on: the tooltip lists both and ends with
   "Sources: designs of every role".
2. Shift+click convert: `loader.log` "... lines of GER: same role only"; the tooltip line
   changes; after the line's next update (or toggling convert off and on) only the fighters are
   listed, and the CAS designs show greyed under "Not converted (another role)". A CAS line of the
   same airframe lists only the CAS.
3. Save and load: the mode stays (the flag). Shift+click again: every role, no greyed section.

### In-game results (2026-11-11, 1.19.4.2, Germany 1936, single player)

- **Decommissioning is required, as J5 read it:** with Hs 123 and Ju 87 still in commission, a
  Ju 87 G 'Kanonenvogel' line said "no equipment in stock that we could use". The user had not
  decommissioned them; the CAS chain (Hs 123, two generations back) is still to be retried.
- **Bf 109 D line** (Basic Small Airframe, fighter), Convert from Stockpile, with decommissioned
  stock: "Order of conversion" listed 280 He 51, 72 Do 22 and 1 Ju 87, then "Sources: designs of
  every role".
- **Shift+click:** the tooltip at once showed "Sources: designs of the same role only", only 280
  He 51 in the order of conversion, and greyed under "Not converted (another role)": Do 22, Ju 87.
  So the line's sources were rebuilt right after the toggle (the rebuild is not only daily).
- Not yet checked: the factor on a source two or more generations back (Infantry Equipment 0, or
  Hs 123 into the Kanonenvogel, which also tells whether the duplicated CAS airframes chain to
  each other), the naval rule, save/load (mode flag) and loading without the loader.

## J6: opt-in tools (after the PR #4 review, 2026-11-11)

**The review (Builder-HD, PR #4 closed):** earlier-generation conversion and the cost factor change
the balance for every country, AI included, as soon as the loader is installed, even for players
who installed it for an unrelated mod. That is a gameplay feature and belongs in a mod; the loader
gives mods tools that script cannot provide and does nothing until a mod uses them. Also a bug:
`ResolveRoleMode` treated every `E8` byte in the rebuild's first 0x100 bytes as a call and read
0x100 bytes at the target without a range check, so on another build a wildcard byte could send it
outside the image and crash the game at startup.

**What script cannot do** (why the loader is still needed): generation pairs for every equipment
of every mod (vanilla: a `can_convert_from` entry per type, and none for other mods' equipment);
a cost per generation (the `NProduction` conversion defines are global); a line's sources and the
convert tooltip (no script access).

**Changes:**
- **Opt-in flags.** `hoi4_loader_conversion_generations` and `hoi4_loader_conversion_role_mode`
  switch the two tools on; the factor, `..._existing_loader_cost` and `..._naval` only count with
  generations on. The old `hoi4_loader_conversion_off` is gone (its meaning is now the default).
- **No list change without the opt-in.** At load `BuildConvertFromList`'s hook only plans (read
  only: the type's earlier generations its list lacks). `Sync` (game entry, and `OnMainThreadFrame`
  every 30 frames in a game, so an `on_startup` flag counts before the first day) appends the
  planned pairs when the flag is set and truncates each list back to where the loader's entries
  start when it is gone (J7 replaced appending at runtime with entries reserved at load and a
  count change). Safe points only: no tick, no conversion test running. After appending, the self-check runs;
  on a failure the pairs are removed again and the feature switches off.
- **Pass-through without the flags.** `CanConvert` refuses a loader pair while the flag is gone but
  the entries are not removed yet; the cost hook scales nothing; the rebuild hook marks nothing;
  Shift+click is the game's click; the tooltip is the game's.
- **All or none at init:** the hooks are queued from one list; on a failure the ones queued so far
  are removed before anything is applied (`HookUnqueue` since J7).
- **E8 fix:** `InText` checks every range against `.text` (`ImageSection`); `CallsTarget` returns
  false outside it, and the rebuild's E8 scan only follows targets inside it.
- **The mod:** the rules-only mod became the example opt-in mod (it sets the opt-in flags from
  game rules, plus a new rule "Same Role Only (Shift+Click)"); since moved to its own repository
  (below). The test mod got "Conversion: opt in (as a mod would)" / "opt out".
- **Console opt-in** (the user's question): the game has no console command that sets a flag or
  runs an effect (only the script effects `set_global_flag` / `clr_global_flag` exist in the exe),
  but its `event` command fires any event. The example mod's rule-to-flag logic moved into the
  scripted effect `hoi4_loader_conversion_apply_rules` (it clears first, then sets per the rules),
  used by `on_startup` and by the hidden event `hoi4_loader_equipment_conversion.1`; `.2` runs
  `hoi4_loader_conversion_clear_flags`. So a save started without the mod opts in with one console
  line, and stays opted in (the flags are saved).

**First in-game test (2026-11-11, 1.19.4.2):**
- Without opt-in: three new games, each "230 types have earlier generations to add (471 pairs, 91
  naval), used only while a mod sets hoi4_loader_conversion_generations"; no list changed.
- "Conversion: opt in": at once "flags: earlier generations ON ... role mode ON", "471 pairs added
  to 230 types' lists", "self-check passed"; the first `CanConvert` with the pairs on the main thread.
- **The example mod did not opt in at game start** (two bugs, from `error.log`, fixed):
  - `on_startup` effects have no scope, and a scripted effect needs one ("hoi4_loader_conversion_apply_rules:
    Invalid Scope ... provided: None"); the call now runs inside `every_country = { limit = { is_ai = no } }`,
    as the test mod does it.
  - A rule-level `desc` is not accepted ("Unexpected token: desc", although vanilla's format
    comment lists it); removed, the option descriptions stay. `main`'s railway rules mod has the
    same five errors.
- **Rebase on `main`** (#2 railways, #5 time control): union merges; signatures 84 + 11 = 95. The
  test mod's create_army category on `main` had lost its `visible` block and brace in the railway
  merge (the railway category ended up inside it); restored.
- **The mod moved out of the loader** (the user, 2026-11-11, as with the railway rules mod): the
  opt-in mod is now its own repository, "HoI4Mod Loader: Equipment Conversion"
  ([ni1saux/HoI4Mod-Loader-Equipment-Conversion](https://github.com/ni1saux/HoI4Mod-Loader-Equipment-Conversion);
  launcher file `hoi4_loader_equipment_conversion.mod`). The loader
  keeps only the tools and the test mod's opt-in decisions; the mod's tooltip localisation keys
  fall back to the loader's English text without it.

**To verify in game:**
1. Loader and test mod, no conversion mod, no opt-in: Infantry Equipment II with decommissioned
   0 and I lists only Infantry Equipment I (the base game); Shift+click on convert toggles convert
   as usual; no mode line. `loader.log`: "N types have earlier generations to add ..., used only
   while a mod sets hoi4_loader_conversion_generations", no "ON" line.
2. "Conversion: opt in": within a second `loader.log` says "earlier generations ON: ... pairs
   added" and "self-check passed"; Infantry Equipment 0 is listed (75%); Shift+click and the tooltip
   work as in J5.
3. "Conversion: opt out": "earlier generations OFF"; back to step 1.
4. A new game with the example mod and its default rules: the flags are set at `on_startup` and
   step 2 holds without the decision.
5. A save started without the mod, then loaded with it: nothing changes until the console's
   `event hoi4_loader_equipment_conversion.1`; then step 2 holds (`game.log`: "opted in from the
   game rules"). `event hoi4_loader_equipment_conversion.2`: step 3.

## J7: PR #7 review (2026-11-11)

**The review (Builder-HD):** opt-in answers #4; one blocker and smaller points.

- **Blocker, multiplayer:** `Frame()` read the flags every 30 frames and `Sync()` then changed the
  lists. Frame rates differ between machines, so a flag a mod sets or clears mid-game would change
  `CanConvert`, the cost and the lists at a different tick on each machine (out of sync). **Fixed:**
  in multiplayer the flags are read at game entry only (new game after `on_startup`, loaded save,
  hot join: the same point everywhere); a flag set mid-game counts from the next load (logged once,
  documented in MODDING). Single player keeps the 30-frame read, so a decision or the console still
  counts within a second. "Single player" is the session as classified at game entry
  (`SessionAllowsLocalWrites`).
- **Growing the list freed the old buffer** at runtime, safe only because of the safe-point rule.
  **Fixed:** at load, right after the game built a type's list (no conversion test runs yet), the
  loader appends that type's earlier generations and sets the count back at once
  (`ConvertListSetCount`): the entries sit in the buffer beyond the count, invisible to the game. At
  runtime only the count changes (`first + n` while opted in, `first` otherwise); nothing is
  allocated or freed after load. Before raising the count, `StillReserved` checks that the game's
  count is unchanged and the entries are still there (otherwise that list is skipped and logged).
- **Shift+click in multiplayer** swallowed the click. **Fixed:** it falls through to the game's
  convert toggle.
- **Hook removal:** `HookUnqueue` (from #3) instead of `MH_RemoveHook` in the plugin.
- **NOTES:** J2 and J3 corrected, J6's mod path and a local path removed.
- **Rebase on `main`** (#3, #6, #8, #9): the two branch commits squashed into one, then rebased;
  add-only conflicts resolved as unions. The test mod's categories fix is now `main`'s (#9).
  Signatures 98 + 11 = 109.

**In-game checks** (still to run, from the review):
1. Opting out removes the pairs ("earlier generations OFF"; the tooltip back to the base game).
2. The factor on a source two or more generations back (Infantry Equipment 0 into II at 75%).
3. The naval flag: without it no hull refits into a newer hull; check whether the designer or
   stockpile still marks a hull as convertible (the design-flag helpers read the list; cosmetic).
4. A new game with the separate mod: the flags at game entry, no `desc` or scope errors.
5. A save made while opted in: loaded with the loader (still opted in), and without it (base game,
   no errors).
6. Multiplayer: a flag set mid-game changes nothing until the next load; no out of sync.

**Results (2026-11-11, the user, 1.19.4.2, single player; the build installed before the J7
changes, i.e. runtime append rather than reserved entries):** 2 (factor two or more generations
back), 4 (new game with the separate mod) and 5 (save made while opted in, loaded with and without
the loader) passed. Multiplayer (6) is not tested for now. Still open: 1 (opt-out), 3 (naval), and a
run of the J7 build itself (the list is now reserved at load).

**Results on the J7 build (2026-11-11, the user, 1.19.4.2, single player):** opt in, opt out and opt
in again work (1; the reserved entries shown, hidden and shown again by the count alone); the naval
flag works (3; whether a hull is still marked as convertible in the designer or stockpile was not
reported). Only multiplayer (6) remains untested.


# Part K: game speed and date display (`time_control`)

Branch `feature/time-control` (from main). Static analysis of vanilla 1.19.4.2 (v1.19.4.2.2da5)
in Ghidra; addresses are for orientation only. **1.19.3 is unchecked.** The loader finds
everything through `src/signatures.h` (seven SIGs, eight CODE shapes) and RTTI, with the
cross-checks below; `tools/check_signatures.py` and `tools/check_code_shapes.py` pass on 1.19.4.2.

## K1 findings

### K1.1 Game speed

- **Storage:** `CGameState +0x4bc`, an int 0..4 (the UI's speeds 1..5).
- **Only writer:** `CGameState::SetGameSpeed(int)` (0x140203f10). It clamps to 0..4, stores the
  value, asserts `ThreadIsMainThread()`, and queues a UI notification. Its three callers are the
  `Execute` of the synced speed commands:
  - `CSetGameSpeedCommand` (0x140f85bc0, speed at `cmd+0x28`);
  - `CIncreaseGameSpeedCommand` (0x140f859a0, speed + 1);
  - `CDecreaseGameSpeedCommand` (0x140f85460, speed − 1).
- **Requests:** `RequestGameSpeed(idler, speed0, bool fromPlayer)` (0x140e4c490):
  1. refuses for observers / game over (`FUN_140bbb0f0(idler+0x6b8)`);
  2. refuses for multiplayer non-hosts;
  3. stores the player's preference (0x14021a230);
  4. posts a `CSetGameSpeedCommand`.

  Its callers:
  - the top bar's speed steps (0x14192c6f0);
  - the console `gamespeed <0-5>` (0x140274800; 0 = pause);
  - `pause_in_hours` (0x140286900);
  - game start (0x140e47560, the remembered speed).

  The +/- keys and buttons post the increase / decrease commands.
- **Multiplayer:** commands are synced, and `CanExecute` says "only the host may change the game
  speed". So a lock that script decides would hold on every machine. The feature is still single
  player only (pause is local, below).

### K1.2 Pause

- **Where it lives:** in the in-game idler, not in the game state: `CInGameIdler +0x6c1`
  (`IsPaused`, vtable slot 94, 0x140e46300).
- **`TogglePause(int mode)`** (slot 72, 0x140e4e0b0):
  - single player: flips the byte (and +0x6c2 = "paused by the player" when mode == 1);
  - multiplayer: posts `CPauseGame`, whose `Execute` calls slot 83 with the player's name.
- **Callers by mode** (virtual calls `[rax+0x240]` found by byte scan):
  - mode 1: the top bar's pause button and its Space shortcut (0x14192efc0), the console, the
    idler's own input handling (0x140e3cb90, 0x1402b7eb0), one UI (0x14156e9c0);
  - mode 0: `CAutomaticPause` (0x14199e050, the event popups' "pause on event") and 0x1401e5660.
- **The Esc menu** pauses through another slot (95, 0x140e4e440, called by 0x140bbc540 when the
  menu opens). The loader does not hook it.
- Other direct writers of +0x6c1: game start, slots 7, 79 and 107. Engine pauses, left alone.

### K1.3 Top bar date

- `interface/topbar.gui`: `time_control_window` holds `pause_button_date(_paused)`,
  `button_speeddown/up`, `button_speedstep1..5` and the `instantTextBoxType` **`DateText`**.
- **`CTopBar` setup** (0x14192c720) keeps the widgets:
  - `+0x80` `DateText`;
  - `+0x68` the idler;
  - `+0xb850..` the five speed steps;
  - listener members for the buttons.
- **`CTopBar::UpdateDate`** (0x14192f460) does
  `SetText(DateText, FormatDate(&gamestate->date))`. Callers: the top bar's game state listener
  (vtable 0x142a8ac90 slot 6) on a date change, and the setup.
- **`FormatDate`** (0x14057a230): `CGameDate { vtable, int hours @+8 }` at `CGameState +0x460`
  (so hours at +0x468, the loader's `kSigGameDate` field).
  - Format: `" %d:00, %d %s, %d"`, with hour = `(h − 43800000) % 24 + 1` and
    year = `(h − 43800000) / 8760`. 43800000 = 5000 × 8760, so the count is hours since year 0,
    365-day years.
  - The loader reads the base from the code.
- **Widget hide/show idiom** (the pause button refresh 0x1419301d0):
  - hide: `w->vtable[0x80/8]()`, then `w[+0x75] |= 0x10`;
  - show: `w[+0x75] &= ~0x10`, then `w->vtable[0x78/8]()`.
- **The whole time panel:** the pause button refresh starts with
  `root->FindWindow(&{"time_control_window", 19}, true)`: root window `CTopBar +0x78`, find slot
  55 (vtable +0x1b8). A window's widget part is at window +0x30. The setup hides the music
  player's window with the same idiom on that part (0x14192d487: `Hide` at +0x80,
  `or byte [win+0xa5],0x10`, i.e. +0x30 + 0x75). `hide_time_controls` hides `time_control_window`
  this way: date, pause buttons, −/+ and the speed steps; the top bar background keeps its empty
  frame.
- `CInGameClock` (0x141842bf0) is the optional real-world clock (`localtime`, "%R"), not the game
  date. Left alone.

## K2 design (agreed with the user, 2026-11-11)

**Script commands** (MODDING.md "Game speed and the date display"):

```
force_game_speed = { speed = 1-5 days = <n> hours = <n> until = "y.m.d[.h]" lock_pause = yes }
release_game_speed = yes
hide_date_display = yes/no
has_forced_game_speed = yes/no
```

**Engine hooks, no `.gui` patch.** A `.gui` change cannot be switched at runtime from script.

| Hook | What it does |
|---|---|
| `SetGameSpeed` | while locked, any value becomes the locked speed: one choke point for buttons, keys, console and commands |
| `TogglePause` | while locked with `lock_pause`, a mode-1 call that would pause returns; unpausing, mode 0 (automatic pauses) and the Esc menu pass |
| `UpdateDate` | after the original, hides or shows `DateText` with the idiom above |
| `CTopBar` destructor | (RTTI slot 0, `kCodeScalarDeletingDtor`) forgets the top bar |

The loader's own actions run in `OnMainThreadFrame`:
- the speed request (the console's `RequestGameSpeed`);
- the unpause (`TogglePause(1)`);
- the date refresh (re-run `UpdateDate` on the live top bar, so a change shows while paused);
- the expiry check against the game date.

**Pause and timing:**
- A lock started while paused unpauses (default 1). A save loaded with a lock stays paused.
- At the end the speed from before comes back (default 2).
- Automatic pauses pass (default 3).

**Saves** (default 4): global flags `hoi4_loader_time_lock` and `hoi4_loader_date_hidden`, which
do nothing without the loader.
- The lock flag's value = speed + 10 × previous speed + 100 × lock_pause.
- Its engine day countdown = ⌈remaining hours / 24⌉ + 1. After loading, the end is
  now + max(1, days − 1) days, so it is rounded to whole days.

**Single player only** (default 5): the effects check `SessionAllowsLocalWrites` taken at game
entry. A save's flags are ignored in multiplayer. `on_startup` fires inside the original
game-entered function, before that check, so the effects do nothing there (documented: use an
event an hour later).

**Cross-checks** (`engine_time.cpp`, the same in `check_code_shapes.py`):
- **The idler global:** the same in four loads (both console sites), and its object must have the
  `CInGameIdler` RTTI vtable at use.
- **TogglePause's slot:** the same in the console's two sites and the top bar's pause click.
  `TogglePause` and `RequestGameSpeed` read the same observer-check member (+0x6b8).
- **The speed field:** the same in `SetGameSpeed` and the increase command's tail. That tail
  reads the loader's gamestate global and jumps to `SetGameSpeed`.
- **The speed count:** the console's bound (5) = `SetGameSpeed`'s clamp + 1.
- **The date:** the date field + `FormatDate`'s hours member = `kSigGameDate`'s field (0x468).
  The base is a multiple of 8760.
- **The widget idiom:** hide and show agree on the flags byte and the bit (mask = ~bit).

**Thread evidence:** each hook logs once on which thread it runs
(`time_control: SetGameSpeed runs on thread ...`, also `TogglePause`, `CTopBar::UpdateDate`, and
the script effects). `SetGameSpeed` asserts the main thread itself. The widget calls happen only
inside `UpdateDate` (after the game's own `SetText`) or from the frame callback.

## K3 in-game test (to do, single player, 1.19.4.2)

Test mod decisions in the category "hoi4_loader test", guarded by
`hoi4_loader_feature_time_control`:

1. **Log.** `loader.log` has:
   - "Time control: 5 speeds, speed +0x4bc, ... TogglePause slot 72, IsPaused slot 94";
   - the top bar line (DateText +0x80, hide slot 16 / show slot 15, date +0x468, base 43800000);
   - "Feature time_control (engine tier): active".
2. **Lock for 2 days at speed 1.**
   - Speed 1 at once; the speed buttons and +/- don't change it ("speed N refused" logged once).
   - Space and the pause button don't pause ("the player's pause refused" logged once).
   - Unpausing after an event popup's automatic pause works.
   - After 2 in-game days the speed from before comes back ("ended (its time is up)").
3. **Lock until a date**, set a few days ahead with the decision's date. It ends at that date
   and hour; compare with the top bar.
4. **Lock with `lock_pause = no`.** Pausing works; the speed stays.
5. **Taken while paused.** The game unpauses and runs at the locked speed.
6. **Release.** Speed from before, pausing works.
7. **Hide the date.**
   - The date text disappears, at once also while paused.
   - It stays hidden as the hours pass.
   - "Show" brings it back.
8. **Save and load** with a lock and a hidden date.
   - Both come back; the game stays paused until unpaused.
   - "restored from the save" in the log.
9. **Save without the loader.** The same save, game started without `version.dll`: it loads, runs
   at normal speeds, the date shows.
10. **Thread evidence.** The four "runs on thread" lines all say "the main thread".

### K3 results (2026-11-11, first run, new 1936 game as single player)

- **Passed:**
  - **Step 1.** Both resolver lines are as expected (5 speeds, speed +0x4bc, slots 72 / 94, paused
    +0x6c1; DateText +0x80, hide 16 / show 15, flags +0x75 bit 0x10, date +0x468, base 43800000).
    The feature is active, all four commands registered, and the guard says yes.
  - **Step 4.** `speed = 3 hours = 36 lock_pause = no` (taken at 1936.1.2.4):
    - locked until 1936.1.3.16;
    - "speed 2 refused" when the player tried to slow down;
    - ended at that hour ("its time is up"), back to the previous speed 4.
  - **Step 7, partly.** The date text is hidden and shown again at once. The black slot, the
    pause / −/+ buttons and the speed steps stay (screenshot from the user).
  - **Step 10.** UpdateDate, TogglePause, SetGameSpeed and the script effects all run on the
    main thread (thread 20656, the frame hook's).
- **Not run yet:** steps 2, 3, 5, 6, 8 and 9 (pause blocking, until a date, force while paused,
  release, save/load, save without the loader).
- **User request after the test:** cover the time panel too. Added `hide_time_controls`
  (2026-11-11, K1.3 "The whole time panel"; one more SIG, one more CODE shape; global flag
  `hoi4_loader_time_controls_hidden`). To test:
  - "Time: hide the time panel": the whole panel goes, at once, also while paused, and stays
    hidden as the hours pass;
  - "show" brings it back;
  - save/load keeps it;
  - whether Space and numpad +/− still act while it is hidden.

  A cover graphic over the empty frame would need the `.gui` patch API of PR #3 (later).

### K3 results (2026-11-11, second run, with `hide_time_controls`)

- **`hide_time_controls`:** the whole panel hides and shows at once (user: OK).
- **Step 2, passed.** `speed = 5` until released, pausing blocked (taken at 1936.1.1.13, speed
  was 1):
  - the speed buttons and numpad +/− were refused ("speed 4 refused");
  - pausing was refused ("the player's pause refused").
- **Step 8, passed for the lock.**
  - The save loaded with "restored from the save: speed locked at 5".
  - After loading, the speed change and the pause were refused again.
  - The panel was shown when saved. Save/load with it hidden: user OK.
- **Thread evidence again:** everything on the main thread (thread 24192).
- **Still open:**
  - step 3 (until a date);
  - step 5 (force while paused);
  - step 6 (release; the trigger `has_forced_game_speed`);
  - step 9 (the save without the loader);
  - whether Space / numpad +/− act while the panel is hidden *without* a lock.

## K4 after the #5 review (2026-11-12, fixed on main)

- **Lock that never ends without the game date.** `ResolveDate` accepted the top bar's date format
  when `kSigGameDate` had not resolved (`GameDateOffset() == 0`). `GameDateHours()` then always
  returned 0, so a timed lock (`days`, `hours`, `until`) never ended and the player stayed at that
  speed with pause blocked, also after loading. Now the game date is required: without it the
  calendar is off and `TimeControlInit` fails (time_control off, logged).
- **Stale single-player decision.** `g_sessionOk` was set in `OnEntered` and never reset, but
  `on_startup` runs inside the game's own entry, before the callbacks. After a single-player game,
  `force_game_speed` / `hide_date_display` in the next game's `on_startup` (e.g. hosting a
  multiplayer game in the same session) passed with the old `true` and wrote global flags on one
  machine only. Now lifecycle has `OnGameEntering` (before the game's entry; it also forgets the
  previous session), and time_control sets `g_sessionOk = false` there. `on_startup` effects do
  nothing, as MODDING already said.
- Not changed (smaller points of the review, for later): the lock stays set in the main menu until
  the next entry; the fault path doesn't restore the previous speed; speed 10 can't be saved;
  two mode-1 pause callers unexamined; `ResolvePanel`'s memcmp without SEH.

# Part L: air scenarios (`air_scenarios`)

Branch `feature/air-scenario-variants` (from `main`). Investigation only, nothing implemented.
Revised on 2026-11-13 after GloomyJZ named what is needed (L2): new scenarios per mission and equipment.
Feature request from GloomyJZ (Discord, 2026-11-11): air scenarios, the 3D animations on the map
for air missions (patrols, dogfights, bombing runs, CAS), can't be extended: their list is in
the exe. Addresses are from vanilla **1.19.4.2** and only for orientation.

## L1 findings

### L1.1 What a scenario is (game files)

- **A scenario is an entity** named `<scenario>_entity` (`gfx/entities/units_planes.asset`),
  e.g. `fighter_1_vs_fighter_1_entity`. It uses a pdxmesh `<scenario>_mesh`
  (`gfx/entities/planes.gfx`): "empty animated joints that we attach above meshes". The
  attachment nodes are the joints, e.g. `fighter_1`, `fighter_2`, `bomber_1`, `defender_1`.
- **Its states are the outcome:**
  - `default` (patrol, bombing, supplying);
  - `pass` / `success` / `fail` (fights).

  Their events fire the planes' own states, e.g. `a_fire`, `d_crash`.
- **Mods can already replace** a vanilla scenario's entity and mesh (same name), but not add one:
  the game loads exactly the 21 names below.

### L1.2 The exe

- **Name table** (`.data`, writable, `0x14312ae30`): 21 `char*`, index 0-20:
  - `fighter_1_patrol`, `fighter_3_patrol`, `scout_1_patrol`, `scout_3_patrol`;
  - `bomber_1_CAS`, `bomber_3_CAS`, `bomber_1_bombing`, `bomber_3_bombing`;
  - `bomber_1/3_carpetbombing`, `bomber_1/3_firebombing`;
  - `fighter_1_vs_bomber_1`, `fighter_1_vs_fighter_1`, `fighter_3_vs_fighter_3`;
  - `missile_1_bombing`, `fighter_1/3_kamikaze`, `fighter_1_vs_transport_1`;
  - `transport_1/3_supplying`.

  After it, the result names (`0x14312aed8`): `default`, `pass`, `success`, `fail`. Besides the
  template loader, only the console command `airc` reads the tables: name to index
  (`FUN_1412db3c0`, `0x15` = not found) and the help text.
- **Templates at startup.** The manager's constructor (`FUN_1412d0e50`, one caller) loops
  `i = 0 .. 0x15`:
  - `template = new(0x40)`, then `FUN_1412cfcc0(template, i)`;
  - the result goes to `manager+0x48 + 8*i`.
- **The template loader** (`FUN_1412cfcc0(template, index)`):
  - `template+0 = index`; looks up the entity `table[index] + "_entity"` through the entity
    database (`FUN_1422ff090()` → `FUN_142301290(db, name)`, a plain hash lookup that logs
    nothing) into `template+8`;
  - null logs "Failed to read airplane scenario entity: <name>" to error.log;
  - then a **hardcoded `switch (index)`** lists the attachment node names per side and role:
    attackers at `template+0x10` (count `+0x1c`), defenders at `+0x28` (count `+0x34`);
  - the node analysis logs "Airplane animation analyze - failed to find attachment node".
- **Playing a scenario:**
  - `FUN_1412d1e40(manager, ..., index, ...)` allocates the instance (0x88 bytes):
    `instance+0 = manager`, `instance+8 = manager+0x48[index]` (the template);
  - then `FUN_1412db6c0(instance, ...)` instantiates the template's entity
    ("Failed to instantiate scenario entity" if not) and attaches the planes to the template's
    nodes.
  - Two callers (`FUN_1412dc9a0`, `FUN_1412dcc20`). Which index a mission uses, and how many
    planes per side (the `NAirGfx` defines `AIRPLANES_1_..._ANIM` / `AIRPLANES_3_...`), is decided
    before that.
- **Graphics only.** Scenarios read the game state but never write it. A different animation on
  each machine changes nothing in the game.

### L1.3 Which scenario a mission plays, and the planes' equipment

- **The slot comes from the call site.** The game starts a scenario through
  `FUN_1412dc9a0(manager, index, ...)` from 24 call sites in the mission handlers
  (`0x1412cf5e5` ... `0x1412d82eb`) and once through `FUN_1412dcc20` (the console command,
  `0x1402a2d99`). Each site passes its own index, mostly a constant:
  - CAS: `bomber_1_CAS` (4);
  - scouting: `scout_1_patrol`;
  - V2: `missile_1_bombing`;
  - kamikaze: 16 / 17;
  - interception: `fighter_1_vs_bomber_1`;
  - dogfights: 13 / 14;
  - air supply: 19 / 20;
  - transport interception: 18.

  The `_3_` slots follow from the plane count. So "a scenario for CAS missions" means "a
  scenario for the slot `bomber_1_CAS` (or `bomber_3_CAS`)".
- **The equipment is known when the scenario starts.** `FUN_1412db6c0(instance, ..., attackers,
  defenders, ...)` gets one list per side. For each attachment node it takes an element of its
  side's list and passes it to `FUN_1412d1820` → `FUN_1412d8640` ("Failed to load entity of
  internal airplane scene, no equipment type"). That function picks the plane model by the
  `<tag>_<equipment>_entity` naming rule. So the elements are the planes' equipment. Still to
  confirm in code: whether an element is the equipment type or the design, and how to read its
  name (the loader already reads type names for equipment_conversion).
- **The mission handlers pick the planes with their own random numbers** (`param_1[1]`,
  graphics state, not the game's synced random). Nothing here writes game state.
- **No free-form data in entities:** `game_data` in vanilla `.asset` files only holds known keys
  (`hitmiss_effect`). A definition therefore needs its own file.
- **The mod list:** the launcher writes `Documents\Paradox Interactive\Hearts of Iron IV\
  dlc_load.json` (`"enabled_mods": ["mod/<name>.mod", ...]`, in load order). Each `.mod` file
  names the mod's folder (`path=`). That is what the game itself loads, so the loader can read
  the mods' definition files with plain file reads, without new engine signatures.

## L2 What is possible (after GloomyJZ's requirements, 2026-11-13)

GloomyJZ (who animates planes for a submod) needs:
1. **new air scenarios** (their own entity, mesh and animation);
2. **assigned to a mission type:** e.g. only for CAS missions;
3. **limited to equipment:** e.g. only for `CAS_gunship_unique_1`, so a gunship's orbiting
   animation never plays for ordinary CAS planes, and ordinary CAS planes don't use it.

All three are possible:
- **Mission type = the game's slot.** A new scenario names the slot it may play in, e.g.
  `bomber_1_CAS`. It needs that slot's attachment nodes, because the game decides the plane
  count and sides per slot (the template's node layout is hardcoded per index, L1.2).
- **Equipment:** the start of a scenario sees the attacking planes' equipment (L1.3), so the
  loader can choose a scenario whose equipment list matches.
- **New scenario:** the loader builds a template for the new entity with the game's own
  template loader (the slot's index, with the entity's name in the name table for that one call)
  and puts it into the scenario instance instead of the vanilla template.

Still not possible: new slots, i.e. scenarios for missions the game has no scenario for
(e.g. naval strike, port strike), or other plane counts than the slot's.

## L3 Proposal (revised; replaces the first variants-only idea)

**Feature `air_scenarios`** (engine tier, needs `lifecycle`; no script commands). It does nothing
until a mod defines scenarios.

**Definition** (in a mod, one or more files):
```
# common/hoi4_loader_air_scenarios/my_gunship.txt
gunship_orbit = {
    entity = gunship_orbit_entity          # the scenario's entity (the mod's gfx/entities/*.asset)
    slot = bomber_1_CAS                    # where it may play: the game's scenario (mission + plane count)
    equipment = { CAS_gunship_unique_1 }   # optional: only for these equipment types (or archetypes)
    weight = 10                            # optional: chance against other matching scenarios (default 1)
}
```

The entity is written like vanilla's (e.g. `bomber_1_CAS_entity` in `units_planes.asset`): a
pdxmesh with the slot's attachment nodes and the slot's states (`default` for CAS, patrol and
bombing; `pass` / `success` / `fail` for fights).

**Behaviour:**
- **At startup:** the loader reads `dlc_load.json` and the enabled mods' `.mod` files, then every
  `common/hoi4_loader_air_scenarios/*.txt` of each mod in load order. A file of the same name in a
  later mod replaces an earlier one, as the game does.
- **When the game builds its templates:** the loader builds one per definition with the game's
  own loader. Kept only if its entity loads and its node counts equal the slot's; otherwise it
  is skipped with a `loader.log` line naming the definition and the reason.
- **When a scenario starts** (slot X, attacking equipment E):
  - candidates are the definitions for slot X whose `equipment` includes every attacking plane's
    type (or its archetype), or that have no `equipment`;
  - with candidates, one is picked by `weight`; without any, vanilla plays.
- **Picking uses the loader's own random numbers.** It's graphics only, so in multiplayer
  different machines may pick different scenarios with no effect on the game.
- **Fail-safe:**
  - signatures and code shapes, cross-checked (the table count 21 from the console helper's
    bound; the loader's `lea` to the same table; the instance's template field at `+8` from the
    instance constructor);
  - SEH around both hooks; any fault logs once and returns to vanilla;
  - templates are kept for the session and never freed;
  - bad definition files are logged (file and line) and skipped.
- **Saves:** nothing is saved.

**Hooks:**
- the manager constructor (after it: build the templates);
- the scenario start `FUN_1412db6c0` (before it: swap `instance+8`).

**Testing:** the console command `airc <slot> <result> <province> <state> <state> <equipment>
<equipment> <tags>` plays a slot with chosen equipment, so a definition can be checked on demand.
The test mod gets a CAS definition limited to one equipment type, using a copy of vanilla's CAS
mesh with a different event timing.

**Effort:** about 3 days. **Risk:** low (graphics only; the game's own template loader; one field swapped).

## L4 Open

- **Decided** (L5): format B, with attacker/defender blocks. Was: approval of L3:
  - the name `air_scenarios`;
  - the folder `common/hoi4_loader_air_scenarios/`;
  - the keys `entity`, `slot`, `equipment`, `weight`;
  - **matching definitions replace vanilla**; vanilla plays only if none match. Alternative: vanilla
    takes part with weight 1.
- **Equipment matching:** "every attacking plane's type is listed" (archetype names allowed),
  or "at least one".
- **To confirm while implementing:** the element type of the equipment lists (L1.3); whether
  the manager is built once per session or per game; the thread of the scenario start.
- **Later, if wanted:** a script effect `play_air_scenario` to play a scenario (vanilla or a
  mod's) at a province from events or decisions (the console command's path).
- **Older builds:** unchecked, as for the other 1.19.4.2 features.

## L5 Agreed design and implementation (2026-11-13)

**Agreed with the owner** (after comparing a naming-rule format "A" with a definition file "B"
in two mock mods in `C:\test`): format **B**.
- Entries in `common/hoi4_loader_air_scenarios/*.txt` with `entity`, `slot`, optional `attacker`
  and `defender` blocks (`equipment` types or archetypes, `country` tags) and `weight`.
- A matching entry replaces vanilla. One matching plane per side is enough; every condition
  written must hold.
- An entry or file of the same name in a later mod replaces the earlier one.
- "Attacker" and "defender" are the animation's sides (`a_` / `d_` events): in an interception
  the fighter is the attacker and the bomber the defender, whoever started the raid.
- The `1` / `3` in a slot's name is the plane count, not a generation.

**Found while implementing:**
- **The country per side is the equipment's creator.** The plane model function reads it with
  `FUN_140c323c0(design)` (`&design->creator`, `+0x20`), and the console command `airc` takes
  "2 country tags for equipment creator". MODDING says so.
- **Each side's list holds designs.** design → type at `+0x3f0` (the same field as
  production_data's), type name `std::string` at `+0x18` (the same as equipment_conversion's),
  archetype from production_data's `+0x538`.
- **A missing joint** is not detectable from the template: the game logs "Airplane animation
  analyze - failed to find attachment node" and keeps the node without a path. That message,
  in the game's own error.log, is the report, as for a wrongly replaced vanilla scenario.
- **The name table is image-relative** (`lea rax,[image base]; mov rdx,[rax+r14*8+disp32]`). The
  loader swaps the slot's entry for its own build call only (the table is in `.data`) and
  restores it in a `__finally`.
- **1.19.5** (`v1.19.5.0.7c6c`, Steam update of 2026-11-12) has every pattern at the same
  addresses as 1.19.4.2.

**Implemented** (`src/engine_air.cpp`, `src/air_scenarios.cpp`, `src/plugin_air_scenarios.cpp`):
- **Signatures:** `kSigAirTemplates` (the manager's template loop: the allocator, the loader, the
  slot count) and `kSigAirSpawn` (the common spawn path: the instance constructor and the
  scenario start).
- **Code shapes,** each cross-checked against the next:
  - the loader's fields, entity database and name table;
  - the entity lookup;
  - the instance's template field (the same as the start's);
  - the start;
  - the plane model function among the start's calls, the creator getter and the design's type.
- **Hooks:**
  - the template loader: after the game's last template, the plugin builds its own once per
    session (re-recording the game's templates if the manager is rebuilt);
  - the scenario start: before it, the instance's template may be swapped. Only the game's own
    template for that slot is replaced.
  - SEH around both; a fault switches to the game's scenarios.
- **Definitions** are read when the templates are built: the game folder, then each mod from
  `dlc_load.json` (descriptor `path`, absolute or relative to the documents folder;
  `replace_path` supported; zip `archive` mods logged as unreadable), in file name order. The
  parser, mod list, matching and weighted pick have no engine access and a unit test
  (`tests/air_scenarios_test.cpp`, 32 checks, smoke test step 0a2).
- **An entry is skipped** (logged with file and line) on a syntax error or unknown key, a missing
  entity or slot, an unknown slot or entity, a `defender` on a slot without defenders, or a
  template whose node counts differ from the slot's.
- **Picking** uses the loader's own random numbers (graphics only).
- **Checks:**
  - `check_signatures.py`: 111/111 on 1.19.4.2 and on 1.19.5;
  - `check_code_shapes.py`: 62/62 on both;
  - build clean; unit tests and smoke test pass.
- **Test mod:** four entries from `C:\test` format B (gunship orbit, long chase, head-on
  weight 3, interception with a defender block), using vanilla meshes and animations.

## L6 In-game test (passed 2026-11-13: real dogfight and CAS)

Single player, test mod enabled, 1.19.5. Start any game and use the console:
1. **Load:** `loader.log` has:
   - `air_scenarios: 21 slots ...`;
   - at game start, "4 definition(s) from 1 file(s)";
   - one line per entry ("hlt_air_gunship_orbit: hlt_air_gunship_orbit_entity plays in
     bomber_1_CAS ...");
   - "4 new air scenario(s) ready".
   `error.log` has no "failed to find attachment node" for them.
2. **CAS:** `airc bomber_1_CAS default 11471 126 29 small_plane_cas_airframe_1
   small_plane_cas_airframe_1 GER FRA`: the plane circles and fires in bursts (instead of
   vanilla's dive). With `small_plane_cas_airframe_2`: vanilla's dive.
3. **Dogfight weights:** `airc fighter_1_vs_fighter_1 pass 11471 126 29 fighter_equipment_1
   fighter_equipment_1 GER FRA`, several times: mostly head-on (both fire almost all the time),
   sometimes the long chase. With `ITA` as the first tag, only the long chase (head-on needs GER).
4. **Interception with a defender block:** `airc fighter_1_vs_bomber_1 success 6103 126 29
   fighter_equipment_0 strat_bomber_equipment_1 GER ENG`: the bomber fires back. With `GER GER`
   (the bomber's creator isn't ENG/USA): vanilla's interception.
5. **Normal play:** a few days of an air war with CAS or fighters; nothing breaks, and
   `loader.log` shows "plays for the first time" if a matching plane flies. With By Blood Alone
   designs, the test entries only match through archetypes (the long chase), because CAS designs
   are `small_plane_airframe` types.
6. **Without the loader** (`version.dll` renamed): vanilla scenarios, no new error.log lines from
   the test mod's air files beyond unused entities.

### L6 results (2026-11-13, 1.19.5, single player, Germany 1936 at war)

- **Step 1 passed:** 4 definitions read and built while the game loaded; no error.log lines.
- **`airc` doesn't work in the Steam build.** The console allows a command only if the command
  carries an "allowed in release" flag (`+0x88` bit 0) or a release-build check says no; `airc` has
  no flag, and the retail exe always reports a release build, `-debug` or not ("Command available
  only for developers."). Steps 2-4 were done in normal play instead.
- **Real dogfight:** "a scenario starts on thread 7032" (the main thread), then
  `hlt_air_long_chase plays for the first time (fighter_1_vs_fighter_1, 1 candidate(s))`: a mod
  scenario replaced vanilla's in a real air war. Head-on didn't match (not German
  `fighter_equipment_1`), as expected.
- **CAS, first try:** the owner saw a CAS loop, but `loader.log` showed no entry playing: the test
  entry matched only `small_plane_cas_airframe_1`. A second try with the archetype
  `small_plane_airframe` (a wrong guess) didn't match either. The new log line (once per slot, when
  a slot with entries starts a scenario no entry matches) named the planes:
  `small_plane_cas_airframe_0 (small_plane_cas_airframe, GER)`. Both CAS animations seen so far
  were vanilla's. The test entry now uses the archetype `small_plane_cas_airframe`.
- **CAS, third try: passed.** `hlt_air_gunship_orbit plays for the first time (bomber_1_CAS, 1
  candidate(s))`; the owner saw the CAS plane circle the battle and fire in bursts, as the entity
  says. With the long chase earlier, a mod scenario has now replaced vanilla's in two slots in
  real play.
- **Not seen in play:** head-on's weight (needs German `fighter_equipment_1` attackers; the owner's
  fighters are designer types) and the interception's defender block (needs British or American
  heavy bombers). Both rest on the matching and pick code the unit test covers.
# Part M: attention areas (`attention_area`, investigation)

Request (2026-11-12): mark a state, province or any collection of provinces with an outline whose
colour, width and effect (pulse, glow) a mod chooses, and move/zoom the camera so the marked area
is in view. Gameplay (what is marked, when) goes in a mod; the loader adds the mechanics.

## M1: what vanilla already has (1.19.4.2 documentation folder)

- **Scripted map modes** (`common/map_modes/*.txt`, documented in `common/map_modes/documentation.md`):
  two layers (`bottom`, `top`), each of `type = none | country | state | state_controller` or one of
  the hard-coded `game_map_mode_*` layers. A `color` trigger sets temp variables `red green blue
  alpha` (0..1), `thickness` (with `thickness = yes`) and `highlighted` (pulsing). `targets` limits
  the scopes. So vanilla can outline whole **states or countries**, never single provinces.
- **Camera:** `goto_state` / `goto_province` effects (centre on one place, fully zoomed in). No zoom
  control, no "fit these provinces".
- **Map mode switch from script:** none (`force_update_map_mode` only rebuilds a map mode). The
  console has `mapmode`.
- **No province scope** in script (`is_coastal` is a state trigger), so "the coastal provinces of
  CHI" cannot be written in vanilla at all.

Conclusion: province-level outlines, the zoom/fit camera and switching to the map mode need the
loader.

## M2: engine findings (1.19.4.2 `v1.19.4.2.2da5`, Ghidra 12.2; addresses for orientation only)

### Gradient borders (the renderer the outlines reuse)

- `CGradientBorderManager` (`FUN_140fbeef0` = rebuild dispatcher) owns **23 layers**
  (`manager+0x18`, one pointer per layer type 0..0x16). Layer types 0xf / 0x10 are the current
  scripted map mode's bottom / top: `FUN_140b01810(scriptedMapMode, layer, isTop)` →
  `FUN_140aff8e0(layerDef = mapMode + (isTop ? 0x78 : 8), layer)`.
- **Layer** (`CGradientBorderLayer`): borders `CPdxArray<border*>` at +0 (data, cap +8, count +0xc,
  allocator +0x10); `+0x18` province → owning border (one border per province **per layer**);
  `+0x48` dirty; `+0x58` dirty province list; `+0x78` non-null while a fill job runs
  (`FUN_141710c60` waits for it; every border setter calls it first).
- **Border** (0x88 bytes, `FUN_1416331e0(mem, layer)` constructs, `FUN_141633330` clears and
  frees its arrays, then `operator delete(0x88)`):
  | Field | Meaning | Setter |
  |---|---|---|
  | +0x18 / +0x24 | province ids / count | `FUN_141635120(border, id)` adds (no duplicates) |
  | +0x48 | dirty | set by every setter |
  | +0x4c (short) | outline mode: 0xf4 without thickness, -1 with | `FUN_141638f60` |
  | +0x50 (float) | thickness (1.0 default) | `FUN_1416391c0` |
  | +0x57 (bool) | highlighted = pulsing (set directly, then +0x48) | - |
  | +0x58 | packed colour | `FUN_141638df0(border, CColor*)` |
  | +0x68/+0x70/+0x78 | camera-distance callbacks (thickness mode) | `FUN_141639750(border, 1)` |
  - `FUN_141635df0(border)`: reset (provinces, colour, flags) without freeing.
  - Colour: `FUN_1422b4b70(c)` init, `FUN_1422b5450(c, r, g, b, a)` floats 0..1.
- **Scripted layer fill** `FUN_140b01900(layerDef, border, scope, provinceList)`: reset if the list
  changed; evaluate `color`; read temp variables `alpha red green blue` (`0x143128530/4d0/4f0/510`,
  clamped 0..1), set colour, `highlighted` → +0x57, then thickness mode (`0xf4`, or -1 + thickness
  + callbacks); then `FUN_141635120` per province. **A border takes any province list**, which is
  what province-level areas need.

### Which layers are drawn

- `FUN_140e85e10(map, mode, force, notify)` sets up a map mode: `FUN_140fb5fc0(manager, &{lo, hi})`
  picks **the two layers drawn** (`-1` = none). The default political mode (0) already uses two
  (`{5, 0}`). So an always-on overlay would need a third slot in the renderer: **not attempted**.
- Scripted map modes are modes `0x28 + index` (database `FUN_1403b6810()+0x28`); the current one is
  stored at `map+0x118` (`FUN_140e81890()` = `DAT_1433ead00`) and drawn from layers 0xf / 0x10.
- Switching: map mode dispatcher `DAT_1433e7818` (`FUN_140ab7ea0`),
  `FUN_140ab8110(dispatcher, mode, 0)`; full border rebuild + refresh `FUN_140ab80b0(dispatcher, x)`.

### Camera

- `goto_state` effect (`CGoToStateEffect` slot 13, `FUN_140371250`): only for the player's country
  (`gamestate+0x520/0x524`); `interface->vt[0x1b8/8](province id)` centres on the state's first
  province, then `FUN_1412f3390(interface->vt[0x138/8](), 0)` = set the target camera height
  (0 → clamped to the minimum, i.e. fully zoomed in). `interface` = `DAT_1433ddb10`
  (`FUN_1402ba210` sets it with `DAT_1433ddb08`).
- Camera object (from `interface->vt[0x138/8]()`): eye `+0x680` (x, height, z), look-at `+0x68c`;
  **targets** the camera moves to smoothly: eye `+0x698..0x6a0`, look-at `+0x6a4..0x6ac`; height
  limits `+0x6d0` (min, int) and `+0x6d4` (max, int; `debug_zoom` sets 0 / 1200);
  `FUN_1412f01b0` clamps to the map size (`DAT_1433e7700+0x40/+0x44`) and the height limits.
- `FUN_1412f15c0(camera, &pos{x,y,z})`: look at a position (sets both targets, keeps the tilt
  offset from `FUN_140210ed0()+0x260`). With `FUN_1412f3390` this gives "centre on (x, z) at height
  h", i.e. fit a bounding box.

### Script parser

- The effect clause reader (`CEffect` slot 3, `FUN_140587f40`) loops `key = value` pairs and calls
  slot 4 (item) per key, so a nested `area = { ... }` can be read by calling it again on a helper
  object. **Bare lists** (`{ 123 23 }`) and colour tuples were not traced; v1 uses repeated keys
  (`province = 123 province = 23`) and `red/green/blue/alpha` keys instead.

## M3: first design (superseded by M5: the owner asked for an always-on overlay)

- The loader's own scripted map mode `hoi4_loader_attention_areas` (defined by the mod: bottom
  `game_map_mode_country`, top `none`). When its top layer is rebuilt, the loader fills it: one
  border per attention area, with the area's provinces, colour, thickness, pulse.
- `focus_attention_area` switches the player to that map mode, then centres and zooms the camera
  on the area's bounding box.
- Still to find: province centre positions, the coastal flag, the map mode index by name, and the
  signatures for all of the above.

## M4: follow-up idea: a general-purpose "area selector" (owner's request, 2026-11-13)

The province filter `add_attention_area` uses (`area = { owner/controller/state/strategic_region/
coastal ... }`) is useful far beyond drawing outlines. Idea: break it out into its own feature, an
**area selector** other effects can iterate. Example from the owner: an event that builds coastal
forts in every coastal province SWE controls:

```
every_selected_province = {            # name to be decided
    area = { controller = SWE coastal = yes }
    add_building_construction = { type = coastal_bunker level = 1 instant_build = yes }  # needs a province target
}
```

Open points before doing it:
- HoI4 has no province scope, so the children need one: either a new province scope (largest
  piece of work; vanilla effects such as `add_building_construction` take `province = <id>`
  inside a state scope), or the selector runs its children in the **state** scope of each
  province with the province id in a temp variable (`hoi4_loader_province`), so vanilla
  `add_building_construction = { province = var:hoi4_loader_province ... }` style effects work
  if they accept variables (to check).
- Determinism: selection reads game state only (ownership, control, map flags), iterated in
  province id order, so it is multiplayer safe as an effect.
- Implementation: keep the selection code in `attention_area` separate from the drawing
  (`AreaSelect(const Args&, std::vector<int>* provinces)`), so the selector feature can reuse it.

## M5: implementation (2026-11-13, always-on overlay)

**Why injection.** Every map mode draws exactly two gradient border layers (manager `+0x64/+0x68`);
the frame update (`FUN_140fbf610`) fills all 23 layers but uploads only those two to the GPU
(`FUN_14170f5d0(ctx, layer, slot, rect, cutoff, thickness)`), and the political map already uses
both (`{5, 0}`: layer 0 is the country colour layer, `FUN_140fb82c0`). A third layer would need a
renderer and shader change. So the loader puts its own border objects into the layer drawn on top
(the second slot, else the first) and keeps them there:
- **Before the game rebuilds that layer** (RebuildAll / Rebuild hooks) they are taken out and freed
  the way the game frees borders (Clear, then `operator delete(p, 0x88)`); after it, new ones are
  added (`operator new(0x88)`, the border constructor, colour, cutoff, thickness, pulse, provinces).
  The game's rebuilds free every border of a layer when the count differs, so leaving ours inside
  would let the game free them under us.
- **When a map mode picks other layers** (SetActiveLayers hook) they move; the old layer is rebuilt
  by the game's own function so it gets its provinces back.
- A province belongs to one border per layer (`layer+0x18[id]`), so inside an area the area's
  border replaces the layer's own one, and the last added area wins on overlaps.
- The manager pointer is never read from a global: each hook records it (`this`). Our borders are
  only freed if they are still in that layer's list; otherwise they are forgotten.
- Game entry (`OnGameEntering`) forgets everything without touching it.

**Camera.** `focus_attention_area` (deferred to the next frame) calls the UI's own
centre-on-province (vtable slot from `goto_state`) for the area's most central province, reads
the camera's target look-at, and does the same for the province farthest from it vertically to
learn the direction of the map's y axis in camera z. Then `LookAt(x, height, z)` on the box centre
(offset from the first province) and `SetTargetHeight` (from `goto_state`'s tail), which clamps to
the camera's limits (`+0x6d0/+0x6d4`). Fit height = max(box width / 1.78, box height).

**Province data.** Province objects: gamestate +8 container, `Get(id)` = vtable slot 0 (as the
railway code); id at `+0xa4` (from `goto_state`); pixel rect: `province->+0xb8 ->+0x88` {x, y, w, h}
(the border fill); coastal: map data `[+0x268][id]->+0xd2 & 8` (the state coastal refresh);
controller (railways), state owner `+0xcc` (province buildings). Land provinces: those in a state.

**Native script API.** `Block` parameters are read by calling the game's effect clause reader
(`CEffect` slot 3) on a parse-only object of the block's sub-command (a clone of the template
effect with the generic item/validate slots), so keys, errors and file/line come from the game.
Repeated Int keys and Number values are core-only (tested in `native_script_test`, section 13).

**Out of the game (2026-11-13):** builds; `native_script_test` 233 checks pass; smoke test
passes; `check_signatures.py` on 1.19.4.2: all 124 match once, the 15 new ones included.

### M5 in-game test plan (not run yet)

Install the DLL and the "HoI4Mod Loader: Attention Areas" mod; start a game as any country.
1. `loader.log`: the three "Attention areas:" resolve lines, `Feature attention_area ... active`,
   the four commands registered; `attention_area: gradient border hooks run on thread ... (the
   main thread)` after the map shows.
2. **Mark China's Coast:** a cyan border around China's whole coast (one outline, not per
   province); the camera moves to it and zooms out to fit. Log: `marks N provinces`, the focus
   line with the calibration values. Check: the camera lands on China, not mirrored north/south
   (z sign), and the whole coast is in view.
3. Switch map modes (political, terrain, supply, a scripted one): the border stays; switch back.
   Wait a few days (refreshes): still there, no flicker.
4. **Mark Sweden's Coast:** pulsing orange, sharp edge. Compare `glow = yes` (cyan) and `glow = no`
   (orange): which is soft, which sharp? Does `width` change anything in both? (Note for
   kCutoffLayer / kCutoffSharp.)
5. **Mark Gotland and Part of Hainan:** red; camera at height 600 on the box between them.
6. **Clear All Marks:** every border gone, the political map's colours are back in those provinces
   at once (the layer rebuild).
7. Save, load: no marks (not saved), no crash; mark again works.
8. Main menu and back into another game: no crash, no stale borders.
9. Without the loader: decisions hidden, no crash; `error.log` has the unknown-effect lines only.

## M6: first in-game test (2026-11-13, 1.19.5.0, owner)

- **Works:** "Mark China's Coast" drew one cyan outline around China's whole coast, in the
  political map mode (the injection into the drawn layer works). `loader.log`: 31 provinces, box
  4630,1032 86x230; the camera centred on it (z sign +1, look-at 4671/1146).
- The "NOT the main thread" line at 06:43:44 was thread 24552, which *is* the main thread: the
  hook first ran while the game loaded, before the first frame, when `IsMainThread()` is still
  false. The line is now written only from the first hook call after the first frame.
- **Too close:** fit height 230 for a 230-pixel box cut the coast at the bottom. Fit factor now 1.6
  (`kFitFactor`): height = 1.6 x max(box height, box width / 1.78).
- **Scattered areas** (Gotland and Hainan): the box centre lies in empty map. Owner: then don't
  move the camera. Now: if the province nearest the box centre is farther than a quarter of the
  box's larger side (at least 40 px), `focus_attention_area` logs it and leaves the camera.
- **Clearing left provinces without the country colour:** the borders the loader freed had taken
  those provinces in the country layer; the game's rebuild of that layer (`FUN_140fb82c0`) skips a
  border whose province list is unchanged and `AddProvince` does nothing for a province already in
  the list, so nobody owned them again. Now, when the loader's borders leave and are not put back
  at once (areas removed or replaced, the drawn layer changes), every border of that layer is
  reset first (`kSigBorderReset`, `FUN_141635df0`, the scripted fill's own reset), so the rebuild
  adds every province again. Around the game's own rebuilds of that layer (same areas going back)
  nothing is reset.
- **Re-test passed (2026-11-13, owner):** the coast fits on screen with the 1.6 factor; the
  scattered Gotland/Hainan area leaves the camera alone; "Clear All Marks" brings the country
  colour back at once.
- Still to check: glow/width looks; map mode switches; save/load; main menu and another game.

## M7: railway queue hover mark (branch `railway-hover-mark`, 2026-11-13)

Owner's request: hovering a railway line in the construction queue marks its provinces with a
thin white outline.
- **Hover signal:** railway_queue's tooltip hook (`TooltipDetour`, `kSigRailTooltip`) already looks
  up the entry's line; for railway lines (`g_vtLine`) it now passes the line's province path
  (`LinePath`) to a handler (`SetRailwayHoverHandler`). UI, main thread.
- **Drawing:** a second draw list in engine_attention (`SetAttentionUiDraw`), drawn after the
  script's areas, so the mark sits on top and the script's areas come back afterwards.
- **Look:** white, alpha 1, width 1, `glow = no` (sharp edge); no pulse.
- **Hover end:** unknown whether the game rebuilds the tooltip every frame while hovered or once.
  The mark stays until no tooltip build for 250 ms; the first five hovers log how long the mark
  showed and how many tooltip builds came meanwhile. If the tooltip is built only once, the mark
  vanishes after 250 ms while the pointer is still there, and another hover-end signal is needed
  (the GUI's hovered object or the tooltip window).
- **To watch:** each hover start and end replaces the drawn set, which resets and rebuilds the
  drawn layer (the country-colour fix, M6). If that causes a stutter on hover, only the provinces
  that leave should be given back instead of the whole layer.
- Out of the game: builds; smoke test passes. Not tested in game.
- **In-game test:** queue a railway (build or upgrade, and a dismantle with the Railway
  Dismantle mod); open Construction; hover the entry: thin white outline along the line's
  provinces; move away: it goes; hover another entry: it moves. Check for stutter. Send
  `loader.log` (the "railway hover mark ... the tooltip was built N time(s)" lines).
- **In-game test (2026-11-13, owner):** hovering a railway entry marked its 31 provinces; the
  tooltip is built every frame while hovered (481 builds in 7.1 s, about 66/s), and the mark goes
  about two frames after the pointer leaves: hover detection works as designed. But the gradient
  border looked like a **fill** with a soft white edge in the construction map mode (the layer's
  own settings decide), not the thin line wanted (the owner pointed at the game's thin red
  highlight outline). Next: the game's highlight outline renderer (`CProvinceGroupHighlight`,
  `CHighlightStates`) for the hover mark.
- **Switched to the game's province group outline (2026-11-13).** `CProvinceGroupHighlight`, the
  thin lines construction mode draws around build targets:
  - `CreateHighlight(owner, shared_ptr* out, CPdxArray<int>* provinces, const int style[2])`
    (`FUN_140bb9490`, `kSigHighlightCreate`): the constructor (`FUN_141725730`) collects the edges
    between a province in the set and a neighbour outside it (`province->+0xb8->+0x70`, 0x30 per
    neighbour), i.e. the group's outer border lines. Owner: `ui+0x6b8`
    (`kSigHighlightCreateSite`, construction mode's secondary targets, style `{10, 2}`).
  - The owner's list at `+0x430` holds **weak** references; its per-frame pass (`FUN_140bb7ca0`)
    drops entries whose last strong reference is gone. So the outline is shown while the loader
    holds the shared_ptr and disappears when it releases it (the game's MSVC layout: uses `+8`,
    weaks `+0xc`, vtable slot 0 destroys the object, slot 1 the control block).
  - Style `{palette index, type}`: the index is into `NGraphics.BORDER_COLOR_CUSTOM_HIGHLIGHTS`
    (15 colours in vanilla, no white; when two groups share a border the earlier colour wins).
    The type (2) is passed as construction mode passes it; its meaning was not traced.
  - **White:** a file patch on `common/defines/00_graphics.lua` appends `1, 1, 1, 1` to that table
    (`PatchGraphicsDefines`, tested in `gui_patch_test` incl. the real file: vanilla's first
    occurrence of the name is in a comment). At runtime the palette (`kSigHighlightPaletteCount`:
    float count, data 0xc before) is checked: if its last colour is white that index is used,
    else colour 0 (light blue) and a log line (another mod replaced the table).
  - The gradient UI draw list is gone again (unused).
- To verify in game: thin white line around the railway's provinces, in the construction map
  mode and in others; it goes when the pointer leaves; script areas unaffected.
- **Second in-game test:** the line's outline came out **green**, and a white line around the
  start province only. Vanilla without the loader (owner's screenshot) shows that white line
  around the start province too: it is the game's own, and the green one was ours. So the colour
  is the style's **second** number: construction mode's `{10, 2}` is palette colour 2 (green,
  "good, while active"), and the loader's `{15, 2}` drew colour 2 as well. Now the loader passes
  `{10 (as construction mode), palette index}`. The first number's meaning is still not traced.
- **Third test:** the outline came out teal, not white, although the palette check found white at
  index 15. The renderer's own colour table is built dynamically (`FUN_14130b730`: 10 fixed
  colours, then the palette), so the limit is elsewhere; the teal matches colour 14 (or 0), so an
  index past the vanilla 15 is most likely clamped. Now the defines patch **replaces colour 14**
  (vanilla: FACTION_THEATER_HIGHLIGHT_COLOR_INDEX, the faction theatre map icon hover, which then
  outlines in white too) instead of appending, and the loader takes the last white colour among
  the first 15.
- **Right-click** on a railway queue entry: the game centres on the line's start province
  through the idler's centre-on-province (slot 55 -> tail jump to slot 56,
  `kCodeIdlerCentreTail`). The loader hooks slot 56 (`HookCentreOnProvince`); while a railway
  entry is hovered and the call is for one of its end provinces, the call is skipped and the next
  frame fits the whole line (`FocusCamera`, fit factor 1.6); a line too long to fit ends up
  centred at the camera's highest zoom (the height is clamped). FocusCamera's own calibration
  bypasses the hook. The first three intercepts are logged. Not yet known whether the right-click
  really goes through that function.
- **Fourth test: still teal**, although the defines now held white at colour 14 (no warning in
  the log). The renderer copies the palette into its own colour table once, in the map graphics
  setup (`FUN_14130c570` -> `FUN_14130b730`: 10 fixed colours, then the palette; table at
  `renderer+0x4b20`, count `+0x4b2c`), apparently before the defines file is read, i.e. from the
  built-in vanilla values. That also explains the teal of colour 15 (clamped to 14). So the defines
  patch is removed again; instead the loader hooks the table build (`kSigHighlightColourTable`)
  and writes white into slot 10 + 14 right after it. `HighlightWhiteIndex` is 14 once that ran
  (logged: "outline colour 14 made white in the renderer's colour table").
- Right-click: no intercept was logged in the fourth test; to check whether a right-click was
  made and whether it reaches the idler's centre-on-province.
- **Fifth test: teal again**, with the table slot white (logged). The draw code (`FUN_14130f0e0`)
  settles the style: for an edge in a group highlight it takes the style's **first byte** as the
  edge's colour id (`cVar15 = *state`), and colour ids index the renderer's table directly: 0-9
  the fixed border colours (country, state, ... borders use ids 1, 2, 4, 5, 7, 8, 9), `10 + i`
  palette colour i (the decision highlights use `(char)i + 10`). So construction's `{10, 2}` is
  palette 0 (teal), `{15, 2}` was palette 5 (green), and `{10, 15}` / `{10, 14}` were both
  palette 0 (teal): every test fits. Now the loader passes `{10 + 14, 2}`: the white slot.
- **Sixth test: white, works** ("Look great!"). Bug: while hovering, the start province's edges
  were missing from the loader's outline; for the ~2 frames after leaving the entry it showed
  complete. Frames of the owner's recording show the game's own start-province outline taking
  those edges. The owner's outline list is sorted every frame by the style's **second number,
  highest first** (`FUN_140bb2cd0`: insertion sort on `highlight+4`), and an edge shared by several
  outlines takes the first one's colour. Construction mode uses 2; the start outline ranks higher.
  The loader's outline now uses priority 100.
- **Seventh test: the start province still had gaps** with priority 100. The draw code checks
  three objects of the owner **before** the outline list: `owner+0x418` (colour id 4) and the
  hovered item (`owner+0x458` type 0 province / 1 state, `+0x460` the object; colour id 5). The
  construction queue (`FUN_141de6d80`, `FUN_141de8c20`) sets the hovered entry's start province
  there through `SetHoveredProvince` (`0x140bbff00`, `kSigHoverSetters`), so no priority beats it.
  Now the loader hooks that setter: while the railway line's tooltip came within the hold time and
  the province is one of the line's ends, nothing is set instead; and when the loader's outline
  appears, a start province already set is cleared (the original setter with null).
- **Eighth test: works** ("Perfect!", Ganzhou - Wenzhou): one complete white outline around the
  whole line, the start province included.
- Right-click verified in the same test: the idler's centre-on-province hook caught it (`right-click on a railway entry: fitting the whole line (11 provinces, box 94x50)`) and the camera framed the whole line.


## M8: `style = outline | band` (branch `outline-style`, 2026-11-13)

Owner's test of the fill decisions in the supply map mode: the gradient band shows as solid red
there and looks broken (the band lives in the political map's border layer; special map modes draw
the layer differently). Owner's choice: a style per area.

- `style = outline` (default): each area gets its own group outline (the railway hover mark's
  renderer, M7) at priority 90 - its index (the hover mark stays at 100, above). Released on
  remove, replace (all outlines are rebuilt on every change) and game entry.
- Colours: when the renderer builds its outline colour table (the hook of M7), the loader appends
  32 zeroed entries with the table's own allocator (vt[1] alloc(bytes, 16), vt[2] free; data,
  cap, count, allocator at count field - 0xc / - 4 / 0 / + 4) and keeps the base id. An area's
  colour is written into a free slot when the area is drawn; identical colours share one; a
  rebuild of the table writes them again. The colour id is the style's first byte, so base + 32
  must stay below 256 (the table has about 26 entries).
- **Open (first test of M8):** does a colour written after the setup reach the screen (is the
  table uploaded every frame, or once)? Is the shader's table larger than the game's count, or
  are entries past the built-in ones read at all? If outlines come out black or in a wrong colour,
  that is the cause; then the fallback is a fixed set of colours written at the build.
- **First test (owner, "Very nice"):** `chi_coast` drew a thin cyan outline around China's whole
  coast. A colour written into an extra slot after the table's build does reach the screen, so the
  open question above is answered: the dynamic slots work.
- `style = band` is the earlier path unchanged (width, pulse, glow).

## M9: the stripe texture (`CMapSecondaryMask`), traced for a stripe / custom fill style (2026-11-13)

Owner's question: the area defense order stripes its states diagonally; can that be a fill style,
or can a modder use any shader for the fill? Addresses from the Part M Ghidra project, for
orientation only.

**Shader side** (`gfx/FX`, plain text, moddable). After the gradient borders, the terrain, water,
tree and mesh shaders call `secondary_color_mask` (`standardfuncsgfx.fxh`) with sampler
`ProvinceSecondaryColorMap` (index 6 in `pdxmap.shader`). It samples a map-sized RGBA texture at
the map uv: rgb is the stripe colour, alpha scales the stripes (`CalculateOccupationMask`:
diagonal cosine stripes, fading with camera distance). Alpha 0 means no stripes. Occupation in the
political map, the supply map mode, operative missions and battle-plan orders all draw here.

**Engine side: `CMapSecondaryMask`** (the gradient border manager holds it at +0x40; map modes keep
a pointer too):
- +0x00 CPdxArray<uint32> colour per province id (RGBA bytes; alpha = stripe strength).
- +0x18 CPdxArray<int> provinces changed since the last paint (count +0x24, allocator +0x28).
- +0x30 the CPU image (RGBA, map size), +0x38 its byte size, +0x3c width, +0x40 height.
- +0x44 repaint everything.
- `Clear(mask)` FUN_141a6e6a0: zeroes the image and every colour, sets +0x44. Called by every map
  mode refresh, the supply overlay, the area defense / battle-plan code (FUN_140fd27d0, FUN_140fdc9b0).
- `SetProvince(mask, province, rgba)` FUN_141a6eaa0: writes the colour if it changed and queues
  the province. `SetProvinceRgbAlpha(mask, province, rgb, alpha byte)` FUN_141a6ead0.
  `SetState(mask, state, rgba)` FUN_141a6eb10: every province of the state.
- `Paint(mask, gamestate, ..., out)` FUN_141a6ecb0, called from the border manager's update
  (FUN_140fbf610, throttled) right after the gradient layers: paints the queued provinces (or all)
  into the image with a parallel job (`CUpdateSecondaryColorThreaded`, body FUN_141a6dd50: the
  province's pixel spans at province +0xb8 -> +0x58, 6 bytes each {x, y, length}, count +100) and
  marks the dirty 256-pixel tiles for upload.
- Operative missions colour states through it (`OperativesMapModeColorOperativeMissionTargetState(...,
  EOrderInstanceType, CMapSecondaryMask&)`); the order-type switch suggests battle-plan orders such
  as area defense use the same path. Not checked in game yet.

**Plan for `style = stripes`:**
- Hook `Paint`: before the original runs, call `SetProvince` for every province of every stripe
  area with the area's colour (alpha = the area's alpha). It only queues provinces whose colour
  changed, so this costs little. The game's own writes (a map mode refresh after `Clear`) are
  overwritten again before the next paint.
- Remember the colour the game had in each province when the loader first overwrote it. On remove,
  write that colour back (the next map mode refresh corrects it if it went stale).
- Needs: signatures for Clear/SetProvince/Paint and the manager's mask offset (+0x40, read from the
  call site in the border update), and the manager pointer, which the attention hooks already get.
- Trade-off: the texture is shared, so marked provinces lose occupation or supply stripes while
  marked.

**Custom shaders:** the loader writes the area's colour, and puts a pattern number in the alpha
byte (for example 255 = default stripes, 1..254 = pattern ids). A mod ships its own
`secondary_color_mask` in `standardfuncsgfx.fxh` that decodes the alpha into its own patterns
(solid, crosshatch, dots, pulse with `vGlobalTime`). Without such a mod, the vanilla shader treats
the alpha as stripe strength, so low pattern ids would show faint stripes. A pattern encoding with
high alpha values keeps vanilla visible. Conflict: two mods replacing `standardfuncsgfx.fxh`.
- **Built (2026-11-13):** `style = stripes`. `kSigStripePaint` (unique on 1.19.4.2 and 1.19.5.0)
  hooks Paint; the detour writes the areas' colours into mask +0 (bytes r, g, b, a) before the
  original. After an area change it gives back the game's colours where areas left (kept per
  province when first overwritten, 0 where the game had none) and sets +0x44 (repaint all);
  otherwise it only rewrites colours the game changed (those provinces are queued already). The
  set is guarded by an SRW lock. Untested in game: the byte order (if red shows blue, the texture
  is BGRA), whether the paint runs often enough, and the supply map mode.
- **First in-game test (owner): works.** Diagonal stripes over Shandong, as area defense draws them.
  `color = red` came out blue: the texture is BGRA (byte 0 blue, byte 2 red); fixed in the plugin.

## M10: can mods add shader code without replacing game files? (2026-11-13) Yes.

Question: the fill and outline pattern shaders would have to replace `standardfuncsgfx.fxh` and
`border.shader`, global files two mods cannot both replace. Could the loader stitch each mod's
pattern code into the vanilla files instead?

- **Shader sources are plain text, built at every start.** `gfx/FX/*.shader` and `*.fxh` are read
  at startup; each effect variant's full HLSL source is assembled and cached by a hash of it in
  `Documents/Paradox Interactive/Hearts of Iron IV/shadercache/dx11_win32/{ps,vs}_5_0/<hash>.scache`
  (the source, comments kept) and `.bin` (the bytecode). A changed source gets a new hash and is
  compiled. Map shaders compile when a map loads, not at the main menu.
- **`.fxh`/`.shader` are Paradox script**: `ConstantBuffer(...) { }`, `Code [[ ... ]]`,
  `PixelShader = { Code [[ ... ]] }`. HLSL is only legal inside `[[ ]]`; anything after the last
  `]]` is a script parse error (`Unexpected token: //` in error.log).
- **Probe, run 1:** a file patch (`register_file_patch(L"gfx/FX/standardfuncsgfx.fxh")`) appended a
  comment at the end. The loader log showed the game reading the file through the patch
  (44889 -> 44918 bytes, about 80 s after start) and error.log reported the parse error at line
  1254: the game parsed the patched copy.
- **Probe, run 2:** the comment went before the last `]]` (inside the PixelShader code). No errors.
  Nothing compiled at the main menu; after starting a game as CHI, 57 new cache entries appeared,
  every one with the probe comment. **The patched HLSL is compiled and used.** Probe removed.

**Consequence:** mods can ship pattern functions in their own files; the loader can insert them
(and a dispatcher keyed by pattern id) into `standardfuncsgfx.fxh`'s PixelShader code and into
`border.shader` at read time, on top of whatever copy is loaded (vanilla or a graphics mod's).
Still open: that the group outline is drawn by `border.shader` with the colour table entry as
`vSelectionColor`; test-compiling mod patterns (D3DCompile) so one broken pattern cannot break the
map; the first start after a pattern change recompiles the affected shaders (slower once).
**Outline path checked (static):** the outline renderer's segment sort (FUN_14130f0e0) puts every
map border segment into one of 12 buckets (renderer +0x4a00, stride 0x18, just before the colour
table at +0x4b20); each 8-byte entry carries the segment, its colour id (the outline style's first
byte; 5 for the hovered item) and a float. Of all `gfx/FX` shaders only `border.shader` has a
selection colour: `ConstantBuffer(2) { float4 vSelectionColor; float2 vTime_Transparency; }`, added
to the border texture's colour with a pulse (`vColor.rgb + vSelectionColor.rgb * pulse`, the pulse
scaled by `vSelectionColor.a`). No shader reads a colour array. So outline colours reach the screen
as `vSelectionColor` in `border.shader` (per draw, from the table entry), which also explains the
first tests' colours mixing with the white border texture. A pattern id can ride in the table
entry: the loader writes the floats, so for example alpha = 2 + id (vanilla saturates the pulse,
showing the plain colour) is free for a mod's `border.shader` code to decode; `Input.uv.y` runs
along the border (marching ants), `uv.x` across it.

## M11: shader patterns (branch `shader-patterns`, 2026-11-13)

Owner's request: modders supply the fill and outline looks as shaders, without the global-file
conflict. Built on M9 (stripe texture), M10 (shader files can be patched as read) and the outline
path note above.

- **Files:** `<mod>/gfx/FX/hoi4_loader_patterns/fill/<name>.hlsl` defining
  `float3 HL_Fill_<name>(float3 vColor, float2 vUV, float4 vMask)` and `.../outline/<name>.hlsl`
  defining `float4 HL_Outline_<name>(float4 vColor, float3 vAreaColor, float2 vUV, float3 vPos)`.
  Found through `dlc_load.json` (enabled mods in order) -> each `.mod` file's `path`. Same name in two
  mods: the later wins (logged). Ids 1..32 per kind in name order. Files with `[[`/`]]` are refused.
- **Fill:** `standardfuncsgfx.fxh` as read: vanilla `secondary_color_mask` renamed
  `HL_vanilla_secondary_color_mask`; before the PixelShader block's last `]]` go the patterns,
  `HL_FillDispatch` and a new `secondary_color_mask` that samples the mask, decodes
  id = 255 - round(alpha * 255) and runs the pattern (else the vanilla function). The loader writes
  the area's colour with alpha 255 - id through the stripe hook (M9). Vanilla, unpatched, shows such
  provinces as near-full stripes.
- **Outline:** `border.shader` as read: the pixel shader's `float4 main( VS_OUTPUT_BORDER Input ) :
  PDX_COLOR` renamed `HL_VanillaBorderMain`; before that MainCode block's `]]` go the patterns,
  `HL_OutlineDispatch` and a new `main` that calls the vanilla one and, when `vSelectionColor.a` > 2.5,
  runs pattern round(a - 2). The loader puts alpha 2 + id into the outline's colour table slot.
- **Script:** `fill_pattern`, `outline_pattern` (tokens, matched case-insensitively), `style = none`
  (fill only). A fill pattern goes through the stripe texture whatever the style; an outline pattern
  needs style = outline.
- **Checked offline:** `shader_patterns_test` (37 checks, including the real vanilla files) and
  `shader_patterns_test --splice`: the demo patterns spliced into every cached game shader variant
  that has the fill function (171) or the border pixel shader (3) all compile with fxc ps_5_0.
- **Demo:** example mod `matrix_rain` (fill: digital rain in the area's colour, map-anchored) and
  `marching_ants` (outline), decisions "Follow the White Rabbit" (Shandong) and "Wake Up, Neo" (CHI).
- **Untested in game:** whether the renderer passes the colour table alpha unchanged into
  `vSelectionColor` (if not, outline patterns fall back to a plain outline); the rain's direction
  (vUV.y may run upwards) and scale; edge pixels where the mask's filtering blends the alpha code.
- **First in-game test (owner, 1.19.5.0): the rain works.** Log: both patterns found, standardfuncsgfx.fxh
  and border.shader patched; 57 new cache entries carry the patterns; no shader errors. The rain rose:
  the map's v grows southwards, so `matrix_rain` now uses -vUV.y (fixed in the example mod, recompiled
  with fxc). Note for `--splice`: use a cache entry without `HL_vanilla` (entries from a patched run
  are patched already).
- **`state = this`** in an area block: the state scope's id (Int word, `Scope::stateId()`), so
  script can pick areas with the game's random scopes. Example decision "Glitch in the Matrix":
  `random_country` (owning a state) -> `random_owned_state` -> matrix rain on `state = this`, then
  `focus_attention_area` from ROOT (the player's country). Repeatable; the same id replaces the
  previous state.
- **`random_provinces = <n>`** in an area block keeps n of the block's provinces, a partial
  Fisher-Yates shuffle seeded by splitmix64 of a counter of add_attention_area runs (reset on game
  entry). Every machine runs the same effects in order, so multiplayer agrees; a hot-joined player
  has another counter. Example decision "Scorched Earth": a random country's provinces,
  `owner = THIS random_provinces = 12`, fill pattern `inferno`.
- **`inferno`** (example mod, fill): value-noise fbm; heat field at about province size (blazing and
  smouldering patches), charred desaturated ground with ash, flames rising north (v decreases) with
  flicker, embers, smoke billows drifting north-east; the area colour is the flames' middle colour.
  Spliced into all 171 cached fill shader variants: compiles with fxc.
- **Second in-game test (owner, Transjordan in rain): edge artefacts.** Green diagonal bands along
  the area's edge: the mask's sampler is linear with mipmaps, so the alpha code blended with the
  neighbour's (0) into codes outside the pattern range, which the vanilla function drew as strong
  stripes (and codes of other patterns). Fixed: the dispatcher reads the exact top-level texel
  (`TexMaskSampler._Texture.Load`, under `#ifdef PDX_DIRECTX_11`; filtered `tex2D` otherwise); the
  vanilla fallback keeps its filtered read. All 171 variants compile. The rain read as checkered
  noise at 4 map px per character: now 8 px, darker ground.

## M12: every look a shader (branch `shader-patterns`, 2026-11-13)

Owner's request: no hardcoded looks; use shaders for everything, a "line shader" for outlines.

- **Script:** `add_attention_area = { id line = <shader> fill = <shader> color/red/green/blue/alpha
  area = { ... } }`. `style`, `width`, `pulse`, `glow`, `fill_pattern`, `outline_pattern` are gone.
  Neither line nor fill given: `line = solid`. Unknown names fall back to `solid` / `stripes` (logged).
- **Built-ins** (`src/shader_builtins.cpp`, mods may replace them by name): lines `solid` (area colour
  across the strip, soft sides, the vanilla alpha for the zoom fade), `pulse`, `dashed`; fills
  `stripes` (`CalculateOccupationMask`, the vanilla stripes), `solid` (45 % wash), `band` (inside the
  edge, 12 map px), `glow` (20 px, breathing).
- **Folders:** `gfx/FX/hoi4_loader_patterns/line/` (`HL_Line_<name>`) and `fill/` (`HL_Fill_<name>`, now
  with the mask sampler as fourth argument).
- **`HL_EdgeDistance(Mask, vUV, max)`**, added before the fill shaders: map pixels to the nearest texel
  with another code (8 rays x 6 radii, exact `Load`s; the mask is map-sized, so 1 texel = 1 map px).
  Bands, glows and scorched edges are fills built on it; a line cannot be wider than the game's strip.
- **Fallbacks:** the file patches set `Patched(kind)`; an unpatched kind gets plain values (fill alpha
  255 = full vanilla stripes, line alpha = the area's alpha = plain outline), logged once.
- **Removed:** the gradient-border injection (state, raw parts, the SetActiveLayers / RebuildAll /
  Rebuild detours, ResolveBorders, ~340 lines) and its eleven signatures and two code shapes: 120
  signatures and anchors remain. Camera, province data, outlines and the stripe hook are unchanged.
- **Checked offline:** `shader_patterns_test` 53 checks (built-ins' shape, both real vanilla files);
  all built-ins plus the example mod's shaders spliced into every unpatched cached variant (171 fill,
  3 border) compile with fxc. Smoke, native script and signature checks pass on both executables.
- **Owner's question (fire line):** a line shader only shades inside the game's border strip (its
  width is the engine's border geometry; in the shader, `1 / fwidth( vUV.x )` gives it in screen
  pixels). A fire line's scorched zone and glow are wider than that, so they belong in a fill shader
  using `HL_EdgeDistance`, with a flickering line shader on top for the core.
- **Untested in game:** all of M12.
- **Third in-game test (owner, close zoom over Sichuan, matrix rain): staircase edges.** The single
  exact texel (second-test fix) shows the stripe texture's texels as blocks at close zoom. Now the
  dispatcher reads the 4 texels around the pixel exactly, picks the shader id covering most of the
  pixel and blends its result by that bilinear coverage with the other side: the vanilla stripe look
  rebuilt from the texels without a shader id (CalculateOccupationMask x their averaged alpha), so ids
  never leak into vanilla stripes. Edges are as smooth as vanilla's filtered ones. All 171 variants
  compile with the built-ins and the example shaders, no warnings in loader code. Still blocky at
  close zoom by design: matrix_rain's glyph pixels; `HL_EdgeDistance` works in whole texels, so a
  band's inner edge steps slightly (smoothing it is possible with fractional radii if it shows).
- **Fire line example** (owner's Shadertoy shader, adapted): example mod `fill/fire_edge.hlsl`
  (distance to the area's edge from `HL_EdgeDistance`, warped by moving fbm noise, in place of the
  distance to a fixed segment: scorched zone, glow in the area's colour, flickering core near the
  edge) and `line/fire_line.hlsl` (the border strip burning: noise along `vUV.y` varies its width and
  brightness, white-hot centre, the area's colour at its sides). Decision "Line of Fire": a random
  country's borders. Both compile in every variant with all other shaders (171 fill, 3 border).
- **Fourth in-game test (owner, "Wake Up, Neo", oblique view): green stripes outside the area,
  fading away from its border.** Pixels whose 4 exact texels carry no shader id went to the vanilla
  function, which reads the filtered mask; its smaller mip levels (far or steep views) spread the
  area's ids several texels out, and vanilla drew them as stripes in the area's colour. Fixed: when
  the 4 exact texels' alpha is zero (no stripes there at all) the vanilla call is skipped; vanilla
  would have drawn nothing there but blur. Residue: next to the game's own stripes (occupied land)
  the blur of an area's ids can still tint them slightly. All 171 variants compile.
- **Fifth in-game test (owner, "Fill Test: Red Glow"): lines work.** `line = dashed` drew red/black
  dashes along Shandong's border: the patched border.shader, the id in the colour table alpha and
  the dispatch all work in game (the open question of M11 is answered: the renderer passes the table
  alpha unchanged into vSelectionColor). The `glow` fill was barely visible (red over the political
  map's orange, breathing down to 20 %, squared falloff): made stronger (45-100 %, linear, bright
  rim). The game's loader.log of that run was overwritten by the smoke test (its fake hoi4.exe writes
  `Documents/.../loader.log` too) — to fix: the smoke run should log elsewhere.
- **Smoke test no longer touches the game's log:** the loader takes its user folder (loader.log,
  generated docs, dlc_load.json) from `HOI4_LOADER_USER_DIR` when set (main.cpp `GetUserDir`); the
  smoke script sets it to `build/smoke/userdir` for every stand-in run and reads the log there.
  Verified: a full smoke run left Documents' loader.log unchanged.
- **DNA helix example** (owner's Shadertoy helix, adapted): example mod `line/dna_helix.hlsl`. The
  strip's `vUV` replaces the shader's `lineCoords` (along = `vUV.y * BORDER_TILE`, across =
  `vUV.x - 0.5`), radius and thicknesses rescaled to strip widths, no end fade (outlines are closed),
  strand one in the area's colour, strand two magenta, depth-sorted, with rungs and glow; alpha 0
  between the strands so the map shows through. Decision "Double Helix" (random country, cyan).
  Compiles with all line shaders in the 3 border variants. Inside the strip it is small: best zoomed in.
- **`alpha` reaches the shaders** (owner's request). Fills: the id stays in the alpha byte; the area's
  alpha (6 bits) goes into the low 2 bits of red, green and blue (`FillTexel`), the colour rounded to
  steps of 4; the dispatcher decodes it (`HL_DecodeMask`) and passes vMask = (colour, alpha). Lines:
  slot alpha 2 + id + 0.9 a, decoded with floor; the dispatcher sets the static global `HL_LineAlpha`
  before the line shader (a global, so line signatures stay unchanged). Built-ins fade with it (look
  unchanged at the default 1). Found while doing this: border.shader includes standardfuncsgfx.fxh,
  so its pixel shader holds the fill additions too; names must be unique across both kinds (now in
  the docs), and the compile check now stacks fill + line in the 3 border variants: all compile, as
  do the 171 fill variants. 56 unit checks.
- **Fifth/sixth test residue, "stripes next to the border" (red boxes, after the blur fix):** the
  vanilla path still ran where the exact texels carry the game's own stripes, and its filtered read
  had the area's ids bled in (stripes tinted in the area's colour). Now, outside areas, the filtered
  read is compared with the exact texels' bilinear value (alpha within 6/255, colour within 0.05);
  if they disagree the vanilla look is built from the exact texels (none carries an id), else vanilla
  runs (graphics mods keep working where nothing bled in). Untested in game.
- **shader_variables** (owner's request). A shader declares up to 4 variables
  (`// hoi4_loader_variables: name min max [default], ...`, parsed by `ParseVariables`: lowercase
  names, not shader words, max > min, no duplicates). `EmitPattern` gives each a `static float
  HL_V<F|L>_<shader>_<name>` and `#define <name>` around the shader's code, `#undef` after; the
  dispatcher assigns them before the call. Channels: fills 4 x 6 bits (`FillTexelN`: v0..v2 the high
  6 bits of r, g, b, v3 their low bits; colour + alpha are just the implicit 4 values), normalised over
  min..max; lines v0..v2 = the slot's rgb as written (exact, any value), v3 the slot alpha's 0..1
  part. Script: `shader_variables = { ... }`, a Block whose keys are the union of all declared names
  plus `color` (`BuildVarKeys`, before the effect is registered, so the game's parser checks keys).
  Values: the block, else red/green/blue/alpha from the area's colour, else the default. Examples:
  `fire_edge` declares red, green, blue, reach (Line of Fire: `reach = 28`); `dna_helix` twist, speed,
  radius (Double Helix: `twist = 6 speed = 8 radius = 0.35`). 54 unit checks; all fill variants and
  the stacked border variants compile. Untested in game.

## M13: examples in the test mod, branches and merge order (2026-11-13)

**Status: experimental.** Script syntax, shader interface and built-in looks may change. Tested in
game on 1.19.5: outlines, stripes, matrix rain (mod fill shader), dashed (line shader, so the
colour table's alpha reaches `border.shader`). Not yet: `shader_variables`, alpha in shaders, the
fill dispatcher's last edge fix (M12 residue), `fire_edge`/`fire_line`/`dna_helix`/`inferno`.

**Examples moved into the test mod** (owner's call): the separate "HoI4Mod Loader: Attention
Areas" mod's decisions, localisation and shaders now live in `mod/hoi4_loader_test`
(`common/decisions/hoi4_loader_test_attention_decisions.txt`, category
`hoi4_loader_attention_category`, `localisation/english/hoi4_loader_test_attention_l_english.yml`,
`gfx/FX/hoi4_loader_patterns/{fill,line}/`). The test plans above that name the separate mod mean
these files now. Rename: on `main` Part L is air scenarios, so this part became Part M (every
commit of the stack was rewritten L -> M before the rebase, references in code included).

**Branches** (a chain, each on the one before; PRs from `ni1saux` to `Builder-HD/main`):
0. `feature/railway-badges` (not experimental, not attention): railway badges split by level, while
   dismantling, removals kept visible (Part H, H6/H7). On `main` directly. It is first in the chain
   only because it adds signatures too: with it underneath, the smoke test's signature count is right
   at every tip and after every merge.
1. `feature/attention-area`: the feature with gradient-border outlines, area selector, camera, the
   native script API additions (`Number`, `Block`, `repeat`, 16 parameters). M1-M6.
2. `feature/railway-hover-mark`: hovering a railway queue entry outlines the line (needs 1). M7.
3. `feature/attention-shaders`: outline/band/stripes styles, then every look a shader, mod shaders,
   `shader_variables`, these examples (needs 2). M8-M13.
4. `feature/area-selector`: the area selector and province data as modules of their own, ported
   onto 3 (needs 3; no behaviour change). M14.
Independent of the chain: `notes/1.19.5-exe-diff` (docs only, merge any time).

**Merge order: 0, 1, 2, 3, 4.** Each PR's diff on GitHub includes the branches below it until those
are merged (the PRs come from a fork, so they can't target each other's branches; review each PR
by its own commits). Merge with a merge commit or rebase-merge, not squash: a squash gives the
lower branch new commits, and the next PR then shows its commits again and conflicts. If one is
squashed anyway, rebase the next branch: `git rebase --onto origin/main <old tip of the merged
branch> <next branch>`. Stopping after any step leaves `main` consistent (built and smoke-tested at
every tip); stopping after 0 leaves out all experimental work. Merging out of order (say 3 alone)
pulls in everything below it.
Signature counts in `tests/run_smoke.sh` per tip: 0: 118, 1: 134, 2: 139, 3: 129, 4: 129 (3 removes
the eleven gradient-border signatures; 4 adds none).

## M14: the area selector as its own module (2026-11-14, branch `feature/area-selector`)

The earlier local branch `area-selector` (M4's preparation, made on the first attention commits)
no longer applied after `state = this`, `random_provinces` and the shader parameters; it is ported
by hand onto `feature/attention-shaders`. No behaviour change:
- `src/area_select.h/.cpp` (`AreaSelect`): `Keys()` (the area block's keys, `state = this` and
  `random_provinces` included), `BlockParam()` (the repeatable `area = { }` parameter for any
  command), `Available()`, `Select(args, index, scope)` -> ascending province ids, and
  `ResetSession()`. The random counter moved with it: `Select` advances it once per call, as
  `add_attention_area` did once per run, and attention_area resets it when a game is entered, so
  the picks are the same as before on every machine.
- `src/engine_province_data.cpp` (`ResolveProvinceData`, `HaveProvinceIds`): province objects and
  ids, rects, coastal flag, controller and state owner, out of `engine_attention.cpp`. It reads the
  province id offset from `kSigGotoStateTail` itself, so the camera code no longer provides it;
  the hover and centre-on-province hooks check `HaveProvinceIds()`. Resolved before
  `ResolveAttention`. No signature added or removed.
- Checks: Release build clean, smoke test, `native_script_test` (233), `shader_patterns_test` (54).
  Not run in game: on load, `loader.log` has a "Province data: id +0x.., ..." line in place of
  "Attention areas: map data ...", the camera line no longer names the id, and areas select as before
  (Gotland/Hainan ids, China's coast, random provinces).
- Still to decide for a selector feature of its own (M4): how its children get a province (a
  province scope, or the province's state scope with the id in a temp variable), the iterator's
  name and form (`every_selected_province`?), and which vanilla effects take a province there.

## M15: the #19 review (2026-11-14, owner Builder-HD)

The review held #17 to #20 open for two problems that affect every loader user, plus smaller
points. All are fixed on `feature/attention-shaders` (#19), the formatting of #18 on #18's own
branch. #17 and #18 are meant to be merged only together with #19: their behavioural points are
fixed where their code ends up, in #19.

**1. The map shaders were patched for everyone.** `AttentionAreaInit` registered the patches of
`border.shader` and `standardfuncsgfx.fxh` whenever the feature was on (the default), so every
player got the dispatcher and a shader recompile. Now `ShaderPatterns::Collect` also notes whether
an enabled mod asks for the patch: it ships a shader in `gfx/FX/hoi4_loader_patterns/{fill,line}/`,
or (a mod that uses only the built-in shaders) the marker file
`gfx/FX/hoi4_loader_patterns/patch_map_shaders.txt`. Only then are the two patches registered;
otherwise the log says so and areas show as plain outlines and stripes. One file check per mod;
scanning every mod's script for `add_attention_area` would read every script file of big mods in
DllMain. (A first version used the feature's guard stub
`common/scripted_triggers/hoi4_loader_feature_attention_area.txt` as the signal; the owner asked
for a name that says what it does, and the guard stays only a guard.)

**2. A broken mod shader broke the map.** Mod shaders are now compile-checked once, in the first
shader file patch call (the game's loading thread; not DllMain, as it loads a DLL; the vfs lock
held there is only taken for patched paths, so `LoadLibrary`'s own file opens don't deadlock):
- The compiler is the system's `d3dcompiler_47.dll` (`src/shader_check.cpp`, `D3DCompile`, ps_5_0).
- The source is a harness of the documented interface (`CheckSourceFill` / `CheckSourceBorder` in
  `shader_patterns.cpp`): the game's DX11 preamble as far as needed (`sampler2D`, `tex2D*`, `vec*`,
  `mod`, `fmod_loop`, map size), `vGlobalTime`, `cam_distance`, `CalculateOccupationMask`,
  `HL_EdgeDistance`; for the border source also `BORDER_TILE` and `HL_LineAlpha`. A `main` calls
  every pattern (an uncalled function is not fully checked).
- The built-ins first: if they fail, the harness does not fit the game and every mod shader is
  left out. Then each mod shader on top of those that passed, fills (alone and in the border
  source) then lines: a failure is that shader's. It is logged with the compiler's error and marked
  not usable: no code and no dispatch case in the patched shaders, and `Redraw` draws `solid` /
  `stripes` for its areas. A failing replacement of a built-in gives the built-in back. Ids never
  shift (a rejected shader keeps its id), so machines with the same mods agree.
- Not caught: a name clash with the game's own shader code (the harness doesn't hold it). MODDING
  lists what a shader may use and says to prefix helpers.
- `shader_patterns_test` runs it (now also in the smoke test): built-ins and the test mod's six
  shaders pass; an undeclared name, a fill using `BORDER_TILE` and a fill/line helper clash fail.
  The first run found that the built-in `stripes` calls `CalculateOccupationMask`, so it is part of
  the interface.

**Fill marker alpha 255 - id.** Whether the game itself ever writes alphas 223..254 into
`secondary_color_mask` (occupation, claims, battle plans, supply) is not proven from the exe. The
loader no longer depends on it: while the fill shader is patched (`SetStripeIdRange`, the number of
fill ids), the paint hook moves a game alpha in 255 - n .. 254 of a province no area holds to the
nearer value outside that range (at most n/255 of stripe strength) and logs each such value once
("the game wrote stripe alpha ..."). An in-game session with those map modes shows whether it
happens at all.

**Smaller points:**
- **One dlc_load.json parser.** `src/mod_list.h/.cpp` (`ModList`): `ParseDlcLoad`,
  `ParseDescriptor` (a small tokenizer of its own: quoted and bare values, blocks skipped, `#`
  comments) and `Enabled(userDir)` (descriptor paths and mod folders resolved). air_scenarios and
  the shader collector use it; `ShaderPatterns::EnabledMods`/`ModPath` are gone. Tested in
  `air_scenarios_test` (two new descriptor cases).
- **`HOI4_LOADER_USER_DIR`** is honoured only when the exe exports `hoi4_loader_smoke_standin`
  (`tests/smoke.cpp`); the game ignores it. DEVELOPING documents it.
- **`has_attention_area` without a lock (#17).** The trigger now reads `g_marked`, a copy of the
  marked ids under an SRW lock, refreshed after every change of `g_areas` (add, remove, game entry).
- **Hot-join (#17).** MODDING warns that `has_attention_area` must not drive game logic in
  multiplayer; the test mod's decisions dropped it from `available` (it stays in `visible`).
- **Palette colour 14 stayed white (#18).** The hover mark no longer changes a vanilla colour: it
  uses the last of the loader's 32 appended colour slots, reserved for white (`HoverWhiteId`;
  areas get the other 31). `WhiteRaw` and the colour 14 overwrite are gone.
- **Formatting (#18):** `SetAttentionDraw`'s comment on its own line, `kCodeBorderCtorLayer` back
  under its comment, `gui_patch.cpp`'s final newline. Fixed on #18's branch; the branches above
  were rebased onto it.

**Checks:** Release build clean; smoke test (now with `shader_patterns_test`, 61 checks),
`air_scenarios_test`, `native_script_test`. **Not run in game:** the use detection (the log line
"... the map shaders will be patched" or "... left alone"), the compile check in the game process
("compile check of N mod shader(s)"), the alpha guard, the hover mark's white slot.

# Part N: equipment designers for other equipment (`equipment_designers`, investigation)

Branch `feature/equipment-designers` (from `main`). Investigation only, nothing implemented.
Owner's request (2026-11-14): an artillery (or infantry) equipment designer that lives in the
infantry/artillery production tab instead of the tank tab (N part 1), and designer stats that fit
the equipment (N part 2). The owner asked to be certain first that vanilla can't already do it.
Addresses are from vanilla **1.19.5** (`v1.19.5.0.7c6c`) and only for orientation. **1.19.3 and
1.19.2 are unchecked** (no copies of those exes).

## N1: what vanilla script already has

- **`interface_category`** on an archetype (`common/units/equipment/*.txt`): one of six values,
  `interface_category_land | armor | air | capital_ships | screen_ships | other_ships`. The
  production screen has one fixed filter checkbox per value (`countryproductionlineview.gui`:
  `show_equipment`, `show_armor`, `show_air`, `show_capital_ships`, ...). The list of values is in
  the exe (strings next to `interface_category_resources`, `_stockpiling`, ...); mods can't add one.
- **Designer layout per archetype:** `interface/equipmentdesigner/_documentation.info`. The window
  `equipment_designer_<TYPE|ARCHETYPE>[_TAG]` with a `module_slots` child draws the blueprint and
  slots. It does not choose which designer opens (see N3: without it the old window opens).
- **Role names per archetype:** `tank_designer_<archetype>` (localisation) names the role dropdown
  entry, e.g. `tank_designer_light_tank_chassis: "Light Tank"`.
- **AI designs:** `common/ai_equipment` supports `category = land` (since 1.11).
- **Nothing** chooses the designer window, its title or its stats. The stat panels in
  `tank_designer_view.gui` / `plane_designer_view.gui` / `equipmentdesignerview.gui` are empty
  `stats_grid` grids that the code fills; the only designer defines are the two
  `EQUIPMENT_DESIGNER_SHOW_MODULE_FORBIDS_*_ROLE_ICON` flags.
- **Super-heavy artillery** (`artillery.txt`, Götterdämmerung) says `module_slots = inherit`, but
  its archetype has no slots: it is not modular and opens no designer.

**Existing mods** (both installed here as Workshop items, files read):
- "Infantry Equipment Designer" (2936314314, 1.17) and "Infantry Equipment & Artillery Designer
  (NCNS)" (3621358522, 1.17.3) give their archetypes `type = armor` with
  `interface_category = interface_category_land` and ship `interface/equipmentdesigner/*.gui`
  layouts. Their pages say it had to go "through the editor of tanks" and shows in the tank tab.
- Web (wiki "Equipment modding", top-mods mirrors of the Workshop pages): no source shows a way to
  pick the designer or its stats from script. Steam Workshop and the Paradox forum refused
  automated reads, so their comments are unchecked.

## N2: exe findings (1.19.5)

- **Three designer windows, one class.** `CEquipmentDesignerView` is created three times:
  `countryequipmentdesignerview` (ships), `tank_designer_view`, `plane_designer_view`
  (strings at `0x142a768f8..`, used by `FUN_14180af20` and `FUN_14181d020`).
- **Which window opens** (`FUN_140bbf870(view, variant, force)`; the only function that logs "The
  variant's equipment type has no matching equipment designer."). It tests the archetype
  (`variant+0x3f0`) with four type predicates and picks the window from `view`:

  | predicate | type mask (`+0x5a0 \| +0x5a8`, normalised by `FUN_14100f620`) | window | flag |
  |---|---|---|---|
  | `FUN_140cf5570` | `0x80004003c1` | `view+0x258` (ships) | `0x10` |
  | `FUN_140cf4fe0` or `FUN_140cf55e0` | `0x408000003c`, bit 19 | `view+0x260` (tanks) | `0x20` |
  | `FUN_140cf4e10` | `0x1f0037fc00` | `view+0x268` (planes) | `0x40` |
  | none | | error, nothing opens | |

  Then `FUN_141820c00` (`FUN_140cf5670` "designable" and `FUN_141e58dc0` the DLC check) and
  `FUN_14181ce00(window, variant)` open it.
- **The window follows `type`, nothing else.** The MIO icon function (`FUN_141fe1c10`) uses the
  same masks: bit 2 gives `GFX_idea_slot_tank_manufacturer`, bits 3/4/5/19/31 give
  `materiel_manufacturer`, the air mask gives `aircraft`, the ship mask gives `naval`.
  The tank designer's seven bits match its seven roles (`tank_designer_` + armor, `_anti_tank`,
  `_artillery`, `_anti_air`, `_rocket`, `_amphibious`, `_flame`). That the bits are exactly
  those types is an inference: the name-to-bit table was not found.
- **The predicates are used everywhere** (E8 scan): `FUN_140cf5570` ~110 calls, `FUN_140cf4e10`
  ~100, `FUN_140cf4fe0` ~40, `FUN_140cf55e0` 11, across combat, XP, MIO, AI and UI code. **They
  must not be hooked**: changing them changes game rules. Any change has to sit at UI entry points.
- **Title:** one localisation key, `TANK_DESIGNER_TITLE` ("Tank Designer"), for every land design.

## N3: in-game probe without the loader (2026-11-14, 1.19.5, Germany 1936)

`version.dll` moved aside and only a script-only probe mod enabled (`Documents\...\mod\
designer_probe`, not in the repo). Four modular archetypes, each with two slots, one module each,
`interface_category = interface_category_land`, unlocked by an on_startup tech. Round 1 without,
round 2 with `equipment_designer_<archetype>` layouts. Checked with screenshots.

| Probe | `type` | Production list | Design button opens |
|---|---|---|---|
| A | artillery | **not listed anywhere** (inf/art, armor, air; also with "show outdated") | — |
| B | infantry | inf/art tab | the old "Create Variant" upgrade window, with and without layout |
| C | armor | **armor tab** (its `interface_category_land` is ignored) | without layout: old window; with layout: **Tank Designer** |
| D | anti_tank | **not listed anywhere** | — |

The Tank Designer for C: title "Tank Designer"; role dropdown `tank_designer_probe_arm_chassis`
(the loc key, since none was given); stats Base (Max Speed, Reliability, HP, Supply Use), Combat
(Soft/Hard Attack, Piercing, Hardness, Armor, Breakthrough, Defense, Air Attack), Misc (Fuel
Capacity/Usage, Suppression, Reconnaissance, Entrenchment). `error.log`: only "not in script enum
script_enum_equipment_bonus_type" documentation warnings for the probe types.

## N4: verdict

**Not possible in vanilla:**
1. A modular **non-armor** land archetype in the inf/art tab with a designer. `type = infantry`
   gets no designer; `type = artillery` / `anti_tank` isn't listed at all; `type = armor` (what the
   Workshop mods do) moves it to the armor tab.
2. The **title** (always "Tank Designer") and the **stats** shown (always the tank set).

The `type = armor` workaround also has game effects: the equipment counts as armor for anything
keyed on the type (MIO tank manufacturers, armor modifiers, AI unit ratios, XP icon).

**Already possible, so not loader work:** blueprint/slot layout per archetype, role names per
archetype, AI designs with `category = land`, the six existing production tabs.

## N5: proposed script side (for approval)

A new feature `equipment_designers`. Mods add `common/hoi4_loader_equipment_designers/*.txt`
(read through the mod list, like `air_scenarios`):

```
small_arms_designer = {
    archetypes = { infantry_equipment support_equipment }  # archetype names; required
    window = land                       # land | air | naval: which engine window to reuse
    title = SMALL_ARMS_DESIGNER_TITLE   # optional loc key instead of TANK_DESIGNER_TITLE
    hide_roles = yes                    # optional: hide the role dropdown (default yes for non-designer types)
    stats = {                           # optional (N part 2); a missing group keeps the engine's list
        base   = { reliability maximum_speed build_cost_ic }
        combat = { soft_attack hard_attack ap_attack defense breakthrough }
        misc   = { }
    }
}
```

- The archetype keeps its real `type` (e.g. `infantry`, `artillery`), so nothing in combat, MIO,
  AI ratios or XP changes. Only the UI routes it.
- The mod still ships the `equipment_designer_<archetype>` layout and module icons (vanilla
  mechanism).
- Without the loader: the archetype behaves as in N3 (B: plain list entry with the old window; A/D:
  hidden). A mod that needs designs players can't make otherwise should check
  `hoi4_loader_feature_equipment_designers` (guard trigger) and warn.
- Errors (unknown archetype, archetype without `module_slots`, unknown stat) are logged to
  `loader.log` and that entry is skipped.

## N6: code plan (where it would hook)

UI only, no game rules:
1. **Open the window:** hook `FUN_140bbf870` (ANCHOR: its unique error-string `lea`; CODE shape for
   the four predicate calls and the `+0x258/+0x260/+0x268` offsets). For a listed archetype, run
   its tail with the configured window (`FUN_141817ff0`, `FUN_141820c00`, `FUN_14181ce00`,
   `FUN_140bbcf20`, taken from the call sites); otherwise call the original.
2. **List it in its tab:** find why A/D are listed nowhere and where B/C get their tab (the
   production list builder; see N7) and add listed archetypes to their `interface_category` tab
   with the designer icon.
3. **Title:** answer `TANK_DESIGNER_TITLE` with the mod's key while the window shows a listed
   archetype (hook the title setter or the loc lookup, whichever is narrower).
4. **Stats (part 2):** find the code that fills `stats_grid` (base/combat/misc). If it walks a fixed
   list of stat ids, give it the mod's list for listed archetypes.
5. **Roles:** hide `dropdown_tank_roles` for listed archetypes, unless N7 shows the role code is
   safe for non-tank types.
- **Fail safe:** each hook has its own pattern; any mismatch leaves the feature off (vanilla
  behaviour). SEH around hook bodies.
- **Multiplayer:** saving a design goes through the game's own synced command, so the UI routing is
  local. Still to check: that the command doesn't re-check "has a matching designer" on the
  receiving side (N7).
- **Saves:** designs are normal variants; without the loader they stay usable in production.

## N7: still to find before code (needs approval of N5 first)

- The production-list builder and its tab test (why `artillery`/`anti_tank` modular archetypes are
  listed nowhere; why `armor` overrides `interface_category`).
- Whether the save-design command (`CCreateEquipmentVariantCommand` or similar) or the variant
  validation checks the designer type again (MP and AI side).
- The `stats_grid` filler and its stat list; the title setter.
- The role dropdown code (`UpdateTankRolesDropdownBox`) with a non-armor type: safe or not.
- AI: whether `ai_equipment` designs for these archetypes need anything (the AI doesn't use the
  window).
- The same patterns on 1.19.4.2 (copy available); 1.19.3 / 1.19.2 impossible (no copies).

## N8: decisions for the owner

1. Approve the script side in N5 (file name, keys, `window`, `title`, `hide_roles`, `stats`)?
2. Part 2 (stats) in the first version, or after part 1 works?
3. `window = air | naval` for non-air/naval types: allow, or land only at first (smaller risk)?

## N9: owner's decisions (2026-11-14) and the second round of findings

**Owner:** N5 approved, plus more customisation: which XP the designer uses, how many slots there
are, what they are called and where they sit. Order: part 1 first, stats (part 2) after; land
first, air and naval afterwards.

### Findings (1.19.5; same bytes at the same addresses on 1.19.4.2)

**Production list (`FUN_141e3c020`, refreshed by `FUN_141e3fb00`).** The add-line list ignores
`interface_category`. It shows a variant when `variant+0x408` (its type mask: archetype type plus
the modules' `add_equipment_type`, `FUN_140c29730`) shares a bit with the tab's mask
(`view+0x1120`, test at `0x141e3c29b`): armor `4`, inf/art `0x80000038`, air `0x1f0037fc00`,
naval `0x80004003c1`. `interface_category` (`CEquipmentType+0x440`) only groups existing lines.
- Probe C (armor) is in the armor tab because of bit 2. Probe B (infantry) is in inf/art.
- Vanilla towed artillery is `type = { artillery infantry }`; the **infantry** bit lists it.
  Pure `artillery` (bit 28) / `anti_tank` (bit 29) match no tab: probes A and D.

**Old window or designer (`FUN_141820c00(ctx, type)`, 9 callers, all UI).** True only if
`FUN_140cf5670` (the type has slots and its normalised mask meets `FUN_14100bfe0`, the DLC mask:
MtG `0x80004001c0`, NSB `4`, BBA `0x1d0026fc00`) and `FUN_141e58dc0` (an
`equipment_designer_<type|archetype>[_TAG]` layout exists). No Step Back unlocks only bit 2, so
infantry can never pass. `FUN_140cf5670` has gameplay callers: not hooked.

**Which window (`FUN_140bbf870`, N2).** Land predicates `FUN_140cf4fe0` (mask `0x408000003c`) or
`FUN_140cf55e0` (bit 19) pick the tank window. The inf/art bits 3/4/5/31 are inside that mask, so
an archetype with `infantry` in its type already routes to the tank window once
`FUN_141820c00` lets it through.

**Saving (`CCreateEquipmentVariantCommand` / `CUpdateEquipmentVariantCommand`, vtables
`0x142a9d1f0` / `0x142a9d2b0`).** Validate (slot 9) checks the XP pool through `FUN_141338880`:
land predicates → army, naval → navy, air → air, none → 0 (the save fails if it costs XP); and the
modules against the type's slots. Execute (slot 10) deducts air / navy / else army XP. **Neither
checks the designer, the DLC or the layout**, so a machine without the loader executes these
commands like any other.

**Inside the window (`CEquipmentDesignerView`).**
- Kind `view+0x3ce0` (0 ship, 1 tank, 2 plane), shown archetype `view+0x5448`.
- Title: `FUN_14181ce00(view, variant)` ("open this variant") sets `*(view+0xf878)` to
  `FUN_141813d40(kind)` (SHIP / TANK / PLANE / EQUIPMENT_DESIGNER_TITLE) through `FUN_142347db0`.
- Slots: setup (`FUN_141820330` → `FUN_14181fe50`) creates one slot window per positionType
  `pos_custom_module_slot_window_%i` / `pos_fixed_module_slot_window_%i`, i = 0..19, stopping at
  the first missing one, looked up in `*(view+0xf2c0)` (vtable `+0xc0`), placed at
  `positionType+0xf0` (`{int x; int y}`) by `FUN_141e5d6c0`. Vanilla's tank GUI has 9 custom and
  no fixed positions. The refresh `FUN_141821be0(view+0x28)` first calls `FUN_14181bb90`, which
  gives the archetype's slots (`+0x70`, stride 0x50, count `+0x7c`, name token `+8`) the windows
  in definition order: `fixed_*` to the next fixed window, others to the next custom one; extra
  slots are dropped silently, unused windows hidden.
- Slot names: vanilla, loc key `EQ_MOD_SLOT_<slot>_TITLE`.
- Roles: the dropdown `*(view+0x134f8)`; its label comes from the type mask. For a type that isn't
  a tank role (infantry) it reads "unknown" (no crash).
- Stats (part 2): `FUN_141823950` fills the three panels from fixed `{int id; int8 kind}` arrays.
- XP shown: by window kind (tank = army). The cost tooltip `FUN_1415c8470` picks army/navy/air by
  the type mask; with the inf/art bits it says army.

### Decisions

1. **Feature `equipment_designers`**, engine tier, after `lifecycle`. Files
   `common/hoi4_loader_equipment_designers/*.txt` from the game folder and the enabled mods, in load
   order (as air_scenarios; a later entry of the same name replaces an earlier one).
2. **Keys:**
   ```
   small_arms_designer = {
       archetypes = { infantry_equipment }   # required
       window = land                         # optional; only land for now (air/naval: logged, entry skipped)
       title = SMALL_ARMS_DESIGNER_TITLE     # optional loc key; default: the window's own title
       hide_roles = yes                      # optional, default yes: hides the tank role dropdown
       slots = {                             # optional: position of a slot window, by slot name
           small_arms_slot = { x = 1 y = 1 }
           fixed_sight_slot = { x = 180 y = 300 }
       }
   }
   ```
3. **The archetype keeps its real type,** which must include a type the land window serves
   (e.g. `infantry`, as vanilla towed artillery has). That type decides the production tab
   (inf/art), the XP pool (army) and the save path, all vanilla. An archetype without one is
   logged ("its type has no land type; add e.g. infantry") and skipped.
4. **Opening:** a hook on `FUN_141820c00`: if the game says no and the type (or its archetype) is
   listed, return true when the archetype has slots, the tank designer is unlocked (No Step
   Back: the DLC mask's armor bit) and the game's own layout check passes. Everything after that
   is the game's own path.
5. **Title and roles:** a post-hook on `FUN_14181ce00` sets the title; a post-hook on the refresh
   hides (or shows again) the role dropdown.
6. **Slots:**
   - Count: up to 20 normal plus 20 `fixed_` slots per archetype. The loader adds the missing
     positionTypes (custom 9..19, fixed 0..19) to `interface/tank_designer_view.gui` when the game
     reads it (whichever copy: vanilla's or a mod's), placed far off screen, so nothing changes
     for other designs.
   - Names: vanilla (`EQ_MOD_SLOT_<slot>_TITLE`); documented, no loader key.
   - Positions: the refresh post-hook moves each listed archetype's slot windows to `slots`, and
     puts windows back at their positionType for every other design.
7. **XP: not in this version.** Land archetypes pay army XP through the game's own command. Paying
   navy or air XP for them means changing the save command's validate and execute, which run on
   every machine (a game rule; out of sync with a machine without the loader). **Owner to decide**
   whether it is wanted with that limit (it would come with the air/naval step).
8. **Stats** (part 2) next, then air and naval windows.
9. **Fail safe:** each hook has its own pattern and CODE checks; any mismatch leaves the feature
   off (vanilla behaviour). Problems in definitions are logged per entry. Multiplayer: UI only.
   Saves: designs are normal variants; without the loader they stay producible, and editing them
   opens the old window.

## N10: implementation (2026-11-14, branch `feature/equipment-designers`)

**Files:** `src/engine_designers.cpp` (engine access), `src/plugin_equipment_designers.cpp` (the
feature), `src/equipment_designers.cpp/.h` (parser and merging, tested by
`tests/equipment_designers_test.cpp`), `Engine::PatchTankDesignerViewGui` in `src/gui_patch.cpp`.
Shared: `src/script_tree.cpp` (the script reader, moved out of air_scenarios) and
`ModList::ScanFolder` (the mod folder scan, likewise).

**Hooks** (all UI, main thread, SEH around each body; a fault switches the feature off):
- `kSigEqdCanOpen` (`FUN_141820c00`): when the game says no and the type or its archetype is listed,
  yes if the archetype has slots, the DLC mask has the tank bit (`kCodeEqdDlcMask` +0x3b, 4), the
  game's land tests (`kSigEqdPickWindow`'s calls) pass and the game's own layout check passes. The
  picker then opens the tank window itself.
- `kSigEqdOpenVariant` (after): the title (`view+0xf878`, SetText from `kCodeEqdTitle`) with the
  definition's loc key, localised once per definition.
- `kSigEqdRefresh` (after; its argument is `view+0x28`): role dropdown (`view+0x134f8`) hidden or
  shown; slot windows placed by name; window visibility.

**Slot windows, as found in game.** The game does not hide unused slot windows: it clears their slot
(`window+0xd8 = 0`, `kCodeEqdSlotClear`) and draws them locked ("This slot is not available for
this equipment type"), which is vanilla's look for tanks with fewer slots. So the loader sets each
window's visibility after every refresh: for listed designs only the windows that hold a slot; for
every other tank design the GUI file's own windows (as vanilla) and none of the added ones. The
visible part: `window+0x670` is a container window; its GUI object, the one hide/show and the
`+0x75` flags belong to (as Find returns them), is at `+0x30` (`kCodeEqdSlotGuiBase`, from the
window's constructor). The first build hid `window+0x670` itself: its vtable slot `0x80` is the
container's Find, which threw a C++ exception (`0xE06D7363`); the SEH caught it and the feature
switched itself off, as designed. The fault log now names the exception and the call stack.

**Positions.** `DesignerPlaceSlot` packs `{int x; int y}` and calls the window's SetPosition
(`kCodeEqdSetPosition`). Putting a window back: its `pos_custom/fixed_module_slot_window_N` is
looked up in the window's position container (`view+0xf2c0`, vtable `+0xc0`) as setup does. The
plugin remembers per window which listed archetype it showed last and resets only on a change.

**GUI patch.** `interface/tank_designer_view.gui` (any copy) gets the missing
`pos_custom_module_slot_window_N` and `pos_fixed_module_slot_window_N` up to 19, each at window 0's
`position` text, after the last existing one. Only registered when a definition exists.

**Checks:** Release build without warnings; `equipment_designers_test` (31 checks, plus vanilla's
`tank_designer_view.gui`: 9 custom, 0 fixed before, all 40 after, idempotent), `air_scenarios_test`
(34), smoke test, `check_signatures.py` and `check_code_shapes.py` on the 1.19.5 and 1.19.4.2
copies (same addresses on both). 1.19.3 / 1.19.2 unchecked (no copies).

**In-game test** (1.19.5, Germany 1936, loader build of this branch, test mod only; driven with
screenshots, not yet by the owner, 2026-11-14):
1. `loader.log`: every signature, anchor and shape resolved; `1 designer(s) for 1 archetype(s)`;
   `tank_designer_view.gui: 9 custom and 0 fixed ... 20 each now`; `serves hoi4_loader_test_small_arms
   (10 slot(s), 1 fixed_, 11 placed by the definition)`. No ERROR. `error.log`: nothing about the
   test files.
2. Vanilla Panzer II design first: "Tank Designer", role "Light Tank", turret, gun and the rest at
   vanilla's places, no extra windows.
3. Decision "Unlock the test small arms": Production > infantry/artillery lists "Test Small Arms" with
   the designer icon. The icon opens **"Small Arms Designer"**, no role dropdown, 11 slots in two rows
   (6 + 5) at the definition's places, including the 10th slot and the `fixed_` slot ("Sight
   (fixed_ slot)", from `EQ_MOD_SLOT_..._TITLE`) in windows only the patch adds.
4. Module picker per slot works ("Module Slot: Kit 1", modules with ★5 army experience to add).
   Saving with grenades: "Spend ★5 to save the changes"; army experience 50 → 45; "Test Small Arms
   Mk0" appears in the infantry/artillery tab and takes a production line.
5. Back to the Panzer II: "Tank Designer", "Light Tank" dropdown and vanilla's slot places again.

**Not tested:** multiplayer (expected unaffected: UI only, the variant commands don't check the
window); a save loaded without the loader with such a design (expected: producible, old window to
edit); another mod replacing `tank_designer_view.gui`; `hide_roles = no`.

**Open (owner):** the `xp` key (N9 decision 7), stats per designer (part 2), air and naval windows.

## N11: stats, XP and more options (owner, 2026-11-14)

**Owner:** the XP option is wanted even though a machine without the loader would go out of sync
("the loader is a necessity anyways"); more options are welcome as long as each is optional; start
with the stats.

### Findings (1.19.5; same addresses on 1.19.4.2)

**Stats.** `FUN_141823950(view, a, b, basePanel, combatPanel, miscPanel)` (callers: the stats
dispatcher `FUN_141823510` for the tank kind, and `FUN_1418247c0`; both pass the window) fills each
panel with `Fill(panel, &{begin,end}, a, &{b's 16 bytes, byte 1}, view->[+0x5e84])`
(`FUN_141e57270`) over static arrays of `{int id; int8 kind}` (kind 0 = a stat, 1 = a special row,
-1 = assert). A row's label is `Localize(table[id])`: `FUN_1414822a0` reads `table` at
`0x14312b560`, 78 `char*` loc keys, id 0 `STAT_ARMY_DEFAULT_MORALE` … id 77
`STAT_COMMON_BUILD_COST_IC`. The value is `builder->[+0xa0 + 8*id]`. The script names
(`soft_attack`) are interned tokens with no static table; the loader keeps its own name → loc key
list and finds the id by the loc key in the game's table at runtime.

**XP.**
- Pool: `FUN_141338880(container, out, type)`: land → `container+0x10`, navy `+0x28`, air
  `+0x40`, copied by `FUN_142572db0`. Callers: the commands' validation and the UI.
- Deduction: the create and update commands' execute (RTTI `CCreateEquipmentVariantCommand` /
  `CUpdateEquipmentVariantCommand`, slot 10) call `IsAir(type)` (`FUN_140cf4e10`) and then
  `IsNaval(type)` (`FUN_140cf5570`) to choose air / navy / army deduction (each with its own side
  effects, so the loader doesn't redo them).
- Shown: the window's line `DESIGNER_ARMY_EXPERIENCE` (`£army_experience $VALUE$`) for the tank kind,
  from the player's container (`session->vt[0xa0]()` → `FUN_140c07da0`) at `+0x10`, on
  `view+0x135c8`. `DESIGNER_NAVY_EXPERIENCE` / `DESIGNER_AIR_EXPERIENCE` exist.
- Cost tooltip: `FUN_1415c8470(?, mask, ?, ?, out)` picks army / navy / air text by three masks
  (`mov rax, imm64` at +0x3c, +0x134, +0x22c).

**Window elements.** Setup finds elements in the window's root container `view->[+0xf2b8]` by name
(vtable `+0xa0`, `{ptr, len}`, flags 0), e.g. the role dropdown.

### Decisions (all keys optional)

1. **`stats = { base = { ... } combat = { ... } misc = { ... } }`**: the stat rows per panel, in that
   order, by script name (the list in MODDING.md, e.g. `soft_attack`, `ap_attack`, `armor_value`,
   `build_cost_ic`). A missing group keeps the window's own list; `{ }` empties the panel. Unknown
   names are logged and skipped.
2. **`xp = army | navy | air`**: the experience the design costs and the window shows. The loader
   answers the pool function for listed archetypes, answers `IsAir` / `IsNaval` differently only
   when called from those two deduction checks (by return address), and fixes the tooltip's mask and
   the window's XP line. A game rule: every machine in multiplayer needs the loader and the mods.
3. **`hide = { <element> ... }`**: elements of the tank window (names from
   `interface/tank_designer_view.gui`) hidden while this designer's design is shown, shown again for
   other designs.
4. **Later candidates** (not in this step): an XP cost factor, a country trigger for who may use the
   designer, a blueprint background per designer, the air and naval windows.

## N12: stats, `xp` and `hide`: implementation and in-game test (2026-11-14)

**Stats** (`kSigEqdStats`, hooked): for a listed archetype with `stats`, the detour calls the game's
Fill with the definition's rows (8-byte `{id, kind 0}` entries the plugin builds once, ids looked up
by loc key in the game's table `kSigEqdStatName`) and the game's own arrays for panels left out.
`check_code_shapes.py` checks that every entry of the game's three arrays names a stat of that table.

**`xp`** (all hooked only when a definition uses it):
- `kSigEqdPool`: the pool for listed types (validation, the window's "can afford").
- `IsAir` / `IsNaval` (the window picker's calls +0x68 / +0x23, the pool's calls must agree): a
  different answer only when the return address is right after the create or update command's
  deduction test (RTTI execute, `kCodeEqdCreateAir/Naval`, `kCodeEqdUpdateTest` twice). Every other
  caller gets the game's answer.
- The window's line: `DESIGNER_<POOL>_EXPERIENCE` with the player's pool (container from
  `kSigEqdXpShown`), set after each refresh.
- Cost texts: the tooltip (`kSigEqdTooltip`) and the icon name function (`kSigEqdXpIcon`,
  `army_experience` / `navy_experience` / `air_experience`, used for `$XPICON$` and `$EXPERIENCE_TYPE$`)
  get one bit of the pool's mask while the tank window's root is visible and shows a listed design
  with `xp`. Their callers are the designer and its module picker only.

**`hide`.** The window's root (`view+0xf2b8`) has several lookups by name, one per element class
(vtable `+0x78` text boxes, `+0xa0` the role dropdown and some buttons, `+0x88`, `+0x68`, `+0x1b0`);
a missing name returns that lookup's placeholder object, not null. The first implementation asked
`+0xa0` only and got the placeholder for every name (the in-game log showed one pointer for four
names), so nothing hid. Now the loader collects the lookup slots from setup's own calls (only those
whose result the window keeps), learns each slot's placeholder from a name no window has, and takes
the first real result. The game shows some elements again when it updates the window's buttons
(`kSigEqdButtons`, called by open, refresh and ~10 other UI paths), so `hide` is applied again after
that too.

**In-game test** (1.19.5, Germany 1936, branch build, test mod only; driven with screenshots, not
yet by the owner):
1. `loader.log`: stats, experience, icon, buttons and 5 lookup slots resolved; all hooks queued; no
   ERROR.
2. The small arms designer: base panel Reliability, Max Speed, Production Cost; combat Soft
   Attack, Hard Attack, Piercing, Defense, Breakthrough; misc empty (as defined).
3. The window's experience line shows the navy icon with 50; module costs ("Costs ★5 to replace")
   and Save ("Spend ★5 to save the changes") show the navy icon.
4. Saving a design with grenades: navy experience 50 → 45, army 50 unchanged; the design is listed.
5. `hide` (with `designer_title` and `production_value` added for the test): the title, the
   production cost, "Select Model" and the historical design button are hidden.
6. The Panzer II afterwards: "Tank Designer", "Light Tank" dropdown, "Select Model", production cost,
   both buttons, the army icon with 50 and the tank's 4 + 8 + 5 stat rows are back.

**Not tested:** multiplayer with `xp` (expected: in sync when every player has the loader and mods;
out of sync otherwise, as accepted), the update command (editing a saved design) paying from the
`xp` pool (same tests, same hook; only the create command was used), `xp = air`.

## N13: review before the PR, two fixes and the remaining in-game tests (2026-11-15)

**Threads.** The archetype table was built at its first use, by whichever hook asked first. The
experience pool hook (`xp`) can also run on worker threads, so two threads could build or read the
table at once. Now it is built on the main thread before every game entry (`OnGameEntering`, or at
an earlier first use on the main thread); other threads read it only once it is complete (an
interlocked flag) and get the game's own answer before that. Game state changes only on the main
thread, so every `xp` command sees the table. In game the table is logged before "game entered".

**Title.** On the second opening of the window the title was blank. The game's SetText takes the
string's buffer (the game passes a temporary), so it emptied the loader's cached title. Now the
title is given to SetText as a fresh copy and freed after, as the experience line already did. In
game: the title stays on every reopening.

**In-game test** (1.19.5, Germany 1936, branch build, test mod only):
1. Unlock, open the small arms designer, save with grenades: navy 50 -> 45, army 50.
2. Reopen the saved design, add a bayonet, save ("Spend navy 5 to save the changes to this design",
   the update command): navy 45 -> 40, army 50. The update command now tested.
3. Close and reopen the window three times: "Small Arms Designer" each time.
4. `loader.log`: no ERROR, no fault.

**Not tested:** multiplayer with `xp`, `xp = air`.

## N14: air and naval windows, backgrounds and module pictures (2026-11-15, branch `feature/equipment-designers-air-naval`)

**Owner (2026-11-15):** a test of a custom background and module pictures (vanilla mechanism,
checked in game); the air and naval windows as planned; more ideas for what is hard-coded or could
improve the designers.

### Findings (1.19.5; same addresses on 1.19.4.2)

**Backgrounds and module pictures are vanilla.** In each designer GUI the window `equipment_preview`
(508x248) has the generic blueprint background, and the archetype's layout window
(`equipment_designer_<archetype>`) is inserted into it by code ("inserted here by code"). A layout
whose first element is a full-size picture covers the background; the `module_slots` windows show a
picture per installed module (`_documentation.info`). No loader key is needed; a see-through
background would be the only case for one (not planned).

**The three windows share one class** (N2) and one GUI structure: `designer_title`, `experience`,
`base_stats` / `combat_stats` / `misc_stats` and their `ref_*` twins, `historical_design_button`,
`equipment_preview` and the `pos_custom_module_slot_window_N` / `pos_fixed_module_slot_window_N`
positionTypes. Files: ships `equipmentdesignerview.gui` (`countryequipmentdesignerview`, 7 custom
and 7 fixed positions), tanks `tank_designer_view.gui` (9 custom), planes `plane_designer_view.gui`
(7 custom, 5 fixed). Only the tank window has the role dropdown and "Select Model".
- Kind `view+0x3ce0`: TitleText (`FUN_141813d40`) gives kind 0 `SHIP_DESIGNER_TITLE`, 1
  `TANK_DESIGNER_TITLE`, 2 `PLANE_DESIGNER_TITLE`, else `EQUIPMENT_DESIGNER_TITLE`.
- **Which DLC:** the DLC designer mask (`FUN_14100bfe0`) is `(DLC 0x14 ? imm64 at +0x1d : 0) |
  (DLC 0x1d ? imm8 at +0x3b : 0) | (DLC 0x26 ? imm64 at +0x4e : 0)`: Man the Guns
  `0x80004001c0` (ships), No Step Back `4` (tanks), By Blood Alone `0x1d0026fc00` (planes).
  The window picker's masks (N2) are wider: naval `0x80004003c1`, air `0x1f0037fc00`. So some naval
  (bits 0, 9) and air (bits 16, 20, 33) types route to a window but are never designable: the same
  gap as `infantry` for the tank window.
- **Stats:** the dispatcher `FUN_141823510(view)` (from the refresh) calls by kind the ship filler
  `FUN_141823c70` (same arguments as the tank's `FUN_141823950`), the tank filler, or the plane
  filler `FUN_141823790(view)` (builds its arguments itself; also writes the air experience line).
  The comparison panels (`ref_*`, `view+0x133c0..`) come from `FUN_1418247c0(view)`, which calls the
  ship or tank filler or, for planes, Fill itself. Fill (`FUN_141e57270`) has 12 callers, all these;
  each filler calls it three times, base, combat, misc, in that order. Arrays: ships `0x142a75a98`
  / `ad0` / `b20`, tanks `b68` / `b90` / `bd0`, planes `c48` / `c70` / `cb0`; the ship's combat list
  is filtered for some hulls, the ship's and plane's misc list is two rows shorter without DLC 0x13.

### Decisions

1. **`window = air | naval`**: the plane or ship window. As for `land`, the archetype's own `type`
   must route there (the game's window picker, unchanged): `naval` needs a type the naval test
   accepts, `air` a type the air test accepts and neither the naval nor the land test. The window's
   DLC is required as vanilla requires it: Man the Guns for ships, By Blood Alone for planes (read
   from the DLC mask, +0x1d / +0x4e). An archetype vanilla already designs (e.g. a fighter airframe)
   simply gets the customisation.
2. **Per window:** `title`, `slots` (positions in that window's coordinates; up to 20 + 20 windows,
   added to that window's GUI file at load), `stats`, `xp`, `hide` (names from that window's GUI
   file). `hide_roles` applies to the tank window only (the others have no dropdown).
3. **Stats, one mechanism for all windows:** Fill is hooked; the dispatcher, the comparison function
   and the plane filler mark the view being filled (main thread, nested calls restore the previous
   mark); Fill's n-th call during a mark is panel n (base, combat, misc). For a listed archetype
   with that panel in `stats`, Fill gets the definition's rows. This replaces the tank-only stats
   hook and also covers the comparison panels. SIGs: dispatcher (kind at +0xf; tank filler call at
   +0x1e5), comparison function (tank filler call at +0x1bb); the plane filler from the dispatcher's
   `cmp eax,2; jne; call`. Cross-checks: both tank calls reach `kSigEqdStats`, the ship calls of
   both agree, the plane filler calls Fill three times.
4. **Test mod:** the small arms layout gets its own background and pictures per module (bayonet,
   grenades, scope); a test air archetype (a type the plane window serves but By Blood Alone doesn't
   design) with an air designer; a naval example in the docs. **Man the Guns is not installed here**,
   so the naval window can be checked offline only; that stays open for the owner.

## N15: air and naval windows: implementation and in-game test (2026-11-15)

**Code** (as decided in N14):
- `DesignerFind_t` returns the wanted window kind; the "can open" detour allows a listed type when
  it has slots, the kind's DLC bit is set (`kCodeEqdDlcMask` +0x1d / +0x3b / +0x4e) and the game's
  window picker sends it there (`DesignerWindowOf`: naval test +0x23, land tests, air test +0x68).
- TitleText's three branches are checked (ship / tank / plane keys).
- Stats: `kSigEqdStatsDispatch`, `kSigEqdStatsRef` and the plane filler (`kCodeEqdStatsPlane`) mark
  the view; the Fill hook counts calls (base, combat, misc). The tank filler is no longer hooked.
- Per kind: the GUI file patched (only for kinds a definition uses), its slot window counts, the
  plugin's look restored only in kinds a definition uses; `hide_roles` only for the tank window.
- `hide` and containers: the root's container lookup (`+0x1b8`, from setup's `plane_role` lookup,
  `kAnchorEqdPlaneRole` / `kCodeEqdRootFindContainer`, rcx checked to be the root) returns a
  container window; its element part is at `+0x30` (the slot windows' `kCodeEqdSlotGuiBase`, and the
  game's own `add rcx,0x30` before showing `equipment_preview`). The first try hid the container
  itself: its vtable `+0x78/+0x80` are lookups, not show/hide, so showing it again threw (C++
  exception in the refresh hook; the fail-safe switched the feature off and logged the frames).

**Routing of vanilla types** (temporary log, 1.19.5): ship window: `convoy`, `support_ship`,
`floating_harbor`; tank window: `train`, `railway_gun`; plane window: `air_transport`, `missile`,
`ballistic_missile`, `nuclear_missile`, `sam_missile`, `emplacement_gun_ammo`, `fighter`. The test
drone (`air_transport` with slots) is not designable in vanilla even with By Blood Alone.

**In-game test** (1.19.5, Germany 1936, branch build, test mod only; screenshots):
1. `loader.log`: both used GUI files patched (plane 7 + 5, tank 9 + 0 windows before), "serves ...
   in the plane window", no ERROR.
2. Production > air lists "Test Drone" with the designer button; it opens "Drone Designer": the mod's
   hangar background, the frame and the default engine's picture, the engine slot top left, the
   three cargo slots at x 220/293/366 on the bottom row, 4 base and 2 combat rows, misc empty, air
   experience 50, no role line, no historical design button.
3. A cargo pod adds its picture and raises the range 800 -> 900 km; saving costs air 50 -> 45.
4. The small arms window: the mod's workbench background, the rifle's body and barrel; bayonet, two
   grenades side by side and the scope add their pictures; stats (3 + 5 + 0) and navy experience
   as before (now through the Fill hook).
5. A vanilla Bf 109 D after the drone: "Plane Designer", "Fighter", 5 + 7 slot windows (locks
   included), all vanilla stats, the historical picture. A vanilla Panzer II: unchanged.

**Offline:** both checkers on 1.19.5 and 1.19.4.2; the GUI patch on all three vanilla designer
files (ship 7 + 7 windows before). **Not tested:** the ship window in game (Man the Guns is not
installed here), multiplayer.

## N16: custom roles (owner 2026-11-15; branch `feature/equipment-designer-roles`)

**Owner:** the `roles` syntax is approved (role twins in script, the archetype is the default role,
optional `name` and per-role `stats`). `production_tab` afterwards, possibly with custom tabs.

### Findings (1.19.5; same bytes on 1.19.4.2)

- **A role is a type mask, not an equipment.** The dropdown builder (`FUN_1418268b0`) takes the
  design's type mask (`view+0x5058` is the design being edited, `+0x408` its mask; `view+0x5448` =
  design `+0x3f0`) without the six role bits (`& 0x81ffffff`, bits 25-30) and calls the entry
  function `FUN_14180f740(ctx, mask)` seven times: the base, then base | bit 29, 28, 27, 30, 26 (only
  with DLC 0x17) and 25 (`48 8B 9E disp32; 48 81 E3 FF FF FF 81; ...; E8`, unique). ctx = {view,
  archetype token, ...}.
- **Entry** (`FUN_14180f740`): a mask with role bits is only listed when some equipment of the list
  `ctx[3]` covers them; it is enabled when no module forbids it (`FUN_140c33d50`) and the mask lies
  within what the design can be (`FUN_140c2ee50`: the type's masks plus what the modules allow);
  selected when it equals the design's mask. Label: `FUN_14100de60(out, mask, token)` (E8 at +0xba),
  a loc key; the disabled tooltip is that key plus `_role_disallowed`; icon `FUN_14100e800`.
- **Labels are a hard-coded switch** on the exact mask (`4` gives `tank_designer_<archetype>`, other
  masks fixed keys, unknown masks "unknown").
- **Choosing a role** (the entry's click handler, vtable `0x142a784e0` slot 2) calls
  `FUN_14152d710(view+0x3ce8, mask)`: if allowed, the design's mask becomes the mask plus the
  modules' types (`FUN_140c37170` / `FUN_140c29730`), then the window refreshes. The design then
  belongs to the equipment whose type mask (`+0x5a8` without bit 24, the builder's own comparison)
  equals it: the role twin (`archetype = X`, `type = { ... }`, vanilla `x_tank_chassis.txt`).
- So the game's own mechanism already handles any twin; only the list (seven fixed masks) and the
  labels (fixed keys) are hard-coded.

### Decisions

1. **Syntax** (as approved; one correction): each role is an equipment, the archetype or a twin of
   it (`archetype = <archetype>`), and **each role needs its own type set**, because the game tells
   roles apart by type. A role's types beyond the archetype's must be allowed by a module
   (`allow_equipment_type`), as in vanilla.
   ```
   roles = {
       field_gun = { name = ROLE_HOWITZER }                      # the archetype: default role
       field_gun_at = { name = ROLE_ANTI_TANK stats = { combat = { hard_attack ap_attack } } }
       field_gun_aa = { name = ROLE_ANTI_AIR }
   }
   ```
2. **Hooks** (UI only, tank window): the entry function, for a design of a listed archetype with
   `roles`: the base call lists the definition's roles instead (each role's mask, through the game's
   own entry: allowed / disabled / selected as vanilla), the six role-bit calls are skipped; the
   label function, for a listed archetype (by token) and a role's mask: the role's `name` (default:
   the role equipment's own loc key). With `roles`, the dropdown shows (`hide_roles` is ignored).
3. **Per-role `stats`:** the stats hook reads the design's mask and uses the role's panels first,
   then the designer's.
4. **Multiplayer and saves:** unchanged; the role is the design's type mask, saved by the game's own
   command, as for vanilla tank roles.

## N17: custom roles: implementation and in-game test (2026-11-15)

**Code** (as decided in N16):
- `kSigEqdRoleBuild` gives the entry function (`kCodeEqdRoleEntry`), its label call
  (`kCodeEqdRoleLabel`), the design's mask offset and, from the builder, the base hop
  (`kCodeEqdRoleBase`: design type `+0x548` (a `duplicate_archetypes` copy's original) `+0x538`).
- **A role's mask** is the game's own `TypeMask(type)` (`FUN_140cf2e70`, from DesignTypes
  `kCodeEqdDesignTypes`). The first try read `type+0x5a8`: 0 for archetypes (their types are in
  `+0x5a0`), so every role clashed; the log showed it.
- Entry hook: for a listed archetype with roles, the builder's first call lists the roles (each
  through the original entry), the six role-bit calls are skipped. Label hook: by archetype token and
  mask, the role's loc key (built as a std::string).
- `DesignerBaseArchetype`: a design of a role copy maps to the listed archetype (title, slots,
  stats, `xp`, `hide` and roles keep working on it). Per-role stats read the design's mask.

**Finding: when the game accepts a role switch** (diagnostic hooks on the click handler, the
set-role function and the design update, removed afterwards). Choosing a role sets the design's mask
and type (`hoi4_loader_test_field_gun_at_1`), then `FUN_14152e1c0` looks in the country's sub-unit
list (`country+0xf70` `+0x20`) for an unlocked battalion (`+0x5bf`) whose `need` contains the design's
type and whose type mask meets the design's (`FUN_1410a0ca0`). None: `Failed to change role to "..." on
"..."` in `error.log`, the design stays. Vanilla's Panzer II switched to Anti-Air because Germany has
the light SP anti-air battalion. So a role needs (vanilla, for tanks too): a module allowing its
types, its equipment researched, and a battalion that uses it.

**In-game test** (1.19.5, Germany 1936, branch build, test mod only; screenshots):
1. `loader.log`: `hoi4_loader_test_artillery_designer: 3 role(s) in the dropdown`; no ERROR.
2. Production > infantry/artillery: one "Test Field Gun" entry; its designer "Artillery Designer"
   shows the dropdown Howitzer / Anti-Tank / Anti-Air (the definition's names, vanilla's role icons);
   Anti-Tank and Anti-Air disabled with the definition's `_role_disallowed` tooltip.
3. The AT barrel enables Anti-Tank; choosing it makes the design "Test Anti-Tank Gun" with the
   Anti-Tank layout (its background), the role's stats (hard attack, piercing) and the battalion's
   model; saved as "Test Anti-Tank Gun A" (army 50 -> 44), listed apart.
4. The design "Test AT Gun M36" (made by the decision) opens in the Anti-Tank role with its layout and
   stats.
5. A vanilla Panzer II: Light Tank / Tank Destroyer / Artillery / Anti-Air, unchanged; with the basic
   anti-air gun it switches to Anti-Air ("FlakPz Luchs").

**Offline:** both checkers and the smoke test (`2/148`) on 1.19.5 and 1.19.4.2. **Not tested:**
multiplayer (the role is the design's types, saved by the game's own command, as vanilla's).

**Loading:** several launches in this session took 10-15 minutes to reach the menu (one core busy
between interface files, also with builds that only changed in-game code); the run before loaded in
seconds with the same mod. Not caused by the role code (it runs only in the designer); to watch.
# Part O: production tabs (`production_tabs`, investigation)

Branch `feature/production-tabs` (from `feature/equipment-designers`, for its shared definition
reader). Investigation only, nothing implemented.
Owner's request (2026-11-15): choose which "add production line" tab lists an equipment, and let
mods add their own tabs (e.g. one tab for artillery, anti-tank and anti-air guns, to declutter the
infantry tab). Only what the game hard-codes belongs in the loader. Addresses are from vanilla
**1.19.5** (`hoi4_1195.exe`, a copy) and only for orientation; the shapes below are unique on
1.19.5 and 1.19.4.2. 1.19.3 / 1.19.2: no copies.

## O1: what vanilla script and the wiki have

- **Wiki** (hoi4.paradoxwikis.com: Equipment modding, Unit modding, Interface modding, Defines; the
  Production modding page doesn't exist). Equipment modding: `interface_category` "Which category
  the equipment appears in the production screen", `group_by` (`archetype | type`), `visual_level`
  "Image priority in production screen", `is_buildable`, `can_be_produced` (trigger). Six interface
  categories. Nothing on how a tab is chosen, nothing on adding tabs; Interface modding: "the effects
  of base game's GUI are hard-coded", new elements "will not be populated with data". No define
  about tabs (NInterface only has offsets for the ship filters).
- **Already scriptable, stays vanilla:**
  - whether a design may be produced at all: `is_buildable`, `can_be_produced` (the list calls it,
    `FUN_140cf1470`, walking archetype/parent), research, the "show outdated" box;
  - grouping and filtering of **existing** lines: `interface_category` (six fixed values with one
    `show_*` checkbox each in `countryproductionlineview.gui`);
  - the buttons' look, position and tooltip: `countryproductionlineview.gui` (`infantry_button`,
    `tank_button`, `aircraft_button`, `naval_button`, each with a `_glow` icon; tooltips are
    commented out, `pdx_tooltip` works);
  - the vanilla trick to get an equipment into a tab: an extra type (towed artillery is
    `type = { artillery infantry }`).
- **Mods:** BlackICE, Millennium Dawn, TNO, Kaiserreich-family, The Fire Rises, Darkest Hour (all
  installed as Workshop items) override `countryproductionlineview.gui` and keep exactly the four
  tabs. None has a fifth.

## O2: engine findings (1.19.5)

- **Buttons** (`FUN_1417d8f10`, the view's setup): looked up by name, stored at view `+0x2758`
  (tank), `+0x2760` (infantry), `+0x2768` (air), `+0x2770` (naval); glow icons at `+0x2788..+0x27a0`.
  Clicks go to four thunks, each a hard-coded type mask:
  | thunk | button | mask (click) | window |
  |---|---|---|---|
  | `FUN_1417d7020` | infantry | `0x80080038` | land/air list `+0x2720` |
  | `FUN_1417d7080` | tank | `4` (armor) | `+0x2720` |
  | `FUN_1417d6ff0` | air | `0x1f0037fc00` | `+0x2720` |
  | `FUN_1417d7050` | naval | `0x80004003c1` | naval list `+0x2728` (dockyards) |
  All call `FUN_1417d6e10(view, mask, naval, window, button)`: it stores the mask at window `+0x1120`
  (and the naval flags at `+0x112d/+0x112e`), refreshes the window (`FUN_141e3fb00`) and the buttons.
- **The list** (`FUN_141e3c020` for land/air, `FUN_141e3cd40` for naval, both called by
  `FUN_141e3fb00` with the country's variant array): a variant is listed when its type is buildable
  (`+0x445`), `can_be_produced` passes, it isn't outdated (or "show outdated" is on), its modules are
  available, and **`variant+0x408 & window+0x1120` is non-zero**. `+0x408` is the design's type
  mask (archetype types plus modules' `add_equipment_type`). So the tab is the type, nothing else:
  pure `artillery` / `anti_tank` match no tab and are listed nowhere (N3 probes on the designer
  branch). `FUN_141e3d660` adds a second kind of entry to the same window by the same mask (from
  country `+0xf68 +0x130`, matched through `TypeMask`; not identified yet).
- **Button state** (`FUN_1417d66b0` -> `FUN_1417d8cc0(button, glow, open button, mask)` per tab,
  enable masks: infantry `0x80000038` (without bit 19), tank `4`, air `0x1f0037fc00`, naval
  inline): enabled if the country has a variant with that mask; glow if one is new (`+0x426`) and
  buildable; frame "selected" while open. `FUN_1417d25c0(mask)` checks military factories (dockyards
  for naval) and **asserts on any other mask**, so a new tab can't go through it.
- **Changing an existing line's equipment** (`FUN_1417d27d0` / `28d0` / `29e0`, from the line item):
  opens the same window with the line's own mask (`+0x2248` of the line item).
- **Adding the line** (`CAddProductionLineCommand`, vtable `0x142a0fbc8`; validate `FUN_1411edb10`):
  checks the country, that it owns the variant (`FUN_140c2cad0`) and the conversion source. **No tab
  or type mask check.** The tab is UI only: nothing synced, the AI never uses it.
- **Other users of the button names:** `FUN_141d285e0` / `FUN_141d288e0` (`infantry_button`,
  `naval_button`) and `FUN_142063990` (`naval_button`) are other views; not part of this.
- **Binding a click** on a button the game doesn't know: the loader already does it
  (`CButtonWrapper`, `kSigButtonWrapperCtor`, province_buildings).

## O3: what is hard-coded (loader material) and what isn't

| Hard-coded in the exe | Scriptable (not the loader's job) |
|---|---|
| which types each of the four tabs lists (masks in the click thunks) | buttons' sprite, position, tooltip, glow icon (gui) |
| exactly four tabs (four names bound in setup) | whether something can be produced (`can_be_produced`, `is_buildable`) |
| button enabled / glow by the same masks | existing-line grouping and filters (`interface_category`) |

## O4: first proposal (2026-11-15, replaced by O5)

A file `common/hoi4_loader_production_tabs/*.txt` with vanilla tab keys (`infantry`, `armor`,
`air`, `naval`) and new tabs (`button`, `glow`, `equipment = { archetypes }`); a listed archetype
would **move** (show only in that tab). Owner: the file and the shape are fine, but a fixed "move"
is a policy for one use case; the loader is general purpose, so every behaviour has to be the
mod's explicit choice. `types = { ... }` later; archetypes first.

## O5: design (owner's decisions, 2026-11-15)

**Open points of O4, resolved:**
- `FUN_141e3d660` is the window's "available MIOs" counter (`INDUSTRIAL_ORG_AVAILABLE_MIOS`,
  window `+0x1170`): MIOs whose equipment types meet the window's mask. It keeps counting by type.
- The toggle (`FUN_141e3d120`): a click closes the window when it is open with the same mask. A
  new tab's mask is its equipment's mask union plus one bit of its own (bits 63 down, never an
  equipment type), so tabs never share a mask, and the MIO counter and the ship filters
  (`FUN_141e3c410`) still see the real types.

**Syntax** (`common/hoi4_loader_production_tabs/*.txt`, engine-tier feature `production_tabs`):
```
# The vanilla tabs are infantry | armor | air | naval; any other name is a new tab.
artillery_tab = {
    button = artillery_tab_button        # required for a new tab: a buttonType in the production view
    glow = artillery_tab_button_glow     # optional iconType, shown while a design of the tab is new
    add = { artillery_equipment anti_tank_equipment anti_air_equipment }
}
infantry = {
    remove = { artillery_equipment anti_tank_equipment anti_air_equipment }
}
```
- **A design is in a tab** when its archetype is in the tab's `add`, or (vanilla tabs) its type
  matches the tab as in vanilla; and its archetype is not in the tab's `remove`. `remove` wins.
  Nothing moves by itself: copy = `add`, move = `add` here plus `remove` there.
- **Archetypes by exact name.** `duplicate_archetypes` copies are archetypes of their own (vanilla's
  `light_tank_destroyer_chassis`, ...): listed separately. An archetype may be in any number of tabs.
- **Merging:** the same tab in several files or mods merges its `add` / `remove`; for `button` and
  `glow` the first definition (load order) wins, a different later one is logged.
- **The button** is the mod's, in `countryproductionlineview.gui` (sprite, position, `pdx_tooltip`,
  as for the vanilla ones); found by name anywhere in the production view. Missing: logged, the tab
  off. The vanilla row has room for one more button (x = 265).
- **Window:** a new tab whose archetypes are ships opens the dockyard list, otherwise the military
  list. An archetype of the other kind (a ship in a land tab, a gun in `naval`): logged, skipped.
- **Button state, every tab** (vanilla ones now by the same membership): enabled when the country
  has a design of the tab, glow while one is new, "selected" while open; off without military
  factories (dockyards for naval), as vanilla.
- **Stays vanilla:** research, `can_be_produced`, `is_buildable`, outdated filter, the designer
  button on each entry, the list a line's equipment button opens (by the line's types), existing
  lines' grouping (`interface_category`). UI only: the add-line command doesn't check the tab.
- **Later, if wanted:** `types = { ... }` next to the archetype lists.

**Hooks:**
1. `FUN_1417d8f10` (view setup, post): find each new tab's button and glow by name, bind the click
   (`CButtonWrapper`).
2. Click: `FUN_1417d6e10(view, tab mask, naval, window, button)`, as the vanilla thunks do.
3. `FUN_141e3c020` / `FUN_141e3cd40` (the land/air and naval list builders): when the window's mask
   is a tab's (vanilla or new), call the original with a filtered copy of the variant array (the
   tab's members) and the window's mask set to all bits for that call; any other mask (a line's
   equipment button) runs unchanged.
4. `FUN_1417d8cc0` (one vanilla button's state): replaced by the membership version when vanilla
   tabs have `add`/`remove`; `FUN_1417d66b0` (all buttons, post): the new buttons' state.
- Patterns: the four click thunks (their masks give the vanilla tab table), the two list builders
  (mask test shape), the button-state functions, the setup (button name `lea`s). Unique on 1.19.5
  and 1.19.4.2.

## O6: implementation and in-game test (2026-11-15)

**Code** (as O5): `src/production_tabs.cpp` (parser, merge; `tests/production_tabs_test.cpp`, 29
checks), `src/plugin_production_tabs.cpp` (definitions, archetype names resolved before game entry,
the membership answer), `src/engine_production_tabs.cpp`.
- Resolve reads everything from the game's own code: the four buttons and glow icons by name from
  the setup's lookups (`kCodePtabFindA/B/C`), each click thunk's mask, window and naval flag, each
  state call's mask and glow; the state function's design loop (`+0xf68` -> `+0xa0`/`+0xac`, design
  mask `+0x408`, new `+0x426`, type `+0x3f0` (= production_data's), buildable `+0x445`), its enable /
  disable / frame slots (`0x298`/`0x2a0`/`0xb0`, frames 2 open / 1 / 3) and the glow's show / hide
  (`0x78`/`0x80`, flags `+0x75` bit `0x10`); the lists' mask test (window `+0x1120`).
- New buttons are found by name in `production_win_top`, then `military_tab`, then the view's root
  (lookup slot `0x68` buttons, `0x88` icons, `0x1b8` containers; a missing name gives a placeholder,
  compared against a probe with a name that can't exist). A click goes through `CButtonWrapper`
  (`Engine::BindButtonClick`, shared with province_building_removal), never freed.
- Lists: for a tab's mask, the original runs with the tab's members (a filtered copy of the design
  array) and the window's mask set to all bits for that call. A list never shows designs of the
  other window (naval mask bits).
- First run: `the production view's container lookups have an unexpected shape`, feature off,
  vanilla tabs (the second lookup is 0x5d bytes after the first and 0x2f long: SigFindIn 0x80 was too
  short, whole match needed; now 0x100). The fail-safe worked as intended.

**In-game test** (1.19.5, Germany 1936, branch build, test mod only, its tabs file; for the new tab
the installed test mod had a generated copy of `countryproductionlineview.gui` with the two elements
of MODDING.md at x = 265, not in the repo; screenshots):
1. `loader.log`: `1 new tab(s), 2 vanilla tab(s) changed`, `button hoi4_loader_test_guns_button bound
   (with glow)`, per tab `4 removed` / `1 added` / `4 added`; no ERROR, no fault.
2. Infantry: armored car, Karabiner 98k, civilian train, support equipment, truck; no towed
   artillery or AA (Germany has a towed artillery line, so vanilla lists it).
3. The new button (tooltip "Towed guns ...") opens a list with the 10.5 cm towed artillery and the
   2 cm FlaK 30 and shows "selected". Clicking the howitzer: the game's MIO choice, "produce without":
   line 22 "10,5-cm leichte Feldhaubitze 18" added, 20/28 -> 21/28 factories.
4. A second click closes the list; then infantry opens and the new button is back to normal.
5. After the decision "Unlock the test small arms": "Test Small Arms" in armor (with the tanks)
   and still in infantry (add only: a copy).
6. A line's own equipment button (the howitzer line) lists by the game's rule (infantry types and
   the guns), unchanged; a destroyer line lists ships.
7. Without the button in the GUI (first run of the generated file was broken): logged `the
   production view has no button ...; the tab is off`, the vanilla tab changes still applied.

**Offline:** check_signatures (5 new, unique) and check_code_shapes (6 new rows) on 1.19.5 and
1.19.4.2; smoke `2/149`. **Not tested:** multiplayer (UI only).

**Ship tab** (same day, owner's request; the test mod's `hoi4_loader_test_ships_tab`: submarines
moved out of `naval`, destroyers copied; its button in the local test GUI at the repair button's
place): the button opens the dockyard list (ship filters, "infinite" amount) with the Zerstörer
1934A, the Type VII and the two base designs; the naval list has no submarine any more and keeps
the destroyers. A Type VII line from the new tab: the game's MIO choice (HDW), then line 22 "Type
VII" on dockyards ("U-31"). No ERROR, no fault. Tested on a local merge of this branch with the
roles branch (both features together, not pushed).

## O7: types and conditions (owner's requests, 2026-11-15)

Owner's decisions on O6's list: a GUI injection feature no (the big mods are total overhauls and
incompatible anyway); `types` yes; a condition for showing a tab yes; filters for existing lines no.

### Types (`add_types` / `remove_types`)

**Finding.** The type names of `type = { ... }` are the game's equipment categories
(`script_enum_equipment_category`). `CategoryOf(const std::string*)` (`0x14100c8c0`) turns a name into
the category's mask bit (0 for any other name): it looks the name up as a token (default token
`0x4c17` = not found) and switches over the static token ids (`FUN_14100c900`; armor `4`, infantry
`0x20`, motorized `8`, artillery bit 28, anti_tank bit 29, the masks the tabs and designs use). The
game uses it for MIO equipment keys and `equipment_bonus` (`FUN_14100c750`, `FUN_140e247b0`). So no
name table in the loader: `kSigPtabTypeByName` (unique on 1.19.5 and 1.19.4.2; both default token
immediates equal), called with an engine string. Checked at first use: `armor` must give exactly
the tank tab's mask and a made-up name 0, else `add_types` / `remove_types` are logged as unavailable.

**Rule** (the plugin's answer per design): an archetype in `remove` -> out; in `add` -> in; the
design's types (its archetype's and its modules' `add_equipment_type`, `+0x408`) meet
`remove_types` -> out; meet `add_types` -> in; else the game's own answer. The more specific entry
wins, and within a level `remove` wins. Lists merge across files and mods like the archetype lists.

**In game** (1.19.5, Germany 1936, combined test build): `motorized` resolved to `0x8`;
`infantry = { remove_types = { motorized } }` left Karabiner 98k and the civilian train in the
infantry list; the truck, the armored car (`type = motorized`) and support equipment (`type =
{ infantry motorized support }`) left it, as their types say. With `armor = { add_types = { motorized } }`
(the test mod) the three show in the armor list next to the tanks: a move by type.

### Conditions (a tab only for some countries, after a tech, ...)

**What the game has.** Scripted GUIs (`common/scripted_guis`, `_documentation.md` there) can attach
to the production screen: `parent_window_token = production_tab`, with `visible = { <trigger> }`
and per element `<name>_click_enabled` triggers. That would make conditions vanilla: the mod puts
its tab button in a scripted GUI, the loader only binds it.

**Test** (local test mod only, not in the repo): a scripted GUI `parent_window_token =
production_tab`, `visible = { tag = GER }`, with a button. The button shows on the production
screen for Germany. The loader does not find it: not at the view's setup (the scripted GUI comes
later), and not on later lookups either (a retry on every button update was added: it stays, as it
is cheap and lets a late button work), neither by name in `production_win_top`, `military_tab` or
the view's root, nor inside its window (`window_name`) looked up the same way.

**Why.** Scripted GUIs live in `CScriptedWindowManager` (created by the in-game UI at `+0x2c8`,
`FUN_140bb4940`; windows built by `FUN_140bdbb20`: an array at manager `+0x20`, count `+0x2c`, each a
`CScriptedWindow` of 0xc10 bytes with its template at `+0xe8`, the template's `window_name` at `+0x30`).
`CScriptedWindow` is not a `CContainerWindow` (its own short vtable `0x1429cb358`; slot `0x68` is not the
container's lookup), so the named lookups the loader uses don't reach into it. Reaching its
elements needs more analysis (how it holds its GUI tree), and holding the manager safely needs its
lifetime (hook after its build; it dies with the in-game UI).

**Options for the owner:**
1. Finish the scripted GUI path: full vanilla triggers and the mod's own position for the button;
   the most analysis (the scripted window's element tree, the manager's lifetime).
2. A loader key reading a **flag**: `visible_flag = <country flag>` (and/or a global flag) for new
   tabs and the vanilla ones (hidden when the flag is missing). Any script can set the flag with any
   trigger logic (focus, decision, on_action); small analysis (where a country keeps its flags).
3. A loader key naming a **scripted trigger** the loader evaluates for the player's country:
   `visible = my_scripted_trigger`. Full trigger power without the scripted GUI, but the loader needs
   to call the game's trigger evaluation with a country scope (not done before; medium analysis).

## O8: `visible` = a scripted trigger (owner's choice: option 3, 2026-11-15)

**Findings** (1.19.5, same on 1.19.4.2):
- Scripted triggers are `CScriptedTriggerTemplate`s (`common/scripted_triggers`), each an AND trigger
  itself (its vtable's evaluate slot 22 is `CAndTrigger`'s), name std::string at `+0x60`, "valid"
  byte at `+0x58`. The database (`CScriptedTriggerTemplateDatabase`) is a global (`0x1433dd4a0`);
  `Find(db, const std::string* name)` (`0x140b07e20`) returns the template or a dummy whose valid byte
  is 0.
- The trigger parser uses exactly that for `<name> = yes` (`0x14059771c`): `mov r15, [db]` ...
  `Find(r15, &name)`, then `test r15; cmp byte [r15+0x58], 0` before building a `CScriptedTrigger`
  (`new 0x68`, ctor `0x14143d880`: template at `+0x60`). `kSigPtabScriptedTrigger` matches from the db
  load to the Find call; `kCodePtabScriptedValid` (SigFindIn 0x100) the valid test.
- `CScriptedTrigger::Evaluate` (RTTI slot 22, `0x14143e120`): `template->vtable[0x18](template, scope)
  == (yes/no byte +0x58)`. `kCodePtabScriptedEval` there gives the template field and the slot.
- A country scope: the `CEventScope` constructor and SetCountry the loader already has (player_scope,
  on_game_loaded). For a UI condition it is built with seed 0, **not** through SyncedRandom (that
  RNG is checked for multiplayer sync; a UI call there would desync).

**Design:**
```
artillery_tab = {
    button = artillery_tab_button
    visible = my_artillery_tab_visible   # a scripted trigger; ROOT/THIS = the player's country
    add = { ... }
}
naval = { visible = has_navy_tabs }      # the vanilla tabs too
```
- The button (and its glow) hides while the trigger is false for the player's country, shows again
  when it is true. Evaluated when the production view sets its buttons up and on every update of
  their state (the game's own moments), so it follows changes when the screen updates.
- No `visible`: always shown (as now). An unknown or invalid scripted trigger name: logged when the
  game starts, the condition ignored (the tab shows).
- Only the button: a hidden tab's list that is open stays open until closed; the add-line command,
  saves and multiplayer are untouched (the condition is evaluated locally, UI only).
- Merging: `visible` like `button`: the first definition wins, a different later one is logged.
- Fail safe: no signature: `visible` logged as unavailable, tabs always shown; a fault while
  evaluating: the feature's usual fault path (game tabs from then on).

**Implementation and in-game test** (2026-11-15):
- `Engine::WithCountryScope(tag, fn, ctx, &result)` (engine.cpp): a CEventScope with seed 0, ROOT and
  THIS the country (SetCountry), under SEH. The tabs call the template's evaluate entry in it.
- First run: `no scripted trigger ... ; the tab always shows`. A diagnostic showed the Find pointer
  outside every module: the call's offset in the signature was 0x55, the E8 is at +0x51 (the
  `4C 8B F8` after it is at +0x55). The fault guard caught it (returned "not found"). Fixed; the
  resolver and check_code_shapes.py now also require the E8 there.
- In game (1.19.5, Germany 1936, combined test build): `visible while hoi4_loader_test_tabs_visible`
  for the guns tab and the naval tab; both buttons show. Decision "Tabs: hide the guns and naval
  tabs" (sets the country flag): reopened, both are gone, the other tabs (infantry, armor, air, the
  ship tab) stay. "Tabs: show them again": both back. No fault, no ERROR.
- Offline: both checkers on 1.19.5 and 1.19.4.2 (one more signature: smoke `2/151`); 37 unit checks.

## O9: `enabled` = a scripted trigger (owner's choice, 2026-11-15)

The last addition to the tabs on this branch. Next to `visible` (hide the button), `enabled` keeps
the button but greys it out, e.g. a tab that is seen from the start and unlocks with research.

**Findings:** nothing new. The pieces are O2's (the disable slot, the disabled frame `3`, the glow
hide) and O8's (scripted trigger lookup, evaluation in a country scope with seed 0).

**Design:**
```
rocket_tab = {
    button = rocket_tab_button
    enabled = my_rocket_tab_enabled   # a scripted trigger; ROOT/THIS = the player's country
    add_types = { ... }
}
air = { enabled = my_has_air_tabs }   # the vanilla tabs too
```
- While the trigger is false the button is disabled (the game's own disabled look, as for a tab
  without designs or factories) and its glow is hidden. True: the button's normal state (enabled
  when the country has a design of the tab, else disabled, as now).
- `visible` wins: a hidden button stays hidden whatever `enabled` says. Both may be set.
- Evaluated at the same moments as `visible` (each update of the buttons' state), after the game's
  or the loader's own state for the button, so it only ever disables.
- The open tab: a tab whose list is open keeps its "selected" look and its list until closed (as
  `visible`). A click on a disabled new tab's button is also refused in the loader's click handler
  (the vanilla buttons don't click while disabled).
- No tooltip of its own: the button's `pdx_tooltip` is the mod's and can't depend on the trigger;
  a mod that wants to explain the lock says so in the tooltip text.
- Unknown trigger name, merging, unavailable signature, faults: as `visible` (logged; the tab stays
  enabled; first definition wins; the feature's fault path).
- Engine API: `PtabCondition_t` gets the condition kind (`kPtabVisible`, `kPtabEnabled`).

**Implementation and in-game test** (2026-11-15):
- `ConditionHolds(tab, kind)` evaluates either condition (O8's path); `ApplyConditions` runs after
  the button's state: `visible` first, then, for a shown button that isn't the open one, a false
  `enabled` calls the disable slot, sets frame 3 and hides the glow. The new tabs' click handler
  refuses a disabled tab unless its button is the open one (kept from the last state update), so
  an open tab still closes.
- In game (1.19.5, Germany 1936, combined test build): `enabled while hoi4_loader_test_tabs_enabled`
  for the air tab and the ship tab; all six buttons enabled. "Tabs: lock the ship and air tabs":
  reopened, both show the disabled look, the others are unchanged; clicking either opens nothing.
  "Tabs: unlock them": both enabled again, the ship tab opens the dockyard list. No fault, no ERROR.
- Offline: 40 unit checks (3 new), smoke OVERALL PASSED; no new signatures.

# Part P: province terrain (`province_terrain`, investigation)

Owner's request (2026-11-15): script changes a province's terrain type at runtime, e.g. a decision
turns a plains province into marsh. Branch `feature/province-terrain`.

## P1: what vanilla and the wiki have

- **Two layers** (wiki, Map_modding): the gameplay terrain of a province is the category in
  `map/definition.csv` (`114;40;15;15;land;false;plains;1`): "This does not change the
  appearance of the province, just the terrain it's assigned". `map/terrain.bmp` (with the atlas
  textures) is only the look: "This does not change the actual province terrain".
- **Categories** (`common/terrain/*.txt`, `categories = { ... }`; vanilla: unknown, ocean, lakes,
  forest, hills, mountain, plains, urban, jungle, marsh, desert, water_fjords, water_shallow_sea,
  water_deep_ocean): `movement_cost`, `attrition`, `combat_width` / `combat_support_width`,
  `units = { ... }` (unit modifiers, e.g. attack), `supply_flow_penalty_factor`,
  `truck_attrition_factor`, `enemy_army_bonus_air_superiority_factor`, `match_value`,
  `ai_terrain_importance_factor`, `buildings_max_level`, a modifier block (any province modifier),
  `is_water` (seas and lakes only), `naval_terrain`, `color` (the simplified terrain map mode).
- **No effect** changes a province's terrain. The only effect mentioning terrain is
  `start_border_war`'s `terrain_factor` (a combat factor).
- **Triggers:** `has_terrain = marsh` (country scope: "has any provinces of the specified
  terrain"), `is_fighting_in_terrain` (combatant scope), `state_and_terrain_strategic_value`
  (state). **None checks one province's terrain.** HOI4 has no province scope; provinces are
  passed by id (`controls_province = 1239`, `province = { id = ... }`).

## P2: engine findings (1.19.5, Ghidra on the copy)

- **Where a province's terrain is:** `CProvince+0xb8` is the map province (already used:
  pixel rect `+0x88`, neighbours `+0x70`, spans `+0x58`, NOTES M); its `+0xa8` is the
  `CTerrainType*`. 61 reads of `province->+0xb8->+0xa8` in about 48 functions (combat, movement,
  supply, AI, the masks below, UI). They read the pointer when they need it, so changing it
  changes what they see, except the copies below.
- **The terrain type** (`CTerrainType`, vtable `0x142a3b470`): `+8` name token, `+0x10` valid,
  `+0x88` category index, `+0x8c` its bit in the masks below, more values from `+0x60` on (fixed
  point, parsed by token in `0x1414db9d0`; the field per key to be mapped from live objects).
- **The database** (`CTerrainDatabase`, getter `0x1402473c0`, global `0x1433dd4f0`): `+0x40`
  array of `CTerrainType*`, count `+0x4c`, index 0 the default. `has_terrain`'s parser
  (`CHasTerrainTrigger` slot 5, `0x1404545b0`) looks a name up exactly so: the parsed token
  against each entry's `+8`, from index 1. The loader can do the same with `Intern(name)`.
- **Copies (caches) of a province's terrain:**
  1. **State mask** `state+0x860`: OR of its provinces' terrain bits, built when provinces join
     (`0x140717f20`, `0x140719940`).
  2. **Country mask** `country+0x15f8`: OR of its states' masks; rebuilt in `0x140745f60` when
     the dirty byte `country+0x15f2` is set. `has_terrain`'s evaluate (`0x1403f72a0`) reads only
     this mask.
  3. **Battles:** `CCombat::SetLocation` (slot 17 of `CCombat`, `CLandCombat`,
     `CLandBorderWarCombat`, `0x14147faa0`) stores the province at `+0x38` and its terrain at
     `+0x48` when the battle starts; `is_fighting_in_terrain` and the battle read that copy. A
     running battle keeps its terrain until it ends.
  4. **Supply:** `CSupplySystem` recomputes flows only for provinces on its dirty lists (NOTES I1);
     the loader already marks provinces dirty for railways (`engine_railway.cpp` `FinishChange`).
- **To check in game** (not settled statically): whether the terrain's province modifiers
  (attrition and the modifier block) are copied into the province's modifiers at load, and
  whether the pathfinder or the AI keep per-province terrain costs between updates.
- **Threads:** script effects run on the main thread in serial code (NOTES "Threading model"),
  never inside a parallel section. A change made inside the effect happens at the same tick on
  every machine in multiplayer.

## P3: what is hard-coded (loader material) and what isn't

- Hard-coded: the province's category comes only from `definition.csv` at map load; nothing in
  script changes it, and no trigger reads one province's terrain. So the change, the caches and a
  per-province trigger are loader material.
- Not loader material: the categories themselves (`common/terrain`, mods add their own), what a
  category does (its values), when a change happens (mod script: decisions, events, focuses).

## P4: proposal (for the owner's decisions)

```
set_province_terrain = { province = 1234 terrain = marsh }   # several `province = ` allowed
reset_province_terrain = { province = 1234 }                 # back to definition.csv's
# trigger, with the guard as every native trigger:
hoi4_loader_feature_province_terrain = yes
province_has_terrain = { province = 1234 terrain = marsh }    # the current terrain, also vanilla's
```
- **Categories:** any land category from `common/terrain` (vanilla's and mods'). Water categories
  and water provinces (sea, lake) are refused with a log line: land/sea is a different layer
  (naval movement, coasts, strategic regions).
- **Takes effect at once, inside the effect:** the province's terrain pointer, then the caches:
  its state's mask, the countries' masks (dirty byte), the supply dirty list. New battles use the
  new terrain; **running battles keep theirs** until they end (as their own copy works).
- **Storage: a global flag per changed province**, `hoi4_ptr_<province>_<category>`, as
  `region_names`: the effects only manage these flags and change the terrain. On loading a save
  (and at game start), the loader applies the flags before the game runs. Without the loader
  the flags are inert and the province has its `definition.csv` terrain: saves stay vanilla.
- **Multiplayer:** this changes the game simulation (movement, combat, supply), so every player
  needs the loader and the mods, as with `equipment_designers`' `xp`. Since the change is made
  in the effect (serial, same tick everywhere) and at load from saved flags, it is deterministic.
- **What doesn't change: the map's look.** Trees, ground textures and the terrain map mode come
  from `terrain.bmp` and the atlas, which the game turns into textures at start. The province
  window and tooltips show the new category; the map still looks like plains. Changing the look
  would be a separate, much bigger feature (the game has a debug path that rebuilds the world
  texture from the terrain bitmap, unexplored).
- **Buildings:** a lower `buildings_max_level` of the new category doesn't remove levels already
  built (to check what the game does with levels above the maximum).
- **Fail safe:** without its signatures the feature is off, the commands don't exist (parse
  errors as for every native command), `hoi4_loader_feature_province_terrain` is `no`.

**Open decisions for the owner:**
1. The map's look stays (only gameplay and the UI's terrain name change); a visible change would
   be a later, separate feature. OK?
2. Running battles: keep their terrain until they end (recommended, as the game's own copy), or
   also switch them?
3. Extras: a `state = 42` form (every land province of a state) and a trigger "the province's
   terrain was changed" — wanted?

## P5: design (owner's decisions, 2026-11-15)

1. **The map's look stays**; a visible change is a separate feature later.
2. **Running battles switch at once**: the battles in the province get the new terrain too (their
   copy at `+0x48`), as it would be in reality.
3. **No "every land province of a state" form; instead a terrain filter, `if_terrain`**, and a state
   trigger. The states are picked by vanilla's own state scopes (`42 = { }`,
   `every_owned_state = { limit = { ... } }`, `random_state`, ...), the provinces in them by their
   current terrain. No "changed" trigger. (`from` was dropped as a name: `FROM` is a vanilla scope
   keyword.)

```
# effects
set_province_terrain = { province = 1234 terrain = marsh }              # one or several provinces
set_province_terrain = { province = 1234 if_terrain = plains terrain = marsh }   # only if plains now
42 = { set_province_terrain = { if_terrain = plains terrain = marsh } } # state scope: if_terrain required
set_province_terrain = { state = 42 if_terrain = plains if_terrain = forest terrain = marsh }
reset_province_terrain = { province = 1234 }   # back to definition.csv's terrain
reset_province_terrain = { state = 42 }        # every changed province of the state (or the state scope)

# triggers (with the guard, as every native trigger)
hoi4_loader_feature_province_terrain = yes
province_has_terrain = { province = 1234 terrain = marsh }
state_has_terrain = { terrain = plains }       # state scope or state = 42: any province of it has it

# e.g. every owned state with plains turns them into marsh
every_owned_state = {
    limit = { hoi4_loader_feature_province_terrain = yes state_has_terrain = { terrain = plains } }
    set_province_terrain = { if_terrain = plains terrain = marsh }
}
```
- **Which provinces:** `province` (repeatable) or the state (`state = N`, else the state scope).
  Both given: the provinces only. A state without `if_terrain` is refused (logged; nothing
  changes), so a state is never switched wholesale by accident. `if_terrain` (repeatable) filters
  either form by the province's current terrain.
- **`terrain`:** a land category from `common/terrain` (vanilla's or a mod's). Water categories and
  water provinces are refused; a province already of that terrain is left as it is.
- Everything else as P4: the change inside the effect (pointer, state and country masks, supply
  dirty, and now the province's battles), global flags `hoi4_ptr_<province>_<category>` as storage
  applied at load, multiplayer needs the loader everywhere, saves vanilla-safe, fail safe.

## P6: implementation and in-game test (2026-11-15)

**Live layout** (a temporary diagnostic dump of the terrain database and seven provinces, 1.19.5):
- The database has 15 entries: index 0 a default object of another class, 1..14 vanilla's
  categories in file order. `CTerrainType`: `+8` name token, `+0x10` valid, `+0x60` movement_cost,
  `+0x68` / `+0x70` combat width / support width, `+0x78` ai_terrain_importance_factor, `+0x88`
  index, `+0x8c` bits, `+0x98` match_value, `+0x1f0` supply_flow_penalty_factor (all x100000).
- `+0x8c` holds the category's own bit and, ORed in by the parser, `is_water` as `0x2` (token
  `0x28b2`; `naval_terrain`'s branch ORs `0x1` the same way). Ocean `0x1002`, lakes `0x2`, the
  water_ categories `0x82` / `0x102` / `0x202`. So a byte pattern can't tell the two flags apart:
  the water bit is found per game as the bit every sea province's category has (sea provinces
  have no state, `province+0xc0` null), and the state masks are checked against the provinces.
- `province+0xb8` (the map province) is the same object as the static map entry (`map data`
  array, NOTES M14), so a category can be read and restored without a game.

**Implementation:** `engine_terrain.cpp` (5 signatures, cross-checked), `plugin_province_terrain.cpp`.
Shared: `Engine::ProvinceById`, `MapProvinceById`, `StateObjectOwner`, `StateObjectProvinces`,
`ProvinceCombatObjects`, `SupplyProvinceChanged` (railways' supply notify slot). Native API: Token
parameters may repeat (`if_terrain`).

**Finding: the game builds the state masks before `OnGameEntering`.** First in-game run, a second
game in the same session (after changing 11 states): the self-check found "11 of 1081 state terrain
masks differ", exactly the changed states, and switched the feature off (fail safe). The restore
now records the provinces it put back; after the entry the self-check skips their states and the
plugin refreshes them (`SetProvinceTerrain` with the current category: masks, battles, supply).

**In-game test** (1.19.5, branch build on main, test mod):
1. Germany 1936: resolve line and `14 categories, water bit 0x2 (3141 sea and 10272 land
   provinces), 1081 state masks match`; the four commands registered, guard yes.
2. "Terrain: status": Brandenburg has Plains (yes), Marsh (no), 6487 Jungle (no), `has_terrain =
   jungle` (no), Brandenburg Urban (yes).
3. "Brandenburg's plains become marsh": `state 64: 4 province(s) -> marsh`; the map tooltip west of
   Berlin reads "A Marsh province in Brandenburg" (Vorpommern next to it still Plains).
4. "province 6487 becomes jungle": status: plains no, marsh yes, 6487 jungle yes, `has_terrain =
   jungle` yes (the country mask follows at once).
5. 11 Jan: "Ethiopia becomes marsh": 33 provinces in 11 states, 4 battles switched (Germany has no
   intel on them). Saved (`GER_1936_01_11_05`).
6. Same session, new game as Italy (with the fix): `1081 state masks match`, 0 flags. An Italian
   attack in Eritrea: the battle window shows Hills, combat width 70 (+35). "Ethiopia becomes marsh"
   with the window open: 2 battles switched; the width shows 50 at once, the terrain tooltip
   "Marsh" with marsh's effects (attack 60%, width 50, division attrition +35%, sickness +100%,
   truck attrition +400%, supply flow -16%, movement x2.00); reopened, the picture is a marsh.
7. Same session, the Germany save loaded: `1071 state masks match` (10 skipped), `33 province(s)
   restored`, `save loaded: 37 province(s) changed by saved flags`; status as after step 4.
8. "invalid uses": water category, sea province 4 (skipped), state without if_terrain, unknown
   category: each logged, nothing changed.
9. "reset every state" (an every_state loop over 1081 states, about 20 ms): all 37 provinces back,
   status as in step 2, the decisions that need plains visible again. It logged a line per state;
   now only uses that change something are logged.

**Offline:** both checkers on 1.19.5 and 1.19.4.2 (160 signatures), smoke `2/160` OVERALL PASSED,
native_script_test 237 (the repeated Token), all unit tests.

**Not tested:** multiplayer; the supply network's values after a change (the province is notified
as for railways); the AI's behaviour; 1.19.4.2 in game.

# Part Q: on_actions for engine events (`engine_on_actions`, investigation)

Owner's choice (2026-11-15): on_actions for moments vanilla fires none for, so mods stop polling
with daily checks. Branch `feature/engine-on-actions`.

## Q1: what vanilla has

Vanilla's on_action files use: on_startup, on_daily/weekly/monthly, war and peace, factions,
puppets, annexation, capitulation, civil wars, coups, elections, government changes, state control
(`on_state_control_changed`), unit leaders (created, promoted, level up, won/lost combat), aces,
operatives, MIOs (`on_mio_tech_research_completed` is the MIO's research, not the country's),
nukes, paradrops, naval invasions, border wars, peace conferences, special projects.
**Nothing for:** a construction finishing, a technology researched, a division finishing training
or destroyed, a battle starting or ending for the countries in it, equipment produced. On_action
keys are dynamic (NOTES D1): a mod's `on_xyz = { ... }` is parsed with or without the loader, so
firing is all the loader has to do.

## Q2: engine findings (1.19.5, Ghidra on the copy)

**Firing (already there, Part D):** `Engine::FireOnAction(name, tag)`: a CEventScope seeded from
the synced RNG, ROOT = the country, then the list's events, random events and effect. Limits: the
name at most 15 characters (short string), only a country scope.

**Where to fire: after the hourly tick.** `CHourlyTickCommand::Execute` calls `CGameState::Update`
(`FUN_1401dd370`: hourly, daily, weekly, monthly parts). It is a command, so it runs at the same
point on every machine, on the main thread, serial. Some events happen inside loops a mod's effect
could change (the construction loop walks the line list; `add_building_construction` appends to
it), and some may happen in parallel sections. So: **collect** each event where it happens (a
locked queue of plain data: kind, tags, ids, tokens) and **fire** them after `CGameState::Update`
returns, sorted into a fixed order (kind, then the ids), the same on every machine whatever thread
recorded them.

**Data for the script.** A scope carries a country, state, character, unit, ... but not a province,
a building type or a technology. Temp variables are thread-local (`set_temp_variable` writes the
table at TLS+0x30, `FUN_1405969d0`); when the engine clears them was not traced. Cleaner: while the
loader fires an event it keeps the event's data, and native commands read it: numeric values that
are also game variables (`hoi4_loader_event_province`, `..._level`) and token triggers
(`hoi4_loader_event_building = { type = infrastructure }`). Elsewhere they read 0 / false.

**Hook points found:**
- **Construction finished (one level):** `CBuildingProductionLine` (vtable `0x1429f8268`) slot 24,
  the daily step (`0x140feec60`, from `production.daily_serial` `0x140ed8390`); per level done:
  `vtable[0x98](line, 1)`, `CBuilding::SetLevel(building, level + 1, notify)` (`0x141163f20`), then
  `FUN_140edba60(construction, building)`, the per-level completion (country `construction+0x2a8
  -> +8`, building type `building+0x1e0`). Its other caller `0x140ed0520` is probably instant
  construction (to check). Railways are their own line class (Part H).
- **Technology researched:** `FUN_140f5ffe0(status, level)` sets a technology's researched level
  (`+0x174`; status `+0x160` the template, `+0x158` the owner). Every way to get one goes there:
  research, `set_technology` (`0x1403382a0`), inheriting, the history setup at game start; so the
  event is recorded only while a game runs and when the level rises. Whether research completes
  in a parallel section is to check (the queue covers it either way).
- **Battle started:** `CCombat::SetLocation` (slot 17, `0x14147faa0`, Part P) runs when a battle is
  set up; its creation in `CCombatManager` (vtable `0x1429cd318`) to trace.
- **Still to trace** (after the owner picks): battle ended (vanilla fires
  `on_army_leader_won_combat` there; `COnActionDataBase` slot 2 `0x140ac87e0` caches that list, the
  firing code reads the cached offset), division training finished (`CMilitaryDeployment`, vtable
  `0x1429da928`), division destroyed, equipment produced (the production line's daily step: daily
  per line, so frequent).

## Q3: what is hard-coded and what isn't

- Hard-coded: which moments fire on_actions. The loader adds moments.
- Not loader material: what happens then (the mod's on_action) and which events a mod listens to
  (an on_action nobody defines is not fired, `OnActionDefined`).

## Q4: proposal (for the owner's decisions)

```
# common/on_actions/my_mod.txt: ordinary on_actions, nothing to register
on_actions = {
    on_hoi4_loader_construction_finished = {
        effect = {
            # ROOT = the country, FROM = the state
            if = {
                limit = { hoi4_loader_event_building = { type = arms_factory } }
                ...
            }
        }
    }
    on_hoi4_loader_technology_researched = {
        effect = { if = { limit = { hoi4_loader_event_technology = { technology = basic_train } } ... } }
    }
}
```

| On_action | ROOT | FROM | Data |
|---|---|---|---|
| `on_hoi4_loader_construction_finished` | the country | the state | building type, level, province (province buildings) |
| `on_hoi4_loader_technology_researched` | the country | | technology, level |
| `on_hoi4_loader_battle_started` | each attacking country | the defender | province, state |
| `on_hoi4_loader_battle_ended` | each country in it | the other side | province, won / lost |
| `on_hoi4_loader_division_trained` | the country | | the division, template |
| `on_hoi4_loader_division_destroyed` | the country | who destroyed it | province |

- Fired after the tick in which it happened; only if some file defines the on_action; a cap per
  tick against runaway loops (logged); only after the game is entered (nothing from the history
  setup or from loading a save).
- **Multiplayer:** recorded from the simulation and fired after the tick in a fixed order, so every
  machine fires the same events in the same order (no setup to test with).
- Fail safe: an event whose hook point is not found on a build is not available (logged).

**Open decisions for the owner:**
1. Which events (the table, or others); a first round could be construction, technology and
   battles, then divisions.
2. The data readers as native commands (`hoi4_loader_event_*`), or per-type on_actions
   (`on_hoi4_loader_construction_finished_arms_factory`, ...) as well or instead.
3. Fired after the tick (recommended: safe and deterministic) rather than at the exact moment.

## Q5: design (owner's decisions, 2026-11-16)

1. **All the events** of the Q4 table.
2. **No `hoi4_loader` prefix** in the names (on_actions and the data commands): it is a loader for
   mods; the prefix is for files only. E.g. `on_construction_finished`.
3. **They behave like vanilla's on_actions in every way:** fired **at the moment** the thing
   happens (right after the engine function that does it, as vanilla fires e.g.
   `on_state_control_changed` inside the control change), only while a game runs (none from the
   history setup or while a save loads; vanilla fires only `on_startup` at the start), with the
   list's `events`, `random_events` and `effect`, and scopes like the closest vanilla on_action.
   Only where firing at that point could break the engine's loop (a mod's effect changing the list
   being walked) the event waits for the end of that loop, still in the same tick; each such case
   is noted.
- **A name vanilla takes later:** at start the loader checks that the game's executable does not
  name the on_action itself; if it does, the loader leaves it to the game (logged), so nothing
  fires twice.

## Q6: how vanilla fires with scopes, and where each event can fire (1.19.5)

**Vanilla's firing with FROM** (`on_state_control_changed`, `FUN_140a29290`; its twin
`FUN_140a28770`): three CEventScopes from `CEventScope(seed)` (`0x14057bdb0`), ROOT =
`SetCountry(scope, &tag, 1)` (`0x140581970`), FROM.FROM = `SetState(scope, state->[+0x58], 1)`
(`0x1405829a0`); the FROM chain is the `+0x20` pointer of each scope (ROOT's FROM = scope 2, its
FROM = scope 3); then `OnAction_Fire(db, list, &rootScope, 0)` (`0x140acaf60`, 85 callers).
`kSigEventScopeState` (at `0x140a2972c`): the second SetCountry call (E8 at `+0x11`) and SetState
(E8 at `+0x20`, the state id disp8 at `+0x1b`), unique on 1.19.5 and 1.19.4.2.
Long names: `FireOnAction` builds a short string (15 characters); the lists can be looked up once
per game with an engine-owned string (`ConstructEngineString`) and kept.

**One rule for "at the moment":** an event fires right after the engine function that causes it
returns, unless that happens inside an engine loop a mod's effect could break; such loops are
marked (a depth counter in their hooks) and the events recorded inside wait for the end of the
outermost marked loop, same tick. Not on the main thread (unexpected): kept until the next safe
point (after the hourly tick).

- **Construction:** recorded in `FUN_140edba60(construction, building)`. It runs inside the line's
  daily step inside `production.daily_serial` (`0x140ed8390`, per country; the loop re-reads the
  line array, bound = the count at its start). An effect that changes ownership could make the
  game cancel the line being stepped (used after its free), so `0x140ed8390` is a marked loop: the
  country's finished levels fire when its construction pass ends.
- **Technology:** recorded in `FUN_140f5ffe0(status, level)` when the level rises. The daily
  research runs serially on the main thread: `gamestate.daily` (`FUN_1401eae60`), after the
  parallel sections, loops over the countries calling `FUN_14072f220` (research update,
  -> `0x140f56740` -> `0x140f5dd50` -> `FUN_140f5ffe0`); the slot loop could be changed by an effect
  (`add_research_slot`), so `FUN_14072f220` is a marked loop. Other callers (`set_technology`,
  `0x14033d1f0`, the steal-tech effect `0x140338540`, ...) fire at once.
- **Battle started:** `CCombatManager` creates battles in 5 functions (callers of
  `province->AddCombat` `0x140eeaeb0`: `0x140c0a6a0`, `0x140c0b1e0`, `0x140c0b360`, `0x140c0b8d0`,
  `0x140c0d4c0`): allocate (`0xf8`), init with the sides (`0x141487890`), `SetLocation` (slot 17),
  add to the province. Fire after one returns. `0x14147e6b0` re-adds battles after a load (no
  event). Battle: sides at `+0x28` / `+0x30` (each with its units at `+0x20`, count `+0x2c`),
  province `+0x38`, terrain `+0x48`.
- **Battle ended:** `CLandCombat` (and `CLandBorderWarCombat`) slot 24 (`0x1413491a0`) =
  `OnBattleEnd(battle, loserSide, winnerSide)`: for each side's leader (side vtable `+0xe8`) it calls
  `FUN_140c748c0(leader, won, side)`, which fires vanilla's `on_army_leader_won_combat` (db `+0x60`,
  `won` = 1) / `lost_combat` (db `+0x68`; navy leaders `+0x70` / `+0x78`), then sets the winner's
  flag (`side+0x4b8 |= 2`). Found through the on_action database's cache (`COnActionDataBase`
  slot 2 stores the lists at `db+0x60/+0x68`) and the one fire site that reads them
  (`0x140c74a58`). Naval battles end elsewhere (to trace if wanted).
- **Division destroyed:** the engine's "destroy unit" is `FUN_1401ecbe0(gamestate, unit, flag)`
  (queues it in the game state's list `+0x578`; 29 callers). In battle: `CCombatant` slot 33
  (`0x14147d4a0`). The others: player commands (`CDeleteUnitCommand`, merges, ship commands),
  effects (`destroy_unit`, `delete_unit(s)`, `create_unit`), transfers (volunteers, exiles),
  `CCountry` slot 4, `CFleet` slot 4, and some country functions (`0x140730aa0`, `0x14072a990`,
  `0x140729270`, ...: to check for encirclement / surrender). The event: destroyed in battle
  (`CCombatant` slot 33), recorded there; the battle update is a marked loop.
- **Division trained:** `FUN_140d48ad0(line)` deploys one: allocates the unit (`0x688`), template,
  equipment, experience, places it, then `CCountry::AddUnit(country, unit, 1)` (`0x14071a7f0`).
  Callers `0x140d489f0`, `0x140d490d0`, `0x140d4b700` (the deployment's updates: the loop over the
  lines is a marked loop). The unit's scope: CEventScope `+0x70` (mask 0x100); its setter to find
  (FROM = the division would let mods use division triggers and effects).
- **Battle sides -> countries:** each side's units (`+0x20`, count `+0x2c`) and their owner tag
  (`unit+0x1d8`, NOTES E/military_counts).

**Data commands (names without prefix, Q5):** `constructed_building = arms_factory` (token
trigger), `constructed_province` / `constructed_level` (values, also game variables),
`researched_technology = basic_train`, `battle_province`. Elsewhere they are false / 0.

## Q7: implementation and in-game test (2026-11-16)

**Implementation:** `engine_events.cpp` (12 signatures, offsets cross-checked; 1.19.5 = 1.19.4.2),
`plugin_engine_on_actions.cpp`. Engine: `OnActionListByName` (an engine-owned string, so any name
length; looked up once per session at the first game entry), `FireOnActionList(list, rootTag,
fromTag, fromState)` (two CEventScopes seeded from the synced RNG, FROM linked at `+0x20` as
vanilla does), `SetState` from `kSigEventScopeState`.
- Marked passes: the hourly tick command (`CHourlyTickCommand` slot 10 by RTTI), the
  construction pass, the research update. A depth counter (main thread); every pass end flushes
  the queue (sorted by kind, tag, province, state, token, level, FROM), and events recorded at depth
  0 on the main thread flush at once. A cap of 20000 per flush against runaway chains.
- Battle sides from `kSigEvBattleSides` (side `+0x28`, the other `+0x30`, units `+0x20` count `+0x2c`;
  province `+0x38` must be side + 0x10). Only `CLandCombat` / `CLandBorderWarCombat` (RTTI): naval
  and air battles' sides hold other objects. Owner tags only if `CountryByTag` knows them. A
  battle's countries are kept from its start: at its end a side may hold no division any more
  (retreated, destroyed), and FROM still names it (the first test run showed FROM = ROOT in 11 of
  27 ends before this).
- `constructed_level` was left out (the level field would need another code source; vanilla
  state triggers give a building's level).
- Instant builds (`add_building_construction` with `instant_build`) do not pass through the
  per-level completion: no event (documented).

**In-game test** (1.19.5, Germany 1936, test mod logging to game.log):
1. Start: every signature found; on the first run the battle sides were off by one byte in two
   constants (`kSigEvSideUnitsDisp`, `kSigEvSideBaseDisp`): the resolver's cross-check refused the
   layout and the battle events were unavailable (fail safe). Fixed and verified against the bytes.
2. No line during the game's setup; `defined by scripts: on_construction_finished, ...`.
3. Decision "Unlock the test small arms" (`set_technology`): `on_technology_researched: ROOT GER`
   at once (outside the tick).
4. Months at speed 5: `on_technology_researched: ROOT ITA` (daily research), `on_division_trained:
   ROOT ITA`, `on_construction_finished` for VEN, ENG, SOV, USA, FRA, JAP (a temporary log in the
   hook: the building types read as `fuel_silo`, `industrial_complex`, states and tags right),
   `on_battle_started` ITA/ETH with FROM the other side and the province, `on_battle_won` /
   `on_battle_lost` in consistent pairs (ITA won FROM ETH, ETH lost FROM ITA).
5. `on_division_destroyed`: **not seen.** A temporary hook on the engine's destroy-unit function
   showed no call at all in about ten game months (no division anywhere was destroyed), so the
   hook (`CCombatant` slot 33) is untested; it needs a war with an encirclement.

6. After the land-battle filter (`271f753`): a new run, about four months: 138 battle starts per
   side (ITA/ETH), 6 won/lost pairs, all consistent; no ERROR.
7. `on_division_destroyed`, tested by the owner (2026-11-16): Germany at war with Poland, a Polish
   division encircled in 11232: `on_battle_started` / `on_battle_won: ROOT GER FROM POL province
   11232`, then `on_division_destroyed: ROOT POL`. So `CCombatant` slot 33 is the battle path; item
   5 only lacked a destroyed division.

**Offline:** both checkers on 1.19.5 and 1.19.4.2 (172 signatures), smoke `2/172` passed, unit
tests unchanged.

## Q8: second round (owner's decisions, 2026-11-16; branch `feature/engine-on-actions-2`)

Same rules as Q5 (vanilla behaviour, no prefix, at the moment or at the end of the pass, a name
the game uses itself is left to it). New on_actions:

| On_action | When | ROOT | FROM | Data |
|---|---|---|---|---|
| `on_naval_battle_won` / `on_naval_battle_lost` | a naval battle ends | each country of that side | the other side's first country | `battle_province` (the sea zone) |
| `on_ship_sunk` | a ship is sunk | the owner | who sank it | `sunk_ship_type = <type>` (trigger) |
| `on_focus_completed` | a national focus completes | the country | | `completed_focus = <id>` (trigger) |
| `on_decision_taken` | a decision is taken | the country | | `taken_decision = <id>` (trigger) |
| `on_province_captured` | a province changes controller | the new controller | the old controller | `captured_province` (value) |

Not included: equipment produced (every line delivers every day: thousands of firings a day).
Map connections are a separate feature and PR (Part R).

**Q8 findings (1.19.5):**
- **Naval battle end:** `CNavalCombat` has no slot-24 result (base `0x140154030`); its end calls
  `FUN_1416b9b10` (from `CNavalCombat`'s `0x141660ce0`), which reports both sides' leaders through
  `FUN_140c748c0` (navy lists `db+0x70/+0x78`), the naval twin of `CLandCombat` slot 24.
- **Ship sunk:** `FUN_140dde4a0(ship, ?, ?, const int* sinkerTag, ?, reason)`, the general handler
  (it fires vanilla's `on_pride_of_the_fleet_sunk`, found by its name string at `0x140ddea11`);
  owner tag at `ship+0x1d8` (`+0x3b*8`, as divisions); callers: the `destroy_ships` effect
  (`0x14035b100`), `0x140f1e0a0`, `0x1410415f0`, `0x141a07e50` (combat, raids, ...).
- **Focus completed:** `FUN_14072c6d0`, called by `complete_national_focus` (`0x140368830`) and by
  `0x140e649d0` (the daily focus progress).
- **Decision taken:** `FUN_14077d990`, called by `CSelectDecisionCommand` (slot 10, `0x1411e4b80`;
  players and the AI) and the `activate_decision` effect (`0x140360280`).
- **Province controller:** `FUN_140ef1860`, called by `set_province_controller` (`0x14037c930`),
  occupation (`0x140bbd450`, 4x), `0x140e4d500`, `0x14071ba50`, peace and more.
Parameters and fields to confirm in game (diagnostic dump), then signatures.

**Q8 implementation and test so far (2026-11-16):**
- **A crash, fixed:** the first build logged the decision's "name" through `TokenName(decision+8)`;
  that field is no token, and the engine's token lookup has no range check: an access violation in
  the loader (outside its fault guards) right after a decision. No `TokenName` on unverified data
  any more; names are read as std::strings under SEH (`ReadName`: 1..63 identifier characters).
- **Decision name:** `decision+0x120` (std::string), from the game's `<name>_desc` key builder
  (`0x140774ae0`, `kSigEvDecisionName`, the literal checked). In game: the player's decision and AI
  decisions (`seize_some_trains_woo`, `GRE_put_the_king_under_house_arrest`) with the right names.
- **Province captured:** in game ITA FROM ETH (and back) with the province ids.
- **Focus: first hook point wrong, then found (2026-11-17).** The hook on `FUN_14072c6d0` fired for
  events too (a dump named `SEA_japan.1`). Its code is only `forward to country+0x1380`, so most
  likely several methods with identical code were folded into one address. The real completion
  sits one level down:
  - `FUN_1402e7d00(progress, focus, const int* tag, info)`, the focus progress's complete
    (`progress+8` = the country). It marks the focus done (`FUN_1402e6760`), runs the reward
    through the focus's vtable slot 10 (`CNationalFocus` `0x1402e80c0`: `completion_reward` at
    `focus+0x408`; `CJointNationalFocus` `0x140e62f20` also runs it for the faction members through
    a lambda, `0x140e649d0`, which calls `0x14072c6d0` per member), shows the popup, and clears the
    current focus.
  - Callers: the daily progress (`0x1402e8bd0`) and `0x14072c6d0` (`complete_national_focus`,
    `CCompleteNationalFocusEffect` slot 13 = `0x140368830`; joint members).
  - Focus id: `focus+0x18` (std::string), read from slot 10's code (`kSigEvFocusName`).
  - Detour after the original (as decisions: the reward has run), `kSigEvFocusComplete`.
  - **In game:** the test decision's `complete_national_focus` (GER, `completed_focus` right) and
    the AI's daily progress: 42 completions in the first 40 days, ITA's
    `ITA_ethiopian_war_logistics_bba` recognised; one country twice (two focuses). Joint focuses
    fire once per member (by the code, not tested).
- **Naval battles and ships sunk (2026-11-17):**
  - **Crash, fixed:** `FUN_140dde4a0` has six parameters; the first detour passed four on, so the
    game read two from the wrong stack slots (access violation at `0x140ddeadc`, inside the
    original, right after the first ship sank). The detour now takes and passes all six.
  - **No admiral, no countries:** the side's leaders (`+0x118`, count `+0x124`, tag `leader+0x120`)
    are empty for fleets without an admiral. Fallback: the side's units read like a land side's
    (`+0x20`, count `+0x2c`; `CNavalCombatant` and `CLandCombatant` share the `CCombatant` base),
    under its own SEH so a surprise only drops the fallback. Gave GER/POL right in the owner's test.
  - **A wrong guess, removed:** the list at side `+0xe8` (count `+0xf4`, the side score
    `FUN_1416b7fd0` sums it) is not ships with an owner at the unit offset: reading it as such
    faulted, and the fail-safe turned the whole feature off for that session.
  - **When the game reports a result:** `0x141660ce0` calls `FUN_1416b9b10` only if neither
    withdrawal flag (`combat+0x10c`/`+0x10d`) is set and the side scores (`FUN_1416b7fd0(side,
    0x20)`) differ; otherwise no won/lost for anyone (vanilla's admiral on_actions neither).
  - **Vanilla overlap:** `FUN_140c748c0` fires `on_navy_leader_won_combat` / `_lost_combat` (or the
    army ones, by `leader+0xe7c`): ROOT the leader, FROM its country, FROMFROM the combatant. Ours
    add the country scope, the enemy as FROM and admiral-less fleets.
  - **In game:** France vs Italy (test decision): 11 battles, each FRA won FROM ITA and ITA lost
    FROM FRA; 80 ships sunk with the right owner and sinker; no faults. Earlier: GER/POL ships sunk
    both ways. Naval battles have no `battle_province` (the side does not carry the province).
- **Impassable borders, seen in passing (for Part R):** a map province's neighbour entries
  (`+0x70`, stride 0x30, count `+0x7c`; neighbour id at `+8`) have bit `0x04` in the byte at `+0x10`
  exactly for the `impassable` pairs of `adjacencies.csv` (10825-1991, 10825-8029, 12730-2098,
  12730-5018), with `-1` at `+0xc` and `+0x28`/`+0x2c` (entries from the csv). Bit `0x02` seen on
  10825-1898 (not in the csv; meaning unknown).
# Part R: map connections (`map_adjacency`, investigation)

Owner's choice (2026-11-17): close and open map connections at runtime, "like the impassable
mountains in Austria" and "impassable states like the Sahara desert". Rivers are left for a later
PR together with loading a new map. Branch `feature/map-adjacency`, from main after #29.

## R1: syntax (approved by the owner, 2026-11-17)

```
set_province_adjacency = { province = A neighbour = B passable = no }   # or yes: opens it again
reset_province_adjacency = { province = A neighbour = B }               # back to the map's
province_adjacency_passable = { province = A neighbour = B }            # trigger
set_state_impassable = { state = 514 impassable = yes }                 # or a state scope; no opens it
reset_state_impassable = { state = 514 }                                # back to history/states'
impassable = yes                                                        # vanilla's state trigger reads it
```

- Both directions always (A to B and B to A); blocks movement, attacks and supply as the game's own
  impassable borders and states do.
- Stored as global flags, applied when a save loads; without the loader the save stays vanilla.
- Divisions inside a state when it closes: whatever the game does with units in a vanilla
  impassable state (to check in game); if that breaks, refuse and log.

## R2: what vanilla has

- **Borders:** `map/adjacencies.csv`, `From;To;Type;Through;...`, type `impassable` (93 lines in
  1.19.5, e.g. the Alps, the Himalayas). Nothing changes them at runtime (no effect).
- **States:** `impassable = yes` in `history/states/*.txt` (22 states: 514 North Africa, 515 Central
  Africa, 552 Western Egypt, 273 Italian Africa, ...), the state trigger `impassable = yes/no`.
  No effect sets it.

## R3: the engine side (1.19.5)

- **Neighbour entries:** a map province's neighbours `+0x70` (stride 0x30, count `+0x7c`); the
  neighbour's id `+8`, through `+0xc` (-1: none), the **type byte `+0x10`**: the csv parser
  (`0x140ab3660`) maps `sea` -> 1, a 5-letter type -> 2, an 11-letter one -> 3, `impassable` -> 4;
  0 = a plain border. In game the four Himalayan csv pairs (10825-1991, 10825-8029, 12730-2098,
  12730-5018) have type 4 in both provinces' entries. `0x1414a6240(mapProvince, id)` finds an
  entry.
- **Readers of type 4 (live, no cache seen yet):** the move check `0x140e98690` (type 4: the
  "blocked" result), the attack check `0x141ad1ca0` (type 4 or a lake end: no attack across), and
  about ten more `cmp byte [entry+0x10], 4` (to sort: supply, AI, map).
- **State impassable:** `0x140a26120(state)` = `*(byte*)(*(state+0x30) + 0x15c)`, about 30
  callers (the `impassable` trigger `0x1404836b0`, movement, supply, AI, ...): read live. Two
  writers (`0x142290a99`, `0x1422b8c46`, the state file parser). To check: `state+0x30` is a
  per-state object (not shared between states).
- **Not it:** map province `+0xd2` bit 0x2 (the attack check refuses it too) is set at map load from
  the province definition (`0x140ab5b10`; bit 0x1 = land): most likely lake.

## R4: plan

- `engine_adjacency.cpp`: neighbour entry by (province, neighbour) through the game's own finder,
  read/write the type byte; the state flag's object and offset from the getter's code.
- The type byte and the state flag live in the static map/state data, which outlives a game:
  originals recorded at the first change, restored before every game entry, the save's flags
  applied after it (as `province_terrain`).
- Flags: `hoi4_adj_<A>_<B>_<0|1>` (A < B; 1 = passable), `hoi4_imp_<state>_<0|1>`.
- Tests in game: a closed border between two German provinces (movement, attack, supply), a
  vanilla impassable border opened, a closed state with divisions inside, a Sahara state opened,
  save and load, a second game in the session.

## R5: implementation and test (2026-11-17)

- **Resolve:** `kSigAdjAttackCheck` (the attack check, `0x141ad1d2c`): the finder's code gives the
  list (`+0x70`, count `+0x7c`, id `+8`, stride 0x30), the compare the type byte (`+0x10`) and the
  impassable value (4). `kSigAdjStateImpassable` (the `impassable` trigger's call): the getter gives
  `state+0x30 -> +0x15c`. Both unique in 1.19.4.2 and 1.19.5.
- **Self-check per game:** the first 64 states' definition objects are distinct (the flag is per
  state). Passed.
- **Borders:** both entries' type set; closed = 4, opened = the original if passable, else 0.
  Originals recorded at the first change, restored before every game entry (as province_terrain).
- **In game (Germany, 1936):**
  - Berlin's five borders closed: a division in Hamburg gets "There is no available land route to
    this province" for Berlin; a neighbouring Brandenburg province stays reachable (5 days 15 h).
    So the game's pathfinding reads the type live (no cached graph).
  - Brandenburg impassable: the province tooltip shows "Impassable: Troops may not enter" and "Unit
    cannot enter province"; a division already inside left the state (to Breslau), as vanilla
    lets units leave. Nothing breaks for units inside.
  - The triggers: `province_adjacency_passable` and vanilla's `impassable` follow every change
    (Berlin-375 closed, Alps 3641-658 opened, Brandenburg, North Africa 514 switched), the resets
    bring back the map's and history's values.
  - Invalid uses refused with a log line (6521-658 no neighbours, state 99999).
  - Save and load: the autosave held the five `hoi4_adj_..._0` flags; after a restart and loading it,
    `save loaded: 5 border(s)` and Berlin unreachable again.
- **Not checked in game:** supply across a closed border (its reader not identified among the
  type-4 compares), an attack order across one (the attack check reads the same byte), a second game
  in the same session (keys do not reach the game's menu from the test tools; the restore is the
  same pattern as province_terrain's, tested there).

## R6: owner's test, map lines and resistance (2026-11-17)

Owner's test of #30: supply across a closed border is blocked as it should be. Two gaps:
- **No red lines.** Vanilla draws the impassable border texture (`map/terrain/border_impassable_*.dds`)
  along the csv's impassable borders and around impassable states. A closed border, a state made
  impassable, or a vanilla impassable state made passable keeps its old lines.
- **Resistance.** Impassable states have none (good). Brandenburg made impassable: resistance
  gone, passable again: back. A vanilla impassable state made passable: resistance stays gone.

**Lines (1.19.5):**
- Border segments: an array at `borders+0x49b8` (stride 0x14: province index a `+0`, b `+2`, a flag
  `+0x12`), a cached type byte per segment at `borders+0x5ca8`. The type function `0x14130b200(a, b,
  flag)` (game provinces) reads everything live: land to land, neighbour entry type 4 -> 3
  (impassable), exactly one side in an impassable state (`0x140ef0160` -> the state getter) -> 3;
  else 2 country (controllers differ), 1 state, 0 province; sea cases 4/5. Texture order (`0x1412ed350`):
  province, state, country, impassable, sea, sea_region.
- The cache is refreshed per segment (`0x14130eb90`) from a dirty set: the tracker
  (`0x141a6c8e0(tracker, province)` adds a province's segments, `0x141a6ca80` recomputes them once per
  frame, called from the map update `0x140ab8b40`).
- The game's own path when a province changes controller (`0x140ef1860`, at `0x140ef213c`): `call
  0x140ab7ea0` (returns the map updater global) then `call 0x140ab8890(updater, province)` (thunk:
  `mov rcx,[rcx+8]; jmp 0x140e847d0`), which marks the province's segments dirty and its map-mode
  colour for an update. **Fix:** the loader makes the same call for both provinces of a changed
  border and for every province of a changed state. The game then recomputes those segments with its
  own rules, so the lines follow vanilla's: closed borders and impassable states get them, opened ones
  lose them.

**Resistance (1.19.5):**
- Vanilla starts resistance by script: `should_initiate_resistance` (`common/scripted_triggers/
  00_resistance_initiate_triggers.txt`) begins with `impassable = no`. The state's resistance object
  is `state+0x268`; its "active" byte `+0x208` is set from the trigger (`0x141020a40`: force enable /
  disable lists, then the trigger) when the controller changes (`0x14101f5e0`) or when the occupied
  country changes (the periodic `0x14101f3f0`, which only restarts if the current occupied country
  is invalid). So a state impassable when it was taken stays inactive after it opens; Brandenburg
  comes back because its byte was set before and the display reads the trigger live.
- `0x141020d90(resistance)`: `+0x50` (the occupied country) <= 0 -> inactive; else `+0x208` = the
  validity check (the trigger). Called by the game after a restart. **Fix:** after a state's flag
  changes (and after the save's flags are applied), the loader calls it for that state: the trigger
  decides as vanilla would at capture. The resistance value itself is the game's (set at capture).
- Not done: `start_resistance`'s full restart (it resets resistance and compliance to the capture
  values); the refresh keeps them, as Brandenburg's case shows the owner expects.

**Signatures** (unique in 1.19.4.2 and 1.19.5):
- `kSigAdjMapRefresh` at the controller change: the getter call `+0x1b` (checked: `48 8B 05 rel32
  C3` -> the updater global), the thunk call `+0x2a` (checked: `48 8B 49 08 E9`).
- `kSigAdjResistRefresh` in `0x14101f3f0`: the refresh call `+0x1b` (checked: `40 53 48 83 EC 20 83
  79`).
- `kSigAdjStateResistance` in the controller change: `lea rcx, [rdi+0x268]`, disp `+3`.
- Without them the feature keeps working without the lines or the resistance refresh (logged).

**When:** after each change; in OnGameEntered for the save's flags and for whatever OnGameEntering
restored (the map graphics and their cached types may outlive a game).

**In game (1.19.5, the owner's France save with 6 borders and 2 states changed):** `map lines yes,
resistance +0x268` resolved; after loading, Berlin's closed borders and Brandenburg's outline had
the red lines. "Reset all" (paused): the lines went away in the next frame. "Close Berlin's
borders": Berlin's ring came back; "Brandenburg impassable": the state's outline came back. Status:
both states' resistance inactive (neither is occupied in that save, as expected). No faults. Not
checked in game: resistance in an occupied state that opens or closes (needs a war; the owner's
test). Seen on the way: between two impassable states (Libyan Desert and the French side) vanilla
draws no red line, only the country border, as the type function says.

# Part S: globe view (`globe`, investigation)

Owner's request (2026-11-24): "an actual 3D planet": a sphere showing the HoI4 map, rotatable in all
directions, built from the current map; strange edges are fine; as general as possible; tested in
game by us. Branch `feature/globe`, from main at #33 (0.7.1-beta). Analysed on a copy of 1.20
(`v1.20.0.0.8873`); addresses below are 1.20 and for orientation only.

## S1: what vanilla has

- A flat map, 5632 x 2048 world units (x east, z north, y up; heights in y). It wraps east-west.
- Camera heights 50..3000 (`NFrontend CAMERA_MIN_HEIGHT / CAMERA_MAX_HEIGHT`), vertical FOV
  0.785 rad (45 degrees), near plane 5, far plane 4000 (constants in the exe, see S2).
- Nothing round anywhere. The main menu camera turns around a point (`CAMERA_LOOKAT_X/Y/Z`, "Rotation
  point in main menu"), over the same flat map.

## S2: engine findings

### Map shaders (`gfx/FX`)

- Every 3D map shader puts world positions on screen with `mul( ViewProjectionMatrix, worldPos )` in
  its vertex shader: `pdxmap` (terrain), `pdxwater`, `border`, `river`, `tree`, `mapname`
  (state/strategic names), `maparrow`, `strait`, `traderoute`, `pdxmesh` (units, buildings, the map
  frame), `particle`. Five of them (`border`, `river`, `mapname`, `strait`, `traderoute`) also
  compute a depth bias with `GetMatrixData( ViewProjectionMatrix, 2, i )` on a shifted copy of the
  position.
- The shadow-map effects (`*Shadow` in `pdxmesh`, `treeshadow`) use the same constant for the light's
  matrix: they must stay flat (the pixel shaders read the shadow map with the flat position).
- `ConstantBuffer( N, ... )` becomes `cbuffer dx11_cbN : register(bN)` (shader cache); vanilla uses
  b0..b4. Every field of b0 (`ViewProjectionMatrix`, `vCamPos`, `vCamLookAtDir`, ...) is in use, so
  there is no spare field for our parameters. The game compiles the assembled HLSL at runtime with
  `D3DCompile` (import), so a source patched as read is compiled and used (M10).
- The pixel shaders work on the flat world position (`prepos`, map UVs): textures, borders, fog of
  war and the day/night terminator stay right if only the screen position is bent.

### Graphics API

- `hoi4.exe` imports `d3d11.dll!D3D11CreateDevice` (DX11 is the Windows default; d3d9 and OpenGL
  paths exist too).

### Map camera (`0x1412f3690` constructor; two instances: `0x140b8ef40`, `0x140e337b0`, most likely
the main menu's and the game's)

| Offset | Meaning |
|---|---|
| +0x10, +0x230, +0x450 | three engine cameras (S2 next table): the main one and two copies shifted by the map width, drawn when the view crosses the wrap line |
| +0x670 / +0x671 | copy 1 / copy 2 in use |
| +0x680 / +0x68c | eye / look-at (x, y, z); +0x698 / +0x6a4 their targets (M2) |
| +0x6d0 / +0x6d4 | min / max height (int) |
| +0x6f8 | map wraps (x is not clamped when set) |
| +0x6fc..+0x734 | the visible ground area: 5 points (4 screen corners and the centre) cast onto y = 0 |

- Per-frame update `0x1412f4ea0` (input, then the three engine cameras' update, then
  `0x1412f3c90` = the visible-area points). A second update path `0x1412f5a10` ends the same way.
- `0x1412f4550`: the north/south edge clamp, also from screen rays.

### Engine camera (constructor `0x142358c50(cam, fov, aspect, near, far)`, update `0x142359cd0`)

| Offset | Meaning |
|---|---|
| +0x00 / +0x40 / +0x80 | view / projection / view-projection (4x4 float) |
| +0xc0 / +0x100 / +0x140 | inverse view / inverse projection / their product |
| +0x180 / +0x18c / +0x198 | position / look-at / up |
| +0x1a4 / +0x1a8 / +0x1ac / +0x1b0 | FOV / aspect / near / far |
| +0x1b4 | a margin subtracted from the four side planes (0 here) |
| +0x1b8..+0x217 | six frustum planes (float4 each), rebuilt from +0x80 by the update and by `0x142359430` |

- Screen to ray: `0x142358dc0(cam, const int px[2], float depth, float dir[3]*, float origin[3]*)`
  (11 callers; e.g. `0x141304a10` picks map objects with it and tries all three cameras), and
  `0x142359040(cam, const float ndc[3], dir*, origin*)` (only the visible area and the edge clamp).

### Not found yet

- The world-to-screen projection of the 2D map icons (unit counters are GUI objects,
  `CUnitCounterItem`, `CTinyUnitCounter`, the `NMapIcons` priorities). The exe has no name for it; a
  heuristic scan over the screen-size getter's callers found nothing. To find at runtime.
- Which systems test against the frustum planes and which against the visible-area points
  (terrain chunks, trees, names, icons). To see at runtime with culling switched off.

## S3: approach

1. **Shape (shader patch, generic).** Each map shader file is patched as read (vanilla or a mod's copy,
   plus any mod `.shader` that uses the expression): in vertex shader code (not the shadow effects)
   `mul( ViewProjectionMatrix, P )` becomes `mul( ViewProjectionMatrix, HL_Globe( P ) )`, and the
   depth-bias rows get the bent position as well. `HL_Globe` (in `standardfuncsgfx.fxh`'s code) bends a
   world position onto the sphere and returns it unchanged when the globe is off (one branch on a
   constant).
2. **The bend.** L = the ground point the camera looks at. A point's longitude comes from x, latitude
   from z (S4 D3). The sphere is turned so L is on top, under the camera; heights go outward along
   the radius. A curvature t (0..1) blends flat (t = 0: identity) into the globe (t = 1: radius
   W / 2pi = 896 units). t comes from the camera height (S4 D4), so zooming out rounds the map
   smoothly into the planet and zooming in brings back the vanilla flat map exactly. Longitude is
   taken relative to L modulo the map width, so the wrap copies land on the same points; the seam is
   on the far side, hidden by depth.
3. **Parameters.** The loader's own constant buffer (`register(b13)`, declared in raw HLSL inside
   the patched code) holding t, the radius, L and the latitude mapping. It is created on the game's
   device (hook of `D3D11CreateDevice`), bound to the vertex stage whenever the game binds vertex
   constant buffers (hook of the context's `VSSetConstantBuffers`), and updated once per frame on the
   render thread. These are API hooks, no game signature. No DX11 device (DX9/OpenGL): feature off.
4. **Rotation.** The globe follows the camera: panning turns the planet under it (east-west all the
   way round; north-south up to the pole at the map's edge), zooming changes the distance. "All
   directions" without new controls; the game's own camera code, input and edge clamps stay vanilla.
5. **Culling.** After the map camera's update (`0x1412f4ea0`, hooked) and only while t > 0: the
   three engine cameras' frustum planes become "accept everything", the visible-area points cover the
   visible half of the globe (its flat footprint). Without this the edges of the globe would be
   missing (the game only draws what the flat camera sees).
6. **Picking.** `0x142358dc0` hooked for the map camera's three engine cameras only, while t > 0: the
   ray is intersected with the sphere, the hit turned back into the flat map point, and the function
   returns a straight-down ray onto that point. The game's own map hit test then finds the right
   province, unit or building unchanged. A ray that misses the planet gets a ray onto a point off the
   map (no province).
7. **2D map icons** (unit counters, victory points, building icons): the projection (S2 "not found
   yet") hooked to put them on the bent position and hide them on the far side. Fallback if it
   cannot be found or hooked safely: the icons are hidden while t is above a threshold.

Fail safe as usual: any pattern missing, no DX11 device, a failed shader patch or compile check ->
logged, feature off, map flat.

## S4: decisions for the owner

- **D1, how it is turned on.**
  - a) A mod file `common/hoi4_loader_globe/*.txt` turns the feature on and sets its numbers (D3,
    D4, default on/off). Without such a file nothing is patched (as `attention_area`'s shader patch).
  - b) An effect `set_globe_view = yes/no` in a country scope. It is **saved**: it sets a country
    flag on that country (`hoi4_loader_globe_on` / `hoi4_loader_globe_off`, the other one cleared),
    so a decision can turn a game into a globe for good. The view follows the flags of the local
    player's country: a set flag wins over the mod file's `default`. Checked on game entry (also
    after loading a save) and when the flags change. Effects run on every machine, so the flags are
    the same everywhere; only the view is local, so multiplayer cannot desync and each player's
    country has its own setting. Without the loader the flags are ordinary unused country flags.
  - c) A trigger `is_globe_view` (country scope: that country's setting as above).
  - **Owner's choice (2026-11-24): a + b + c, with b saved in the savegame.**
- **D2, rotation.** Camera-driven (S3.4) for now. A free tilt/roll (e.g. right-drag) would need
  input hooks and new picking maths; proposed later if wanted.
- **D3, latitudes.** Proposed: the map's z range spans the full sphere (south edge = south pole,
  north edge = north pole: closed, poles stretched), with `north = 90 south = -90` in the mod file
  so a mod can choose a true-aspect band (about +-65 degrees, open caps) instead.
- **D4, zoom.** Proposed: flat below `flat_height = 800`, full globe from `globe_height = 2500`
  (mod file), vanilla `CAMERA_MAX_HEIGHT` (3000; a mod's defines can raise it, the far plane is
  raised with it while the globe is on). The defaults get tuned in the in-game test.
- **D5, main menu.** Proposed: in a game only (the main menu's camera is the other instance).
- **Owner's choices (2026-11-24):** D1 as above; D2 camera-driven; D3 full sphere, configurable;
  D5 in a game only.

## S5: risks and limits

- Performance: at globe zoom the whole map is drawn (culling off); at that height trees and units are
  hidden by the game anyway. To measure.
- Lighting stays the flat map's (same sun direction everywhere); day/night by longitude still works.
- 3D units and buildings stand upright in the flat frame (tilted far from L); only drawn close up,
  where t is about 0.
- The 2D map icons (S3.7) are the least known part.
- Checked on 1.20 only; 1.19.x is unchecked (copies of 1.19.4.2 / 1.19.5 exist, to scan).

## S6: test plan (run by us in game, 1.20)

1. Without the test mod's globe file: no shader patched (loader.log), map vanilla.
2. With it: zoom out step by step; screenshots flat -> curved -> planet.
3. Pan east, west, north, south at globe zoom: the planet turns, wraps east-west, reaches both poles.
4. Click provinces at the centre and near the planet's edge: the right province opens; select and
   move a division close up.
5. Map modes, names, borders, rivers, weather, fog of war on the globe.
6. `set_globe_view = no` / `yes` from the test mod's decisions; save, load, second game.
7. Frame rate flat vs globe.

## S7: implementation (2026-11-24, branch `feature/globe`)

- **Files:** `globe.cpp/.h` (pure: settings file, bend and inverse, shader text patch; unit test
  `globe_test`), `globe_d3d.cpp/.h` (the constant buffer), `engine_globe.cpp` (signatures, hooks),
  `plugin_globe.cpp` (feature). `vfs.cpp`: several features may patch one file (the patchers run in
  order on each other's result): `attention_area` and the globe both patch `border.shader`.
- **Signatures (1.20):** `kSigGlobeArea` (visible area, hooked), `kSigGlobeScreenRay` (hooked),
  `kSigGlobeEdgeClamp` (hooked), `kSigGlobeFrustum` (planes offset), `kSigGlobePickCams` (copies,
  flags, wrap), `kSigGlobeCameraClamp` (map global and size, eye, look-at), `kCodeGlobeAreaStore`
  (area points, first match in the area function), plus attention_area's `kSigCameraLookAt` for the
  targets. Cross-checked: main camera in two places, one map in both clamps, the copies' stride, the
  targets right after eye and look-at. All unique and identical on 1.20, 1.19.5 and 1.19.4.2
  (`check_code_shapes.py`: 98/98 on each; smoke `2/191`). 1.19.3 / 1.19.2: no copies, unchecked.
- **Shader patch:** 11 files (`pdxmap`, `pdxwater`, `border`, `river`, `tree`, `mapname`,
  `maparrow`, `strait`, `traderoute`, `pdxmesh`, `particle`); in each vertex MainCode block (not
  `*Shadow*`) `mul( ViewProjectionMatrix, X )` -> `mul( ViewProjectionMatrix, HL_Globe( X ) )` and
  the depth-bias `dot( P, float4( GetMatrixData( ViewProjectionMatrix, 2, ...` bends P; the
  constants (`cbuffer HL_GlobeConstants : register( b13 )`) and `HL_Globe` go in front of each patched
  block, guarded, DX11 only. All 42 cached vanilla vertex shaders compile with it (vs_5_0).
- **The bend (`HL_Globe`, `Globe::Bend`):** longitude = (x - Lx) wrapped by the map width / R,
  latitude = (z - z_equator) * radians per unit; the sphere is turned so L is on top; heights go
  outwards. R = W / 2pi / t, the z scale blends from 1 (flat) to the latitude band's (t = 1), so
  t -> 0 is the identity. Anything beyond the map's four edges (frame, logo, filler water) sinks by
  4 t per unit outside. A wrap copy's pass (its `vCamPos.x` a map width away from L) gets the same
  planet in its frame.
- **Per frame:** after the map camera's update and from the main-thread frame callback (the game
  updates the camera only while it moves): t from the eye height, L = the eye-to-look-at ray on
  y = 0; publish; open the three engine cameras' frustum planes (zero normal, d = -1e30: the update
  negates the planes, so "outside" is n.p + d > 0); widen the visible area's corners x50 around L;
  keep L inside 0..W by shifting eye, look-at and targets by whole map widths (next frame). Outside
  a game or with the view off: t = 0.
- **Picking:** the screen-ray hook, for the in-game map camera's three cameras while t > 0: the ray
  (a copy's shifted back by its map width) is intersected with the sphere (a miss: the sphere's
  point nearest the ray), turned into the flat point, taken on the camera's side of the seam,
  shifted into the copy's frame, and the ray's direction is aimed from the camera at it (origin
  unchanged), so edge panning and zoom to the cursor keep a direction.
- **Script:** `set_globe_view = yes/no` (country scope) sets `hoi4_globe_<TAG>_1|0` (global flags,
  the other cleared; the NOTES D1 text said country flags, global ones per tag do the same and follow
  map_adjacency's storage); `is_globe_view = yes/no`. The view: the local player's country's flag,
  else `default`.

## S8: in-game test (2026-11-24, 1.20, test mod, Germany 1936; run by us)

Mouse and wheel through `SendInput`/`mouse_event` (keyboard still does not reach the game).

1. **Start:** loader.log: the layout line, `globe: on (default globe, flat up to height 800, globe from
   2500, latitudes -90 to 90)`, the DX11 device and buffer b13, 11 shader patches when the map
   loads; `border.shader` patched by both features in turn. No shader errors in error.log.
2. **Zoom:** flat up to 800, curving between, a whole planet at 3000 (about a third of the screen
   high), the sky and clouds behind it. Europe, Africa, Asia and the Americas recognisable; names,
   borders, rivers and the political colours follow the surface.
3. **Bugs found and fixed on the way:** (a) the map frame and logo stood on the north pole like a hat
   -> geometry beyond the edges sinks; (b) hovering picked Burma over Germany: the game also picks
   with the two wrap copies, whose rays missed the sphere -> copies' rays shifted back; (c) edge
   panning went the wrong way and the view drifted: the first fix (a straight-down ray) killed the
   ray's direction -> rays now keep the camera as origin; (d) panning east stalled at x 4790: the flat
   point came back wrapped (x 200 instead of 5832) -> taken on the camera's side of the seam; (e) the
   camera then ran off the map (x 23725 after a few turns) -> shifted back by map widths; (f) past
   the seam the planet showed only filler water: with the copies switched off nothing drew the map
   there -> copies left on, each drawing the planet in its frame (this also fixed a blue haze: the
   distance fog measured flat distances from the wrong camera); (g) `set_globe_view` at the highest
   zoom showed only after the next camera move -> refreshed every frame; (h) the Atlantic looked washed
   out: where a copy camera is active, both it and the main camera drew the same part of the planet
   and the transparent layers (water, borders) blended twice -> each point belongs to one pass (the
   copy whose offset matches its flat distance from the camera; the boundary is the far side's
   middle meridian, which shows as a thin line only when looking down on a pole).
4. **Picking:** hover over Germany: Sachsen; west of it: Limousin; Libya: Libyan Desert; a click on
   China's coast opened Fujian's state view. Zooming in toward Japan lands on the flat map near
   Japan / the Sea of Japan.
5. **Turning:** north up to the north pole (zooming out toward a northern point even puts the pole in
   the middle), south down to the south pole; east and west round and round with no seam: Europe ->
   India -> China -> Pacific -> Americas -> Atlantic; dragging the map turns it too.
6. **Switch and save:** "Globe: flat map" -> `is_globe_view` false, zooming out stays flat (the
   vanilla map). Autosave on 1 Feb, game restarted, Continue: `globe: 1 saved view choice(s) read`,
   still flat although the mod's default is globe. "Globe: back to the globe" -> the planet again;
   the status decision logs `GER sees the globe`.

**Not done / open:** multiplayer; 2D icons are not moved (the game hides them at globe heights);
lighting stays flat; edge panning at globe height is fast (the game pans by flat distances).

## S9: owner's review and second round (2026-11-24)

Owner's points after the first version, and what changed:

1. **"The color of the water changes if you zoom out."** On the planet the oceans were light grey.
   Not the refraction (painting it red changed nothing) and not the seabed showing through sagging
   water (sinking the seabed changed nothing but made spiky coasts): the game's water surface was not
   visible at all on the sphere. It is a coarse grid; bent only at its corners, its flat quads cut
   deep under the curved surface. Now: the water (`pdxwater.shader`, new patch mode `kHide`) is not
   drawn while bent, and the terrain's colour on the seabed becomes the sea (`HL_GlobeSea`: the colour
   map's tint times the water shader's refraction lightness, darkened like its "darkness offset",
   blended in at the coast), inserted before `gradient_border_apply( diffuse.rgb` so map modes and sea
   borders stay. Oceans now match the flat map's dark blue.
2. **"Names are sometimes visible through the globe."** Names, arrows, routes and particles are drawn
   without a depth test. `HL_GlobeCull` (mode `kCull`, for `mapname`, `maparrow`, `strait`,
   `traderoute`, `particle`): a vertex beyond the planet's horizon (dot(normal, camera - point) < 0)
   is moved behind the camera and clipped.
3. **"It looks really strange when you're not fully zoomed out", "you can see the inside of the globe
   and how its geometry is cooked".** The owner's suggestion: be a sphere as soon as the view would
   reach past the original edge / where the logo was. Now: no gradual curvature. `Globe::WantSphere`:
   a sphere above `globe_height`, never below `flat_height`, in between when the flat view's visible
   area (the game's own corner points, read right after its camera update, before the loader widens
   them) reaches z < 0 or z > map height; once a sphere, it stays one down to 85% of the height it
   became one at. `t` moves to 0 or 1 over `transition` seconds (per frame, main thread).
4. **"Looking at the top of the globe it's missing a slice."** The earlier split of the planet between
   the main camera and the game's wrap copies relied on the game switching the copies on, which it
   only does near the seam: elsewhere a wedge was nobody's. Now the copies are off again while bent
   and the main camera draws the whole planet (its frustum is open); a copy's pass, should one run,
   draws nothing.
5. **"I can click outside of the globe to select states."** The screen-ray hook now knows who asks:
   the map camera's own two calls (pan direction `kSigGlobePanRay`, update path `kSigGlobeZoomRay`,
   by return address) keep the rim point for a cursor in space, so edge panning still turns the
   planet; every other caller (hover, clicks, object picking) gets a ray onto a point far off the map
   (z = -100000), which holds nothing. Tested: no tooltip and no state view in space.
6. **"Make the background of the world look like space", with space.png.** New key `background =
   "<path>"` (looked up like a game file: last enabled mod that has it, else the game folder). The
   image is loaded with WIC onto the game's device when it is created (slot t20) and bound to the
   pixel stage with the constants (now also bound there, b13). `sky.shader` is patched: its colour goes
   through `HL_GlobeSky`, which shows the image (screen-fixed, drifting with the longitude, mirrored
   where it repeats, manual bilinear `Load`) while bent. The owner's `space.png` (1024x1024 starfield)
   is in the installed test mod only, not in the repository.

Also fixed: the frame callback widened the visible area again every frame (the factor compounded);
the area is now widened and read only right after the game's own update. The distance fog
(`standardfuncsgfx.fxh`, `CalculateDistanceFogFactor`) measures across the wrap line the short way
round. New signatures: `kSigGlobePanRay`, `kSigGlobeZoomRay` (unique on 1.20, 1.19.5, 1.19.4.2; smoke
`2/193`). Offline: all 42 cached vertex shaders and 56 cached pixel shaders (3 water, 2 terrain, 1 sky
variants among them) compile with the patches.

**In game (1.20, test mod):** zooming out over Germany stays flat until the view would reach the
northern edge, then folds into a close planet; zoomed out fully it is a small planet on the starfield;
oceans dark blue everywhere, also across the Pacific seam; no names through the planet; hovering and
clicking in space find nothing; the view down on the north pole has no missing slice; panning east
goes round with no seam.

## S10: third round (2026-11-24): polar caps, dragging, icons

Owner's points and changes:

1. **"Add some polar caps, it's very stretched at the top and bottom."** New keys `polar_cap = <latitude>`
   and `polar_cap_color = { r g b }` (no caps without the key). Constants grew to five float4 (b13,
   80 bytes): D = (z where the north / south caps start, edge width = 2 degrees, on), E = colour. The
   terrain's pixel shader (`pdxmap`, the block where HL_GlobeSea goes) returns `HL_GlobeCap( vOut,
   Input.prepos )`: the cap colour (times 0.8, as it is unlit) over the final colour, the edge wavy
   with 5 and 9 waves round the planet (the first try, with frequencies per map unit, made a
   star-shaped edge at the pole). Things on the ground use a new mode, `kBend` = `HL_GlobeSurface`
   (border, river, tree, pdxmesh), the ground itself `kTerrain` (pdxmap); `HL_GlobeSurface` and
   `HL_GlobeCull` drop vertices under a cap (z beyond where the cap starts). Dropping now pushes a
   vertex along its view ray past the far plane (`HL_GlobeAway`), so a partly dropped triangle is cut
   where it was seen instead of smeared toward the camera; the depth-bias row uses the same function
   as the position. Picking on a cap finds nothing (`Params::InCap`).
2. **"Movement over where the two map edges meet is very strange, you lag left and right with the
   middle mouse button; in general the middle mouse button seems very buggy."** Two causes: the camera
   was moved back by a map width whenever it left 0..W, in the middle of a drag (the grabbed point
   then lay a width away and the drag jumped back); and the drag got the planet's point under the
   cursor, whose flat distance grows toward the rim, so each frame's correction overshot. Now: the
   map camera's own rays stay the game's flat rays while bent (drag, edge panning, zoom to the
   cursor): it moves as over the flat map, which turns the planet smoothly. Its drag and zoom ask
   the screen-to-map helper `FUN_140ba89e0` (shared with hover and clicks), so that helper is hooked
   and marks (thread-local) the calls from the camera's two call sites (`kSigGlobeCamPoint1/2`,
   0x1412f5b82 / 0x1412f5f34); the screen-ray hook then leaves those rays alone. The camera is moved
   back over the map only when the planet folds back into the flat map (or at once if flat).
   Tested: six middle drags westward turn the planet Europe -> Siberia -> Japan -> Pacific -> North
   America, steadily, across the seam.
3. **"Sometimes the map turns into a sphere and the city names and port icons are still there."**
   The sphere now appears at lower heights (the edge rule) than where the game hides its 2D icons.
   The map icons' update `FUN_140bb03c0` (`kSigGlobeIcons`) hands each province's icons the engine
   camera that sees it; the icons compare their `NGraphics *_CUTOFF` with its height (`camera + 0x184`,
   e.g. `FUN_1417271d0`, the victory point / capital icon: `CAPITAL_ICON_CUTOFF` at 0x1433e59b0). The
   hook sets the three engine cameras' heights to 1e7 for the length of that call while bent and puts
   them back (the matrices are made already, so drawing is not touched). Tested: flat over the
   Baltic with city names, ports and counters; one wheel step later a planet without any.

New signatures: `kSigGlobeCamPoint1`, `kSigGlobeCamPoint2`, `kSigGlobeIcons` (unique on 1.20, 1.19.5,
1.19.4.2; smoke `2/196`). Offline: 42 cached vertex shaders (all four modes) and 56 pixel shaders
(water, sea, caps, sky) compile.

## S11: fourth round (2026-11-24): polar seas instead of caps over the map

Owner: "the polar caps currently cover some of the things; better to put the caps on top of the
actual map and have some water between the map and the caps."

- The caps no longer touch the map: the terrain pixel shader's `HL_GlobeCapOut` patch and
  `Params::InCap` are gone, and `HL_GlobeSurface` / `HL_GlobeCull` no longer drop anything under caps.
- The map covers `north` .. `south` (test mod: 82 N .. 60 S); beyond its edges nothing is drawn
  (vertices beyond the map, and all of a wrap copy's pass, go through `HL_GlobeAway`; before, they
  sank into the planet), so the sky's pixels show there.
- The sky's pixel shader (`HL_GlobeSky`, now returning float4) traces the view ray onto the sphere;
  where it hits (only possible beyond the map's band, the map covers the rest), it draws the polar sea
  (constants F) or the ice (constants E) from the flat z where the ice starts (D.x / D.y, computed from
  `polar_cap_north` / `polar_cap_south`, clamped to the map's edges so the ice is never over the map),
  with the wavy edge (5 and 9 waves round the planet, amplitude 0.35 of a 2-degree edge). The colour
  is scaled by 0.35 (about what the lighting makes of a terrain colour). Its alpha is the glow: the
  sky returns 1 (bloom); the planet's surface 0 (the first try kept 1 and the ice glowed).
- Constants: six float4 (96 bytes). New keys `polar_cap_north`, `polar_cap_south`, `polar_sea_color`;
  `polar_cap = X` sets X / -X. `Unbend` reports a hit beyond the map's band as a miss, so picking on
  the polar seas finds nothing.
- Measured in game (screenshot pixels): vanilla's sea near the south edge 39..47 / 52..62 / 76..87,
  the polar sea with { 0.1 0.17 0.3 } 31 / 48 / 75, hence the default { 0.14 0.19 0.27 }.

# Part T: several planets (`globe` planets, plan)

Owner's request (2026-11-24): "adding more planets, a second earth for now, the same map; I want to be
able to have multiple maps and keep all functionalities; both planets have separate countries, which
work independently like normal HoI4 countries; I should be able to switch between the planets, no
matter which country I am, by zooming out and zooming into the planet." Then: "the planets should be
completely split maps: divisions can't move between the two planets, same with ships and planes; I
also want to add a LOT of planets later, up to 10 smaller than earth, but 2 is a good start."

Owner's choices (2026-11-24): one country per planet for the test; two new tags; branch
`feature/planets` off `feature/globe` (not merged); planes kept apart by the loader (not by distance).

## T1: the idea

HoI4 has exactly one map (one province list, one state list, one pathfinding graph). Independent
worlds with real countries therefore have to be **parts of one map**: the engine sees one big map and
everything (supply, AI, combat, saving, multiplayer) works as normal; the loader draws each part as its
own planet and keeps everything from crossing between them.

- **Map content (a mod):** the planets are rectangles of the map, separated by gaps of lake pixels.
  Lakes are neither land nor sea for movement: no division walks and no ship sails across them.
- **Loader (general):** `planet = { ... }` blocks in the globe settings name the rectangles; each is
  drawn as its own sphere, picked, and zoomed into; the loader blocks what does not need a path
  (planes, and units sent without walking).
- **Without `planet` blocks** the whole map is one planet: today's globe, unchanged.

## T2: layout and size

- **Earth-sized planets use the full map width**, stacked in bands: the engine's east-west wrap (the
  Pacific) then works for each of them as now. Twin Earth: 5632 x (2048 + 256 gap + 2048) = 5632 x 4352
  (both multiples of 256), about 26,800 provinces and 2,160 states.
- **Smaller planets** sit side by side in a band (e.g. four 1408-wide planets in one band). The
  engine's wrap is only at the map's edge, so their east-west seam needs connections: plain
  `adjacencies.csv` lines between the seam's provinces (land and sea), if the engine treats those as
  ordinary neighbours (T5 Q3); else the loader adds the neighbour entries at map load (the entry
  layout is known from Part R: `mapProvince+0x70`, stride 0x30).
- A smaller planet is drawn with its own radius (width / 2 pi); travel times on it are the map's
  (pixels), so a small planet is also quick to cross.

## T3: settings (draft)

```
globe = {
	# ... the existing keys; north / south / polar_* become the defaults for every planet
	planet = {
		name = PLANET_EARTH_A          # localisation key (for logs and a later UI)
		x = 0  y = 2304  width = 5632  height = 2048   # map pixels, y from the map's bottom (as z)
		north = 82  south = -60        # optional: this planet's latitudes and polar seas
		polar_cap_north = 85  polar_cap_south = -68
	}
	planet = {
		name = PLANET_EARTH_B
		x = 0  y = 0  width = 5632  height = 2048
	}
}
```

A trigger `is_on_planet = PLANET_EARTH_A` (state / province scope) for script follows easily.

## T4: what the loader does

- **Drawing:** a planet table (up to 16 planets) in the constant buffer; each vertex finds its planet
  by its flat position and is bent onto that planet's sphere; anything in no planet (the gaps) is
  dropped. Polar seas per planet (the sky shader traces every sphere).
- **Where the planets are in space:** the planet the camera is over is where it is now (under the
  camera, turning with it); the others stand beside it in a fixed arrangement, so zoomed out you see
  them all. With many planets the camera's top height may need raising (a define in the mod).
- **Flat map:** the camera stays inside its planet's rectangle (a planet's edges behave as the map's
  top and bottom edges do now).
- **Switching:** zoomed out, zooming in (wheel) with the cursor over another planet moves the camera
  onto that planet, at the point under the cursor; a click there selects as usual.
- **Picking:** the ray is tested against every sphere; the nearest hit gives the flat point.
- **Nothing crosses (T5 Q4):** divisions and ships by the map itself (lake gaps); planes and units
  moved without a path by loader hooks.

## T5: questions for the first test (before writing the loader part)

1. **Does the engine take a map taller than 2048?** (5632 x 4352.) The camera's limits, the minimap,
   the terrain textures (`map/terrain/colormap*.dds`, `world_normal.bmp`) and the province bitmap
   size have to follow. If it refuses, the planets go side by side in width instead (with seams, T2).
2. **Twice the provinces and states:** loading time, memory, the game's caches (province ids up to
   26,800, state ids up to 2,162).
3. **Seams:** do plain `adjacencies.csv` lines make ordinary neighbours (land and sea)? Tested with a
   small seam on the twin map.
4. **Everything that moves units without a path**, to block across planets (engine work, signatures
   on 1.20, 1.19.5, 1.19.4.2): air missions and air base range, rebasing air wings, paradrops, naval
   bombers / carrier air, nukes and missiles, expeditionary forces and volunteers. Units handed over
   in peace deals stay where they are (fine). Lend-lease and trade move equipment, not units: left
   alone unless the owner wants otherwise.

## T6: the test content

- `tools/make_planets_map.py` builds the twin-Earth mod **from the owner's own vanilla install** into
  `Documents/.../mod/hoi4_loader_planets_test/` (a total-conversion map mod, separate from
  `hoi4_loader_test`). The generated files are copies of game data, so they are **not committed**;
  only the generator is. It writes: the bitmaps (provinces, heightmap, terrain, rivers, trees, cities,
  world normal) stacked with the lake gap; the terrain textures; `definition.csv` (planet B's
  provinces numbered after A's, colours remapped); states, strategic regions, supply areas (new ids);
  `buildings.txt`, `unitstacks.txt`, `weatherpositions.txt`, railways, supply nodes, adjacencies,
  airports and rocket sites, continents (z offsets and ids remapped).
- History: two new tags (`PLA` "Earth A", `PLB` "Earth B"; plain flags, no focus trees) owning all of
  their planet's states, one bookmark with both. Vanilla countries own nothing, so they do not exist
  in that scenario.
- The globe settings with the two planets.

## T7: steps (each its own commits; the owner tests in game after each)

1. Generator for the twin map (map only, all states owned by `PLA` / `PLB`), load test (T5 Q1-Q3).
   Stop and report if the engine refuses.
2. Loader: `planet` blocks, drawing several planets, picking, flat camera kept in its planet,
   switching by zooming. Tests (pure maths, settings, shader compile).
3. Blocking across planets (T5 Q4), with signatures and fail-safe (without them: logged, and the
   feature says that planes can still cross).
4. Docs (MODDING, CHANGELOG, DEVELOPING), the test decisions (zoom to each planet, status).

## T8: step 1, the twin map (2026-11-24)

`tools/make_planets_map.py --game <HoI4> --out <Documents>/mod/hoi4_loader_planets_test` writes the
twin map in about a minute: 5632 x 4352 (Earth A at z 0..2047 with vanilla's ids, a 256-row gap of 22
lake provinces in one strategic region, Earth B at z 2304..4351), 26,848 provinces (B's = A's + 13,413,
colours remapped by a per-byte table chosen so no colour collides), 2,162 states (+ 1,081), 609
strategic regions (+ 304, and the gap's), buildings / unitstacks / weather positions / railways / supply
nodes / adjacencies (rules renamed `<NAME>_PLB`) copied with ids and z moved. Tags `PLA` / `PLB` own
their whole copy (capital state 64 / 1145, 12 infantry divisions in Berlin each), a single bookmark;
vanilla's countries keep only their capital line, so they own nothing and do not exist.

Three engine limits, each a crash, all found and lifted by the new feature `large_map`:

1. **Map scratch buffer (crash at "Executing History").** The map texture builders write 4 bytes per
   map pixel into `app+0x348`, allocated once at start with a fixed 50 MB (1.20 `0x1422963aa` in
   FUN_142296360: `mov dword [rdi+0x350], 0x3200000; mov ecx, 0x3200000; call new; mov [rdi+0x348],
   rax`), never checked. Found from the minidump: the write pointer (R12, at the crash `0x1412f2921` in
   FUN_1412f2550, the terrain type texture) was exactly 50.00 MB past the buffer's start saved on the
   stack. Vanilla needs 44 MB; a width-5632 map can be at most 2,327 rows. The loader runs in DllMain,
   before that code: it patches both immediates to width x height x 4 (whole MB), read from the
   provinces bitmap the game will load (`map/default.map`'s `provinces`, last enabled mod first).
   `kSigMapScratchSize` (shape: the size field = the pointer field + 8, both immediates 50 MB).
2. **Texture file limit ("Failed to load texture larger than MAX_TEXTURE_SIZE: map/heightmap.bmp",
   world_normal.bmp, the colour map; then a crash).** FUN_14248da20 refuses files over 16 MB
   (`cmp eax, 0x1000000` after the file size); the file is read into a buffer grown to its size, so
   only the limit is in the way. Raised to the scratch size + 1 MB. `kSigTextureFileLimit`.
3. **Terrain blocks (crash at the game's start in the texture binding, FUN_14249b270 from the terrain
   draw FUN_14130d210).** The first three texture pointers in the draw's list (renderer `+0x5c50`,
   `+0x5ba0`, `+0x5bd0`) had their upper half replaced by 0x7f7fffff (FLT_MAX) and their low byte by
   0. FUN_1413155d0 fills a per-block array at renderer `+0x5348` (8 bytes: a camera-copy byte, a float
   distance initialised to FLT_MAX), one entry per 256 x 256 block, counted as (width >> 8) x (height >>
   8): 176 on vanilla, 374 on the twin map; the next renderer field is `+0x5b48`, so the array holds
   256. The terrain chunks store their block as a byte (FUN_141bbc520, keyed type * 256 + block). Both
   count with `sar reg, 8` (two each); the readers only use the stored byte. The loader sets the four
   shifts to the smallest value that keeps the map within 256 blocks (twin map: 9, 512 pixels, 11 x 8
   = 88). `kSigTerrainBlocksBuild`, `kSigTerrainBlocksCamera`.

All four signatures unique on 1.20, 1.19.5, 1.19.4.2 (shapes 102/102). **In game (1.20):** main menu,
the bookmark offers Earth A and Earth B, the game starts as Earth A (Berlin, 12 divisions, "Plains
province in Moravia, owner Earth A"); zoomed out, Earth A below and Earth B above the gap (vanilla's
"Hearts of Iron IV" frame drawn at the bands' edges), each with its country name. error.log: only
vanilla scripts for countries that do not exist here, and missing character names for the new tags
(the generator now writes `common/names`).

## T9: step 2 design, the planets and the overview (owner's choices, 2026-11-25)

Owner: "when you zoom out enough, you get a 2D view of all the planets, you can put them all over, with
the planet name spanning the planet." Choices: the mod places the planets in the overview; each shows
as a flat disc (the planet seen from afar) or a mod's image, the mod chooses; the name curved across
it like the game's country names; zooming in lands where the cursor points, and zooming into empty
space pulls toward the closest planet a little more with each step.

Three zoom levels, driven by the camera's height:
- **Flat** (below the sphere rule): the flat map of the current planet; the camera stays inside its
  rectangle (north-south clamped, east-west wrapped within the planet for planets narrower than the map).
- **Globe** (as Part S): the current planet folds into its sphere; the others are not drawn.
- **Overview** (from `overview_height` to `overview_full_height`, progress p 0..1): every planet at its
  `overview = { x y size }` place (no block: a row by size), each at size x S world units; S goes from
  the globe's scale (p = 0: the current planet exactly as the globe) to the scale where the whole layout
  fits the view at `overview_full_height` (p = 1). The point of the layout under the camera (the focus)
  goes from the current planet to the layout's centre. Names fade in with p. Planets with `image` show it
  (drawn in the sky pass, a disc facing the camera) from p = 0.5, their map before.
- **Switching:** zooming in while p > 0 picks the planet under the cursor (else the one closest to the
  cursor's point of the layout); it becomes the current planet (the camera jumps to where that planet
  was last looked at, which is how it is shown, so nothing jumps) and the focus moves smoothly toward
  it; the planet then turns so that the point under the cursor comes on top. The game's own camera rays
  point straight down while p > 0 (no lateral zoom or edge pan in the overview).
- **Drawing:** one constant buffer with a table of up to 16 planets (8 float4 each: rectangle; centre
  and radius; look-at and its latitude; equator, radians per z and per x, kind; ice and height scale;
  name row; image cell; name width). Each vertex finds its planet by its flat position (none: dropped).
  The sky pass traces every planet (sphere or image disc) for the polar seas, the images and the names
  over them; the terrain's pixel shader lays the name over the map. Names: the localised `name` key,
  rendered by the loader (GDI, bold serif, upper case, an outline) into a texture, one row per planet,
  drawn along an arc across the planet. Images: loaded with WIC into one texture of 512 x 512 cells.

## T10: step 2, the planets and the overview (2026-11-25)

- **Pure part (globe.cpp/h):** `Settings::planets` (parsed `planet` blocks; a later block of the same
  name replaces it; at most 16), `ResolvePlanets` (the rectangles on the loaded map, keys inherited from
  the globe block, the overview row by size when not given), `PlanetAt`, `MakeParams(settings, planets,
  mapW, View)` filling the constant table (4 globals + 8 float4 per planet, 2112 bytes), `OverviewScale`
  (from the globe's scale at p = 0, the current planet exactly as its globe, to the scale where the
  layout fits 85% of the view at `overview_full_height`, geometric in the eased p), `Bend`, `RayPlanet`,
  `Unbend` per planet. The overview places planet i at look-at + (o_i - focus) x scale, radius
  size_i / 2 x scale, sphere top at y = 0; its rotation is its last look-at (the current planet: the
  camera's).
- **Shaders:** every vertex finds its planet by its flat position; on no planet (the gaps, the frame)
  it is dropped near the closest planet's edge (dropping it at its flat position made long slivers from
  the planet's edge across the screen). The sky pass traces every planet (sphere or the image's disc at
  the sphere's top) for the polar seas, the images and the names; the terrain's pixel shader returns
  `HL_GlobeNameOut( float4( vOut, ... ), Input.prepos )`. The names: an arc of radius 1.8 planet radii
  (2.5 looked straight), at most 1.6 radii long and 0.3 high, fill (red channel) dark, outline (green)
  light, faded in with the eased p. New mode `kLabel` for mapname.shader: the game's country and state
  names are dropped while the name alpha is above 0.25.
- **D3D:** the constant buffer is sizeof(Params); t21 the names (GDI on the main thread: a 2048 x 128
  row per planet, Georgia bold, upper case, letter spacing, the largest size that fits; the outline is
  the fill widened by 5 pixels), t22 the images (WIC, scaled to 512 x 512 cells, 4 per row).
- **Camera (plugin):** the current planet is where the flat camera is; flat, the look-at is kept in its
  rectangle (east-west wrapped within it); on the globe north-south within it. In the overview the
  game's own camera rays point straight at the look-at (no lateral zoom or edge pan); a zoom-in step
  (the height falling) picks the hovered planet, else the one closest to the cursor's layout point; a
  new planet gets the camera at its last look-at (nothing jumps) and the focus glides to it; each step
  sets a turn goal 40% of the way to the point under the cursor (the first try went all the way:
  Africa to Australia in one step).
- **Tried and dropped:** keeping the low flat view within 200 of the planet's edges by the visible area
  (vanilla's CAMERA_OUTSIDE_MAP_DISTANCE): the area the engine keeps is much smaller than the screen
  (z -121..131 at height 310), so it never acted; the look-at clamp alone gives vanilla's map-edge look.
- **Tests:** 318 checks (new: planets read and resolved, the gap on no planet, globe and overview
  placement, the overview's start equal to the globe, the layout fitting the view, picking in the
  overview, image planets), 84 cached vertex shaders (all five modes) and 112 pixel shaders compile.
- **In game (1.20, the twin map):** the overview shows Earth A and Earth B side by side over the
  starfield, "EARTH A" / "EARTH B" curved across them, no country names; zooming in over Earth B made
  it the current planet and went down to its globe and flat map (Australia), turning toward the
  cursor; zooming in over empty space below the middle glided to Earth A; hovering in the overview
  found provinces (sea zone tooltips); flat, the camera stops at each planet's edges. The vanilla map
  with the test mod (no planet blocks) is the one globe as before, `large_map` left alone.

## T11: owner's points on the overview (2026-11-25)

Owner: "if I zoom out to the planet selection and zoom in again, first it turns the planet in a weird
way instead of showing it the way it was; zooming in and then turning it with the middle mouse button
jolts back to where you zoomed. When the other planet disappears you should be able to move around.
Use the normal HoI4 font. You can hook into the max scroll, add general stuff to the loader."

- **No turn on zooming in:** the turn toward the cursor (a goal 40% of the way per step, animated) is
  gone; a planet zoomed into keeps the face it showed. The jolt was that animation pulling the camera
  back to its goal against the drag.
- **Moving once alone:** the camera's own rays point straight at the look-at only while another planet
  is on screen (its disc within the view: |offset| - radius below half the view's width / height at
  the camera's height); otherwise they are the game's, so dragging, edge panning and zooming toward
  the cursor turn the planet as on the globe. Tested: drags across and down turned Earth B (Africa to
  the Americas, then toward the pole), nothing snapped back; with Earth A still on screen drags do
  nothing.
- **The game's map names** are now dropped as soon as the overview shows at all (they came back half
  way while the planet names were still faint).
- **Font:** the map names' font is `gfx/fonts/hoi_mapfont4` (interface/core.gfx): a BMFont text `.fnt`
  (Tahoma bold 84, lineHeight 84, base 70, 575 characters, kerning) with a 2048 x 1024 uncompressed
  32-bit `.dds`. The game's mapname.shader uses the texture's RGBA as it is (the glyphs carry a dark
  core, alpha about 0.5..0.75, and a light low-alpha rim), so the names texture now holds the font's
  RGBA and the shader returns it times the names' fade. Read from the copy the game loads (mods first);
  key `name_font`; GDI Georgia (dark core, light widened rim) as the fallback.
- **camera_range (new feature, general):** `NFrontend.CAMERA_MAX_HEIGHT` (not NGraphics: the first test
  named the wrong table and nothing changed) is read by the map camera's constructor (1.20
  FUN_1412f3690: `cvttss2si eax, [rip+define]; mov [r14+0x6d4], eax`, `kSigCameraMaxHeight`, which also
  gives the define's address). The far plane is set by the engine camera's set-up (FUN_142358c50(cam,
  fov, aspect, near, far): `movss [rbx+0x1b0], xmm0`, `kSigCameraFar`) from a shared 4000.0
  (0x1429ccb94, also read by the edge clamp and others, so not patched) and read back by the
  projection's rebuild (FUN_142359750 / FUN_142359cd0) on every camera update. Each frame the in-game
  camera's three engine cameras get far = define x 4/3 when theirs is less. Tested: with 6000 the
  camera reached it, `far plane 8000 instead of 4000`, both planets whole. The planets test now
  raises the define to 6000 (`common/defines/zz_hoi4_loader_planets.lua`), the overview from 2600 to 6000.

# Part U: space, a navy between the planets (plan)

Owner's request (2026-11-25): "a new kind of mode similar to navy mode, with spaceships. If you zoom
out enough you see it; it should work like the navy, with space zones as sea zones and provinces in
them, spaceships assigned to missions there as in the sea zones. You either scroll out further so the
planets appear smaller, or the planets get smaller when you zoom out. Use normal ship models for now.
Where the planets are there are no space zones (spaceships can't fly there)."

Owner's choices (2026-11-25): the space map the size of one planet (a generator option, to change
later); a starfield with the zones' borders; regular ships never enter space,
spaceships never land. **Later features, not in this part:** supply ships that carry supplies from
one planet to another, and troop carriers with space invasions ("you can't defend a whole planet, but
you can defend the space outside it").

## U1: the idea: space is more map

The engine's navy works on sea provinces, sea strategic regions (missions are given per region),
naval bases, fleets and ship equipment. Space is made of exactly these, so all of it works natively
(movement, missions, combat, repairs, the naval UI, the AI):

- **The space map:** a rectangle of the map (as a planet is) filled with sea provinces; their strategic
  regions are the space zones. Each planet has a **hole** in it, at the place where it is shown.
- **Spaceports are state buildings on the planet** (owner, 2026-11-25: "just make it a state building,
  whoever owns the state can deploy ships; a planet can have multiple spaceports, so two can fight over
  a planet and both send ships out"; and: "make it a really expensive building so you can't just
  easily slap it down"). A visible ring of spaceport provinces around the planet was turned down as
  silly.
- **Hidden ports:** the engine bases ships at a naval base next to the sea they sail. So each hole in
  the space map holds a pool of hidden land provinces (16 per planet, each its own state, naval base 0),
  covered by the planet's disc: nothing extra to see; they touch only space provinces, so no division
  walks there and no regular ship sails there. Each spaceport on the planet is given one of them: the
  hidden port belongs to the owner of the spaceport's state and its naval base level follows the
  spaceport's level. A captured spaceport state takes its hidden port along; a spaceport gone frees
  its port. Kept in step by script (on construction finished, from the loader's engine_on_actions, and
  weekly: `transfer_state`, `set_building_level`; the pairing in state variables). Fleets based there
  show as docked at the planet.
- **Kept apart by the map:** no adjacency links a planet's seas to space (the lake gaps), so regular
  ships cannot enter space and spaceships cannot land. One rule is the loader's (U4): a new ship is
  deployed only at its kind of base (spaceships at a planet's hidden port, regular ships at planet
  ports).
- **Missions** (owner, 2026-11-25: "space zones aren't 100% the same as sea zones, they should have
  their own missions"). The engine's naval missions work in space zones as they are; renamed and tuned
  for space they are the start: **patrol, strike force, raiding** ("basically blockading"), **escort,
  training**. New missions, each engine work of its own (later parts):
  - **Blockade a planet:** ships in the zones around a planet keep the enemy's spaceships from leaving
    its spaceports (later its supply ships too).
  - **Orbital bombardment:** ships over a planet support ground combat on it (planet-wide shore
    bombardment).
  - **Intercept:** ships attack enemy fleets entering the zone, a defensive screen.
  - **Terrorize** (owner's own): "gives space superiority basically, but instantly runs away and
    doesn't try attacking at all, also has a lot of debuffs for attack and defense, but they also lower
    resistance and compliance by a small margin in planets close by; similar to patrol."
- **Its own map mode** (a space view of fleets and zones, apart from the naval one) and **its own
  control rules** (space superiority instead of naval supremacy): later parts too.
- **Spaceships:** new ship hull archetypes and ship units in script (as `ship_hull_light` and the
  vanilla ships are made), normal ship models for now, their own technologies.

## U2: the camera: the overview becomes the space map

The Part T overview (planets floating in space) is replaced by the space map when a mod defines one:

- **Over space** the camera is an ordinary flat camera over the space rectangle: the game draws the
  space provinces, their borders, the fleet counters, the mission map mode, selection and picking as
  over any sea. The loader draws each planet as a disc (as in the overview) in its hole, with its name.
- **Planet -> space:** zooming out past a planet's globe, the camera moves to the planet's hole in the
  space map at the height at which the disc there looks exactly as the globe did (camera height x hole
  radius / globe radius): no jump. From there on it zooms out over the space map as over a map.
- **Space -> planet:** zooming in over a planet's disc below that height, the camera goes back to the
  planet's globe (the reverse), then its flat map.
- So both readings of "zoom out further / planets get smaller" hold: the space map is zoomed like a
  map, and a planet shrinks into its hole on the way.
- **Look:** in the space rectangle the terrain's pixels show the background image (space.png) instead
  of land and water, the game's water is not drawn there, and the borders of provinces and zones stay
  (as the sea's in the naval map mode).

## U3: settings (draft)

```
globe = {
	space = { x = 0  y = 4608  width = 5632  height = 2048 }   # the space map (map pixels)
	planet = {
		name = PLANET_EARTH_A
		x = 0  y = 0  width = 5632  height = 2048
		orbit = { x = 1500  y = 5632  radius = 160 }   # its hole in the space map (centre, radius)
	}
	...
}
```

Without `space` the Part T overview stays as it is.

## U4: the loader's part

1. Settings (`space`, `orbit`), the shaders: the space rectangle flat with the background, the planets
   drawn as discs in their holes while the camera is over space, the names on them.
2. The camera switch between a planet's globe and its hole in the space map (both ways), picking over
   space (the game's own, it is flat) and on the discs.
3. Deployment: find where the game picks the naval base a new ship goes to (production, "deploy at")
   and allow only bases of the ship's kind (spaceship = its hull archetype is one of the mod's space
   hulls, from a setting; a space base = a naval base in the space rectangle). Signatures on 1.20,
   1.19.5, 1.19.4.2; fail-safe (without them: logged, ships may be deployed at the wrong kind of base,
   and they would then be stuck there).

## U5: the test content (generator)

`tools/make_planets_map.py --space <width>x<height>` (default: one planet's size) adds:
- the space band (lake gaps around it, as between the planets), filled with sea provinces of about
  vanilla's sea province size (a jittered grid), grouped into space zones (strategic regions of about
  30 provinces), no weather;
- per planet a hole at its place, filled by 16 hidden land provinces (each its own state, owned by the
  planet's country for now, naval base 0, no other buildings);
- the spaceport (a state building, very expensive, only on planets) and the script that pairs each
  spaceport with a free hidden port of its planet and keeps owner and naval base level in step;
- the spaceship hulls (light, cruiser, heavy, carrier copies of vanilla's hulls under new names),
  spaceship units and a technology that gives them, localisation;
- the globe settings: `space`, each planet's `orbit`.

## U6: questions for the first test

1. Does the engine take sea provinces and naval regions that touch no other sea (only their orbit
   ports)? Naval missions, combat and the AI there.
2. One-province states in space whose naval base and owner are set by script: ships deployed there,
   repaired, based; two countries' ports in the same hole.
3. New hulls in the naval designer from script alone (the designer, the equipment variants, the
   production line).
4. The camera switch: setting the camera's position and height directly (the map camera's eye and its
   target, as GlobeShiftCamera moves them) without the game's zoom fighting it.
5. Where the deployment location is checked (U4.3).

## U7: steps (each its own commits; the owner tests in game after each)

1. Generator: the space band, the holes with their hidden ports, the spaceport and its script, the
   spaceship hulls and units; load test and the naval part by hand (build a spaceport, build a
   spaceship, deploy it at the planet, give a mission in a space zone).
2. Loader: settings, the space look, the planets in their holes, the camera switch, picking.
3. Loader: deployment by kind.
4. Docs, tests, the test decisions.
- Still open from Part T: keeping planes and non-walking unit moves on their planet (T7 step 3).
- Later parts: the new space missions (blockade a planet, orbital bombardment, intercept, terrorize),
  the space map mode, space superiority; supply ships between planets; troop carriers and space
  invasions.

## U8: step 1, the space band (2026-11-25)

`tools/make_planets_map.py --space-height 2048` (default; 0: none) adds above the planets a gap of
lakes and the space band: 5632 x 2048 (the map 5632 x 6656, 28,038 provinces; `large_map`: scratch
143 MB, terrain blocks of 512 pixels, 11 x 13 = 143), a column of lake tiles at the east edge (no
east-west wrap), a grid of 56 x 21 cells of about 96 pixels: 1,126 sea provinces in space zones of 6 x
5 cells (strategic regions "Space Zone N", no weather), per planet a hole of 5 x 5 cells (its 16 border
cells hidden ports: land, `plains`, a new continent `space`, each its own state "Spaceport Dock N
(Earth A)", `wasteland`, owned by the planet's country, flags `hl_port`, `hl_port_<k>`, `local_supplies
= 20`; its inner 3 x 3 cells a lake), the holes in a land region "Orbit of Earth A". Planet states get
`hl_planet_<k>`.

Content: spaceship hulls `space_hull_light/cruiser/heavy` (vanilla's hull archetypes and their numbered
hulls copied, renamed, `active = yes`, vanilla's `alias` dropped), units `space_destroyer`,
`space_light_cruiser`, `space_battleship` (vanilla's, `sprite` kept: the normal ship models), the
spaceport (`space_port`, a state building, 40,000, one per state, sharing slots), Germany's 1936
technologies and its first light / cruiser / heavy hull designs on the space hulls ("Orbital Frigate",
"Orbital Cruiser", "Orbital Battleship"). The script `hl_space_port_sync` (weekly, in a country scope:
a scripted effect called with no scope is refused, "Invalid Scope"): per planet, ports whose spaceport
is gone go free (naval base 0), spaceports without a port get a free one of their planet (state
variables `hl_port` / `hl_port_of`), every paired port gets its spaceport's owner (`is_owned_by`; `owner
=` is no state trigger) and naval base 10. The test start: each capital a spaceport paired with its
planet's first port, and a fleet there (3 Orbital Frigates, 1 Orbital Cruiser, `load_oob`). The globe
settings get the band as a temporary planet "Space" so the camera can go there (until step 2).

Found on the way:
- **"Failed to load the map: some errors are present in the map definition"** when a game started,
  with nothing in error.log: the check is FUN_141d70d00 (the map object's byte `+0x979`, cleared by
  FUN_140202130) and its message `MAP_ERROR: gun emplacement province ... is invalid for state ...`
  (from FUN_140cb89a0) does not reach error.log. Fixed by giving each port state the building
  positions a vanilla one-province coastal state has (per province: supply node, bunker, special
  project facility; per coast: naval base spawn (the sea next to it), coastal bunker, naval supply hub,
  naval headquarters, floating harbour (the province itself); per state: factories, air base, ...).
- "Bases in Low Supply" for the ports (nothing reaches space by rail or sea): `local_supplies = 20`.
- Warnings left: the space hulls are not in `script_enum_equipment_bonus_type` (documentation only;
  vanilla's list would have to be replaced).

In game (1.20): the game starts as Earth A; the overview shows Earth A, Earth B and Space (the holes as
rings of the owners' colours); over space the naval tooltip ("Control ratio", "Patrol Missions",
"Minimum for zone control 375"), the region window "Space Zone 16", the zones' borders as a grid; the
"Orbit of Earth A" base had its naval base (a low-supply alert, gone with `local_supplies`); no
script errors. Not yet checked by hand: building a spaceport, producing spaceships, deploying them,
giving a mission in a space zone (the owner's test).

## U9: owner's test of step 1, and the space navy kept apart (2026-11-25)

Owner's test: patrolling in a space zone works; another spaceport works (it gets a hidden port of its
own on the ring); **spaceships can be deployed to any planet port but not to the spaceports**, though
assigning a new spaceship to the space fleet deploys it at that fleet's port; **regular ships can be
deployed to the space fleet** too. Owner: "the space map should be everywhere, with the planets inside
it so the spaceships can move around" (the Part U2 picture; the "Space" disc in the overview was only
step 1's way there), "add a new production tab for the spaceships", and "maybe better a whole new type,
similar to the navy, as navy and air are different".

Decision (owner, 2026-11-25): **the space navy stays the engine's navy underneath, kept strictly apart
by the loader** wherever the two meet. A fourth unit domain beside army, navy and air is wired into the
engine everywhere (combat, movement, supply, missions, UI, AI, saves, multiplayer) and was not chosen.
Where they meet, from the test:
- **Production:** spaceships in a production tab of their own (`production_tabs`, a new tab and button),
  not in the naval tab.
- **Deployment:** a spaceship line deploys only to spaceports (and space fleets), a regular ship line
  never there (the deployment's base list and its fleet list both filtered).
- **Fleets:** a fleet based at a spaceport is a space fleet: no regular ship joins it, no spaceship joins
  a planet's fleet (assignment, reinforcement, transfer, merging).
- Later, as planned: the space map mode, space missions, space superiority.

Steps from here: step 2 the space map as the zoomed-out view (U2); step 3 the separation above.

## U10: step 2, the space map as the zoomed-out view (2026-11-26)

- **Settings:** `space = { x y width height }`, `space_height` (2600), per planet `orbit = { x y radius
  }` (the generator: the hole's centre, radius 250 for a hole of 5 x 5 cells of 96: a little smaller
  than the hole, so the spaceport docks show as a ring in the owners' colours round the planet).
- **Constants:** two more float4: S = the space map's rectangle, U = (over space, the camera's look-at
  x). The wrap-copy test and the background's drift now use U.y (the camera's look-at x; with the
  camera over space it is not on a planet).
- **Shaders:** over space a point in the space rectangle stays where it is (flat), except inside a
  planet's hole (dropped where it was seen; its neighbours are flat too, so nothing is smeared);
  points on a planet are bent onto its sphere at its orbit (`MakeParams` with `View::space`: centre
  (orbit x, -r, orbit z), radius r, the planet's own radians per x and z, turned to its last look-at);
  the gaps dropped. The terrain's ground over space is dark (`HL_GlobeSpaceGround`) and its final
  output gets the background image added (`HL_GlobeNameOut`), so the space map is as bright as the
  sky beside it and the map modes and borders stay over it (first tried: the background as the
  ground's diffuse, lit and fogged it was far darker than the sky, even times 2.5). The game's map
  names on the planets' globes are dropped over space, the space map's own kept.
- **Camera:** `GlobeSetCameraHeight` (new) moves the eye and its target along the line from the
  look-at, so the camera keeps its angle. Planet -> space when the globe is whole (t = 1), the height
  reaches `space_height` and the planet has an orbit: the camera to the orbit's centre, height times
  r / (planet width / 2 pi). Space -> planet when the camera's look-at or the cursor (the game's hover
  ray hitting the disc; zooming toward the cursor does not bring the look-at onto the disc) is over a
  planet's disc and the height is below 90% of the matching height: the camera to the planet's last
  look-at, height divided by the same factor, the globe kept (its sphere state's enter height set).
  Over space the camera's own rays and the edge clamp are the game's, the 2D icons are not hidden
  (fleet counters), the look-at is kept inside the space rectangle; non-camera rays that hit a disc are
  re-aimed at that planet's province.
- **Tests:** 329 checks (new: space and orbits read; over space both planets drawn, each in its orbit
  with its top at the map's level, turned as last looked at; a ray onto a disc finds its province).
- **In game (1.20, the twin map with space):** from Earth A's globe at 2628 the camera went to the
  space map at 733; zoomed out, the space map showed both planets in their rings over the starfield,
  as bright as the background beside it; the cursor over Earth B while zooming in: at 652 the camera
  went to Earth B's globe at 2336. Not yet: fleets and missions checked over the new view (the owner's
  test), the step 3 separation.

## U11: the 1.20.1 crash, and the space map checked in game (2026-11-26)

- **The crash:** Steam updated the game to 1.20.1 (`v1.20.1.0.0fd1`); its hash was not listed, so the
  engine tier was off (`large_map` with it) and the twin map with space crashed while loading (an
  access violation, as before `large_map`). Signatures 202/202 and code shapes 104/104 match on a copy;
  listed as `1.20.1_vanilla`.
- **Black crescent in each hole:** the disc's sphere hung below the map (top at the map's level), so
  the tilted camera saw into the hole beside it, where the rim's triangles (partly dropped: the part
  before the far plane still drawn) showed dark. The sphere is now centred on the map's level: its
  outline covers the whole hole from any angle and the rim lies behind it. The camera heights at the
  switch keep the distance to the sphere's top: planet -> space `h * scale + r`, space -> planet
  `(h - r) / scale`, below `space_height * scale * 0.9 + r`.
- **Space darker than the sky beside it:** the sky writes alpha 1 (its glow), the space map's ground
  wrote 0. Measured on screenshots across the space map's west edge: alpha 0 gave 24 against the
  sky's 34 (blue 76 / 92), alpha 1 gave 45 / 35, alpha 0.5 gives 34 / 35 (blue 92 / 93): 0.5.
- **Wrong look-at after space -> planet:** `SpaceFrame` moved the camera to the planet's last look-at,
  but `Frame` went on with the space look-at it had read (z ~5600), and `Confine` moved the camera
  south by the difference (Earth A ended on its south edge). `SpaceFrame` now returns the new look-at
  and height. Earth A round trip: Europe before and after; Earth B: Africa on its disc and its globe.
- **"Between the planets" across space:** the game writes a sea region's name across its provinces;
  the gaps' strategic region surrounds the space map, so its name ran across space. The generator
  gives it an empty name.
- **Fleets over space (1.20.1):** the naval map mode's hover names the space zones ("Space Zone 5",
  the dominance tooltip); the First Space Fleet (docked in Spaceport Dock 1 (Earth A)) took a patrol
  over Space Zone 15 and was "Operating in Space Zone 13" after 4 days; its counter shows over space
  when zoomed in (the game's own icon cutoff hides it far out). Not yet: the naval map mode's sea
  colours over space (they are drawn by the game's water, hidden while bent); a space map mode is a
  later part.

## U12: the lag over space, and the docks out of sight (2026-11-26)

- **The lag (owner: "if I zoom in fully to the space map it just starts lagging like crazy"):** over
  space the loader opened every frustum plane and widened the visible area each frame (as for the
  globe), so the game handled both whole planets as visible. Measured (1.20.1, frame rate logged
  every 2 s): 53-55 fps from 1700 down to 924, then 24 below about 900 (`UNITS_ICONS_DISTANCE_CUTOFF`,
  `FACILITY_DISTANCE_CUTOFF`, the base icons: 900), 17 at 206 and 11 below about 100 (shadows 400,
  railways 300). Not the widened area (11 fps without it).
- **Fix:** the terrain decides what it draws in two functions, both testing boxes against the main
  camera's four side planes (`lea rax, [r8+0x1c0]`, the planes at engine camera +0x1b8, the cameras at
  map camera +0x10 / +0x230 / +0x450): the per-block camera choice FUN_1413155d0 (renderer, map
  camera), 256 x 256 blocks into renderer +0x5348, and the per-patch detail and camera choice
  FUN_1413146e0 (renderer, ?, map camera), 64 x 64 patches into renderer +0x4970, which the terrain
  draw FUN_14130d210 reads (a patch is drawn when its byte has the camera's bit). Hooking only the
  block choice drew nothing on the discs (the sky's sphere showed); both are needed. Over space, while
  a disc is in view, the main camera's six planes are opened for those two calls alone and put back
  after; nothing else sees them open, the visible area is not widened. Result: 60 fps (the vsync cap)
  at every height from 1700 down to 50, the discs drawn with their terrain. Signatures:
  `kSigTerrainBlocksCameraStart` (the block choice's start; the bytes large_map rewrites are not in
  it) and `kSigTerrainPatches` (inside the patch choice; its start from `.pdata`, not a chained
  fragment), both unique on 1.20.1, 1.20, 1.19.5 and 1.19.4.2; the shape check (both read the planes
  at the frustum planes + 8, the patch choice starts within 0x1000 before the match) passes on all four
  (105/105). If either is missing or different, over space every plane is opened as before.
- **A disc in view:** the game's visible area (read right after its camera update) within 1.2 radii of
  a planet's orbit (its sphere rises a radius above the map). Over empty space nothing is opened.
- **The docks out of sight (owner: "the space docks shouldn't be visible right?"):** first tried
  hiding a square `hole` round the orbit: borders, models and names dropped there (fine), and the
  terrain there drawn as the space round it, which never matched: the docks are land, and the light,
  the fog of war and the border glow treat land and sea differently (+12 brighter even with no shine
  and no border glow; the background alone was darker, the hole's ground clipped showed black where
  the background image is dark, a fogged estimate was +15 brighter). Dropped. Instead the disc covers
  them: centred on the map, a sphere covers everything within its radius from any angle, so the
  generator now gives the disc the radius of the hole's corners (half its diagonal + 4: 348 for holes
  of 5 x 5 cells of about 97). The neighbouring sea cells lie partly under the disc's edge (a fleet
  there shows at the planet's edge, as in orbit). Space -> planet then at 1254 (2600 x scale x 0.9 +
  348), planet -> space at 1361.
- **In game (1.20.1):** both discs drawn whole, no ring, no square; Earth A -> space at 1361, the
  cursor over Earth B: at 1254 to Earth B's globe at 2333 (Africa); the First Space Fleet docked in
  Spaceport Dock 1 (Earth A), its missions bar; error.log without errors.

## U13: step 3a, the spaceships' production tab (2026-11-26)

- No loader code: the planets test uses `production_tabs`. `common/hoi4_loader_production_tabs/
  hoi4_loader_space_tabs.txt`: a tab `hl_space_ships` with the three space hulls, removed from `naval`;
  its button `hl_space_tab_button` (naval picture, tooltip "Spaceships") and glow in the generator's copy
  of `interface/countryproductionlineview.gui`, in the free place of the top row (x = 265), inserted
  before the naval repair button.
- **In game (1.20.1):** `hl_space_ships: button hl_space_tab_button bound (with glow)`, naval 3
  archetypes removed, the new tab 3 added; the button opens the dockyard list with the Orbital Cruiser,
  the Orbital Frigate and the light, cruiser and heavy space hulls; the naval tab lists vanilla's ships
  only (convoy to submarines).
- Next (3b): deployment and fleets kept apart in the engine (spaceship lines only to spaceports and
  space fleets, regular ships never there, no mixed fleets).

## U14: step 3b, the two navies kept apart (`ship_domains`, 2026-11-27)

A general feature: domains of ships (archetypes) and of naval bases (continents of their states);
domain 0 is everything else.

**Where built ships go (1.20 addresses).** A finished ship is equipment until a naval deployment
target (`CNavalDeployment`, vtable `0x1429e11f8`: tag +8, task force handle +0xc, theater group handle
+0x14, naval base province +0x1c, design +0x20, the country's design info +0x28 with +0x10 "is a ship")
delivers it: `FUN_140d72900(target, count, line, ?)`, called by the naval production line
(`FUN_140ff6b30`), the delivery of equipment lists (`FUN_141078790`) and `create_ship`
(`FUN_14036aa60`). Not a ship: into the stockpile (country +0xf68, `FUN_140ed4ee0(stockpile, design,
count)`). A ship: the province is the target task force's fleet's base (`FUN_140dd9520`: task force
+0x340 fleet, +0xd8 base, +0xa4 id), else the target's base (+0x1c), else the default
(`FUN_140d76200`: the country's base manager `FUN_1407426c0(country)`, its list +0x18 / +0x24, `may
use` `FUN_140f1fcf0(base, &tag)`, the highest level +0x18, base province +0x10); then
`FUN_140d74410(target, province, count, line, ?)` puts the ships into a task force at that province
(an existing one of the target, or of the theater, else a new one in a reserve fleet).
- The hook: from the ship branch's code (`kSigShipDeployBranch`, the function's start from the unwind
  table) the ships' domain (design +0x3f0 type, +0x538 archetype: production_data's offsets) against
  where the game would put them (the same order, calling the game's functions); if that is another
  domain: the target's task force and theater cleared and its base set to the best base of the
  domain for the one call (put back after); with none: the stockpile.
- **The domain's bases:** the manager's list holds only the bases the map started with (535 on the
  twin map: none of the docks, whose bases the start script builds); the lookup by province
  (`func_0x140f16250(manager, id)`, a hash; `kSigShipBaseByProvince`, its manager call cross-checked
  with the default base's) finds them. And `may use` is `FUN_140eeefe0(province, &tag, &tag, 1)`:
  the access test `FUN_140ef28d0` and the province's area +0xd0 equal to the country's
  (`FUN_1407390d0(country, 0)`): a dock is never in the capital's area, which is why in step 1 the
  spaceships could not be deployed to the docks. A domain's bases need the access test only
  (`kSigShipBaseAccess`, its country call cross-checked).
- **Continents:** `CIsOnContinentTrigger` (slot 22) reads a STATE's continent: the states array (game
  state +0x2c8 / +0x2d4, the loader's StateById), state +0x30, +0x140, compared with the database's
  entry for the token (`kCodeContinentRead`). Province +0x30 is something else (null), the static map
  province +0x140 faults. So: per state its continent, its provinces the domain.

**The commands** (lockstep `CCommand`s, slot 9 can execute, hooked by RTTI; refused = the low byte
cleared): `CMoveShipsCommand` and `CNavyDetachShipsAndMergeCommand` (ship handles +0x28, count +0x34,
target task force handle +0x40, minus 0x10), `CSetFleetCommand` (fleet handle +0x28, task force handles
+0x30 / +0x3c), `CSetFleetHomeBaseCommand` (fleet +0x28, province +0x30), `CSetNavalDeploymentTargetCommand`
(line +0x28, task force +0x30, theater group +0x38, base province +0x40). Every object read is checked
by its class (`CShip`, `CTaskForce`, `CFleet`, `CNavalProductionLine`) and a task force's ships must
point back to it (ship +0x728); a ship's archetypes are its equipment's (ship +0x40: +8 entries of
0x18 with the archetype first, +0x14 count); task force ships +0x348 / +0x354; fleet task forces
+0xb8 / +0xc4. Anything unexpected lets the command through (logged).

**Checks:** signatures 207/207 and code shapes 108/108 on 1.20.1, 1.20, 1.19.5, 1.19.4.2.

**In game (1.20.1, the planets test regenerated):** `space: 3 archetype(s), 1 continent(s)`, `32
province(s) in states on the domains' continents (2194 of 2194 state(s) with a continent)`.
- "Test: build a spaceship" (`create_ship`, Orbital Frigate): `PLA: 1 space ship(s) delivered at
  province 26872 (a base of their domain) instead of 9498`: a new "Earth A Reserve fleet 2" docked in
  Spaceport Dock 1 (Earth A) with the Light Space Hull 1 (Orbital Frigate). Before the access test
  was split off it went into the stockpile (no usable base).
- "Test: build a destroyer" (a regular Test Destroyer design): kept where the game put it, "Earth A
  Reserve fleet 1" docked in Holland (Rotterdam).
- An Orbital Frigate line's deploy target: the destroyer's reserve fleet and Abruzzo (a regular base)
  refused (the line stays as it was; the log line once), the First Space Fleet accepted.
- Not tested yet: the commands that need drag and drop (ships between task forces, task forces into
  fleets, a fleet's home base); the AI over months.

## U15: the owner's test of step 3b: the deploy list, the fleet window, Earth A's stripes (2026-11-27)

- **Deploy target list (owner: both kinds listed in both lines' lists, choosing the wrong one just does
  nothing).** The list is built by `FUN_141e3b3c0(view)` (`kSigShipDeployList`: the theater entries,
  then the fleet entries from `FUN_14071c270(country, out)`, the country's task forces (fleets +0x278 /
  +0x284, each fleet's task forces via `lea rax, [rcx+0xb8]`), then the bases of the capital's area that
  "may use" (`FUN_140f1fcf0`) allows). The window holds its naval line's handle at +0x600 (a refit
  line's at +0x608), as the entries' click handlers (`FUN_141e38d60` ...) read it for the command (the
  builder's own +0x5f0 / +0x4f8 is the game GUI, not the line). While the list is built for a line of
  a known domain the task force list drops those of other domains and "may use" says no to bases of
  other domains. In game (1.20.1): the Orbital Frigate line lists Earth A Theater 1 and the First Space
  Fleet only; a Test Destroyer line the theater, the destroyer's reserve fleet and the Earth bases, not
  the First Space Fleet.
- **The fleet window (owner: regular ships could be put into a space fleet there).** Its drag and drop
  is `CReorganizeShipsCommand`: the fleet (+0x48) and its new task forces, entries of 0x80 (+0x30, count
  +0x3c) with their ship handles (+0x58, count +0x64) and an existing task force (+0x70); refused when
  its ships are of two domains, or of another than the fleet's. Not tested in game (drag and drop).
- **Earth A's dark stripes:** the generator stacked the DDS textures (colour map, water colour, water
  spec) with the space band's filler rows after the copies, but DDS rows are top-down (north first),
  so everything moved south by the band: Earth B (identical copies) by chance in place, Earth A's
  rows the filler (the texture's north edge row repeated down every column: stripes along the
  meridians, strongest at sea). The band's rows now go first. The BMPs (bottom-up) were right.
- **Owner's test (2026-11-27):** everything works: the deploy target lists, the fleet window, the
  stripes gone.

## U16: a new fleet of two domains, the domain's bases in the deploy list (2026-11-27)

- **New fleet** (`CCreateFleetCommand`, slot 9): the selected task forces (handles +0x38, count +0x44,
  as `FUN_1413e6d30` reads them) and ships (+0x50, count +0x5c) must be of one domain. Not tested in
  game (it needs a selection across fleets).
- **Correction:** `FUN_140ef28d0(province)` is not an access test: it only looks the province up in
  the game's naval base table (game state +0x698, a hash by province id). The game's "may use" is
  "has a base" and "its area (+0xd0) is the country's"; there is no ownership check of its own. With
  only the first, Earth B's dock showed in Earth A's list. A domain's base is now usable by the
  country that controls the province (`DomainBaseUsable`: the base table and `ProvinceController`),
  in the delivery, the list and the command check alike.
- **The domain's bases in the list:** the builder makes its base entries in a pool at the window
  (CPdxArray +0x5a8: count +0x5b4, capacity +0x5b0, allocator +0x5b8 with alloc(size, 8) at vtable +8
  and free at +0x10): an entry from `operator new(0x5d8)` and `FUN_141e346e0(entry, gui, window)`
  (gui = window +0x5f0 +0x4f8), filled by `FUN_141e39860(entry, base)`; then sorted (`FUN_141e32a60`
  up to 32, else `FUN_141e32d00`, both with (begin, end, ...)) and added to the list widget from the
  pool. Hooked: both sorts; after the game's sort, when the sorted array is the window's pool and the
  line has a domain, one entry per usable base of the domain is made the game's way and appended (the
  widget is filled from the pool right after; the entries stay in the pool for the next build).
- **Choosing it:** the target command's can-execute checks the base with the game's "may use"; while
  that runs for a line of a known domain, "may use" says yes to the domain's usable bases and no to
  other domains' (only then; the AI and other ships still never use the docks).
- **In game (1.20.1):** the Orbital Frigate line lists Earth A Theater 1, the First Space Fleet and
  Spaceport Dock 1 (Earth A) (10), not Earth B's dock; choosing the dock sets it ("Spaceport D...")
  and it stays after 18 days.

## U17: merging task forces and a theater's new fleet (2026-11-27)

The owner could still mix them: two task forces selected and a right-click on the theater's fleet
list made a new fleet; a navy task force selected and a right-click on a space task force merged
them. A temporary build logged every naval command's can-execute to find which ones these are
(and the reserve route the test needed):

- **Merge** (`CMergeNaviesCommand`, can-execute `FUN_1414038e0`): task force handles +0x28, count
  +0x34 (minus 0x10), all into one task force (`FUN_140727b20`). Now: all of one domain.
- **A theater's fleets** (`CSetNavyTheaterGroupForCommand`, can-execute `FUN_141b17c10`, 16 bytes on all
  four builds, `kCodeTheaterFleetCanExec`): country tag +0x28, new-theater flag +0x2c, theater handle
  +0x30, fleets +0x38 / +0x44 (moved whole), task forces +0x50 / +0x5c (minus 0x10): unless they are
  one fleet's all, they become a new fleet (`FUN_140dbe050(tag)`, `FUN_140dbaa80(fleet, tf, 1)`). The
  right-click on the fleet list and "New Theater" both send it. Now: the task forces of one domain.
- **The set-fleet command without a fleet** (a new one) was let through; now its task forces must
  be of one domain too.
- **Reserve fleets** (`CSetAsReserveFleetCommand`: fleet +0x28, task forces +0x30 / +0x3c, ships +0x48
  / +0x54, theater +0x60; `FUN_1413efeb0`) are left alone: the game also delivers new ships of any
  kind into a theater's reserve fleet, so it stays a pool that may hold both; nothing can make a
  fleet or a task force of both out of it.

**In game (1.20.1):** the space fleet's task force assigned to Earth A's reserve, a test destroyer
delivered there too. Both selected, right-click on the fleet list: `a new fleet in a theater
refused`; "New Theater": refused; destroyer selected, right-click on the space task force: `merging
task forces refused`; nothing changed. Checks: 108/108 shapes, 208/208 signatures on 1.20.1, 1.20,
1.19.5, 1.19.4.2; smoke passed.

## U18: planets of different sizes in space (2026-11-27)

Owner: "can we have different sizes for planets?" The loader had it already: a planet's disc in
space is its `orbit` radius, and everything over space reads it per planet (the camera's height
factor `orbitR / (width / 2 pi)` both ways, the disc's culling margin, its name). What was fixed is
the generator, which made every hole 5 x 5 cells:

- `--planet-sizes 5,3`: per tag the hole's side in cells (odd, 3 to 9; default 5): its 4n - 4 border
  cells the docks (16 for 5, 8 for 3), the inner cells the lake, the disc's radius half the hole's
  diagonal + 4 (348 for 5, 210 for 3). Refused when the holes don't fit the band.
- **Found on the way:** with 5,3 the game said "Failed to load the map: some errors are present in
  the map definition", nothing in error.log: the generator never emptied `--out`, so the 8 dock states
  Earth B no longer has (`2187-...2194-Spaceport dock 9..16 PLB.txt`) stayed, on provinces that are now
  space. A run now empties `--out` first, only when its `descriptor.mod` is this script's (anything
  else: refused).

**In game (1.20.1, `--planet-sizes 5,3`):** the map loads (24 docks); over space Earth B is drawn at
about 0.6 of Earth A's size, its name scaled with it, its docks out of sight under it.

**The zone name in the planet** (owner's report): see U19.

## U19: the space map's names at a planet's disc (2026-11-27)

The owner's screenshot: over space, "Space Zone 24" arcing round Earth A's top with only "E 24"
readable, the rest wedges reaching into the planet. The zone's cells wrap round the hole, so the
game curves its name along them, partly over the disc (which reaches past the hole to its corners).
`HL_GlobeLabel` sent every name vertex through `HL_GlobePoint`, which pushes a space point inside a
disc away (the ground there is dropped): a letter with one edge inside was stretched off.

- **Over space** the space map's names now stay flat (unless in a wrap copy), and the map name
  shader's pixel stage hides a name's texels over a disc (`HL_GlobeSpaceCover(v.vPrepos)`, patched
  after `vSample = tex2D( DiffuseTexture, v.vTexCoord )`, only in `mapname.shader`): the planet
  hides what lies under it. Keeping them flat alone showed the docks' own names (their owner
  "Earth A", twice) over the planet.
- **On a planet's globe** every name not on that planet is dropped (the space map's, other
  planets'); before, they were bent round its horizon by `HL_GlobePoint`'s "on no planet" branch.

**In game (1.20.1):** over space the zone names stand flat in their grid, "Space Zone 24" reads whole
along Earth A's top edge, its letters cut where the planet covers them; no dock names over the
planets; Earth A's globe from 2300 shows no zone names at its pole. Smoke passed.

## U20: space terrains, and the space zones' tooltips in space words (2026-11-27)

Owner: "different types of spaces ... like asteroid belt which gives a penalty for movement" and the
deep space tooltip saying "Ocean" with the naval lines. Both in one run (owner: "start with 1 and since
its pretty easy you can also do 2 in the same run").

**1. Terrains: plain data.** Vanilla has sea terrains beside `ocean` (`water_fjords`,
`water_shallow_sea`, `water_deep_ocean`: `naval_terrain = yes`, per unit type `units = { attack
movement defence }`, `navy_visibility`, `positioning`, `minimum_seazone_dominance`), picked per
strategic region (`naval_terrain=water_deep_ocean` in 63 vanilla regions; definition.csv says `ocean`
for every sea province). The tooltip's first line is the terrain's name key (`water_deep_ocean: "Deep
Oceans"`). The generator now writes vanilla's terrain file with `space_deep` ("Deep Space", minimum
250) and `space_asteroids` ("Asteroid Belt": the three space units -30% movement, -10% attack and
defence; navy visibility -0.3, positioning -0.15, minimum 100) added, a belt column of zones halfway
between each two neighbouring planets (5 zones, 126 provinces, "Asteroid Belt N"), every other zone
deep space, the provinces' definition.csv terrain the same as their region's.

**2. The tooltip's words: `ship_domains` waters.** A domain's `terrains` are its waters; their zones'
tooltips read any key `K` as `K_<domain>` when the mod defines it.
- **The keys:** `MINIMUM_SEAZONE_DOMINANCE_NEEDED`, `NAVAL_DOMINANCE_CONTESTED`,
  `NAVAL_DOMINANCE_CURRENT_VALUE`, `NAVAL_DOMINANCE_BASE`, `SEAZONE_MINIMUM_DOMINANCE`,
  `CONVOY_DOMINANCE_COST_REDUCTION_EXPLANATION`, all localised through `kSigLocalize`
  (`FUN_1422b2250(out, key, params, count)`, the key a C string).
- **One Localize hook for all:** `AddLocalizeKeyFilter` (engine.cpp): filters in order, the first
  replacement wins, none runs while filters (and their own Localize calls) run. `railway_queue`
  hooked Localize itself before (one MinHook target can't be hooked twice); its swap is a filter now.
- **The context:** the long tooltip is `FUN_140e7e970(kind, out, CStrategicRegion, flag)` (found by
  its only reference to the convoy key; its object is a `CStrategicRegion`, not a province: RTTI
  logged in a debug build after `ProvinceIdOf` read 0 from it). Its +0xe8 is the region's
  `CNavalRegionDominance`, passed to the dominance text `FUN_14108d910(dominance, out, country)` and
  the minimum line `FUN_14108e150(dominance, out)`; the short tooltip zoomed out (`FUN_1417d14d0`, a
  GUI window's virtual, `*(window+0x1d58)+0xe8`) calls the same two. Hooked: the region tooltip and
  both lines; each sets a thread-local domain from its object while it runs. The objects come from
  the plugin: after each game entry, per strategic region whose first province is a domain's water,
  `RegionById(id)` and its dominance (`RegionDominanceObject`, the +0xe8 read from
  `kCodeTooltipRegionDominance`). Unknown pointers have no domain.
- **The test mod's words:** "This space zone needs at least N Space Dominance to count as under
  friendly control", "Contested space", "Current space dominance", "Base value from spaceships on
  Patrol Missions", "Minimum for space control", "Space Dominance keeps the routes between the
  worlds open".

**Checks:** 209/209 signatures and anchors, 109/109 code shapes on 1.20.1, 1.20, 1.19.5, 1.19.4.2;
smoke passed.

**In game (1.20.1, `--planet-sizes 5,3`):** `space: 3 archetype(s), 1 continent(s), 2 terrain(s)`,
`1142 province(s) in the domains' waters, 100 zone object(s)`. Zoomed out over space: "Current space
dominance", "Base value from spaceships", "Minimum for space control: 375" (deep space) and 150 in the
belt. Zoomed in with the space fleet selected: "Deep Space" / "Asteroid Belt" headers and the whole
text in space words; the zone label "Asteroid Belt 1". Earth A's Norwegian Sea: vanilla's "Ocean" and
navy text. Not tested: the railway dismantle tooltip on the shared filter (the same check as
before); movement through the belt (the terrain's own effect).

**Seen on the way (not changed):** on a planet's globe in the naval map mode, the sea names near the
north pole are drawn torn (their letters stretched round the pole's hole).

## U21: the sea zone window's tooltips over space (2026-11-28)

Owner's screenshots: with a space zone selected, the window's terrain picture said "This seazone
requires at least 150 Naval Dominance" and the marker on its dominance bar "Naval Dominance: We
require a control ratio of 60%...". Neither was in U20's context.

- **The window's tooltip method** (`CCountryNavalRegionView`, slot 0 of a secondary vtable, so no
  RTTI lookup: `kSigNavalRegionViewTooltip`, unique on all four builds, `FUN_1417d14d0(view,
  element, out)` on 1.20): its region at view +0x1d58 (the `CStrategicRegion`; +0xe8 its dominance,
  as before). The picture calls `FUN_1414dcff0` (the second user of
  `MINIMUM_SEAZONE_DOMINANCE_NEEDED`). Hooked: the region's domain is the thread's context while it runs.
- **Static tooltips** (`pdx_tooltip` in the .gui) are not localised through `kSigLocalize` (a debug
  build saw no call for the marker's key, nor through its formatter `FUN_1422b1b20`, which only
  Localize calls). The window's method is called for the marker too and returns 0 ("the widget's
  own text"). So: the .gui is observed as the game reads it (a file patch that returns nothing:
  element name -> key), an element's name is element +0x60 -> +0x28 (a `CIcon`'s; found by a debug
  scan for `dominance_marker`, trusted only when it is one of the .gui's names), and for a 0 the
  loader writes the domain's text (`KEY_<domain>` through Localize, read once and kept) with the
  engine's own string assign (`FUN_14012b3c0(out, text, length)`, the call the picture's text uses,
  `kCodeNavalRegionViewAssign`) and returns 1. Keys without `_<domain>` keep the widget's text.
- **Test mod:** `NAVAL_CONTROL_RATIO_MARKER_TOOLTIP_space` "Space Dominance: We need a control ratio
  of 60% or more to count a space zone as fully under friendly control."

**In game (1.20.1):** Asteroid Belt 1's picture: "This space zone needs at least 150 Space
Dominance..."; its marker and Space Zone 13's: the space text; the close button: vanilla's "Close";
the Tyrrhenian Sea on Earth A: vanilla's "Ocean / This seazone requires at least 375 Naval
Dominance" and "Naval Dominance: We require...". Checks: 210/210 signatures, 109/109 shapes on four
builds; smoke passed.

## U22: the fold height at the map's top and bottom (2026-11-28)

Owner: at the top or bottom of the map the view turned into the globe, though in the middle one
could zoom out further. Cause: `WantSphere` also folded between `flat_height` and `globe_height`
when the flat view reached past the planet's north or south edge (`g_edgeInView`, the design of
Part S: never show the map's frame). `Confine` kept only the look-at on the planet, so near an edge
the far part of a tilted view went past it as soon as one zoomed out a little.

Now (`Frame`, before the fold decision, only while the globe view is on and the map flat): if the
last visible area's north-south span fits the planet, the camera is shifted (`GlobeShiftCamera`) so
the area stays on it, and the edge does not fold; a view taller than the planet, or past a narrow
planet's east or west edge, still folds as before. Zooming out at an edge pushes the camera toward
the middle, as vanilla's camera does at its map edge.

**In game (1.20.1):** at Earth A's north edge (Norway at the top of the screen) the camera stops,
zooming out holds the map's edge at the top of the screen and the globe folds at height 2209 (area
227..2048, `globe_height` 2200); at the south edge (Cape of Good Hope) at 2210 (area 0..1823): the
same as in the middle. Smoke passed.

## U23: plan, hyperlanes (2026-11-28, branch `feature/hyperlanes`, waiting for approval)

Owner: "the hypertunnels are prop just gonna be a specific terrain type, which ships with a hyper
engine can use and ships without get debuffs, this would also propably have to be a thingy".

**The idea:** a hyperlane is a corridor of space provinces with a terrain of its own
(`space_hyperlane`). Ships with a hyper engine module move fast in it; ships without are slowed
hard (or can barely move). A fleet moves at its slowest ship's speed, so one ship without a hyper
engine slows the whole fleet, as the game already does.

**The problem:** a terrain's effects are per unit type (`space_destroyer = { units = { movement =
... } }`), not per module, and the loader has no per-module effect.

**Finding: a module can already change a ship's unit type** (vanilla files, 1.20.1). `light_cruiser`
and `heavy_cruiser` both `need = { ship_hull_cruiser = 1 }`; the hull's type is `screen_ship`;
`heavy_cruiser` has `type = { capital_ship }` and `priority = 6`, `light_cruiser` `type = {
screen_ship }` and `priority = 5`; the heavy battery modules `add_equipment_type = capital_ship`. So
a cruiser with a heavy battery becomes a heavy cruiser: the unit type whose hull and `type` the
design's types meet, highest priority first. A design's types are built from its archetype and every
module's `add_equipment_type` (design +0x408, NOTES J5).

**Option A (recommended, first): pure mod data, no loader code.**
- A module `space_hyper_engine` (an engine slot) with `add_equipment_type = hyper_drive`.
- Per space unit a hyper twin with a higher priority: `space_destroyer_hyper` (`type = {
  screen_ship hyper_drive }`), `space_light_cruiser_hyper`, `space_battleship_hyper` (`type = {
  capital_ship hyper_drive }`), the same stats otherwise, names "Hyper Destroyer" etc.
- The terrain `space_hyperlane`: the plain units `movement = -0.8` (and attack/defence penalties),
  the hyper twins `movement = +0.5`; the hyper twins also get a small penalty outside lanes if
  wanted (a terrain effect on `space_deep`).
- The ship domain keeps working: domains go by hull archetype, not unit type.
- **To find out in game first** (an hour's test before anything else): does a design with the
  module become the hyper twin (as a heavy battery makes a heavy cruiser)? Is `type = { a b }` "all
  of" or "any of"? Do refitting a design and the AI's own designs pick it up? Does the twin show in
  the designer's role and the production tab? Does a fleet in the lane really move at the twin's
  speed (the terrain's `movement` for ships)?
- **Cost:** twice the space unit types, and a twin for every new space unit. Combat roles stay
  right (the twin keeps `screen_ship` / `capital_ship`).

**Option B (if A fails): a loader feature `module_terrain`.** A list per module: terrain effects
for every ship whose design has that module (`space_hyper_engine = { space_hyperlane = { movement =
0.5 } }`), and effects for ships without it. The engine part: where a ship's (or fleet's) speed and
combat values in a province's terrain are computed, add the module's effects. Not looked at yet:
the naval movement and combat code that reads the terrain's unit modifiers. Larger: new hooks in
movement and combat, multiplayer-safe (every machine computes the same), checked on four builds.

**The test map** (`tools/make_planets_map.py`): a hyperlane corridor of cells between the two
planets' orbits (along the top of the space band, around the asteroid belt column), zones named
"Hyperlane N", the module unlocked by a test decision, two test designs (with and without the
engine), and a test decision to place one fleet of each at a lane's end.

**Hyperlanes as adjacencies** (a link between two far provinces, as a strait) are not part of this:
the owner chose terrain. They stay possible later with `map_adjacency` and `adjacency_rules` (a rule
can be limited per country, not per ship).

**Order:** 1. the in-game test of option A with hand-written test data; 2. if it works, the
generator writes it (no loader change); if not, the RE for option B and a plan for it.

### U23.1: option A tested in game (2026-11-28)

Hand-written test data in the generated planets mod (not in the repo; the next generator run
replaces it): a module `space_hyper_engine` (category `light_ship_engine`), a sub-unit
`space_destroyer_hyper` (Hyper Destroyer), a terrain effect for it in `space_asteroids`, decisions
that build a "Hyper Frigate" (an Orbital Frigate with the hyper engine) and count the sub-units with
`has_navy_size = { unit = ... }`.

- **`add_equipment_type = hyper_drive` does not work:** "incorrect type category: hyper_drive" in
  error.log. The equipment types are a fixed engine list (`EQUIPMENT_CAPITAL_SHIP`, `_SCREEN`,
  `_CARRIER`, ... about 40); a mod can't add one.
- **`need_equipment_modules` does** (vanilla's way for battlecruisers: `need_equipment = {
  ship_hull_heavy = 1 }` and `need_equipment_modules = { any = { ship_armor_bc_1 = 1 ... } }`). The
  sub-unit chooser (`FUN_140c389d0(design, the country's sub-unit list)`, 1.20) returns the **first**
  unlocked sub-unit whose test passes (`FUN_1410a44f0`: one `need_equipment` entry matching the
  design's type, the design's type bits meeting the sub-unit's, every `need_equipment_modules`
  group satisfied). `priority` is not the order: the list is in file load order (alphabetical), as
  vanilla's `battle_cruiser.txt` before `battleship.txt`.
- First run (twin in `zz_hl_hyper_test_units.txt`, after `space_destroyer.txt`): the Hyper Frigate
  became a `space_destroyer` (count 4, no twin). Renamed to `space_a_destroyer_hyper.txt` (before
  it): **the Hyper Frigate is a `space_destroyer_hyper`**, the three Orbital Frigates stay
  `space_destroyer`.
- **The terrain:** Asteroid Belt 1's tooltip lists "Hyper Destroyer: Movement +50%" beside the plain
  space units' -30%. No error.log lines for the test data.

**So option A works as data**, with two rules for the generator: the twins' files must sort before
the plain units' files, and the twin uses `need_equipment` + `need_equipment_modules` (not `need`).
**Still to check:** a fleet's real speed in the lane (terrain movement for ships is vanilla's own,
as fjords slow battleships); refit of an existing design to the hyper engine (the ship should
switch sub-unit); the designer showing the role; the AI building hyper designs.

**Next (for approval):** the generator writes it: a `space_hyperlane` terrain and a hyperlane
corridor of zones between the planets, the hyper engine module (and a technology or decision to
unlock it), a twin per space unit (`space_a_*_hyper.txt`), lane effects (twins much faster, plain
ships much slower), and test decisions.

### U23.2: the generator, and the race (2026-11-28)

**Generator** (`tools/make_planets_map.py`): a hyperlane between each two neighbouring planets (the
row of cells through the holes' middles, from beside one hole to beside the next, through the belt;
zones of their own, "Hyperlane N", terrain `space_hyperlane`), three hyper engines
(`space_hyper_engine_light/cruiser/heavy`, one per hull's engine category), the technology
`space_hyper_drive` (given to both test countries), a hyper twin per space unit
(`space_a_<unit>_hyper.txt`: `need_equipment` + the plain unit's `need_equipment_modules` + an `any`
group of the hyper engines), "Hyper Frigate/Cruiser/Battleship" designs, a "Hyper Squadron" of two
Hyper Frigates at each dock, lane effects (twins movement +2.0, plain -0.75 with -0.25 attack and
defence; the belt's -0.3 for twins too), the space domain's waters + `space_hyperlane`, and the test
decisions "build a hyper frigate", "count hyper ships", "hyperlane race". The space hulls' `naval_range`
is ten times vanilla's: a 96-pixel cell is about 680 km, so vanilla's 2000 km reached about three
cells and a spaceship's patrol anywhere farther was "No accessible regions".

**Found: space fleets got a naval base on Earth.** Given a patrol, a space fleet's home base became
Rotterdam (22911, an Earth sea base), then "No accessible regions"; nothing was refused (no command:
the game's own logic). Two places, both hooked:
- `FUN_140dd3090(task force)` (`kSigShipNearestBase`): the nearest base a task force may use (the
  base manager's list, which holds no dock, and "may use", which never passes one). For a task force
  of a domain: a base of its domain stays, else the domain's best base (`BestBaseForTag`, the tag at
  task force +0x1d8, the disp at +20); the province object through the game's own provider (game
  state +8, slot 1, as the function returns it).
- `FUN_140dc38b0(fleet, CProvince*, flag)` (`kSigFleetSetHomeBase`; stores at fleet +0xd8, checked):
  every home base set ends here (`FUN_140dbaa80`, a task force put into a fleet, calls it). For a
  fleet of one domain the same rule. In game: `a fleet's home base: 26889 (a base of its domain)
  instead of 22911` (PLB's AI), and both space fleets kept "Spaceport Dock 1" with their patrols.

**In game (1.20.1):** "count hyper ships" sees 2 Hyper Destroyers (the Hyper Squadron, from
history) and 3 Space Destroyers. No error.log lines (only "Found no grid box for tech
space_hyper_drive": the technology has no place in the tech tree view).

**The race:** one Hyper Frigate and one Orbital Frigate, each its own fleet, placed at the first
lane's west end (`PLA_lane_test`), both given a patrol in Hyperlane 3: **the same speed** (Hyperlane 1
until 4 Jan, Hyperlane 2 on 7 and 11 Jan, Hyperlane 3 by 14 Jan, every snapshot alike). So a
terrain's per-unit `movement` does not change a fleet's travel speed (it is a combat or display
modifier for ships; vanilla's fjords "movement -20%" for battleships likewise). The unit type switch
and the per-terrain unit modifiers work as data; **travel speed per unit type in a terrain does not**.

Earlier, from the dock, both the First Space Fleet and the Hyper Squadron went to Hyperlane 3
through deep space and Asteroid Belt 2 (the dock is at the hole's corner; the lane row is not the
shortest way): the pathfinder goes by distance.

**Next (needs approval):** a loader feature for fleet travel speed by terrain and unit type, e.g. the
terrain's per-unit `movement` applied to the fleet's speed in that province (general: it would also
make vanilla's fjord penalties slow battleships). Needs the naval movement code first (not looked at).

## U24: plan, fleet speed by terrain and module (`terrain_speed`, 2026-11-28, waiting for approval)

Owner: "space cruisers etc. should still be space cruisers not really hyper cruisers". So no hyper
twins (removed from the generator: a ship with the hyper engine stays its unit type), and U23.2
showed a terrain's per-unit `movement` does not change travel speed anyway. The speed has to come
from the loader, keyed by **module**, not unit type.

**What a mod writes** (general, not space-specific):

```
# common/hoi4_loader_terrain_speed/*.txt
space_hyperlane = {                  # a terrain (common/terrain)
    naval_speed = -0.75              # every ship in a province of this terrain: speed x (1 - 0.75)
    modules = {                      # instead, for a ship whose design has one of these modules
        space_hyper_engine_light = 2.0       # speed x 3
        space_hyper_engine_cruiser = 2.0
        space_hyper_engine_heavy = 2.0
    }
}
```

- A ship's speed in a province of the terrain is its own speed times (1 + the value); with several
  listed modules the highest value. A fleet moves at its slowest ship's speed (the game's rule), so
  one ship without a hyper engine slows the whole fleet in the lane, as wanted.
- Land units: not part of this (`movement_cost` already exists for them).
- Later, if wanted: combat values per module in a terrain the same way.

**What has to be found first (RE):** where the game turns a task force's speed into progress along
its path (per hour; the province it is in or entering), and where the arrival time shown in the UI
comes from (it should match). Both hooked so the factor applies to the ship's or task force's speed
in that province's terrain; deterministic (the same on every machine, multiplayer-safe), checked
on 1.20.1, 1.20, 1.19.5 and 1.19.4.2, fail-safe (off when not found).

**Test:** the planets test's hyperlane race (a Hyper Frigate and an Orbital Frigate from the lane's
west end to Hyperlane 3): with the feature, the Hyper Frigate there in about a third of the time,
the Orbital Frigate in four times the time; outside lanes both as before.

**The routing:** the pathfinder goes by distance, so fleets don't prefer a lane on their own (the
player sends them along it with patrols in its zones). Making the pathfinder weigh the speed is a
separate, bigger step; not planned.

### U24.1: `terrain_speed` built (2026-11-29)

**The speed** (1.20.1): `FUN_140c90120(out, task force, ship, stats, fleet, province, flag)`
(`kSigNavalSpeed`; the stats' speed disp at +32 = 0x1a8, the task force's province disp at +0x38 =
0x1f0): out = stats +0x1a8 (fixed point, 1/100000); the speed modifiers (modifier 0x29) of the ship
or the task force, the province's strategic region bonus; with `flag` the organisation penalty;
then out x max(0.1, 1 + modifiers). Callers: the task force's speed `FUN_140dd6b80` (a virtual:
times `NAVAL_SPEED_MODIFIER`, found as the only reader of that define's global next to the task
force code), `FUN_140dd8c30` (the UI's) and the stats refresh `FUN_140ddfea0`, which sets the task
force's stats +0x1a8 to its slowest ship's speed (ship +0x80 stats, +0x228 speed).

**A ship's design** (found with a debug dump in the hook, removed): the ship's equipment (+0x40) holds
`{CEquipmentType*, id, amount}` entries at +8 / +0x14 and, at +0x20 / +0x2c, `{CEquipmentVariant*,
amount}` (the list the stats rebuild `FUN_140c95520` reads through `FUN_141098fb0`). The variant's
slots: +0xb8 / +0xc4, 16 bytes each with the `CEquipmentModule*` at +8 (as the sub-unit test reads
them); a module's name token +8, its category token +0x40 (the game's own module test,
`FUN_1415cd700`, compares both). The test frigate: `space_hyper_engine_light` (light_ship_engine),
`ship_mine_layer_1`, `ship_light_battery_1`, `ship_fire_control_system_0`, `ship_torpedo_1`.

**The hook:** after the game's own result, for a task force (its own stats): in the province's
terrain, every ship's speed times its factor (`terrain_speed`'s answer for its design's module
names and categories), the slowest of those over the stats' speed (the slowest unchanged) scales
the result. A single ship (the `ship` argument): times its factor. Integer math (deterministic).
Every object checked by its class (`CTaskForce`, `CShip`, `CEquipmentVariant`, `CEquipmentModule`).

**In game (1.20.1, the race):** both fleets from Hyperlane 1's west end, a patrol each (my click
gave Space Zone 26 this time, so both routed through Asteroid Belt 3): the Hyper Frigate left
Hyperlane 1 within 16 hours (2 Jan 04:00 in Space Zone 24), the Orbital Frigate only between 6 and
10 Jan: about the expected x12 (x3 against x0.25). Outside the lane both alike (Asteroid Belt 3 to
Space Zone 26 in 8 to 9 days each). No error.log or loader.log errors. Checks: 213/213 signatures,
109/109 shapes on 1.20.1, 1.20, 1.19.5, 1.19.4.2; smoke passed.

**Not yet:** the arrival time the UI shows (the UI caller goes through the same function, so it
should match; not compared), the pathfinder (by distance).

### U24.2: the space hulls in the Ship Designer (2026-11-29)

Owner: "the ships should be designable. like tanks with the DLC." (Man the Guns is base game now:
no `dlc024` folder, and the Ship Designer opens.) The designer opens from the round button on the
right of a production list row (wrench and hammer for tanks, anchor for ships); the space hulls had
no layout window, so they showed no picture. The designer finds a hull's layout as the window
`equipment_designer_<archetype>` (`interface/equipmentdesigner/ships/ship_hull_light.gui` etc.):
the generator copies vanilla's three under `equipment_designer_space_hull_light/cruiser/heavy`
(the space hulls copy vanilla's slots, so the slot names match) and adds `GFX_SMI_space_hyper_engine_*`
icons (vanilla's best engine's picture). No loader code.

**In game (1.20.1):** the space designs and hulls show their ship pictures in the spaceship tab;
Orbital Frigate's button opens the "Ship Designer" with the light hull's blueprint and slots;
battery, fire control, radar/sonar, torpedo and rear custom slots list their modules; the engine slot
lists Light Engine I-III and **Hyper Engine** (IV); choosing it makes "Orbital Frigate Mk2", save
3 naval experience (as for any ship). No error.log lines.

## U25: plan, space fighters (2026-11-29, branch `feature/space-fighters`, waiting for approval)

Owner: "spacefighters, which can only be deployed from like carrier spaceships? but not just
carrier spaceships can hold them just every spaceship with a port."

**Vanilla, as found (1.20.1 files):**
- Planes on ships: the `carrier` sub-unit (`type = { carrier }`, `need = { ship_hull_carrier = 1 }`)
  carries air wings; its capacity is the design's `carrier_size` (deck space modules: `carrier_size`
  1 to 3, times `CARRIER_SIZE_STAT_INCREMENT` = 10 planes). Deck space modules fit only carrier
  hulls (and a submarine's own `ship_submarine_deck_space`, `submarine_carrier_size`, which adds
  `add_equipment_type = carrier`).
- Planes for carriers: airframes with `carrier_capable = yes` (the `cv_*` airframes). Any other plane
  never goes on a carrier; a carrier plane can still use land air bases.
- Air zones over space are ordinary strategic regions: planes can fly missions there from any air
  base in range (the owner: "this is fine").

**Tested in game (hand-written data in the generated mod, removed by the next generator run):** a
module `space_hangar` (category `ship_airplane_launcher`, `carrier_size = 1`, also with
`add_equipment_type = carrier`) on an Orbital Cruiser's three custom slots: the "Hangar Cruiser"
builds, is delivered to the spaceport dock and stays a Space Cruiser, but **gets no air wing part**:
its fleet window has none, and its production line has no air wing composition button (vanilla
carriers have one). So a non-carrier hull with `carrier_size` does not host planes: the game keys
air wings on the carrier sub-unit (or its hull), not on the stat.

**What the owner wants, in parts:**
1. **Any spaceship with a hangar module hosts space fighters**, up to its hangar capacity, not only
   a carrier hull.
2. **Space fighters only from those ships**: never from a land air base (they have no air base of
   their own to fly from).
3. Normal planes never go on a spaceship (and space fighters never on a sea carrier).

**Options:**
- **A, data only:** a space carrier hull (`space_hull_carrier`, a copy of vanilla's carrier hull)
  and a `space_carrier` unit: then 1 and 3 work as vanilla carriers do, `carrier_capable` space
  fighters fly from it. 2 (no land bases) is not possible as data. Not what was asked ("not just
  carrier spaceships"), but works today.
- **B, a loader feature (`ship_hangars`, recommended):** a mod lists hangar modules (and their
  capacity) and plane archetypes that may only use ships:
  ```
  # common/hoi4_loader_ship_hangars/*.txt
  space_fighters = {
      modules = { space_hangar = 10 }          # planes per module, on any ship whose design has it
      archetypes = { space_fighter_airframe }  # these planes: only on such ships, never at air bases
  }
  ```
  To find first (RE): where the game decides a ship is a carrier (the fleet window's air part, the
  air wing transfer to a carrier, its capacity), and where planes are allowed on an air base or a
  carrier (the transfer command's can-execute, as ship_domains guards commands). Hooks: "is a
  carrier" true for ships with a listed module, the capacity from the modules, and the transfer to
  an air base refused for the listed archetypes (and a ship's hangar refused for other planes). The
  biggest risk: the carrier logic in naval combat (carrier air missions read the carrier sub-unit
  in many places); if hosting is decided in one place it works, if in many it may not.
- **The test map:** a hangar module, a space fighter airframe and design, a "Hangar Cruiser" at
  each dock, test decisions.

**Order (B):** 1. RE of the carrier decision and the plane transfer, as far as it goes; a short
report with what is one place and what is many. 2. If feasible, the feature; else option A.

### U25.1: research for option B (2026-11-29)

**A ship is a carrier by its design's equipment type, not its unit or hull.** `FUN_140c93370(ship)`
(1.20; 49 callers: combat, deployment, the fleet UI) is true when the ship's type bits (+0x628) or
its equipment's have the carrier bit (0x400000) or the submarine-carrier bit (0x2000000000).
`FUN_140caa5a0(manager, ship)` gives such a ship its own `CAirBase` (ship +0x730; base +0x60 the
ship's handle, +0x7c its kind from `FUN_140c93150`); a land base has +0x68 (its province) instead.
`FUN_140fea180(base)`: 0 land, 1 carrier, 2 submarine carrier.

**In game:** the hangar module with `add_equipment_type = carrier` (and `carrier_size = 1`): the
"Hangar Cruiser" (three hangars on an Orbital Cruiser's custom slots) stays a Space Cruiser (CL in
the fleet window) and **is an air base: "Capacity 0/30 airplanes"** (3 x 1 x
`CARRIER_SIZE_STAT_INCREMENT` 10), with the plane icons on its fleet and task force. (The first try,
without the carrier type, had none.) So **part 1 is data**: any hull with a slot that takes the
hangar's category hosts planes. The production line still has no air wing composition button (a
UI test of its own, by unit type; not needed: wings can be sent to the ship).

**Parts 2 and 3 (which planes may use which base): the loader.**
- `CStratAirTransferCommand` (moving wings; can-execute `FUN_1419d8370`) asks
  `FUN_140fe4940(air wing, base)` whether the wing may use the base; it has 5 callers (the transfer,
  4 more to identify: likely the AI's and the automatic rebasing).
- `CDeployAirWingCommand` (new wings from the stockpile; can-execute `FUN_1411f2270`, a long one
  that writes its reasons as text) has checks of its own: still to read.
- Still to look at: wings that rebase on their own when a base is lost, and the AI.

**Proposed design (instead of a new `ship_hangars` feature): planes in `ship_domains`.** A domain
lists plane archetypes too; a plane of a domain may only use air bases of its domain, every other
plane only those of no domain:
```
space = {
    archetypes = { space_hull_light space_hull_cruiser space_hull_heavy }
    continents = { space }
    terrains = { space_deep space_asteroids space_hyperlane }
    planes = { space_fighter_airframe }        # new
}
```
A carrier's domain is its ship's (by hull archetype), a land air base's is its state's (by the
continents, as naval bases): so space fighters fly only from spaceships with a hangar (and air bases
on the space continent, if a mod gives those any), sea planes never land on a spaceship, and space
fighters never on a sea carrier. The hangar module and the space fighter airframe are data (the
test map gets them). Hooks: `FUN_140fe4940` (refused across domains) and the deploy command's
can-execute (refused the same way), the others as found.

### U25.2: planes in ship domains, built (2026-11-29)

Owner: "the space fighters can mostly behave like carrier planes". So: a space fighter is vanilla's
carrier fighter copied, and the loader only decides which bases a plane may use.

**Generator:** `space_fighter_airframe` (vanilla's `cv_small_plane_airframe` and its 1936 model,
`parent` dropped, `derived_variant_name` kept: without it the design is "Unbuildable plane
variant"; air range x10), its wing type `space_fighter` (vanilla's `cv_fighter`, `need =
space_fighter_airframe`: a plane design is buildable only when an unlocked unit needs it,
`FUN_140cb0a20`), unlocked by `space_hyper_drive`; the module `space_hangar` (category
`ship_airplane_launcher`, so the cruiser and heavy hulls' custom slots take it, `add_equipment_type =
carrier`, `carrier_size = 1`); designs "Hangar Cruiser", "Space Fighter", "Test Carrier Fighter";
test decisions "build a hangar cruiser", "air wings in the capital" (a wing of each in Berlin).

**Loader** (`ship_domains`, `kSigAirWingMayUseBase`, hooked after the game's own answer): a wing's
domain by its design's archetype (wing +0x1d8 +0x20: `{CEquipmentVariant*, amount}`), a base's: a
land base's +0x68 is its **CState** (not a province: the first try read it as one and let every
plane through), its domain its first province's; a carrier's +0x60 its ship, the ship's domain.
Different domains: false, logged ("an air wing at an air base refused").

**In game (1.20.1):** "Test Space Fighters" (domain space) from Berlin to Hamburg: refused, standing
by; "Test Carrier Fighters" (no domain) the same way: "To Mecklenburg". The Hangar Cruiser is a
30-plane air base and stays a Space Cruiser.

**Not tested:** a space fighter onto the Hangar Cruiser and a carrier fighter refused there (the
docks are under the planet's disc, and selecting a wing and then a fleet in space is beyond the test
automation): the owner's test. New wings from the stockpile (`CDeployAirWingCommand`, its own
checks) are not hooked yet, nor the AI's own air basing (it asks the same check, 4 more callers).

### U25.3: new wings from the stockpile (2026-11-29)

Owner's test: both Test Carrier Fighters and Space Fighters could be put onto the Hangar Cruiser.
A debug build logging every air command's can-execute and execute (removed) showed the owner had
**deployed new wings** from the stockpile through the cruiser's air base window:
`CDeployAirWingCommand` (three executes per click), not the transfer, and the base check was never
asked. Its execute (`FUN_1411e3c50`): the base's handle +0x30 (a `CAirBase`); with the flag +0x78 the
planes are the equipment at +0x38 (`FUN_1411fee90` returns it: a wing's layout, designs at +0x20 /
+0x2c of it), else those of the archetype at +0x80 (an equipment type: its +0x5a8 type bits against
the air mask), as a carrier's fill picks them; then `FUN_140caed90` makes the wing. Now the command is
the tenth in `ship_domains`' list (can-execute, slot 9): refused when the planes' domain and the
base's differ ("an air wing at an air base refused"). Checks: 214/214 signatures, 109/109 shapes (10
can-execute slots distinct) on four builds; smoke passed. **The owner's test again**: the deploy
needs planes in the stockpile, which the fresh test start doesn't have.

### U25.4: plane lists by domain, camera jumps, Space Fighters in the designer (2026-11-29)

Owner: the Plane Designer for space fighters; double-clicking a plane in space doesn't move the
camera right; space fighters not in a land base's list, carrier planes not in a space carrier's, space
fighters not among a carrier's planes.

**Designer (generator):** the plane designer finds an airframe's blueprint by name
(`equipment_designer_<type>[_<culture>]`, interface/equipmentdesigner/planes): vanilla's 8 blueprints
of `cv_small_plane_airframe_1` copied under the space fighter's name. Its list picture: the graphic
database (gfx/interface/equipmentdesigner/graphic_db) default entry for both space fighter types,
vanilla's basic small airframe icon and light plane model. In game: the designer opens it with the
blueprint, the wing shows the picture.

**Plane lists.** The base view's "Create new Air Wing" list (`CPlaneTypeSelectionWindow`, entries
`CPlaneTypeSelectionEntry`) and its quick-deploy buttons (`CWingQuickDeployWidget`) ask
`FUN_141f0dd80(entry, base)`: planes in stock and the planes fit the base's kind; a no only
*disables* (vtable +0x298 enable / +0x2a0 disable; the hide idiom is +0x80 and the flag,
kSigGuiHideShow). The entry: +8 its wing type (`CSubUnitDefinition`), +0x10 its planes'
`CEquipmentType` (both found by logging the RTTI of their vtables). Now that check also says no for
another domain (`kSigAirQuickDeployFits`), and after each entry's and button's update
(`kSigQuickDeployEntryUpdate`, `kSigQuickDeployButtonUpdate`) its window's element (window +0x40 /
+0x10; a window's element part at +0x30, `GuiWindowElementOffset`, the designers'
`kCodeEqdSlotGuiBase`) is hidden or shown by domain. Two mistakes on the way: the first try took +8
for an equipment type (both types no domain), the second read the entry's type disp one byte early
(+47, the ModRM byte 0x4d: a fault; the fail-safe switched ship domains off for the session).

**Wing types' domains.** The deploy command's +0x80 (no design: quick-deploy) is the wing type too.
Its domain by its need: `FUN_140cb0a20` (the plane check's "an unlocked wing type needs this design's
type", `kSigSubUnitNeedsType`) looks up `unit+0x310` by `design+0x3f0` (its type) with
`FUN_1410980f0`, which takes the type's archetype (+0x538, production data's archetype offset) and
searches an array of {archetype, amount} (16 bytes, data +8, count +0x14), found only with the
archetype's byte +0x10 set (`kCodeSubUnitNeedLookup`). The loader reads the array itself against the
domains' archetypes (new `archetypeAt` in ShipDomainHooks), once production data's offsets are
resolved (after the hooks: the first try checked them at hook time and turned itself off).

**In game (1.20.1):** at the Hangar Cruiser the list shows Space Fighter only (an empty row where
Fighter (Carrier) was), its quick-deploy button deploys a wing ("Deploying", 10/30); at Berlin the list
has every land type and Fighter (Carrier), no Space Fighter, and no Space Fighter button.

**Camera jumps (globe).** A game "go to" sets the camera's eye and look-at targets and the camera
glides there; the flat camera is kept on its planet each frame (Confine shifts the camera and its
targets), so a target on another planet or on the space map was never reached: the camera stopped at
the planet's edge. Now each frame the target look-at is read (`GlobeCameraTarget`); on another
planet, or on the space map off every planet (over space: on a planet), the camera is put at the
target (`GlobeSnapToTarget`) in that place's mode. **Not seen in game:** every test fleet is docked
(double-clicking a docked fleet doesn't move the camera), and double-clicking the new wing did
nothing while it was still deploying: the owner's test.

Checks: 218/218 signatures, 110/110 shapes on 1.20.1, 1.20, 1.19.5 and 1.19.4.2; smoke passed.

### U25.5: camera jumps, second round; no more falling into a planet (2026-11-29)

Owner: after a double-click into space the port names stayed on screen and the ship wasn't drawn; a
ship docked in the space dock took the camera onto the planet, zoomed in close, instead of the planet
in space; low over space near Earth, moving a little over its disc dropped into the planet.

- **The view not updated:** the game updates its view (visible area, map icons, what is drawn) only
  while its camera moves; the jump put the camera exactly on its target. `GlobeSnapToTarget` now
  leaves 1% of the way to glide.
- **Docks:** they lie on the space map under the planet's disc, so the jump went into space at the
  game's low zoom, under the disc, and SpaceFrame took that as zooming into the planet. A jump onto a
  disc now raises the camera to space_height x the planet's scale + its orbit radius (where zooming
  out of its globe arrives), the planet in space.
- **Falling in:** SpaceFrame went into a planet whenever the camera or the cursor was over its disc
  below the matching height (1256 for the test's Earth, the space map arriving at 1362), panning
  included. Now only zooming in does (the height falling this frame), with the cursor on the disc
  (without a fresh hover: the camera's look-at). In game: low over space, dragged across Earth's disc
  and left under the centre: stays in space; zooming in with the cursor on it: into Earth at 1256, on
  to its flat map. The ping-pong in the owner's log (into Earth, 25 ms later sent back to space) came
  from the same rule.

**Not seen in game:** the jumps themselves (the owner's test: double-clicking a ship in the dock, a
wing or a fleet in space).

## U26: the space map mode (plan, 2026-11-29)

Owner: "it should be practically the same to the navy map mode, theaters, reserve pool etc. etc. but
it should also color planets with space docks owned by us or allies, lanes should be highlighted,
asteroid fields should be like striped orange, and everything the navy map mode has." Space wording
in its UI (Space Theater, Space Reserve, ...). It also settles the mixed reserve fleets (U17: a
theater's reserve fleet may hold both navies; left until now on purpose).

### U26.1: what the game gives

- The naval map mode is hard-coded (`CMapModeDispatcher`, `CMapModeWithButton`): sea zone colours by
  dominance, missions, the theaters' outliner. Vanilla's scripted map modes (common/map_modes) only
  colour countries and states by triggers: no sea zones, no theaters. So the space mode is **the naval
  map mode with a space switch**, not a new mode from scratch: everything the navy mode has comes
  from the game, the loader filters it to one domain and adds its own layers.
- Theaters: `CNavyTheaterGroup` (fleets, a reserve fleet), the outliner rows (`CNavyTheaterGroupItem`,
  `CNavyTheaterFleetRowItem`, `CNavyTheaterReserveFleetRowItem`, `CNewTheaterGroupItem`), commands
  `CSetNavyTheaterGroupForCommand` (guarded since U17), `CSetAsReserveFleetCommand`,
  `CAssignToTheaterGroupCommand`, `CDisbandTheaterGroupCommand`, `CReorderNavyTheaterGroupCommand`.
- Known gap (MODDING, space map): the naval map mode's sea colours don't show over the space map yet
  (the game's water carries them and is hidden while the map is bent).
- The loader already has: domains of ships, fleets and zones (`ship_domains`), the zones' space
  wording (`waterKey`), stripes and fills per province set (`attention_area`, M9), the planets'
  discs drawn by the loader (globe).

### U26.2: the shape

- **One more map mode button, "Space"**, beside the naval one. Space mode = the naval map mode for the
  domain's ships and waters: its theaters, fleets, missions and zone colours, only of the domain; the
  naval mode then shows only the navy's (its theaters, its zones). A general building block: a mode
  per domain, named and styled by data (below), nothing space-specific in the loader.
- **Theaters per domain:** a theater holds fleets of one domain; its reserve fleet too. New ships go
  to the reserve of a theater of their domain (one is made when there is none, as the game makes the
  first navy theater: "Space Theater 1"). Assigning a fleet to a theater or to its reserve is refused
  across domains (as the other ship_domains commands). This is what fixes the mixed reserves.
- **The outliner and the Navy Overview:** in space mode they list the domain's theaters and fleets
  (their rows of the other domain hidden, or not built), in naval mode the navy's.
- **Layers of the space mode** (data, the mode's file): planets with a dock of the player (one colour)
  or an ally (another) tinted on the space map, their discs drawn so by the loader; zones of a terrain
  filled or striped in a colour (the test: `space_hyperlane` lit, `space_asteroids` orange stripes).
- **Wording:** keys read as `KEY_<domain>` while the mode is on (the waterKey way): theater and
  reserve names, the overview's titles, the mode's button and tooltip.
- **Settings (draft):** `common/hoi4_loader_ship_domains/*.txt`, in a domain's block:

      map_mode = {
          name = MAPMODE_SPACE           # its button's name and tooltip keys
          icon = GFX_mapmode_space       # selected / deselected sprites
          own_dock_planet = { 0.2 0.8 0.3 }    # a planet with a dock of the player
          ally_dock_planet = { 0.2 0.5 1.0 }   # ... of an ally
          terrains = {
              space_hyperlane = { fill = { 0.3 0.7 1.0 0.5 } }
              space_asteroids = { stripes = { 1.0 0.55 0.1 } }
          }
      }

### U26.3: steps (each its own commits; the owner tests after each)

1. **The naval map mode's colours over the space map.** First, because the space mode is that mode:
   find where the zone colours are drawn (the water's pass) and draw them over space (bent map). Pure
   rendering; no gameplay.
2. **Theaters per domain** (`ship_domains`): delivery to a theater of the ships' domain (a new one when
   none), the reserve and theater commands guarded. Gameplay; checked by the logs and the outliner.
3. **The space mode:** its button (a copy of the naval one in the map mode bar, a loader-made mode
   that turns the naval mode on with the domain set), the outliner and Navy Overview filtered by it,
   the naval mode filtered to the navy.
4. **Its layers:** dock planets tinted, terrain fills and stripes, from the data above.
5. **Wording**, and the planets test's data (the mode's block, icons, keys).

### U26.4: questions for the owner

- Over the space map, should the game switch to the space mode by itself (and back to the naval mode
  over a planet when the naval mode was on), or only by the button?
- A spaceship's first theater: made by the loader when the first spaceship is built ("Space Theater
  1"), as the game does for the navy, or left to the player?
- In space mode, should the planets' own zones (seas on Earth) be greyed, or the mode only shows
  space (the camera over the space map)?
- Dock colours: own green, ally blue as drafted?

### U26.5: the owner's answers (2026-11-29)

- Zooming out to the space map keeps the current map mode; the space mode only by its button.
- A spaceship's first theater is made by the loader (as the game does for the navy), and the player
  may still make theaters by hand.
- In space mode the planets' sea zones are greyed out.
- Dock colours as drafted: own green, allies blue.

### U26.6: step 1, the naval map mode over the space map (2026-11-29)

**Why nothing showed:** the naval map mode's sea colours are the water's: `pdxwater.shader` lays the
gradient borders (with the sea's cutoffs, `GB_OUTLINE_CUTOFF_SEA`), the secondary colour mask and
`dominance_fx_apply` (its third gradient border texture, the friendly and enemy colours, bound only for
the water) over the sea. The terrain's own `gradient_border_apply` uses the land's settings, and the
loader hides the water while the map is bent, the space map included.

**Now:** over space the water stays, every vertex of it (`HL_GlobeHide`): its grid is coarse, and the
first try kept only vertices on the space map, which dropped every quad with a corner beyond it (a test
that painted the space water red showed nothing; keeping every vertex painted the whole view). Its
pixel shader (`kSpaceWater`, before its lighting) cuts pixels off the space map and in a planet's hole
(the second try: there the water's depth kept the sky pass from drawing the disc's polar cap, a black
cap on Earth's disc), and on the space map draws no sea, only the map mode's layers as the water calls
them: each is a blend toward its colour, so applied over black and over white the two results give the
colour and its coverage, drawn with the water's own alpha blending over the space ground.

**In game (1.20.1):** normal map mode over space unchanged; naval map mode: the zones' borders glow as
the seas' do; the First Space Fleet's patrol over Asteroid Belt 2: the mission's outline at once, the
zone filled blue once it operates there (April 1936). Not seen: dominance colours (150 needed, the
fleet's not that strong) and the selected zone's highlight (not drawn over space: another layer).
Checks: globe_test 398 checks, 121 vertex and 150 pixel shaders compiled (36 water).

### U26.7: step 2, theaters of one domain (2026-11-29)

**Where theaters mix.** A fleet without a theater goes to the country's first theater:
`FUN_1415b6f60(manager, fleet)` (the manager at country +0x160: its theaters, raw pointers, list +0x10
/ count +0x1c; none: one made by `FUN_1415b71f0(manager)`, a `CNavyTheaterGroup` named by the game);
it adds with `FUN_141659450(theater, fleet)` (the fleet's theater at +0xd0, the theater's fleets list
+0x20 / count +0x2c). Callers: the country's fleet update `FUN_1407471c0` (at setup only), two more.
A reserve is not a fleet of its own: the theater's fleets whose task forces are on mission 8 (no
mission). `create_ship` and deliveries with a target theater add a new fleet to that theater
directly, and the map's fleets get their theater while still empty (no domain yet).

**Now (ship_domains):** the default placement is hooked (`kSigTheaterDefault`): a fleet of a known
domain goes to the first theater of its domain, else an empty one, else a new one. Each day, after
the country's daily update (`FUN_1407303a0`, found by its profiler zone `country.daily`,
`kAnchorCountryDaily`), a theater's fleets of another domain than its first fleet's move to a theater
of theirs. That function is engine_events' research update too (`MH_ERROR_ALREADY_CREATED` on the
first try): it is now one hook, `AddCountryDailyListener` (engine_events' detour calls the listeners
after the original; whichever registers first installs it). Commands: `CSetNavyTheaterGroupForCommand`
into an existing theater (+0x30, not new: flag +0x2c) checks the moved fleets' (+0x38) and task
forces' (+0x50) domain against the theater's; `CSetAsReserveFleetCommand` (fleet +0x28, task forces
+0x30, ships +0x48, theater +0x60) the same (refused command 10, "a fleet into a theater's reserve").

**In game (1.20.1):** at the start both test countries' theaters hold only spaceships (the test map
has no navy). "Test: build a destroyer": the destroyer (`create_ship`) went into Earth A Theater 1;
the next day `a theater made for the fleets of domain 0`, `1 fleet(s) moved to a theater of their
domain`: Earth A Theater 2 with the destroyer, Earth A Theater 1 the six spaceships. **Not tested:**
the refused commands (dragging a fleet into the other theater or its reserve; the owner's test).
Checks: 221/221 signatures, 111/111 shapes on four builds; smoke passed.

### U26.8: step 3, the space mode: what it will take (research, 2026-11-29)

- The map mode bar (`interface/mapmodes_interface.gui`, `MapmodesInterface_Ingame`) is numbered slots
  (`mapmode_button_N`, `_s` the selected look) the code binds to its modes (`CMapModeWithButton`,
  `CMapModeDispatcher`); the naval one sounds `ui_mapmode_strategic_navy`. Vanilla's scripted map
  modes (common/map_modes) only colour countries and states, and the naval UI (the theaters' outliner,
  the mission bar, the zones' colours) comes with the hard-coded naval mode only.
- So the Space button is the loader's: a button added to that window by a file patch (as the
  production tab button, U13), its click bound by `BindButtonClick` (as province building removal's
  cross): it switches the game to its naval map mode (the function the naval button calls: to find)
  and sets the space flag; the naval button (or any other mode: the dispatcher's current mode, to
  find) clears it. Its selected look while the flag is set (`SetElementVisible` on a `_s` copy).
- In space mode: the theaters' outliner rows (`CNavyTheaterGroupItem`, its fleet and reserve rows)
  of the other domain hidden after their update (as the plane lists, U25.4), the naval mode the other
  way round; the planets' sea zones greyed (the water and terrain shaders: a flag in the globe's
  constants, the zones on a planet desaturated while it is set); the Navy Overview's rows likewise.
- Not changed by the space flag: zooming to the space map keeps the current mode (U26.5).

### U26.9: step 3, the space map mode (2026-11-29)

**Engine (`engine_map_mode.cpp`):** the map mode change `FUN_140ab9e60(dispatcher, mode, flag)`
(`kSigMapModeSet`; the current mode `**(dispatcher + 8)`), the map mode bar's click `FUN_141614310(bar,
button)` (`kSigMapBarClick`: the slot's mode from `bar + 0x3240 + slot * 4`, the dispatcher from its
global getter, both read from `kCodeMapBarClickSet`), the bar's setup `FUN_141614ed0(bar)`
(`kSigMapBarSetup`: its root window at +0x3358; buttons found by name through the root's vtable
+0x68 (`kCodeMapBarFind`), windows through +0x108, whose element part is +0x30 as the setup hides its
own). The naval map mode is **2** (a first logging build read 8: that is a small mode of the right
column; logged again by clicking the naval button: `0 -> 2`).

**ship_domains:** a domain's `map_mode = { button glow }`. At the bar's setup the button is bound
(`BindButtonClick`), the glow window found. Its click: the naval mode (`MapModeSet(2)` when not
already), `SetMapModeDomain(domain)`, the camera to the space map (`Globe::RequestSpaceView`: the
current planet's orbit at the height zooming out of its globe arrives at); a second click, the bar's
click (hooked: before its change) or a change to another mode turns it off. The naval outliner
(`FUN_14191e3a0`, found by its read of the player's theater list, `kSigOutlinerTheaters`) builds one row
per theater with ships: while it builds, the manager's list holds only the mode's theaters (a copy
in its place, put back after), so no gaps. **globe:** `HL_GlobeU.z` set while a domain's mode is on;
`HL_GlobeGreySea` in the terrain's final output greys the planets' seas (blended at the coast).

**In game (1.20.1):** the button left of the naval one (`GFX_add_prod_naval_line` for now), bound with
its glow. Click: `the space map mode on`, `map mode 0 -> 2`, the camera to Earth A's orbit, the glow
on, the outliner only Earth A Theater 1 (the spaceships); Earth's seas grey. The naval button or a
second click: off, the outliner only Earth A Theater 2 (the test destroyer's). **Not yet:** the Navy
Overview's lists, the seas greyed on the flat map (the globe publishes no constants while flat), the
space wording, the button's own icon (step 5).
Checks: 225/225 signatures, 112/112 shapes on four builds; globe_test 398 checks, shaders compiled;
smoke passed.

### U26.10: the space mode's polish: tooltip, the naval button's look, the shown theater (2026-11-29)

Owner: the button has no tooltip; the naval button shows selected in space mode; switching to space
mode keeps the navy theater (its fleets and admirals at the bottom) when one was shown.

- **Tooltip:** the bar's `pdx_tooltip` is ignored: the bar is the tooltip provider of its slot
  buttons (`FUN_141613820(bar + 0x28, button, out)`, `kSigMapBarTooltip`, attached by the setup through
  the button's vtable +0x238, `kCodeMapBarSetTooltip`), and it builds a slot's text from its mode
  (`FUN_140e74790`: `MAPMODE_<name>`, its description, `MAP_MODE_CLICK_INFO`, `SHORTCUT`). The loader
  attaches the provider to its button too, and for it calls the provider with the naval slot's button
  (tables `kCodeMapBarTooltipTables`: buttons self +0x3248, selected +0x32a0, modes +0x3218) while a
  localisation filter reads the keys as `KEY_<domain>` (ship_domains' WaterKey). In game: "Space map
  mode", the mod's description and click lines, no shortcut.
- **The naval button's look:** three tries. Hiding its selected button with the loader's hidden flag
  left a black slot: the game hides the normal button itself, again each frame (its flags +0x75 bit 8
  "shown", bit 0x10 the forced hide; vtable +0x78 show, +0x80 hide; shown again each frame: hidden again
  140 ms later and every frame after). A placeholder mode in the naval slot's table entry made the game
  draw it unselected, but the slot's icon comes from its mode (the land icon). Now: the selected button
  kept hidden by the flag while the mode is on, and the mod's `naval_look` button (the deselected big
  sprite, frame 3, in each layout window; found there, `MapBarElement` searches the layout holding the
  bar's first slot button) shown over the slot; a click on it: the naval mode, the domain's off.
- **The shown theater:** the naval UI shows the theater at selection +0x44c (its handle, theater +8),
  set by `FUN_140bc1ab0(selection, theater)`, the selection from the in-game UI global's vtable +0xb8
  (`kSigTheaterSelect`, in CSetNavyTheaterGroupForCommand's execute). Turning a domain's mode on or off:
  when the shown theater is not of the mode, the first one that is (`SelectTheaterForMapMode`).

**In game (1.20.1):** tooltip as vanilla's; space mode: the naval button unselected with its anchor,
the Space button glowing; clicking the naval look: naval mode, shown selected; the destroyer's fleet
clicked (Earth A Theater 2 at the bottom: one fleet), then Space: the bottom shows Earth A Theater 1's
fleets. Checks: 227/227 signatures, 112/112 shapes on four builds; smoke passed.

### U26.11: the Navy Overview by mode (2026-11-30)

Owner: "fix the fleet list"; the planets' seas on the flat map need no greying (the space mode is
only seen over space).

The Navy Overview (`CCountryMilitaryOverview`, rows `CNavyMilitaryOverviewItem`) builds its rows in
`FUN_1417a6480` from the country's list collected by `FUN_14071c270(country, out)`, the same list
ship_domains already hooks for the deploy target list (a second hook on it: `MH_ERROR_ALREADY_CREATED`).
Its entries are **task forces** (`CTaskForce`, found by logging an entry's RTTI; the first filter
read them as fleets and kept them all). Now the existing hook also filters the overview's call, known
by its return address (`kSigNavyOverviewFleets` + 13; 13 callers in all): task forces of the map mode's
domain (space mode: the domain's; otherwise the navy's and those of none). In game (1.20.1): normal
mode "1 Fleets" (the test destroyer's), space mode "2 Fleets" (First Space Fleet, Hyper Squadron).
The window is built when it opens: one open while the mode changes keeps its list until reopened, and
its top counters (ships by type, totals) still count every ship. Checks: 228/228 signatures, 112/112
shapes on four builds; smoke passed.

## U27: admirals of a domain (plan, 2026-11-30)

Owner: "there should be their own generals for space ships and navy cause well yeah they arent the
same." A domain's fleets (spaceships) get admirals of their own; navy admirals command only the navy.

### U27.1: what the game gives

- Admirals are characters with the navy leader role (`CNavyLeader`). The commands and windows:
  `CSetFleetLeaderCommand` (an admiral to a fleet), `CChangeNavyLeaderDialog` (the picker the fleet
  window and the bottom panel's portraits open), `CCreateUnitLeaderCommand` (hiring, the bottom panel's
  "+"), `CAssignAdmiralToNavyHeadquarter` / `CRemoveAdmiralFromNavyHeadquarter` (a theater's admiral),
  `CPromoteUnitLeaderCommand`. Script: `create_navy_leader`, traits (`common/unit_leader`).
- Nothing in an admiral says navy or space; the loader needs a mark the mod gives.

### U27.2: the shape

- **The mark: a trait.** A domain's block names one: `leader_trait = space_officer` (a trait the mod
  defines in `common/unit_leader/`, e.g. "Space Officer", shown in the admiral's traits). Admirals with
  it are the domain's, every other admiral the navy's. General: any domain, its own trait; the trait is
  ordinary script (events and decisions can give or test it).
- **Commanding:** setting an admiral of one domain on a fleet of another is refused (the command can't
  be executed, as the other ship_domains refusals); the same for a theater's admiral (its theater's
  domain).
- **The picker:** the admiral list for a fleet (or a theater) shows only admirals of its domain.
- **Hiring:** an admiral hired while the domain's map mode is on (the bottom panel's "+", the space
  theater shown) gets the trait; in the naval mode a navy admiral, as now.
- **The test mod:** the trait (no effect, an icon and name), two space admirals for each test country
  at the start, its localisation.

### U27.3: steps (each tested by the owner)

1. The trait in the domain block and the refused commands (fleet, theater): gameplay, logs.
2. The picker filtered.
3. Hiring in the space mode with the trait.
4. The test mod's trait and space admirals; docs.

### U27.4: questions for the owner

- A trait as the mark (visible in the admiral's window as "Space Officer"), or should it be hidden?
- Can an admiral ever change sides (a decision or focus that makes a navy admiral a space one), or
  never? With a trait a mod can do it by script.
- Does the AI need the same rules from the start (its admirals assigned by its own code, which may not
  go through the command), or is the player enough for now?

### U27.5: the owner's answers (2026-11-30)

- The mark is **hidden**. Traits can't be hidden (vanilla's traits have no such key), so the mark is a
  **character flag** instead: `leader_flag = space_admiral` in the domain's block; admirals with that
  character flag are the domain's. Hidden, and ordinary script: `set_character_flag`,
  `clr_character_flag`, `has_character_flag` (an admiral can change sides by script).
- A space admiral is an ordinary admiral in every way: the same character, role and skills, and
  every vanilla and loader effect and trigger works on it as on any admiral. The loader only adds the
  rules of U27.2 (commanding, the picker, hiring in the space mode sets the flag).
- The AI: the same rules wherever it goes through the same commands; checked in step 1.

### U27.6: steps 1 and 2, built (2026-11-30)

- **An admiral's character:** a fleet's admiral is a `CNavyLeader` (a role), not the character; the
  flags are the character's (`+0x110`, has_character_flag's evaluate: `kCodeCharacterFlagEval`, its
  scope's character `FUN_14057dbb0` from the scope's handle +0x50, the flag lookup `FUN_140d21700`).
  The admiral's character handle: `+0xf48`, as every_navy_leader puts it into its scope (vtable slot
  26, a thunk to `FUN_140583e50`: `mov rax,[rdi+0xf48]; mov [rbx+0x50],rax`). The first try read the
  flags from the admiral itself (none found: every admiral "of no domain", the space admiral refused
  on a space fleet); a scan for a CCharacter pointer or handle in the admiral and before it found
  none either; every_navy_leader showed the link.
- **Step 1:** the fleet's admiral setter `FUN_140dc3c20(fleet, leader)` (`kSigFleetSetLeader`, exact
  offsets +0xb0 / +0xb4: with them wildcarded a second setter matched) is hooked: an admiral of another
  domain is not set (every path: the player, the AI, the game). `CSetFleetLeaderCommand` (admiral
  +0x28, fleet +0x30) is refused the same way (refused command 11).
- **Step 2:** the leader pickers' search filter `FUN_141b647e0(picker, leader)` (`kSigLeaderPickerFilter`,
  shared with other pickers) leaves out admirals of another domain in `CNavyLeaderWindow` (its fleet's
  handle +0x1e08, as its assign handler builds the command from it).
- **In game (1.20.1):** "Test: a space admiral" (Space Admiral Vega, flagged): onto the Hyper Squadron
  (space): commands it; onto Earth A Fleet 1 (the test destroyer's): refused, "No Commander". The
  picker: Earth A Fleet 1 lists no one, the Hyper Squadron lists Vega. Checks: 230/230 signatures,
  113/113 shapes on four builds; smoke passed.
- **Step 3 (hiring in the space mode) is open:** the hire command runs on every machine of a
  multiplayer game, but the map mode is each player's own; setting the flag from it would differ
  between machines. Needs the owner's choice (see the report).

### U27.7: step 3, promotion in the space mode (2026-12-01)

Owner: no multiplayer check needed for now. In 1.20 the player gets admirals only by promoting a ship
captain ("Show Ship Captains", "Promote Captain"): `CUpgradeShipCaptainCommand` (execute slot 10,
`FUN_1411ed320`; its +0x28 is the **ship**, not a leader: logged by RTTI). `FUN_1414f1160(ship, 2, ..)`
makes a new navy leader with `FUN_14072f880(country)` (the maker `CCreateUnitLeaderCommand`'s execute
calls for kind 2, `kCodeHireAdmiral`) from the ship's captain data; a ship holds no pointer or handle to
a leader or character (scanned). Tries: hooking the hire command flagged nothing the player made; the
maker hooked alone flagged its result at once, before the game finished the admiral (its character
then was another: the admiral stayed the navy's); `CPromoteUnitLeaderCommand` never ran.
Now: while the upgrade command runs in a domain's map mode, the maker's result is kept, and after the
command its character (U27.6) gets the domain's flag with the game's flag setter (`set_character_flag`'s
`FUN_140d21a70`, the loader's `pFlagSet`). In game (1.20.1): space mode, Captain Oscar Brandt (Orbital
Cruiser 1) promoted, `a captain promoted in a map mode is an admiral of domain 1`; the Hyper Squadron's
picker lists Admiral Oscar Brandt. Checks: 230/230 signatures, 113/113 shapes on four builds; smoke passed.

## U28: a Space Command in the Officer Corps (plan, 2026-12-01)

Owner: a whole section for the spaceships in the Officer Corps, below Navy Command and above Air Force
Command, purple themed, with the owner's logo (Downloads/SpaceShipsLogo.png, 60 x 60, a purple star
badge) like the navy's in its top left; stats that matter for space; three spirit slots of its own;
the doctrine button linking to a new space doctrine. As vanilla as possible, the loader only where
needed. The space commander (the section's chief) later. The mod is the owner's own project now (not
on GitHub); the loader's parts still go to the branches.

### U28.1: what is data in 1.20 (no loader)

- **The section's look:** `interface/countryofficercorpview.gui` (the mod's copy): a `space_header`
  container like `navy_header` (banner, background, icon, title, roster buttons), purple sprites, the
  air section and the window moved down to make room.
- **The doctrine:** `common/doctrines/folders` (a `space` folder: name, ledger, icon, tab, colour),
  `grand_doctrines`, `tracks`, `subdoctrines` for space; the .gui's own rule: a container named
  `space_doctrine_button` "will automatically be linked to doctrine folder space" (vanilla's comment).
- **The stats:** a scripted GUI (`common/scripted_guis`, `parent_window_name` = the section's
  container) with values from scripted localisation / variables.
- **Spirits' effects:** ideas with `equipment_bonus` for the space hulls and the space fighter
  (vanilla, space-only).

### U28.2: what needs the loader (to be checked first)

- **Spirits:** an idea category's `type` is one of army / navy / air spirit; the Officer Corps fills
  each section's spirit view (`navy_spirits_view`) and their pickers (`*_spirit_window_item_grid`) in
  code by that type. A fourth, space, type and its view: either the loader teaches the code a space
  spirit view (general: any mod section), or the space spirits are navy-type ideas in their own slots
  shown in the space view (the loader routes those slots there). Research first, then the smallest way.
- **Ledger:** `ledger = navy` for the space folder (no new ledger needed if the navy's is fine).

### U28.3: steps (the owner tests after each)

1. The section (GUI, logo, purple theme) and the doctrine folder with its button: all data.
2. The stats row (scripted GUI).
3. The spirits (research, then the loader part if needed, then the data).
4. The space doctrine's contents (grand doctrines, tracks, subdoctrines) with space-only effects.

### U28.4: questions for the owner

- Where do the mod's files go now: still generated into the test mod by the repo's
  `tools/make_planets_map.py`, or a mod folder of its own outside the repo?
- Stats, proposed (shown as numbers with icons, like the navy row): spaceships, space fleets, space
  admirals, space fighters, spaceport docks, space zones under control, hyper-engine ships, space
  dominance total.
- Spirits, proposed (three slots, one pick each, space-only effects through `equipment_bonus`):
  Space Command (e.g. Deep Space Patrols: hull speed and range; Fleet in Being: hull defence),
  Space Fleet (e.g. Hyperlane Doctrine: hyper engine ships faster; Carrier Doctrine: space fighters
  stronger), Space Academy (e.g. Orbital Gunnery: hull attack; Reactor Training: hull reliability).
- The doctrine: one grand doctrine to start (e.g. "Orbital Supremacy"), or three to choose from like
  the navy's?

### U28.5: the owner's answers (2026-12-01)

- The mod stays generated by `tools/make_planets_map.py` in the repo for now; the owner may take their
  own space content out later (the generator stays so others can make planets). Keep the space mod's
  parts separable from the planet-making parts.
- **Stats:** general stats of the branch, as the navy row's (naval invasion capacity) and the army's
  (entrenchment speed, supply use, unit speed): stats that apply to every spaceship, not counts.
- **Spirits:** Space Command, Space Academy, Space Fleet, at least 4 different perks each; icons come
  later from the owner, so each perk names its own sprite (a placeholder until then).
- **Doctrines:** three grand doctrines: a big-ship doctrine, a quantity-over-quality one, and a
  special one (maybe stealth ships).
- The space commander (the section's chief): later.

### U28.6: step 1, the section and the doctrine folder (2026-12-01)

The space mod's own content is in `tools/space_mod.py` (needs Pillow; `make_planets_map.py` checks for
it before it writes anything, and calls it after the space map mode), the owner's logo in
`tools/assets/space_ships_logo.png`. All data, no loader:

- `interface/countryofficercorpview.gui` (the mod's copy of vanilla's): `space_header` made from
  `navy_header` (no chief and rosters yet), its own sprites and names; the logo where the navy's icon is.
- The game places the vanilla sections itself: `spirit_row_offset` (56, a spirit row per section with
  the spirits DLC) and `no_taog_offset` (-57 without TAOG). A section of its own at a fixed position
  missed both and covered Navy Command's spirits, so `space_header` is a child of `navy_header`
  (`clipping = no`) at y = 205 + 56 and moves with it; air, special forces and the air spirits are
  moved down by 261 (the space spirits' row stays free for step 3). The column already scrolls in
  vanilla (`verticalScrollbar` on `officer_core_view`).
- Purple sprites recoloured from vanilla's navy ones (background tile, banner, doctrine button, the
  doctrine's medium icon, folder icon and tab), uncompressed DDS.
- `common/doctrines/folders`: a `space` folder (navy ledger, purple tab); the container
  `space_doctrine_button` links to it by name (vanilla's rule).

In game (1.20.1, Earth A): Space Command (purple, logo, "Space Command") between Navy Command and Air
Force Command, nothing covered; its doctrine button opens a "Space Doctrine" tab (no grand doctrine
yet); no new lines in error.log.

### U28.7: step 2, the stats row (2026-12-01)

Vanilla's section rows (`modifiers_grid`, entries like `modifier_entry`) are filled by the game's code
from its own list per branch (icons `gfx/interface/modifiers/MODIFIER_<NAME>.dds`); nothing in the
data picks them. So the space row is data of its own, no loader:

- Eight stats of every spaceship, each a modifier of its own (`common/modifier_definitions`, percent,
  fuel use good when negative): `space_ship_speed_factor`, `_attack_`, `_hull_`, `_armor_`, `_range_`,
  `_reliability_`, `_detection_`, `_fuel_use_factor`. Alone they do nothing: the spirits and
  doctrines add them next to the real effect on the space hulls (ideas: `equipment_bonus` for the
  space hull types; doctrines: a `category_space_ships` block), so the row shows the country's total.
- A scripted GUI (`player_context`, `parent_window_name = "space_header"`) draws the row where
  vanilla's grid is (x 7, y 132, 71 x 33 slots, 7 a row) with `[?modifier@<key>|+%0]` (`-%0` for fuel)
  and a tooltip per stat. The copied `modifiers_grid` is dropped.
- The modifiers read by name are dynamic tokens: listed in `common/synchronized_dynamic_tokens`
  (error.log asked for it, against OOS).
- Each stat has its own sprite `GFX_<key>` and texture (`gfx/interface/hoi4_loader_space/stats/`),
  a purple vanilla icon until the owner's.

In game (1.20.1): the row under Space Command, eight stats at 0%; a test dynamic modifier (speed +10%,
fuel use -15%, not kept) showed `10%` and `-15%`, both green; the tooltip shows. No error.log lines.
Also fixed: the space map mode's glow window had `alwaystransparent` (a container takes none).

### U28.8: step 3, the spirits (2026-12-01)

Research: an idea category's `type` is `army_spirit`, `navy_spirit` or `air_spirit` for the Officer
Corps; the game builds each section's spirit view and picker (`*_spirit_entry`, `spirit_window`,
`*_spirit_window_item_grid`) in code from that type. A fourth type would need the loader to teach the
code a new spirit view, so the slots are data instead (no loader):

- The perks are hidden ideas (`hidden_ideas`): their `modifier` adds the stats row's modifiers (U28.7),
  their `equipment_bonus` the real effect on `space_hull_light/cruiser/heavy` (speed `naval_speed`,
  attack `lg/hg/torpedo_attack`, hull `max_strength`, armor `armor_value`, range `naval_range`,
  reliability, detection `surface_detection`, fuel use `fuel_consumption`).
- Three slots in the section's spirits row (scripted GUI on `space_header`, scale 0.9 as vanilla's
  view): vanilla's plaque, the slot's emblem (`GFX_officer_corp_spirit_icon_strip` frame) while empty,
  the perk's icon (`image = "[<slot>_icon]"`, scripted localisation) once picked; tooltips.
- The picker is vanilla's `spirit_window` as a scripted GUI (banner, emblem by a `frame` variable,
  title, cards of 231 x 74 two a row). A visibility trigger does not hide a container, so the four
  cards follow the open slot (`space_spirit_slot` 1..3) through scripted localisation (name, effects,
  icon, tooltip, cost red while unaffordable) and one click effect branching on the slot: pay the
  slot's command power (Space Command 50, Space Fleet 35, Space Academy 20 as vanilla's), drop the
  slot's other perk, take this one, close.
- Perks: Space Command: Deep Space Patrols, Fleet in Orbit, Decisive Engagement, Silent Running;
  Space Academy: Orbital Gunnery, Reactor Engineering, Zero-G Drills, Navigator Corps; Space Fleet:
  Line of Battle, Hyperlane Raiders, Picket Screens, Long Haul Logistics. Each has its own sprite
  `GFX_idea_space_spirit_<perk>` (a purple vanilla spirit icon until the owner's).
- The section is 256 high (its spirits row) and the stats row moved below it, as the game does for
  vanilla's sections.
- The generator now writes vanilla's `script_enums.txt` with the mod's equipment in
  `script_enum_equipment_bonus_type`: the space equipment's startup errors are gone, and so is the
  error for each `equipment_bonus` naming a space hull.
- Not done: the AI does not pick space spirits.

In game (1.20.1, Earth A, +100 command power for the test only): the three slots with their emblems;
Space Command's picker lists its four perks at 50; Deep Space Patrols picked: its icon in the slot, the
tooltip, the stats row Speed 10% / Range 15%; Space Academy's picker lists its perks at 20. No
error.log lines.

### U28.9: the spirit picker, closer to vanilla (2026-12-01)

Owner (side session): simple QoL, the picker closing with the Officer Corps. The picker is a child of
`countryofficercorpview` (`parent_window_name`; the window gets `clipping = no`) where vanilla's
`spirit_window` opens (551, 5), so it hides with the Officer Corps. Vanilla's wording ("Spirit of the
X", "Select Spirit of the X"), its framed list, cards with name and cost (the effects in the tooltip),
the current spirit on the strip's lit frame (2) without a cost, an unaffordable cost red with a tooltip
line, vanilla's pressed plaque (`GFX_officer_corp_spirit_bg_clicked`) while a slot's picker is open
(another slot's click switches the picker), the close button on Escape. Tested in game (1.20.1, +100
command power for the test only).

### U28.10: the spirit slots as vanilla's (plan, 2026-12-01)

Owner, on the scripted picker: it stays open when another spirit menu (e.g. the navy's) opens;
vanilla's pickers move over the whole screen and go back to their start when closed, ours moves only
inside the Officer Corps. Done in data: the slot's emblem stays, the perk's icon in front of it.

The rest is the scripted GUI's limit: vanilla's picker is one window (`spirit_window`, a top-level
window of countryofficercorpview.gui) the code fills, places, closes when another one opens and when
the Officer Corps closes; a scripted GUI cannot see those windows (no trigger for a window), and as a
child of the Officer Corps it is dragged only inside it.

**Proposed loader feature (general): a mod's spirit slots in a section of their own.**
- The mod defines its slots as vanilla does: idea categories with `type = navy_spirit` (or army/air)
  and its spirits as their ideas, the entry and picker item templates by name as vanilla's
  (`<category>_entry`, `<category>_window_item_grid`), and its own view container with a
  `spirit_grid` (e.g. `space_spirits_view` in the space section).
- The loader (config: category -> view name, e.g. in the domain's data or a small `spirit_views`
  list) has the Officer Corps put those categories' slots into that view instead of the type's
  (`navy_spirits_view`). Everything else stays the game's: vanilla's picker (moving, closing, one at a
  time), the costs, swapping, tooltips, the AI picking them as any navy spirit.
- Research first (four builds): the code that fills `army/navy/air_spirits_view` (strings at
  `0x2a6ff30..0x2a6ff60`, `spirit_grid`) and how it groups categories by type; the hook point is
  where a category's view is chosen. Fail safe: unknown shape -> log, slots stay in the type's view.
- Then the space mod drops its scripted slots and picker: the perks become ideas of three categories
  (`space_command_spirit`, `space_academy_spirit`, `space_fleet_spirit`, navy type), the stats row
  and the effects stay.
- New branch `feature/spirit-views` from `feature/space-officer-corps`.

### U28.11: spirit_views, built (2026-12-02)

Owner: yes, a loader feature, "small very general hooks".

**Analysis (1.20.1, same on 1.20, 1.19.5, 1.19.4.2).** The Officer Corps window's setup (a virtual
method, FUN_14179b4c0) calls the spirit view builder FUN_141dace80(controller, ?, window, prefix) for
"army", "navy", "air" (controllers at the window +0x618/+0x658/+0x698, 0x40 bytes: +8 the view, +0x10
its grid, +0x20/+0x2c the entries). The builder: FUN_14105e720(prefix + "_spirit") -> the category type
(a token lookup: 1..4 for the spirit types, 0 for an unknown name); FindWindow(window, prefix +
"_spirits_view") (FUN_142336390, recursive); FindGridBox(view, "spirit_grid") (FUN_142339dd0); the old
grid emptied (FUN_1414246e0(grid): each child's deleting destructor, so the grid owns its entries); then
for each idea category (FUN_140a92360(db, i): +8 valid, +0x78 type) of the type, its slot
(FUN_140a92680(db, &cat+0x10): +0x10 valid, +0x38 the name), an entry FUN_141dac0a0(mem, ?, slot name +
"_entry", callback, slot, category, controller), stored in the controller's list and added to its grid
(FUN_1402f7ea0(grid, entry, 1), `mov rcx, [r14+0x10]` right after the constructor).

**Hooks (two).** The entry constructor (only the builder calls it): for a slot listed in
`common/hoi4_loader_spirit_views`, the controller's grid field points at the mod's view's grid until the
next entry (or the builder's end), so the builder's add puts it there. The builder: before a run, the
mod's grids this controller filled are emptied with the game's own function. The entry stays in the
type's controller: the game updates it, its click opens the game's picker (one at a time, movable over
the screen, back to its place when closed, closed with the Officer Corps), the costs are the type's
experience (navy experience for navy spirits: the earlier scripted picker's command power was wrong),
the AI picks as for any navy spirit. Fail safe: unknown shape -> no hooks; a fault -> off for the
session, the grid field restored.

**Checks.** `kSigSpiritViewBuild` (1 match on four builds), 5 code shapes in it (find view, find grid,
clear, entry make, entry add; the grid field +0x10 the same in three of them, slot name +0x38).
Signatures 231/231, shapes 114/114 on four builds; smoke passed (stubs regenerated, MODDING tables).

**The planets test.** The scripted slots and picker are gone: `common/idea_tags` three categories of
`type = navy_spirit` (Space Command 50, Space Academy 20, Space Fleet 35, vanilla's costs), their ideas
(modifiers for the stats row, equipment bonuses for the space hulls, `ai_will_do`), the templates
copied from vanilla's navy slots (`naval_command_spirit`, `naval_academy_spirit`, `navy_spirit`:
their emblems), `space_spirits_view` in Space Command where vanilla's navy view is in Navy Command.

In game (1.20.1, Earth A, +100 navy experience for the test only): Navy Command keeps its three
slots, Space Command shows its three; a space slot opens the game's picker ("Spirit of the Space
Command", four perks, cost in navy experience, the tooltip with each hull's bonuses); opening a navy
slot replaces it; Deep Space Patrols and Orbital Gunnery picked (navy experience 100 -> 30): their
icons in front of the slots' emblems, the stats row Speed 10%, Attack 5%, Range 15%, Detection 5%.
No error.log or loader.log errors. Not tested yet: a loaded save (the builder's second run).

## U29: admirals and captains by domain in the Officer Corps (plan, 2026-12-02)

Owner: Navy Command's "Admirals" and "Captains" list every admiral and every ship, space ones too.
Space Command gets the two buttons of its own (its admirals; its ships with their captains), Navy
Command's list only the navy's. Promoting a spaceship's captain makes a space admiral (a Star Wars
canon name for it, if there is a good one), a navy captain an admiral.

### U29.1: what the game does (1.20.1, first look)

- The Officer Corps setup (FUN_14179a5d0) finds `commander_roster_navy` by name (FUN_142335dd0,
  stored at the window +0x1d88) and gives it a click listener (the window +0xc80);
  `commander_roster_ship` gets a bound callback (a lambda, stored at +0x1da0); the badge
  `commander_roster_ship_badge` (+0x2388) counts promotable captains. The windows they open are
  sub-windows the window makes on demand (+0x2478 .. +0x2498).
- U27: admirals of a domain are characters with the domain's flag (`leader_flag`); the fleet commander
  picker already lists only a fleet's domain's admirals. U27.7: a promoted captain (the upgrade
  command's ship) becomes a domain's admiral while that domain's map mode is on.

### U29.2: proposed (general: any ship domain, nothing space-specific in the loader)

1. **Promotion by the ship's domain** (replaces U27.7's map-mode rule): the upgrade command's ship ->
   its domain (by its hull archetype, as ship_domains already does) -> the new admiral gets the
   domain's flag; a ship of no domain -> a plain admiral. Small change, existing hooks.
2. **Buttons of a domain:** the domain's definition names its two buttons, e.g.
   `officer_corps = { admirals = commander_roster_space captains = commander_roster_space_ship }`;
   the loader gives them the game's own handlers (the same windows) with the domain remembered.
3. **The lists filtered:** while opened from a domain's button, the admiral roster lists only that
   domain's admirals and the captain list only that domain's ships; opened from Navy Command's, only
   admirals and ships of no domain. The badge counts by domain too. Research first: how the two
   windows build their lists (the hook point is where an entry is added, as the fleet commander
   picker's filter, U27).
4. **Mod side (the planets test / the owner's mod):** the two buttons in Space Command (vanilla's,
   renamed, their texts and tooltips), the domain's `officer_corps` line.

Fail safe throughout: unknown shapes -> the buttons do nothing (logged), the lists stay the game's.
Checked on the four builds; the owner tests. Branch `feature/space-rosters` from `feature/spirit-views`.

### U29.3: questions for the owner

- The name for a space admiral. Star Wars canon ranks of the navies (Republic and Imperial):
  Commodore (right above Captain), Rear/Vice Admiral, Admiral, Fleet Admiral, High Admiral, Grand
  Admiral. The navy keeps "Admiral"; for space, e.g. "Fleet Admiral" (commands a fleet) or "Commodore"
  (a promoted captain). It names the button, the list's title and the tooltips (localisation; the
  game's leader windows show no rank before a name).

### U29.4: built (2026-12-02)

Owner: yes to the plan; the space admiral is a **Fleet Admiral** (canon Imperial rank).

**Analysis (1.20.1, the same on 1.20, 1.19.5, 1.19.4.2).**
- The Officer Corps setup FUN_14179a5d0(view): root FUN_1412c8730(view), `officer_core_view` in it
  (FUN_142336390(root, &name, 1, 1)), its buttons by name (FindButton FUN_142335dd0(core, &name, 0, 1)):
  `commander_roster_navy` (+0x1d88) gets the view's observer (+0xc80), `commander_roster_ship` a bound
  lambda (+0x1da0; its call FUN_14179e190 toggles the captain window: open -> close, else open).
- The roster windows: pointers in the view at +0x2478 .. +0x2498 (five). `CShipCaptainWindow`'s items
  (slot 9, FUN_141b5ab00(window, out, country, ?)): every ship of the country (FUN_140734580), each as
  ship + 0x18; out = {data, capacity +8, count +0xc}. Its and `CNavyLeaderWindow`'s slot 5 is "is open"
  (their GUI window at +0x6c0 / +0x678 shown). The admiral roster is a `CNavyLeaderWindow` without a
  fleet, using the leader filter FUN_141b647e0 (U27) as the fleet commander picker does.
- A button's click FUN_142321e10(button, force, ?): when pressed (+0xb0 == 1) or forced, its observers
  (button +0x80: list +8, count +0x18, each one's slot +8) get the event (type 5, the button at +0x18).

**Hooks.** The setup (after it: the view, Navy Command's two buttons and each domain's by name); the
click (a domain's button -> Navy Command's, forced, the domain remembered; Navy Command's -> the navy
remembered; when a click for another list closed the window it was showing, it is clicked again so the
window opens with the new list); the captain list (after it: entries of another list removed, only in
the Officer Corps' own windows); the existing leader filter (in the Officer Corps' windows without a
fleet: the remembered list's admirals). Promotion: by the ship (`ShipOf(cmd + 0x28)` -> its domain), no
longer by the map mode. Fail safe: unknown shapes -> no roster hooks (the game's lists), a fault -> off.

**Checks.** 2 signatures (`kSigOfficerCorpsSetup`, `kSigButtonClick`), 3 code shapes groups
(find button, sub-windows; captain list start and entry; is open), 233/233 signatures and 115/115
shapes on four builds; smoke passed.

**The planets test.** Space Command's `commander_roster_space` ("Fleet Admirals") and
`commander_roster_space_ship` ("Captains"), copies of Navy Command's; the space domain's
`officer_corps` in a file of the space mod's own (merged into the generator's domain).

In game (1.20.1, Earth A): Space Command's Captains lists the six spaceships, Navy Command's only the
test destroyer; switching between the two keeps the window open with the other list. Promoting Captain
Bernard Richter (Orbital Cruiser 1): `a captain promoted from a ship of domain 1 is its admiral`;
Fleet Admirals lists him, Navy Command's Admirals not. Promoting the destroyer's Captain Carl Keller:
Navy Command's Admirals lists him, Fleet Admirals not. No loader.log or error.log errors.

**Not yet:** the game's own wording in those windows ("Admirals" as the window title, "Admiral" before
a name, "promote ... to the rank of Admiral") is the same for both lists; the citation badge counts
Navy Command's button only.

## U30: Fleet Admiral traits (plan, 2026-12-02)

Owner: Fleet Admirals get traits of their own instead of the navy's; a long list of ideas (a space
tree of 7 roots and ~40 traits, 14 personalities, 14 earned, 5 upgraded, 3 terrain), "IDEAS, NOT
NECESSARY: take some of them, make them work". The space mod is Star Wars (canon names).

### U30.1: what vanilla's data does (common/unit_leader/00_traits.txt)

- Navy tree: 7 earned roots (`basic_trait`, `gain_xp` in combat scope, e.g. `capital_ship > 0`,
  `screen_ship > 0.5`, `is_winning`, `gain_xp_on_spotting`; `gui_row`, column 0) and 22 assignable
  traits under them (`any_parent`/`all_parents`, `mutually_exclusive`, `gui_row`/`gui_column`).
- 18 navy personalities (`personality_trait`, rolled by `new_commander_weight`, FROM = the country:
  academy spirits set factors), 4 terrain traits (`basic_terrain_trait`,
  `gain_xp = { is_fighting_in_terrain = <terrain> }`).
- Every trait may have `allowed` (unit leader scope): the Fleet Admirals' traits allow only admirals
  with the space domain's flag, vanilla's navy traits only admirals without it.

### U30.2: proposed (data; the loader only for the personality)

The space mod (tools/space_mod.py), all data:
1. **Vanilla's navy traits** for navy admirals only: the generator copies vanilla's 00_traits.txt with
   `allowed = { NOT = { has_character_flag = space_admiral } }` added to the navy's (a mod replaces the
   file; army traits untouched).
2. **A space tree** (allowed: the flag): 7 earned roots as the navy's, space-themed: Line of Battle
   (capital ships), Screen Commander (screens), Carrier Group Commander (space fighters), Hit-and-Fade
   Raider, Holotable Tactician (winning), Long-Range Sensors (spotting), Damage Control Drills. Under
   them about 14 assignable traits from the list: Turbolaser Gunnery / Deflector Discipline (one of
   them) -> Full Broadside / Divert Power to Shields!, Star Destroyer Wedge; Corvette Wolfpack,
   Point-Defense Master, Picket Line; Hangar Bay Chief -> Starfighter Screen / Bomber Run; Hyperspace
   Ambush / Running Dark (one of them), Hammerhead Maneuver (needs Hyperspace Ambush and Corvette
   Wolfpack); Microjump Maneuvers / Tractor Beam Lock (one of them), Master of the Holotable; Probe
   Droid Network. Effects with vanilla's leader modifiers (they act on the admiral's fleet, which is a
   space fleet).
3. **Terrain:** Deep Space Navigator, Asteroid Field Ace, Hyperlane Runner (the space terrains).
4. **Personalities (8):** By the Book, Reckless, Overcautious, Drops Out Too Close, Code of Honour,
   Rules Through Fear, Calm Under Fire, Former Fighter Jockey.
5. Each trait names its own sprite (a vanilla icon until the owner's).
Left for later (need factions, techs or eras that don't exist yet): Base Delta Zero, Planet-Killer
Overseer, Death Squadron Flagship, Gravity Well Tactics (Interdictor tech), the faction-only
personalities, the upgraded traits.

**The loader (general):** a promoted captain's admiral is made, personality rolled from the navy's,
before the loader marks it the domain's. A ship_domains on_action `on_domain_admiral` (ROOT = the new
admiral, unit leader scope; FROM = the country), fired right after the loader marks an admiral of a
domain: the mod swaps the personality there (remove the navy's, add a space one by weights). Research
first: how the game fires its unit leader on_actions (`on_unit_leader_promote_from_ranks_*`).

To test first in game: does the trait tree hide traits a leader is not `allowed` (then the space tree
can reuse the navy's rows), or show them locked (then the space tree needs rows of its own)?

Branch `feature/space-admiral-traits` from `feature/space-rosters`.

### U30.3: built (2026-12-02)

Owner: yes, the loader on_action for the personality.

**The space mod (tools/space_traits.py, called from space_mod.py).** The generator writes vanilla's
00_traits.txt with `allowed = { NOT = { has_character_flag = space_admiral } }` on its 51 navy traits
(added to an existing `allowed`), and the Fleet Admirals' traits (`allowed = { has_character_flag =
space_admiral }`): 7 earned roots (Line of Battle: capital ships; Screen Commander: escorts; Carrier
Group Commander: carriers' wings; Hit-and-Fade Raider: attacking; Holotable Tactician: winning;
Long-Range Sensors: spotting; Damage Control Drills: defending), 18 assignable traits under them
(Turbolaser Gunnery / Deflector Discipline exclusive, then Full Broadside / Divert Power to Shields!;
Star Destroyer Wedge; Corvette Wolfpack; Point-Defense Master, Picket Line; Hangar Bay Chief, then
Starfighter Screen / Bomber Run exclusive; Hyperspace Ambush / Running Dark exclusive; Hammerhead
Maneuver (all parents: Hyperspace Ambush and Corvette Wolfpack); Microjump Maneuvers / Tractor Beam
Lock exclusive, Master of the Holotable; Probe Droid Network), 3 terrain traits (Deep Space Navigator,
Asteroid Field Ace, Hyperlane Runner: the space terrains' attack, movement, defence) and 8
personalities (By the Book, Reckless, Overcautious, Drops Out Too Close, Code of Honour, Rules Through
Fear, Calm Under Fire, Former Fighter Jockey; some speed up a root's XP). Effects with vanilla's navy
leader modifiers (the admiral's fleet is a space fleet). Each trait its own sprite GFX_trait_<key>
(a purple vanilla icon). on_domain_admiral: the navy personalities removed, one space personality added.

**The loader.** The unit leader on_actions (on_unit_leader_created, FUN_14070cc..: the scope
constructor, FUN_140583e50(scope, leader, true), FROM the country linked at +0x20). That setter is
every_navy_leader's (its thunk `mov rcx, r8; mov r8b, 1; jmp`, U27), already resolved and checked:
FireOnActionListLeader fires a list with it, the ship_domains hook `admiralJoined` after the loader
marks a promoted captain, the plugin fires `on_domain_admiral` (looked up before each game). No new
signature; smoke passed.

In game (1.20.1, Earth A): Captain Victor Vogel promoted from a spaceship: Fleet Admiral with Rules
Through Fear (the navy personality swapped); Leader Details shows only the space tree (the earned
roots, the exclusive pairs, Hammerhead Maneuver joined to both parents) and the space terrain traits.
The test destroyer's Captain Adam Keller promoted: an admiral with navy personalities (Career Officer,
Craven) and only vanilla's navy tree. A trait a leader is not `allowed` is hidden from the tree: both
trees share the rows.

Later: Base Delta Zero, Planet-Killer Overseer, Death Squadron Flagship, Gravity Well Tactics, faction
personalities and the upgraded traits (they need factions, techs or eras); "Admiral" wording (U29.4).

## U31: the Death Star, a planet built in game (plan, 2026-12-02)

Owner: the Death Star as a planet that is spawned in, "so much cooler"; both stages (hidden, then a
skeleton, then the finished station); and the opposite too: a planet that disappears at runtime. A
national focus starts the construction, special projects for things like the superlaser, upgrades
(orbital defences: defence around its orbit). It should feel HEAVY to build and be really rewarding.

The map is fixed when the game loads: the Death Star's provinces and states exist from the start (a
planet of the generated map), the loader only shows them when the game says so.

### U31.1: the loader (globe, general: any planet of any mod)

A planet's look by the game's state, read from global flags (saved with the game, the same on every
machine; script sets them with `set_global_flag`, a value for a stage):
```
planet = {
    ...
    shown_by = hl_planet_death_star      # hidden until this global flag is set
    hidden_by = hl_planet_alderaan_gone  # hidden while this global flag is set (a planet destroyed)
    stages = {                           # the image (space map disc, overview) by the flag's value
        flag = hl_planet_death_star
        1 = "gfx/.../death_star_skeleton.png"
        2 = "gfx/.../death_star.png"
    }
}
```
A hidden planet: no sphere, no disc or orbit on the space map, no name; the camera can't go there
(jumps and zooming skip it), clicks there do nothing. Its provinces and units still exist: what
happens to them is the mod's script (the loader only draws). Research first: how the globe builds its
per-planet constants and picks the camera's planet, and reading global flags each frame cheaply.

### U31.2: the map (tools/make_planets_map.py, general)

`--extra-planet` style option for a small round planet with its own look (grey plating, the
superlaser dish, the equatorial trench in the colour map) and a few states, owned by a placeholder tag
that never plays until it is handed over.

### U31.3: the space mod (separable, as the Space Command)

- **Start:** a national focus (a small space focus tree for the test countries; the factions later):
  "The Ultimate Weapon", long; it reveals the skeleton (stage 1) and starts the construction.
- **Heavy:** construction phases as timed missions (decisions), each needing the last: hull frame,
  reactor core, superlaser housing, final plating; months each, political power, a large share of the
  civilian factories while they run (`civilian_factory_use`), steel and chromium; about two years in
  all for a strong country, longer for a weak one. Delays if the work is sabotaged (later: espionage).
- **Rewarding:** finished, the states go to the builder (stage 2): a dynamic modifier "The Ultimate
  Weapon" (space dominance, command power, stability; enemies' war support down), the station a
  fortress in orbit.
- **Special projects:** the Superlaser (its prototype unlocks "Fire the Superlaser": a target planet's
  states devastated and the planet hidden by `hidden_by`, an Alderaan), later its upgrades (recharge,
  a single-reactor ignition against fleets).
- **Upgrades:** Turbolaser Batteries, Deflector Shield Generator, Hangar Complex, Tractor Beam Array:
  each a long, costly decision; defence and dominance in its orbit.
- **Ties in:** the Fleet Admirals' Planet-Killer Overseer trait (U30 "later") needs the finished
  Death Star.

Steps (the owner tests after each): 1. the loader's shown/hidden/stages with a test planet; 2. the
Death Star planet on the map; 3. the focus and the construction; 4. the rewards and upgrades; 5. the
superlaser special project and a planet destroyed. Special projects need 1.20's own DLC (Götterdämmerung).
Branch `feature/death-star` from `feature/space-admiral-traits`.

### U31.4: the owner's rework of the construction (2026-12-02; replaces U31.3's start and phases)

Owner: the focuses first ("Project Stardust"), then the construction appears but can't be entered
yet; 5 to 7 focuses choosing its character (quality, speed, firepower, ...); during them the special
projects (engine, superlaser, a third) and decisions; one final focus locks the decisions and finishes
it: only then the planet can be set foot on. The owner has Gotterdammerung (special projects).

- **The loader (U31.1) gets a stage that is shown but closed:** in `stages`, a stage may be
  `enter = no`: the planet's disc and name shown on the space map, but the camera can't go onto it.
- **The focus tree (proposed, 7 + the final):**
  1. Project Stardust: the skeleton appears (stage 1, closed); the three special projects and the
     construction decisions open.
  2. Prefabricated Sections (speed) or Precision Assembly (quality).
  3. Kyber Crystal Shipments (firepower: the superlaser) or Layered Deflectors (defence).
  4. Turbolaser Emplacements (defence around its orbit).
  5. Conscripted Labour (cheap and fast, stability down) or Imperial Engineering Corps (costly, better).
  6. Hangar Complexes (starfighters, an air base in orbit).
  7. Hyperdrive Integration (needs the engine project).
  Final: Fully Operational: needs the three special projects done; locks the decisions; the station
  finished (stage 2, open), its states handed over, the rewards.
- **Special projects (three):** the Superlaser, the Hyperdrive (station-scale, later moving it
  between systems), the Hypermatter Reactor (canon: what powers it; feeds the superlaser's recharge).
- **Decisions while it is built (locked by the final focus):** e.g. Expedite Construction (more
  factories, faster), Requisition Materials (steel, chromium), Jedha Kyber Mining (the superlaser
  project faster), Security Crackdown (against sabotage, stability cost).
- **Heavy:** long focuses, the factories and resources the decisions eat, three special projects at
  once; **rewarding:** U31.3's rewards, the superlaser, the upgrades the choices made.

### U31.5: the owner's additions (2026-12-02)

- **Imperial Guard decisions:** while the station is built, decisions that raise its garrison; when
  the construction is finished (Fully Operational) those divisions spawn on the Death Star (e.g. the
  Emperor's Royal Guard, stormtrooper legions, a Death Star Troopers division; each decision one).
- **Hangar bay decisions:** more fun decisions that feel worth it, e.g. TIE Fighter wings stationed
  on it (space fighters in its air base), TIE Interceptor and TIE Bomber squadrons, a Lambda shuttle
  fleet (transport), and launch tubes (sortie efficiency in its orbit).

### U31.6: step 1 built: planets at runtime (2026-12-02)

`globe` keys per planet: `shown_by`, `hidden_by` (global flags) and `stages = { flag = ... <value> =
{ image enter } }`. The plugin reads the flags (ForEachGlobalFlag, every 250 ms) and sets each resolved
planet's `hidden`, `closed` and `imageInSpace` (the stage's image cell, the stage images appended to
the planets' images in the atlas). MakeParams: a hidden planet's kind 0 (not drawn; no hole in the
space map: a hole needs the sphere over it, the sky has nothing under the map there: a black disc in
the first try); a stage image over the space map kind 2, hit as its sphere and the picture laid on it
facing the camera (laid flat at the sphere's top it left a black crescent of the hole beside it). The
camera: ZoomTarget, FollowJump, SpaceFrame and GoToSpace skip hidden/closed planets; a camera on one
that becomes hidden or closed goes to the space map. Overview: hidden planets out of the layout.

In game (1.20.1, planets test): Earth B hidden by the test decision: gone from the space map (its dock
icon is left at its orbit: the mod's to remove); its stage 1: the half-built station picture on its
disc, zooming in over it stays in space; the stage cleared: Earth B as before, zooming in goes onto it.
Unit test 111/111 (6 new), smoke passed.

### U31.7: step 2 built: the Death Star on the map (2026-12-02)

tools/make_planets_map.py (`--no-death-star` leaves it out): a band above the space band, `gap` rows
of lake tiles, then 512 rows: the Death Star's rectangle (1024 x 512, x 0) of 8 x 4 provinces of 128
(land, urban, the space continent) and lake tiles beside it (in the gap region). Its 4 states by rows
of cells (Thermal Exhaust Sector, Southern Trench, Northern Trench, Superlaser Array with the victory
point Superlaser Command, 25), megalopolis, 250000 manpower, infrastructure 5, local supplies 50,
flag hl_death_star, owner and core DST (a placeholder country "Death Star": no units, not in the
bookmark). A strategic region of its own (space weather). Its hole in the space band (size 3) is the
last of plan_space's: its 8 border cells hangar docks (owner DST, flag hl_death_star_dock, not
hl_port: the spaceport script leaves them alone), its orbit region SPACE_ORBIT_DST; a hyperlane from
Earth B's hole reaches it. The look: heightmap 104 (sea 95) with 32-pixel grooves, the equatorial
trench (99) and the superlaser dish (a bowl at x 640, z 380, radius 48, with a rim); terrain.bmp 13
(urban: its city meshes make it a station-city); rivers 255; the colour map (uncompressed BGRA, half
size) grey panels, dark grooves and trench (its lights in the emissive alpha), a light dish. Building
positions per state (no naval ones), unit stacks per province, a weather position. Globe: planet
PLANET_DEATH_STAR (north 90, south -90, no ice), its orbit, `shown_by = hl_death_star_project`, stage
1 its frame picture (closed); stage 2 (no stage block) its map, open. The test decision "the Death
Star's next stage" cycles hidden -> frame -> finished -> hidden. Earth B keeps only hidden_by.

In game (1.20.1): map 5632 x 7424 (large_map: 160 MB scratch buffer), no map errors; hidden at start;
frame in its orbit beside Earth A and B; finished: a grey plated sphere with its trench, zooming in goes
onto it ("An Urban province in Thermal Exhaust Sector, owner Death Star"); hidden with the camera on
it: the camera to the space map. Found and fixed: GoToSpace from close up landed south of the orbit
(the game eases the camera's tilt while raising it): the look-at is kept on the orbit for 500 ms.

Left: the docks' icon at a hidden planet's orbit; 4 "failed to generate a portrait" lines for the
placeholder country (special projects' scientists); the frame picture is a placeholder.

### U31.8: a hidden planet's orbit, plain space (2026-12-03)

Owner: the dock icon at a hidden planet's orbit. The orbit's hole holds its docks (land provinces) and
its inner lake: their ground, borders, names and icons were drawn there. Params: a hidden planet's
`q[7].z` = 1 over the space map. Shader: HL_GlobeHiddenHole(p) (inside such an orbit); HL_GlobeSurface
and HL_GlobeCull drop what lies there (borders, rivers, trees, units, the dock's model); the names'
pixel cover (HL_GlobeSpaceCover) is 0 there; the terrain's and the water's map mode calls (gradient
borders, secondary colour; on the water also the dominance effect) read their uv at the point just
outside the orbit (HL_GlobeHiddenHoleOffset, straight out from its centre, map units to uv as the
shaders make uv: x / MAP_SIZE_X, -z / MAP_SIZE_Y, times MAP_POW2), so the space sea's tint goes on over
the hole (a disc a little darker than the space around it in the first tries, then gone). In game: the
hidden Death Star's orbit is plain space; stage 1 still shows its frame there.

### U31.9: step 3 built: the construction (2026-12-03)

tools/space_death_star.py (the space mod's, separable; make_planets_map.py calls it when the Death
Star is on the map): for the countries of the space focus tree (PLA, PLB), U31.4/U31.5 as built.

- **Focuses (hl_space_focus):** Project Stardust (one Death Star in the world: not while another
  country builds or has it) -> Prefabricated Sections / Precision Assembly -> Kyber Crystal Shipments
  / Layered Deflectors -> Turbolaser Emplacements -> Conscripted Labour / Imperial Engineering Corps
  -> Hangar Complexes -> Hyperdrive Integration (the hyperdrive project done) -> Fully Operational
  (cost 20, the three projects done). Project Stardust: the global flags (stage 1, the frame),
  the builder's flag, the choices' variables and the construction's dynamic modifier "Project
  Stardust" (civilian factory use 10, political power -0.25, then what the choices change); a physics
  facility (nuclear_facility) in a core state if the country has none (vanilla's foci do it so:
  random_core_state with all_provinces; the capital first). The choices change the variables
  (factory use, special project speed, stability, firepower, defence, sortie, invasion capacity).
- **Special projects (specialization_nuclear, the builder only):** the Superlaser (insane, long; 20
  steel, 10 chromium, 10 tungsten), the Hypermatter Reactor and the Station Hyperdrive (large, long);
  each sets `<id>_done`; vanilla's generic nuclear prototype rewards.
- **Decisions ("Project Stardust", the builder until Fully Operational):** Expedite Construction,
  Requisition Materials (reactor progress), Jedha Kyber Mining (superlaser +15 %), Security Crackdown;
  the Imperial Guard: Royal Guard Detachment (1), Stormtrooper Legion (up to 3), Death Star Troopers
  (up to 2), each political power and manpower, a variable; after Hangar Complexes: TIE Fighter
  Wings (up to 5), TIE Interceptor Squadrons, TIE Bomber Squadrons, Lambda Shuttle Fleet, Launch
  Tubes (sortie efficiency).
- **Fully Operational:** the station's and its docks' states to the country, stage 2 (open: the camera
  can go onto it), the decisions gone, "Project Stardust" off and "The Ultimate Weapon" on (stability
  +10 %, war support +15 %, political power +0.5, command power +25 %, navy experience +25 %, capital
  ship attack and defence, sortie efficiency and invasion capacity from the choices); anti-air 5 on its
  states (turbolasers), air base 10 in the Superlaser Array (hangars); the guard's templates and
  divisions in the Superlaser Array at Superlaser Command (create_unit is a state effect: in a country
  scope it fails, "invalid scope state"); 50 space fighters per TIE wing.
- **Tests:** "Test: the Death Star's projects done" (complete_special_project x 3), "Test: the next
  Death Star focus" (completes the next focus in order, its `available` not checked).
- The placeholder country's scientists get European portraits (portraits/, per tag: the game picks
  them by the capital's continent, the station's is none of Earth's; the 4 lines of U31.7 gone).

In game (1.20.1, planets test, Earth A): the focus tree with its exclusives; Project Stardust: the
frame in its orbit, the decisions, the modifier (political power -0.25, factory use 10), a Nuclear
Research Facility in a core state, the three projects listed; the hangar decisions after Hangar
Complexes; Royal Guard Detachment taken (75 political power, 5000 manpower); the projects completed by
the test decision; Fully Operational: the decisions gone, stability 65 -> 75 %, war support 50 -> 65 %,
the station's sectors Earth A's (its map colour and name on the sphere; "An Urban province in Thermal
Exhaust Sector, owner Earth A" on it), the modifier as above, the templates and "Royal Guard 1" in the
save; error.log clean of the mod's lines.

## U32: open air bases; the planets test without space fighters (2026-12-03)

Owner: deploying space fighters on the Death Star but not on the planets is cool, but most ships, like
TIE fighters, flew both in space and on planets; then: "remove the space fighters entirely, we should
just use normal fighters now", they are the same.

**The loader (`ship_domains`, general):** a domain's `open_air_bases = yes`: its air bases (land bases
on its continents, its ships with a hangar) also take planes of no domain. The three checks (a wing
moved to a base, a wing deployed from the stockpile, a base's quick-deploy and "Create new Air Wing"
entries) answer by one rule (PlaneFits): the same domain, or planes of no domain at an open domain's
base. Default (no key): as U25.2. The log line of the domain says so ("its air bases take planes of no
domain too"). No new signature.

**The planets test:** the Space Fighter is gone (its airframe, wing type, blueprints, pictures, names,
its unlock in Hyper Drive, its design and test wing); the space domain lists no planes and has
`open_air_bases = yes`: every plane flies from any air base and carrier, sea or space. The hangar holds
10 carrier planes; the design "Test Carrier Fighter" is now "Carrier Fighter"; "Test: air wings in the
capital" gives a wing of them and 40 in the stockpile; the Death Star's fighter wings (U31.9) are 50
carrier fighters each.

In game (1.20.1): the loader log "space: 3 archetype(s), 1 continent(s), 3 terrain(s); its air bases
take planes of no domain too"; the Hangar Cruiser (docked at Spaceport Dock 1) a 0/30 air base, its
"Create new Air Wing" list shows Carrier Fighter (40), deployed: 10/30, "Fighter (Carrier) deploying",
nothing refused. Unit tests and smoke passed.

Seen on the way: in the air map mode the hidden Death Star's orbit shows the air regions' borders
meeting at its centre (a star of lines); U31.8 drops the borders there in the other modes. Left.

# Part V: more planets, the province limit (investigation)

Owner (2026-12-03): a preview of the owner's galaxy map ("Star Wars - Twilight of the Republic") in
the planets test, six planets as Earth copies: A Endor, B Jakku, C Corellia, D Nubia, E Duro,
F Coruscant; "if it doesn't work, you gotta make it work, planets will only be added". Asked how the
six should fit once the limit below showed: "try raising the limit". Branch `feature/province-limit`
(from `feature/galaxy-space`, the galaxy space band for the generator, not started yet).

## V1: what was tested (1.20.1, the planets test generator)

| Map | Provinces | Height | Result |
|---|---|---|---|
| 4 copies, space 2048 | 55,014 | 12,032 | main menu |
| 5 copies, space 2048 | 68,449 | 14,336 | "Failed to load the map", error.log: `prov 68450 has no continent` |
| 6 copies, space 1792 | 81,771 | 16,384 | the same, `prov 81772 has no continent` |
| 2 copies, gap 3584 / 4096 / 4608 / 5120 (gap lakes 256 x gap) | 28,046 | 13,312 to 16,384 | crash (access violation) |
| 2 copies, the same gaps in 256 x 256 lake tiles | 28,618 / 28,882 | 13,312 / 16,384 | main menu |
| 4 copies, space 4352 / 6400 (grid space band) | 56,367 / 57,607 | 14,336 / 16,384 | crash (divide by zero) / "Failed to load the map", nothing logged; not followed up |

- **Height is not the limit** (16,384 rows load). The crashes were lake provinces of about a million
  pixels; the generator now tiles the gaps (commit "any number of copies, gap lakes in 256 x 256
  tiles", which also replaces the copies' colour tables by explicit colour maps: the old search found
  a free table for one extra copy only).
- **The province count is**: every map above 65,535 provinces fails, every map below loads.

## V2: why (Ghidra, 1.20.1, without auto-analysis; addresses for orientation only)

- `prov %d has no continent` (`0x1429c04a0`) is logged by `0x140ab7860`: per province index 1..count
  (`map+0x230`) of the definitions (`map+0x830`, 0x28 bytes each), a land province (`+5 & 2`) whose
  continent (`+6`) is 0. With more than 65,535 provinces the count is one more than definition.csv's
  rows: an index that no definition fills.
- **The province bitmap is an array of 16-bit indices.** The loader of provinces.bmp's pixels
  (`0x140ab2a20`, called first by `0x140ab8510`, the one that logs "Bitmap and province definition
  disagree ...") walks `map+0x40` x `map+0x44` pixels reading `*(uint16 *)(index_map + 2 * (y * w + x))`
  (`index_map = *(map+0x830) + 0x18`) and stores each province's spans as three int16 (x, y, length,
  6 bytes each, `province+0x58`, count `+0x64`). So a province index is 16 bits wherever the engine
  goes from a map point to a province (borders, picking, the spans every map mode paints from).
- The GPU side is not indexed: the map shader takes colour textures painted on the CPU
  (`GradientBorderChannel1/2`, `ProvinceSecondaryColorMap`), no province index texture.
- `max_provinces` is a token of `default.map`'s parser (id 10289) but nothing found reads it; vanilla's
  default.map has no such key.

**Raising it** means a 32-bit index map: its allocation, its builder (the colour lookup that fills it),
every reader of `index_map` and the int16 spans (x up to 32,767 is fine; the province is not in them,
the index map is), on every supported version. Readers are not yet counted (needs the full analysis).

## V3: for now, lite copies (`--lite`)

Owner (2026-12-03): "make the notes and do a lite version for now", the limit to be raised later on a
branch of its own. `tools/make_planets_map.py --lite PLA,PLC` (or `all`): those copies are **lite**,
each state's land provinces one province (the one with the state's biggest victory point, else its
first; its definition coastal if any of them was). Sea provinces and lakes stay. A lite copy is
1,081 land + 3,133 sea + 126 lake = 4,340 provinces against vanilla's 13,382, so six planets fit
(27,333) with room for the space map.

- Ids: every copy's provinces in vanilla's order after the copies before it (no more fixed offset); a
  lite copy's merged provinces map to its head. Colours: copy 0 keeps vanilla's (a lite copy 0 its
  heads'), the others one fresh colour per province.
- Remapped and deduplicated: state provinces, victory points (a merged province keeps the biggest),
  the state's province buildings (per merged province the first of each building), strategic
  regions, adjacency rules, adjacencies.csv (a strait inside one merged province is dropped),
  buildings.txt, unitstacks.txt (the head's positions), railways (a stretch inside one merged
  province is gone; a line of fewer than 2 provinces dropped), supply nodes, victory point names.

**In game (1.20.1, the space grid band):**

| Map | Provinces | Height | Result |
|---|---|---|---|
| 2 lite copies, space 2048 | 9,982 | 7,424 | main menu |
| 5 lite copies, space 2048 | 23,044 | 14,336 | main menu |
| 6 lite copies, space 1024 | 26,834 | 15,616 | main menu |
| 6 lite copies, space 1792, no Death Star | 27,195 | 15,616 | main menu |
| 6 lite copies, space 1792 and the Death Star | 27,333 | 16,384 | abort (0xc0000409, fast fail 7) right after `Loaded 27334 provinces.`, no crash dump, nothing in error.log |

The last row's cause is not the height (V4.2): with the Death Star's hole the grid band has two
hyperlane zones in pieces, a map error the game stops at.

## V4: the preview, a space map of the mod's own (`--space-map`)

The preview the owner asked for: Earth A Endor, B Jakku, C Corellia, D Nubia, E Duro, F Coruscant,
all lite, under a strip of the owner's galaxy map (`Star Wars - Twilight of the Republic`, its
`tools/build_galaxy_map.py` and `tools/export_space_band.py`, kept in that mod, not here).

```
python tools/export_space_band.py          # in the Twilight mod: build/space_band (rows 1580..3372 of the galaxy)
python -I tools/make_planets_map.py --game ... --out ... --tags PLA,PLB,PLC,PLD,PLE,PLF --lite all \
    --space-map "<Twilight>/build/space_band" --space-planets endor,jakku,corellia,nubia,duro,coruscant
```

### V4.1: the generator (`plan_space_map`)

- `--space-map DIR` replaces the grid: `DIR/map/provinces.bmp` (24-bit, width a multiple of 256 up to the
  map's less 256, height a multiple of 256: the band's height, `--space-height` is ignored),
  `map/definition.csv` (ids 1..n: sea, lakes, a land province in each planet's pocket),
  `map/strategicregions/`, `planets.csv` (key, name, centre province, x, y from the bottom, radius,
  centre radius), `terrain_categories.txt`, `common/hoi4_loader_terrain_speed/`, `localisation/english/`.
- Each `--space-planets` key (one per tag): its pocket's centre becomes up to 8 hidden ports (wedges
  meeting in the middle), each with its naval base on the sea province it touches most; the planet's
  zone holds them. Other planets' centres become lakes. Its globe disc: the centre's radius + 1 (the
  ring of orbit provinces stays visible).
- The band's provinces get new ids and colours, zones `SPACE_ZONE_<band id>` (names from the band's
  `STRATEGICREGION_<id>`), lake tiles east of it. The band's terrains go into 00_terrain.txt and the
  space domain's terrains beside the grid's (the space traits still name `space_deep`), its speeds into a
  file of their own (the generator's `space_hyperlane` speed with the hyper engines kept).
- Positions (unitstacks, weather, ports' buildings): each province's pixel nearest its centroid.
- No Death Star with a band (it needs the grid's hole); the preview keeps to 15,616 rows anyway.
- `--lite` also groups a lite copy's sea provinces: up to 3 vanilla ones each (`LITE_SEA_GROUP`),
  connected, inside one strategic region (3,133 -> about 1,230 a copy; a lite copy is about 2,435
  provinces). Not needed for the limit (V4.2), kept: fewer naval provinces load faster.
- Victory point names of lite copies: their packed ids are vanilla keys of other provinces, so the names
  go to `localisation/english/replace/` (a mod's key in the plain folder loses to vanilla's: "Mexico
  City" stood next to Karlsruhe).

### V4.2: what stopped the game (found with a small ctypes debugger: hoi4.exe under DEBUG_ONLY_THIS_PROCESS, a stack scan for return addresses)

1. **A strategic region in pieces** (its provinces not connected) fails the map check
   (`0x1401e40f0` -> `0x1401e6500` -> `0x1401e5e00`, "MAP_ERROR: Strategic region ... is fractioned!",
   then `0x140202130` "IsMapInGoodState": the MAP_LOADING_ERROR message and `abort()`, 0xc0000409 fast fail 7,
   the log lost with the process). Lake-only regions in pieces are fine (the planets gap, the galaxy's
   edge). Cases: the crop of the galaxy (5 zones; the export now gives a piece to the neighbouring zone
   of its galactic region), and the grid's hyperlane zones (two lanes ending at one hole in one zone,
   V3's last row; the zone key now includes the lane). The generator refuses a band with a zone in pieces.
2. **A region whose box centre lies in none of its provinces, on the box's centre line**: at the bitmap's
   load (`0x140ab2a20` -> `0x140b14300`) each region's box of its provinces (`0x141644310`) and then a
   search from the box centre towards it in steps of 10 (`0x141644b70`) that divides by
   `x - box centre x`: 0 (0xc0000094). Endor's zone with its ports in a region of their own was a ring
   round an empty middle. Ports and ring stay in one zone.

The water-edge count in V3's notes (65,208 against 64,922) was a coincidence: with sea groups and the
galaxy band (17,342 provinces, 36k edges) the map still stopped until the zones were whole.

### V4.3: in game (1.20.1)

6 lite planets and the galaxy strip: 17,342 provinces, 5632 x 15,616, main menu after about 70 s (most
of it "Precalculating Naval Distances"), a game started as Earth A. Over space: the galaxy's zones and
the planets where the owner drew them (Coruscant, the Corellia/Nubia/Duro trio, Jakku, Endor). **The
planets are small at the galaxy's scale**: their discs (radius 7 to 12 pixels) are a few screen pixels at
the space map's lowest camera, too small to zoom onto. Bigger pockets (the galaxy tool's
`PLANET_MIN_D`) or the band drawn larger are the owner's call.

## V5: plan for raising the limit (branch `feature/province-limit`; findings in V6)

Owner (2026-12-05): note what raising the limit needs, for the branch after the preview. The branch
`feature/province-limit` exists (local and origin) with only Part V's first commit, which is also on
`feature/galaxy-space` (`2771425`): start it again from `feature/galaxy-space` (reset or a new branch).

### What is known (V1, V2)

- 65,535 provinces load, 65,536 and more do not: the first failure is `prov N+1 has no continent`
  (`0x140ab7860`), the count at `map+0x230` one more than definition.csv's rows.
- The per-pixel province index map is `uint16` (`index_map = *(map+0x830) + 0x18`, read in
  `0x140ab2a20` as `*(uint16 *)(index_map + 2 * (y * w + x))`); the spans per province are int16
  x, y, length (fine up to 32,767 wide or high, they hold no index).
- The GPU gets colour textures painted on the CPU, no index texture: the shaders need no change.
- `max_provinces` is only a parser token (id 10289), nothing reads it.

### What is not known yet (the first work on the branch)

1. **Who writes the index map**: its allocation (size `2 * w * h`?), the colour -> index lookup that
   fills it, whether anything stores the 65,536th index as 0 (the "one more" count suggests a wrap).
2. **Who reads it**: every function that goes from a map point to a province (picking under the mouse,
   borders, adjacency built from the bitmap, the spans, map modes, river and coast detection, the
   region checks of V4.2, the naval distance precalc). Needs the full auto-analysis of the 1.20.1
   copy (the headless runs so far had none) and the xrefs of the `+0x830` field and of the
   function(s) returning `index_map`.
3. **Other 16-bit province ids**: adjacency lists, path finding nodes, supply, unit positions, the
   province lists of states and regions, save files and network messages (`short` province fields).
   Search: `movzx reg, word ptr` next to the province array (`map+0x830`, 0x28 bytes a definition),
   and test maps step by step (each fix shows the next failure).

### Options

- **A: a 32-bit index map.** Allocate `4 * w * h`, make the builder write 32 bits and patch every
  reader to read 32 bits. Clean, but every reader is a patch site (signatures on each supported
  build), and a missed one reads garbage.
- **B: a high plane beside the 16-bit map.** Keep the engine's map; the loader keeps a second array
  of the index's high bits, fills it at load and hooks the readers that need the full index (point ->
  province). Readers that only compare neighbouring pixels stay right as long as two touching
  provinces never share the low 16 bits (a generator can ensure that, a hand-made map not). Fewer
  patches if most reads go through a few helpers.
- Choose after step 2 (how many readers, whether they share helpers). Either way a loader feature of
  its own (feature flag, active only for a map above 65,535 provinces), generic, nothing about planets
  in it; without the loader such a map fails as today.

### Tests

- Repro: 5 full copies (`--tags PLA,PLB,PLC,PLD,PLE`, 68,449 provinces) fail today; then 6 full
  copies (81,771) and more. With the fix: main menu, a game started, then for provinces above 65,535:
  picking one on the map, its borders and map modes, a division moving in and fighting there, a ship
  in a sea zone above the limit, supply, save and load, the tooltip and victory point name.
- The checks of V4.2 apply to every test map (regions whole, no region whose box centre misses it),
  or the game stops for another reason.
- Load time: the naval distance precalc was most of the 70 s at 17,342 provinces.

### Tools

- Ghidra 12.1.4 at `C:\tools\ghidra_12.1.4_PUBLIC`; the lasting project is V6.1's.
- `tools/crash_trace.py`: the small debugger of V4.2 (starts hoi4.exe under DEBUG_ONLY_THIS_PROCESS,
  prints each fatal exception with its registers and the return addresses on the stack as offsets
  from the image base; its arguments go to the game).

## V6: who writes and reads the index map (1.20.1 `b6eac19f...`; addresses for orientation only)

### V6.1: tools

- Lasting Ghidra project: `C:\tools\ghidra_projects\hoi4_1.20.1\hoi4_1201.gpr` (the copy
  `hoi4_1.20.1.exe` beside it, full auto-analysis; `analysis.log` there). Scripts (Java, headless
  `-postScript`) in `C:\tools\ghidra_projects\hoi4_1.20.1\scripts`:
  - `IndexMapAccess.java <out> [obj offset]`: decompiles every function in parallel and follows the
    p-code: each 2-byte LOAD/STORE whose address contains `LOAD8(LOAD8(x + 0x830) + 0x18)` (also through
    casts, phis, `map[0x106]`). The way to redo the site list on a new build.
  - `DumpAllC.java <out>`: every function decompiled into one file (105,774 functions, 240 MB, about
    4 minutes on 28 threads), for grepping. `DecompileAt`, `SiteContext` (a site with the instructions
    after it), `FuncGrep` (matching instructions of a function), `DumpListing`.
- Even a project without auto-analysis has every `.pdata` function, so the decompiler scripts work on a
  fresh import in minutes; the full analysis adds names, xrefs and function bodies.
- The scripts are also in the repo (`tools/decompiler/`, Ghidra scripts). `IndexMapAccess` reports accesses of every size and
  the object or data pointer passed to a call or stored (`PASS_*` / `STORE_*`). From its output and a
  `DumpListing` of the whole program, `tools/province_limit_sites.py` writes the signatures and the site
  table of `province_limit` (V6.6).

### V6.2: the object at `map+0x830` (the provinces bitmap; 0x78 bytes, built by `0x1415e2750`)

| Offset | What |
|---|---|
| `+0x00` / `+0x08` / `+0x0c` / `+0x10` | definitions: array (0x28 bytes each), capacity, **count**, allocator |
| `+0x18` / `+0x20` / `+0x24` / `+0x28` | the index map: `uint16` array (one per pixel), capacity, size (`w * h`), allocator |
| `+0x30` / `+0x34` | width, height |
| `+0x38`, `+0x58` | the two file paths (definition.csv, provinces.bmp) |

A definition (0x28 bytes): `+0` **id as int16**, `+2..4` R, G, B, `+5` flags (`& 2` land, `& 4`, `& 8`),
`+6` continent, `+7` a byte, `+8` the type name (`std::string`).

- `0x140ab2460` (map loader) creates the object, calls `0x1415e36e0(obj, definition.csv, provinces.bmp)`
  and copies count (`+0xc` -> `map+0x230`), width and height (`map+0x40/+0x44`).
- `0x1415e36e0` parses definition.csv (`0x1415e2b50`: `strtol` of column 0 stored as **int16**, then
  `0x1415e25b0` appends the row in file order, no sort), loads the bitmap, then builds the index map. It
  also has a fix-up path (`.fixed.csv` and `.cache` next to the files, two checksums) that is used when the
  bitmap has colours without a definition; no binary cache of the index map.
- **The builder is `0x1415e4180(obj, bitmap, addUnknown)`**: sizes the index map to `w * h` (allocator
  `+0x28`, 2 bytes each), fills a flat colour table of 2^24 `uint16` (32 MB) with each definition's
  int16 id, then per pixel writes the table's id; an unknown colour (id 0) becomes a new "Unknown"
  definition through `0x1415e25b0` with id = count.
- **Why one more province than rows** (V1): row 65,536's id is stored as 0, the table skips id 0, so its
  pixels are "unknown" and get a new definition; rows above wrap to 1, 2, ... and overwrite the table
  entries of the first provinces.
- Everything else uses definitions **by position**: `0x140ab7860` creates province `i` from row `i`
  (`map+0x268[i]`), the bitmap checks loop over positions. The int16 id is read only by the builder and
  the `.fixed.csv` writer (`0x1415e4a70`). So a builder that uses the row position as the id needs no
  wider definition.

### V6.3: the readers

`IndexMapAccess` on the whole program: **93 two-byte reads in 49 functions**, every one a read (no
other writer), each preceded by its own fetch of `obj->data` (93 fetches); plus `0x140ab2a20`'s loop, which
keeps `&obj->data` on the stack (found by hand), so **50 functions, 89 distinct instructions** (some
code is shared by two `.pdata` functions). No function reads `+0x18` any other way, and the only other
code that keeps the object is the map editor (`0x141be5310`, `0x141be69b0`, `0x141be73b0`: copies of the
definitions).

The read is inlined everywhere, always the same shape (the bounds checks against `+0x30`/`+0x34` around it):

```
mov  rdx, [map + 0x830]
...  (x, y in range?)  imul eax, ecx ; add eax, r8d ; movsxd rcx, eax
mov  rax, [rdx + 0x18]
movzx r32, word [rax + rcx*2]        ; 86 of 89; 8 of them with -2 / +2 (the pixel left / right)
```

The other 3 walk a row with a byte offset (`movzx eax, word [r10 + rax]`, `add r10, 2`): the bitmap
loader `0x140ab2a20` and the two 6 x 6 averaging loops `0x1416b5800`, `0x1416b5cc0`.

What uses them (from strings and callers): the bitmap loader (spans, boxes, "has no pixels"), the
coast/land half map (`0x140ab7860`), the X-crossing check (`0x140ab10a0`), the adjacency builder and
rivers (`0x1414a8040`, `0x141bba720`), the map-error checks ("One-pixel province", `0x141bb61b0`), the
strategic-region box search of V4.2 (`0x141644950`, `0x1416459e0`), picking under the mouse
(`0x140ba9050`, `0x140bab5b0`, `0x140ba9360`), province updates and map modes (`0x140bb03c0`,
`0x1412e30f0`, `0x1412ea670`, `0x141638070`, `0x14163a600`), cities and city lights (`0x140baa4a0` /
`0x1416f6280`), map look (`0x140e3b980`), strategic areas (`0x140e94e40`), building and unit positions
(`0x141714900` ... `0x14171c000`, `0x141716d60` "map building location is not over the land",
`0x141719a20` ports), entity province from position (`0x1417167a0`), and the province debug tooltip
(`0x1416ebbb0`).

After the load: the value is used as a 32-bit index (`map+0x268[id]`, most with `id == 0 ||
id >= map+0x274` -> province 0) at all sites but one: `0x141bbbca6` tests `dx, dx`. `0x141bb61b0` keeps
pixel-component labels in 16 bits (a counter, not a province id).

### V6.4: other 16-bit values found so far

- `map+0x188`: a per-pixel `uint16` map read by the adjacency builder `0x1414a8040`: river segment ids
  (indexed with rivers.bmp), not provinces.
- The game side keeps province ids as `int` (count at `gamestate+0x2bc`, lookups through int
  arguments); nothing seen stores them in 16 bits. Saves are text. Not checked: network messages and
  path finding tables (the test maps will show them).

### V6.5: options, counted

- **A (32-bit index map)**: replace the builder (`0x1415e4180`) with the loader's own (4 bytes a pixel,
  the id = the row position, unknown colours as the game does), and rewrite the 89 reads in place:
  `movzx r32, word [b + i*2 + d]` -> `mov r32, dword [b + i*4 + 2d]` + `nop` (one byte shorter), the 3
  row walks' loads (V6.6: their doubled offset and step stay) and `0x141bbbca6`'s `test dx, dx`.
- **B (a high plane)**: the same 89 sites need the full id (every one indexes provinces with it),
  so each needs a detour with its own registers instead of a byte rewrite, plus the builder.
  Nothing is saved: the readers share no helper.

### V6.6: checked before the patch (the four points)

The full analysis changes the count: **92 reads in 47 functions**, not 89 in 50. `IndexMapAccess` finds 89
(one more than the quick project: `0x14163818a` in `0x141638070`); 3 more go through a pointer to
`&obj->data` that the function keeps on the stack (`add rax, 0x18`, the only two FIELD lines that are not a
plain load): `0x140ab2bda` (the bitmap loader's row walk) and `0x141bb6e42`, `0x141bb6fb5` (the border
builder). Function counts differ from V6.3 because the quick project splits some functions at `.pdata`
chunks.

1. **Where the `* 2` comes from.** 89 of the 92 take it from their own SIB byte (`[b + i*2 (+-2)]`), with the
   index made just before by `movsxd`/`cdqe` of `y * w + x` (one by `lea eax, [rsi + rdx]`, a sum, then
   `cdqe`, at `0x1416ebe6f`); none is doubled earlier. Rewriting the load in place (`mov r32, dword
   [b + i*4 (+-4)]`) is enough there. The 3 row walks double the offset before the loop and step it by 2:

   | Load | Doubled by | Step |
   |---|---|---|
   | `0x140ab2bda` `movzx esi, word [r12 + rax]` | `0x140ab2bc4` `lea r12, [rax + rax]` | `0x140ab2da6` `add r12, 2` |
   | `0x1416b591d` `movzx eax, word [r10 + rax]` | `0x1416b590d` `add r10, r10` | `0x1416b597c` `add r10, 2` |
   | `0x1416b5dbd` `movzx eax, word [r11 + rax]` | `0x1416b5dad` `add r11, r11` | `0x1416b5e1b` `add r11, 2` |

   `rax` is the data pointer there, the other register 2 x (pixel index). The doubling and the step stay;
   only the load changes, to `mov r32, dword [rax + reg*2]` (offset x 2 = pixel x 4). So no instruction
   before a load needs a patch. What the loads feed: at every site but one the value goes on as a 32-bit
   index; `0x141bbbca6` tests `dx, dx` right after (patched to `test edx, edx`). Checked by script: the
   eight instructions after each load until its register is written again use no 16-bit form of it.
2. **Nothing handles the index map as a block.** Per function, fetches of `obj->data` = reads (89 = 89),
   and the widened scan (accesses of every size, plus the object or the data pointer passed to a call or
   stored) reports only 2-byte reads (no wider or narrower access: no SIMD, no byte copies) and never the data pointer passed on or stored; the object is passed only by the map's teardown (`0x140aae840`: destructor, delete), the map loader (`0x140ab2460` -> `0x1415e36e0`) and the map editor below (one more hit, `0x142444ec0`, is another type's `+0x830`: a string destructor). Code that gets the object itself: its constructor (`0x1415e2750`), destructor
   (`0x1415e28a0`, frees), `0x1415e36e0` (sets the size to 0 before the build), the builder, and the map
   editor (`0x141be73b0` passes it to `0x140adc630`, `0x141be67f0`, `0x1415e5600` -> `0x1415e2a10`,
   `0x1415e5730`), which use only the definitions and the file paths. The `size * 2` copy in
   `0x141bb61b0` looks like it (data `+0x18`, capacity `+0x20`, size `+0x24`, allocator `+0x28`) but is a
   0x30-byte grid cell's own list. No `memcpy`/`memset` of `2 * w * h` outside the builder.
3. **All or nothing.** The plugin carries the 92 sites (`src/province_limit_sites.inc`, one SIG each in
   `signatures.h`, made by `tools/province_limit_sites.py`); every one must match exactly once and have
   the analysed shape, and the builder and the definition append must be found, or nothing is patched and
   the log names what was missing. `tools/check_code_shapes.py` applies the same rules to an exe copy.
4. **Memory.** The index map takes 4 bytes a pixel instead of 2: 5 copies (5632 x 14336, 80.7 M pixels)
   161 -> 323 MB, 6 copies (5632 x 16384) 185 -> 369 MB, vanilla's 5632 x 2048 would be 23 -> 46 MB. The
   colour table is 64 MB instead of 32 MB, only while the builder runs (allocated and freed by it).

### V6.7: the first test (5 copies), and the borders

`province_limit` on, 5 copies (`make_planets_map.py` now writes 68,409 rows; V1's 68,449 came from an older
generator): all 92 sites and the builder found, `index map 5632 x 14336 built with 32-bit ids: 68410
definitions (2874 above 65,535), 0 unknown colour(s)`, game.log `Loaded 68410 provinces.` (no extra
"unknown" province, no "no continent" error), history executed. Then an access violation at
`0x141bb658f`, while loading LOAD_GFX_PDXMAP_BORDERS.

`0x141bb61b0` (called from `0x14130fdc0`, the map's graphics load) builds the **border meshes**, and it has
its own 16-bit limits, independent of the index map:

- **Component labels**: it flood-fills every connected area of one province and labels it with a 16-bit
  counter (`inc r15w`) in a 16-bit per-pixel buffer, where 0 means "not visited". The planets map has more
  than 65,535 areas, the counter wraps to 0, the fill takes labelled pixels for new ones and runs off its
  coordinate stack (the crash). Later passes compare labels as words and size a per-label byte array
  from `(uint16)(last label + 1)`.
- **Border records** (`renderer + 0x49b8`, 0x14 bytes each, one per pair of provinces along a border
  chain): `+0` / `+2` the two provinces **as int16** (truncated from the int keys of the edge tree at
  `+0x1c` / `+0x20`), `+4` / `+6` vertex counts in 16 bits; the record's index is kept as a word at `+0xe`
  of the chain, and the grid cells (`renderer + 0x49e8`, 256 x 256 pixels, 0x30 bytes each) list the
  records they hold as `uint16`. More than 65,536 records wrap.
- The border renderer reads them that way: `0x141312930` (`ushort` record index from the cells; compares
  `+0` / `+2` with lists of 16-bit province ids), `0x14130bf10`, `0x1413123e0`.
- Vertex buffers hold up to 0x10000 vertices each (the caller passes the limit); that one is handled
  already (a new buffer starts), not a province limit.

So option A as counted in V6.5 covers the index map but not the borders: a map above 65,535 provinces now
gets past "Failed to load the map" and stops at the border builder. Ways on, not started:

- **Widen the border data**: 32-bit labels in `0x141bb61b0` (label buffer, counter, compares, the count
  array), 32-bit record indices in the cell lists and at `+0xe`, the province fields of the records, and
  the renderer functions above. Same method as the index map (per-site signatures, all or nothing), but
  the records are a fixed 0x14-byte layout with no room for two 32-bit ids, so the record (or a side
  table of full ids, indexed like the records) has to change too; about 110 word-sized operations in
  `0x141bb61b0` alone to classify.
- **Replace the border builder** with the loader's own (it is one function with clear inputs: the index
  map, the province array, the cell size), producing the same structures; the renderer's 16-bit fields
  still need the same treatment.

## V7: the remaining 16-bit limits, surveyed (2026-12-05; 1.20.1 `b6eac19f...`, addresses for orientation only)

Owner (2026-12-05): before the border work, list every remaining 16-bit limit a map above 65,535 provinces
(or with more than 65,535 border records, areas or other per-province items) can hit, per subsystem: what
overflows, crash or only wrong, how many sites.

### V7.1: how

- **By subsystem, from its strings.** Each function's string references (`tools/function_strings.py`: every
  `lea`/`mov` of an .rdata/.data string in the listing, 120,647 of them) locate a subsystem's code (asserts, log lines,
  defines, file names); its functions were then read in the decompiled C and every 16-bit operation
  (`word ptr`, `movzx/movsx r32, r16`, 16-bit `inc`/`cmp`/`test`) checked in the listing.
- **Across the exe, from the province id.** All 1,741 loads of `dword [x + 0xa4]` (CProvince's id),
  followed 40 instructions: the only 16-bit use is the land pathfinder (`0x140e9ddd2`). All 92 patched
  index map loads followed 80 instructions: only `0x141bbbca6` (handled). This misses ids that reach
  16 bits by other ways (a loop counter, a neighbour list, a parameter), which is why the subsystem pass
  is the main one.
- **Tried and dropped:** a Ghidra data-flow scan (province lookups -> parameters -> 16-bit cuts, joined
  across calls). It recognised too few lookups (the game gets provinces through many containers) to be
  worth keeping.
- **Counts of areas, records and junctions:** V7.2.

Static analysis, not proof: a finding marked "crash" is the likely outcome, and "clean" means no 16-bit
province value was found in the code read, not that none exists. The test maps decide.

### V7.2: the borders, counted

**How many.** Areas are 4-connected regions of one province (what the border builder's flood fill labels);
border records are the builder's chains (one per stretch of border between two provinces); junctions are the
lattice points where three or four areas meet (the builder numbers them too, see below). Records and areas
in game: a diagnostic hook after `0x141bb61b0` logging the record count (not committed). Offline:
`tools/border_counts.cpp`, a counter over provinces.bmp (4-connected areas; pixel edges between two colours joined into chains at
shared corners; corners with 3+ border edges), which is 1 to 2.5 % below the game's record count (the game
splits a few chains more; vanilla 40,608 vs 40,959, 27k 86,054 vs 88,161).

| Map | Provinces | Size | Areas | Records | Junctions |
|---|---|---|---|---|---|
| Vanilla | 13,413 | 5632 x 2048 | 14,366 | **40,959** (game) | 26,704 |
| 27k preview (V3: 6 lite copies, space 1792, no Death Star; the generator of `b41eece`) | 27,195 | 5632 x 15,616 | 33,777 | **88,161** (game) | 55,014 |
| 5 copies (`--tags PLA,PLB,PLC,PLD,PLE`) | 68,409 | 5632 x 14,336 | 73,174 | ~208,000 (206,766 offline) | 135,898 |
| 6 copies (`--tags PLA,...,PLF`) | 81,836 | 5632 x 16,640 | 87,554 | ~250,000 (247,624 offline) | 162,837 |

(The current generator's `--lite all` makes 15,765 provinces, not 27,195: since `a3b2a1e` lite copies also
group sea provinces. Its counts: 22,299 areas, 51,437 chains, 44,497 pairs.)

So the record count passes 65,536 already at 27k provinces, and the 27k preview **started** that way
(main menu and the country selection, 2026-12-05): record numbers wrapping does not crash at load.
It shows: Earth A (records below 65,536) has its land and sea province borders; Earth F (the last copy,
records 73k to 88k) has no sea province borders and its land borders drawn in another style. Areas and
junctions pass 65,535 only on the 5-copy map (the crash of V6.7 is the area labels).

**The 16-bit values in the border code** (1.20.1; instruction counts from the listing):

| Value | Where | 16-bit uses | Above 65,535 |
|---|---|---|---|
| Area label (one per pixel, 0 = not visited) | builder `0x141bb61b0`: the label buffer (a `uint16` vector, `0x140ab76b0` + memset of n*2), the flood fill, the neighbour passes, the per-label byte array sized `(uint16)(last + 1)` | about 30 | **crash**: the counter wraps to 0, the fill takes labelled pixels as new ones and overruns its coordinate stack (V6.7) |
| Junction number (in fact chain slots, V8.1; 4 `uint16` slots per lattice point, 0 = empty) | builder, the junction pass (`[rsp+0x7c]`, `0x141bb76a0`..`0x141bb7acd`) | about 12 | number 65,536 is 0 = an empty slot: junctions merge or vanish (wrong chains; a crash not excluded) |
| Record number | builder: chain `+0xe` (`0x141bb8163`/`8168`), grid cell lists (`uint16`, `0x141bb82fa`..`83af` with their growth); renderer: cell list read `0x141312e79`, the per-type draw lists (8-byte entries: `uint16` record, type byte, pass mask byte, float width; written `0x141313a5e`, read `0x14130cb63`) | about 12 | only looks wrong (the 27k preview): cells and draw lists name record n - 65,536 |
| Record province ids (`+0` / `+2`) | written in the builder (`0x141bb8134` / `8138`, from the int keys of the edge tree); read: `0x141312930` 8 (2 of them `cmp word`), `0x1413123e0` 4, `0x141312640` 3, `0x141a70230` 2 (province -> its records) = **17 reads in 4 functions**, plus `0x141312930`'s per-group `uint16` province lists (built from 16-bit copies of province ids, compared with `+0` / `+2`; about 8 instructions) | 2 + 17 + ~8 | looks wrong: id n becomes n - 65,536 (colours, country and special borders of the wrong province); a province 65,536 (id 0) is skipped (`rec+0 != 0 && rec+2 != 0`), its borders are missing |
| Vertex counts (`+4` / `+6`, x2) and buffer number (`+0x10`) | builder, `0x14130bf10`, `0x14130c900` | - | per chain and per buffer, not per map: fine |

Record layout (0x14 bytes): `+0` / `+2` provinces (`uint16`), `+4` vertices x 2, `+6` vertices x 2 - 2,
`+8` first vertex (int), `+0xc` int, always 0 and read by no one, `+0x10` vertex buffer (`uint16`), `+0x12`
border type (byte), `+0x13` byte.

**Full province ids: side table or bigger record.** A side table (two ints per record, indexed by record
number) needs a detour at each of the 17 reads and the 2 compares (their base is the record array; a
second base does not fit in place). A bigger record is cheaper than its name: the 4 unused bytes at
`+0xc` make room inside the 0x14 bytes, so the stride (every `* 0x14`, `lea r, [r + r*4]`) stays. The ids
become ints at `+0` and `+4`, the vertex counts move from `+4` / `+6` to `+0xc` / `+0xe`:
- the 17 reads: `movzx r32, word [..]` -> `mov r32, dword [..]` (+ `nop`), `+2` -> `+4`; the 2 compares
  `cmp word [..], r16` -> `cmp dword [..], r32`;
- the 3 reads of the vertex counts (`0x14130c240` `+6`, `0x14130cc60` `+6`, `0x14130cc65` `+4`): displacement only;
- the builder's record write (the composite on the stack: `0x141bb8134`..`815f`, then two qword stores);
- `0x141312930`'s 16-bit province lists: element size 2 -> 4.
All in-place rewrites, the same kind as the 92 index map sites. Chosen: the bigger record.

### V7.3: the limits, by subsystem

Sites = instructions that would change (from the listing; for structures, every access of the 16-bit
field, so a re-layout costs about that many). "Wrong" = the game goes on with the wrong province, distance
or line; "crash" = an out-of-range access, a sentinel collision or an endless loop is likely.

| Subsystem | Where (1.20.1) | What is 16-bit | Above the limit | Sites |
|---|---|---|---|---|
| **Borders** | builder `0x141bb61b0`, renderer `0x141312930` and 5 more (V7.2) | area labels, junction numbers, record numbers, the records' province ids | labels: **crash** (the 5-copy map, V6.7); junctions: wrong, crash not excluded; records and ids: wrong (the 27k preview) | ~80 |
| **Unit pathfinding** (armies and fleets) | A* `0x140e9d990`, path rebuilt in `0x140e9b530` | per-province node `+0` own id (0 = unvisited), `+2` parent id; the open set (`0x140e9ad40`, its id parameter a `ushort`) gets the neighbour's id as a word (`0x140e9e621`); the path rebuilt from the 16-bit parents (`0x140e9b599`, `b62c`, `b6c9`). The same A* moves armies and fleets | the search expands province n - 65,536 (another copy): **no path to any province above 65,535** (the goal never matches, the search floods the land mass), paths through such provinces jump between unconnected provinces; a province 65,536 stores own id 0 and stays "unvisited"; a parent cycle (endless loop) is possible in principle | 11 |
| **Pathfind cache** (on by default) | province cost `0x140e9c9f0`, edge flags `0x140e9d520` | keys `(province << 16) + country` (`0x140e9ca40`) and `(neighbour << 16) + from province` (`0x140e9d597`) in 32-bit hash keys | provinces n and n + 65,536 share a cost, edges collide: costs and passability of another edge (units refused valid moves or let across blocked ones). Two 17-bit ids do not fit one 32-bit key: a wider key, a slot-based key (from << 8 \| neighbour slot; neighbours are < 256), or the cache off | 3 |
| **Supply: rail and river connections** | per supply node: `0x141aa45e0` -> `0x141aa2eb0` (heap `0x141aa2460`/`26e0`, hash `0x141aa1db0`/`22e0`) | heap node `+0x10` province, `+0x12` parent, `+0x16` steps; path table 4 bytes per province {rail parent, river parent} (walk ends at parent 0); the connection map keyed by a 16-bit province; neighbours pushed as `(short)id`; provinces fetched by the 16-bit id | province n is n - 65,536: the wrong copy's railways and rivers, connections of provinces above 65,535 missing or misrouted; province 65,536 (id 0) is no province: **crash likely** (`0x141aa3a77` reads `+0x188` of the result without a check) | ~92 |
| **Supply: flow** | Dijkstra `0x14129fe60` and its twin `0x1412a11e0` (heap compares `0x1412ab5b0`, `0x1412ab640`) | heap entry `+0x18` province, `+0x1a` came-from; the naval base hop packed `CONCAT22(.., (short)id)`; result map keyed by the 16-bit id | supply credited to the wrong provinces (scratch arrays are indexed by the cut id, so no out-of-range access) | ~162 |
| **Supply: flow records** (0x90 bytes) | built in `0x1412a2570`; read by `0x1412b62d0` (calls the pathfinder `0x140d1e510` with them), `0x141aa2780` (railway path drawing), `0x1416d9700` (supply map mode tooltip), `0x1416fb7e0` (supply arrows), `0x1417206d0`; copied by `0x1412a9fb0`, `0x1412aa090`, `0x141aa23c0` | `+0x80` from node, `+0x82` to node, `+0x84` river (`+0x80 == 0` = no connection) | node searches miss ("Could not find FromNode/ToNode" asserts, flow dropped), arrows and tooltips on the wrong provinces; id 0: **crash likely** (`+0x188` of no province) | ~55 |
| **Supply: railway gun AI** | BFS `0x1415607d0` (from `0x141563560`) | queue entry `CONCAT12(depth, (short)id)`, the start parameter, visited bits by `id & 0xffff` | wrong provinces scored; id 0: assert "Province 0 in railway gun distribution", **crash likely** | 5 |
| **Supply: distributed supply** | `0x1412ad980` | a supply node's province (int at node `+4`) cut to 16 bits into an entry `+0xc` | unclear (no reader of `+0xc` found); likely only wrong | 9 |
| **AI province BFS** | `0x141398580` (from `0x1413a1b30`): a 128-entry ring buffer | entries {uint16 province, int16 depth}; read back with `movzx` and passed to the province getter (`0x141398ba2`) | the wrong province (n - 65,536), no crash (the getter takes it; the "_ProvinceId == ProvinceId" check is debug only) | 5 |
| **Naval distances** (`naval_dist.cache`) | built by `0x140ab0770` (nodes numbered in `0x140ab63a0`); read by `0x140ef1040` (GetNavalDistance), `0x140f1fe80`, `0x14129fe60`, `0x1412a11e0`, `0x140dd3090` | map `+0x2c0`: per province its naval node as **int16** (-1 = none, readers `movsx` + `js`); the matrix `+0x2a8` uint16 distances (cost / 100,000, 0xffff = unreachable); its size `N * (N - 1)` in int32 (`0x140ab07bc`) | not a province limit but a node limit: above **32,767 nodes** distances read "unreachable" (wrong naval and invasion distances); above **46,341** nodes the size overflows: **crash**. The cache is the matrix on disk, N(N+1) bytes: the 27k preview has **23,138 nodes, 535 MB** (`naval_dist.cache` of 2026-12-05). Long routes on a big sea could also pass 0xffff (unchecked) | 18 (+2 size, ~6 distance) |
| Rivers | rivers.bmp loader `0x140ab6cc0` (map `+0x188`: uint16 per river pixel, 8-connected river components), `0x1414a8040` (crossings) | river component ids | only above 65,534 river components (vanilla 319, 5 copies 1,595): the fill would loop. Not reached | 12 |
| Land masses | `0x140ab1680` ("Calculated N land masses"), map province `+0xd0` | land mass number, 0 = unvisited | only above 32,767 land masses (signed compares in the pathfinder `0x140e9e7f0`). Not reached | 17 |
| Naval island groups | `0x1412b82a0` (supply, `IslandIdsForRegions`, this `+0x230`/`+0x248`/`+0x260`) | island ids per province | bounded by strategic regions (1,520 on 5 copies); only above 32,767 regions | 50 |

**Checked clean** (province ids are ints there, or the 16-bit values do not grow with the map):
- Adjacency: map province neighbours (`+0x70`, 0x30-byte entries, int id at `+8`), game-side neighbour
  lists (`0x140a24640`, `0x140ef4700`, `0x140e93900`, counts asserted < 255 per province),
  CalculateAdjacencies `0x140ab8510`, adjacencies.csv and adjacency rules `0x140ab53b0` (int triples),
  straits `0x1402921a0`, continents (a byte), the neighbour graph `0x140ab5d90` (int ids, int16 degree).
- Rivers drawing: `GetProvinceRiverPoints` `0x14130eef0` (int id), the river meshes `0x141bba720`,
  `0x1413095c0` (16-bit grid and vertex indices only).
- Fronts: front building and loading (`0x140f70790`, `0x140f7e850`, `0x140f7f3d0`, `0x140f7fc50`,
  `0x140f6d4e0`, `0x140f7ab50`), the AI fronts (`0x1410c8ef0`..`0x141136350`, `0x14154a850`), front drawing
  (`0x1412e2dd0`, `0x1412e30f0`, `0x1412ea670`, `0x1412ecbd0`: int16 pixel coordinates, so a map up to
  32,767 pixels a side). `0x140f77ff0`'s int16 arrays hold distances, not ids.
- Minimap (GUI and camera only), map modes (the dispatcher `0x140ab9e60`, the map mode classes, the
  gradient borders `0x141636fa0`..`0x14163c610`: per-province entries by int id, edge records with int
  province ids and 16-bit pixel coordinates), province picking (`0x140ba9050` and its 13 callers keep an
  int), selection (`0x140248b30`), `renderer + 0x5ca8` (per record, border renderer only),
  buildings.txt (`0x141716d60`).
- Network commands and saves (read side): province ids read through the int token reader
  (`0x142546710`, e.g. CCreateOperationCommand `0x141ac2500`; the save loader `0x1401fbab0`). Saves are
  text, and the binary format has no 16-bit values. Not traced: the write side of the commands.

**Not settled:** which provinces become naval nodes (a flag byte of the map province decides; the 27k
preview's 23,138 nodes are more than its 19,712 sea provinces), so N on the 5- and 6-copy maps comes from
their `naval_dist.cache`; the uint16 indices into the per-country supply arrays at `+0x108` (supply,
raids `0x1416c33c0`.., AI fronts `0x141b0f420`..: bounded per country as far as read); the distributed
supply entry's reader.

**The whole cost**, above 65,535 provinces: the borders (~80 sites, under way: V8), the land pathfinder
(11 sites, plus the pathfind cache's 3), supply (~320 sites in four structures, two with a likely crash), the AI BFS (5). Naval
distances are a separate, node-count limit (32,767 / 46,341 nodes) that the 6-copy map may approach. Supply
is the largest part: four record layouts, each with its own users, so a per-structure widening, as for the
borders.

## V8: the borders in 32 bits; the 5-copy map reaches the main menu (2026-12-05; 1.20.1 `b6eac19f...`, addresses for orientation only)

Owner (2026-12-05): the border work in this order: 32-bit area labels and record numbers first (these
crash), then the records' province ids (a side table or a bigger record, whichever touches fewer sites);
all under the one `province_limit` flag, all or nothing; test the 5-copy map after each step, and once
it starts a game, 6 copies.

The changes are in-place rewrites listed in `tools/province_limit_borders.txt` (address, new bytes, what
the old instruction was); `tools/code_sites.py` grows a unique signature over each and writes the SIG
lines (`signatures.h`) and the table (`src/province_limit_borders.inc`); `tools/check_code_shapes.py`
checks the table against an exe copy. The loader finds all 94 border changes, the 92 index map reads and
the scratch buffer size before it writes anything, and writes none of them if one is missing.

### V8.1: step 1: area labels, chain slots, record numbers (56 changes)

**Correction to V7.2:** the "junction numbers" are the lattice's **chain slots**: 4 `uint16` slots per
lattice point (`rbp-0x78`, `count * 4` elements), each holding the number of a chain that passes it
(0 = empty), with a counter shadow at `[rsp+0x7c]`. They grow with the chains (about the record count),
not with the junctions.

| Part | Changes | What |
|---|---|---|
| Label buffer (`rbp+0x148`, data at `rbp-0x38`) | 3 | reserve `2n` `uint16` (= `n` ints; `r8d`, the reserve's growth flag, is no longer set: with or without growth at least `2n`), clear `4n` bytes |
| Flood fill | 12 | the counter `r15w` -> `r15d`, every label read, compare and write `word [x*2]` -> `dword [x*4]` |
| Neighbour pass | 5 | the same |
| Per-label byte array | 2 | sized `last + 1` from the 32-bit counter |
| Chain walk | 8 | a pixel's label kept at `[rsp+0x3a]` as a dword (`0x3c`..`0x3f` unused there), its compares |
| Chain slots | 16 | element size 2 -> 4 (`0x141bb6d47`), the counter shadow written as a dword (the slot also holds dwords elsewhere), the two slot scans (`0x141bb76a0`.., `0x141bb7aa3`..) |
| Record numbers | 8 | the record count at `+0xc` read whole (`0x141bb8163`), the grid cells' record lists 4 bytes an element (compare, growth, both writes), the renderer's cell read (`0x141312e79`) |
| Draw lists | 2 jumps | below |

The cells' record lists are moved by pointer when the cell array grows (`0x141bb8ae0` -> `0x141bb60c0` ->
`0x140f9acf0` swaps the buffers when the allocators match, and they do), never copied element-wise. The
visible list (`0x1433f2118`, `{u32 record, u8 mask}`) and the per-record byte array (`0x1433f2138`) are
already int-indexed and sized by the record count (`renderer + 0x49c4`).

**The draw lists** (12 per border type at `renderer + 0x4a00`, 8-byte entries: `uint16` record, type byte
(read: the colour), pass mask byte, float width) have no room for a wider record in place. The pass masks
are 1, 2 or 4 (the only callers, `0x141311140`, pass 1 or 2 as `param_7`, tested with `test byte [e+3],
cl`), so bits 3-7 of the mask byte are free and take the record's bits 16-20. Two jumps to loader code
placed within reach of the game's .text (`VirtualAlloc` in a free region within 2 GB, then `PAGE_EXECUTE_READ`):
- writer (`0x141313a74`, 10 bytes: `mov [rsp+0x53], cl; movss [rsp+0x54], xmm0`): `mov eax, [rsp+0x64]`
  (the whole record, from the visible list), `shr eax, 16; shl eax, 3; or cl, al`, then the two
  replaced instructions;
- reader (`0x14130cb63`, `movzx r15d, word [rax+rbx*8]`): `movzx r15d, byte [e+3]; shr r15d, 3;
  shl r15d, 16; mov r15w, word [e]`.
So **2,097,151 border records** at most (the 6-copy map has about 250,000).

**Tested (the 5-copy map, 68,410 provinces, 73,174 areas, ~208,000 records):** the builder finished
(V6.7's crash gone); the load went on to the buildings (V8.2), and after that fix to the border types
(V8.3).

### V8.2: the scratch buffer

The game gives each thread a 4 MiB scratch buffer (`0x14256cdc0`, lazily; the size from
`0x14256cf30(0x400000)` in the game's start `0x140128470`, `mov ecx, 0x400000` at `0x1401284ae`); release
builds do not check its end (`0x140690e70`: the check is debug only). The buildings loader
(`0x141716d60`, map/buildings.txt) takes two arrays from it: (states + provinces) x building types bytes,
59 building types on vanilla. On the 5-copy map the province array alone is 68,410 x 59 = 4,036,190
bytes: a write past the buffer (`0x14260b839` in the memset, from `0x140690f1f`). Not a 16-bit limit,
but a per-province size that `province_limit` has to cover: the loader raises the immediate to 4 MiB per
32,768 provinces (12 MiB for 65,537 to 98,304 provinces), from DllMain, before the game's start runs.
A mod with many more building types needs more; nothing checks this.

### V8.3: step 2: the records' province ids (38 changes)

**What it stopped at:** with the records numbered right, a record naming a province above 65,535 named
province n - 65,536 instead, and the border type of two provinces that are not neighbours crashed
(`0x14130ea50`: the neighbour entry of A for B, `0x1414a98e0`, is null; from `0x141312640` <- `0x141312930`).

**Chosen: the bigger record** (V7.2), in place: the record stays 0x14 bytes, the provinces become ints at
`+0` / `+4`, the vertex counts x2 move from `+4` / `+6` to `+0xc` / `+0xe` (the int at `+0xc` was always
0 and read by no one). The changes:
- the builder's record (built at `rbp+0x38` from the edge tree's int province ids, which the loop reloads
  from int slots): the provinces as dwords, the counts at `+0xc` / `+0xe`, and the zeroing of `+0xc`
  (`0x141bb814c`) made a `nop` (5);
- the vertex counts' three readers (`0x14130c240`, `0x14130cc60`, `0x14130cc65`): displacement only (3);
- `0x141312930`: the province-0 tests (`cmp word [r], r12w`, r12 = 0) as dwords, the province pointer and
  colour-key reads (8); its per-group province lists (10, below);
- `0x1413123e0` (4 reads and a `movzx edx, ax`), `0x141312640` (3 reads), both a record's border type;
- `0x141a70230` (each province's records): 2 reads and their `test ax, ax` (4).

**The group lists** in `0x141312930`: for each entry of `gamestate + 0xa10` (0x20 bytes, count at
`+0xa1c`; only this function reads them, through `0x1401f1640`) a hash set of provinces (Robin Hood,
8-byte slots `{distance byte, int key at +4}`); the renderer copies the keys' low words into `uint16`
vectors and gives a record whose province is in group g the border type 10 + g. Now the whole key, 4
bytes an element (read, growth, the two writes, both scans).

### V8.4: the test (5 copies, `--tags PLA,PLB,PLC,PLD,PLE`)

- `loader.log`: 93 index map changes, 94 border changes, the scratch buffer 12 MiB.
- **Main menu, Single Player, New Game, the country selection, the game setup map**: all reached. The
  setup map of Earth E (the last copy; its land provinces 65,536 and up lie in rows 3,072 to 5,096 of the
  bitmap, the copy's space and seas above) shows its land and sea province borders; on the 27k preview
  the last copy had no sea province borders (V7.2).
- **Start**: the game crashes at `0x141aa3a77`, the supply connection search of V7.3 (a 16-bit province id
  looked up and its `+0x188` read without a check). Expected; the next step.
- `naval_dist.cache` of the 5-copy map: 818,274,630 bytes = N(N+1), **N = 28,605 naval nodes**, below the
  int16 node index's 32,767 (V7.3). Six copies would be about 34,300: past it, naval distances read as
  unreachable.
- Not tested yet: 6 copies (after a game starts), and everything in game (clicks, borders up close, map
  modes, movement, supply, save and load, names).

### V8.5: what remains before a game starts (V7.3)

Supply first (the crash above; ~320 sites in four structures: the connection search `0x141aa2eb0`, the
flow Dijkstra `0x14129fe60` / `0x1412a11e0`, the flow records `0x1412a2570`, the railway gun BFS and the
distributed supply), then the land pathfinder (11 + the cache's 3) and the AI province BFS (5); for 6
copies also the naval node index (int16 at map `+0x2c0`, 18 sites, and the matrix size).

## V9: the borders on every map; the scratch buffer sized from the buildings (2026-12-05; 1.20.1 `b6eac19f...`)

Owner (2026-12-05): the 27k preview (27,196 provinces, 88,161 border records, below the index map's limit)
drew its last copy without sea borders, because the border changes only came with the index map. Apply
the border patches whenever all their signatures match, on any map, if they are safe on small maps; keep
the 32-bit index map for maps above 65,535 provinces. Size the scratch buffer from what the buildings
loader needs, and warn when it gets close to the end.

### V9.1: the parts and when they apply

| Part | Applies | All or nothing over |
|---|---|---|
| Borders (V8, 94 changes) | every map | its 94 changes and the two jumps' code |
| Scratch buffer size | when the estimate (V9.2) is above the game's 4 MiB | the immediate (`kSigScratchBufferSize`, must still be 4 MiB) |
| Scratch watch | always (when found) | the hook (`kSigBuildingsScratchAlloc` -> the allocator, `kCodeScratchAlloc`) |
| Index map (V6, 92 reads + the builder) | above 65,535 provinces (rows or ids) | the index map, the borders and the scratch size together: nothing is written if any is missing |

**Safe on small maps:** the border changes only widen storage; on vanilla the label buffer takes 4 bytes
a pixel while the builder runs (46 MB instead of 23 MB on 5632 x 2048, freed after), the chain slots
and the cells' record lists twice as much; the records stay 0x14 bytes, their province ids now ints
(vanilla's fit either way), the draw entries keep their size (record bits 16-20 in the mask byte are 0
below 65,536 records). No other loader feature reads the border records.

The feature's flag (`hoi4_loader_plugin_province_limit`) is set when the borders apply (and, above 65,535
provinces, the index map with them); the log names the parts that did not.

### V9.2: the scratch buffer

The buildings loader (`0x141716d60`) takes two arrays at once from the thread's scratch buffer:
`[gamestate + 0x2d4]` (states) x slots, then `[gamestate + 0x2bc]` (provinces) x slots, slots =
`[building database (0x1433e36e8) + 0x4c] + 1` = **59** on vanilla. Vanilla's `common/buildings` has 56
`buildings` entries and 7 `spawn_points` (63); the slot count also indexes spawn points
(`[db + 0x4c] - 2 + n`), so it is below or at the entry count. The loader can't read the database before
the game starts (the buffer's size is set at the game's start, before any thread allocates one), so it
estimates:

- need = (provinces + states) x entries, provinces from definition.csv (rows or max id + 1), states =
  files in `history/states`, entries = the `buildings` and `spawn_points` blocks' entries of
  `common/buildings` (the folder as the game reads it, mods included);
- size = need + need / 4 + 1 MiB (the buffer's other users), rounded up to whole MiB, at least the game's
  4 MiB, at most 1 GiB (the game keeps it in an int).

Vanilla: (13,414 + 1,081) x 63 = 913,185 bytes: 4 MiB stays. 27k preview: 2.2 MB: 4 MiB stays. 5 copies:
(68,410 + 5,497) x 64 = 4.73 MB -> **7 MiB** (the test mod adds a building).

**The watch:** the allocator the loader calls (`0x140690e70`; the game has an identical copy at
`0x1401bd240`, so it is found through the loader's call) bumps `{base +0, used int +8}` and compares
with `[0x143697c94]` (the buffer's size) only in debug builds. A detour reads used + the aligned request
before the game's code runs: past 90% of the size `loader.log` gets a WARNING, past the size an ERROR
(each once). Its 7 other callers are covered too; the 441 inlined copies of the same bump are not.
Tested with a 50% threshold (a local build): the 5-copy map logged "a scratch allocation of 4,036,190
bytes takes the thread's scratch buffer to 4,360,576 of 7,340,032 bytes": 68,410 x 59, and 324,386 bytes
were already in use.

### V9.3: tests

- **Vanilla, no mods:** `loader.log`: 94 border changes, "13414 provinces ... fit the engine's 16-bit index
  map; it stays as it is", the scratch buffer stays 4 MiB. A 1936 game as Germany: country, state, sea and
  province borders as before (zoomed out and in); ran to March 1936; after a restart, Continue loaded the
  autosave (1 March 1936) with the same borders. No errors in `loader.log`.
- **27k preview** (`gen_b41`, 27,196 provinces): borders patched, index map left 16-bit; Earth F's sea
  shows its province borders (setup map, zoomed in); a game as Earth F starts.
- **5 copies:** index map, borders and a 7 MiB scratch buffer; the index map built as before (V8.4).
## V10: supply with 32-bit province ids (2026-12-05; 1.20.1 `b6eac19f...`)

Owner (2026-12-05): start on supply; after it the land pathfinder, the AI search, then the naval node
limit (32,767); 6 copies need all of these. Once 5 copies start a game, run the in-game checklist on them
before trying 6.

The changes widen the game's own structures in place (no code of the loader's), above 65,535 provinces
only, all or nothing together with the index map (V9.1): `tools/province_limit_supply.txt`, generated
with a widen list (V10.2) and `tools/code_sites.py` into `src/province_limit_supply.inc`.

### V10.1: step 1: the connection search and the connection records (185 changes)

**The connection search** `0x141aa2eb0` (per supply node, from `0x141aa45e0`): a Dijkstra over railways
and rivers. Its heap entry (0x20 bytes) is re-laid out; the fields were packed, the entry's last 6 bytes
unused:

| Field | Was | Now |
|---|---|---|
| cost, ? | qword +0, qword +8 | the same |
| province | uint16 +0x10 | int +0x10 |
| parent | uint16 +0x12 | int +0x14 |
| river | int16 +0x14 | int16 +0x1a |
| steps | uint16 +0x16 | uint16 +0x1c |
| level, flags | bytes +0x18, +0x19 | the same |

The popped entry is kept at `rsp+0x60`, a new one built at `rbp-0x80`; the heap's sift-up is inlined
three times in the search, sift-down and sift-up in `0x141aa2460` / `0x141aa26e0` (steps compared
first, then the province). The seed `0x141aa45e0` writes the node's province into a default entry from
`0x141aa1c70` (both of its paths: the default's river -1 / level 0xff moved with the fields). The path
table (from the scratch buffer) was 4 bytes a province {uint16 rail parent, uint16 river parent}, now 8
{int, int}: its size `lea edi,[rsi*8+7]` and clear `shl r8,3`, the parent writes and the path walk.

**The connection map** (slots of 0xa0 bytes, int key at +8, a 0x90-byte record at +0x10): the key was
read as a word from the popped entry (`0x141aa1db0`, `0x141aa22e0`); `0x141aa22e0` writes a new slot's
default record.

**The connection records** (0x90 bytes; in the connection map and in the flow paths' vectors):

| Field | Was | Now |
|---|---|---|
| from province (0 = no connection) | uint16 +0x80 | int +0x80 |
| to province | uint16 +0x82 | int +0x84 |
| river | int16 +0x84 | int16 +0x88 |
| level, flag bytes | +0x86, +0x87, +0x88, +0x89 | +0x8a, +0x8b, +0x8c, +0x8d |

+0x8e..+0x8f stay padding. Writers: the search (slot +0x90..), `0x1412a2570` (a flow path's records, built
at `rbp-0x79`). Copies: `0x141aa23c0`, `0x1412a9fb0`, `0x1412aa090` (field by field). Readers:
`0x141299a00` (no connection), `0x1412b0200`, `0x1412b62d0` (walks a pointer at record +0x82: to `[p+2]`,
from `[p-2]`, the flag `[p+9]`), `0x1417206d0`, `0x141aa2780` (railway path drawing), `0x1416d9700` (the
supply map mode's tooltip), `0x1416fb7e0` (supply arrows). The debug-only asserts (gated by byte
`0x143695aa1`, 0 in release) are widened too where they read a moved field.

**Test (5 copies, 68,410 provinces):** `loader.log`: "supply: 185 code changes"; a game as Earth E (the
copy above 65,535) **starts** (the crash at `0x141aa3a77` is gone) and runs to 20 January 1936. The
supply map mode shows Earth E's supply hubs red (not connected) around its capital: the flow Dijkstra
(V7.3) is still 16-bit. Next: the flow Dijkstra `0x14129fe60` / `0x1412a11e0` (heap +0x18 / +0x1a, the
16-byte entries in `0x1412b62d0`), the railway gun BFS `0x1415607d0`, the distributed supply `0x1412ad980`.

### V10.2: the widen list

`widen.py`-style derivation (the spec's new bytes from the listing): per instruction an op, `w2d` (a word
access made a dword one: `movzx r32,word [m]` -> `mov r32,[m]`, `movzx r32,r16` -> `mov r32,r32`, a
`66`-prefixed `mov`/`cmp` without the prefix) or `disp` (only the displacement or SIB scale changes),
with `disp=` / `scale=`; the result is padded with NOPs and never longer than the original. Writes of
immediates that span moved fields are given as raw bytes.

### V10.3: step 2: the flow search (92 changes, 4 of them jumps to placed code)

**The flow search** `0x14129fe60` and its near copy `0x1412a11e0` (both from `0x1412b06c0`): the Dijkstra that
sends supply from the capital's node along the connections. Its entry (0x20 bytes) is a cost and two
more qwords (+0, +8, +0x10), the province uint16 +0x18, the came-from province uint16 +0x1a, a level byte
+0x1c, flags +0x1d / +0x1e and a carried byte +0x1f: no room for two ints. The entries live in two places:

- the heap (a vector at `rbp-0x78`), sorted by the comparators `0x1412ab5b0` (the first copy; used by its
  heap functions `0x1412a5500` / `0x1412ae830`) and `0x1412ab640` (the second; `0x1412a5650` /
  `0x1412ae9f0`), the province the last tie-break;
- a table of one entry per province (from the scratch buffer, `rbp-0x80`), written only by copying a
  template built at `rsp+0x38`.

The heap entry keeps the province as an int at +0x18 (over the came-from); the table entry keeps the
came-from there instead (the table is indexed by the province, so it does not need it). The template's
+0x18 now holds the popped province, which is the came-from of everything pushed from it. Two pieces of
code of the loader's (placed near the game's code, a `jmp` to them over the old instructions and one
back, `kSupplyCaves`):

- the pop (`0x1412a03f0`, `0x1412a1770`, 22 bytes each): the popped province from the heap entry
  (`rsp+0x70`), the came-from from the table entry of that province (the start's own entry reads as
  0, as the game's had);
- the push (`0x1412a10a3`, `0x1412a2437`): the new heap entry gets the province from the neighbour list,
  then the original `jle` (its target fixed up in the placed copy).

The rest are `w2d` / `disp` changes of the province reads (the neighbour loops over the connection map's
slots, slot +0x10 = record, and the naval connections), and the comparators' tie-break as a dword.
Behaviour change: ties between table entries of equal cost now break by came-from instead of province
(the order among equal-cost paths only).

**Sites with no unique pattern.** The two copies are byte-identical in places, so some patterns match
twice whatever their length. `tools/code_sites.py` anchors such a site to the nearest unique site of the
same function: the row names that site and the distance, and the loader checks a `CODE` pattern at that
site + the distance (`kCodeSupplyFlow_*`, 30 of them; `Rewrite.anchor` / `delta`). Bytes inside a
change's span are never wildcarded (a cave's `jle` was, and pointed elsewhere).

**The connection map's new slot** `0x141aa1bf0` (from `0x141aa1db0`, step 1 had missed it): reads the key
from the popped entry as a word and writes the default record at the old offsets; both widened
(`supply_link_slot_*`).

**Test (5 copies):** `loader.log`: "supply: 277 code changes"; a game as Earth E starts, its supply hubs
are connected (the supply map mode: a railway level-1 connection Memel to Königsberg, 15.0 throughput;
Hannover's hub connected from the capital), and the game runs to February 1936.

Still 16-bit in supply (V7.3): the railway gun search `0x1415607d0`, the distributed supply
`0x1412ad980`, and the 16-byte entries of `0x1412b62d0`.

### V10.4: the game's stale fix-up of definition.csv

When `definition.csv` has errors, the game (`0x1415e36e0`, writer `0x1415e5730`) writes two files to the
**user folder**: `map/definition.csv.fixed.csv` (its corrected copy: every row with the ids as it
stored them, colours it did not know appended as "unknown" provinces) and `map/definition.csv.cache`
(`definitions="<hash of definition.csv>"`, `provinces="<hash of provinces.bmp>"`). On later runs, if
both exist (`PHYSFS_exists`) and the hash matches, it loads the fixed copy instead of definition.csv; on
a mismatch it deletes both and reads definition.csv.

A run **without** province_limit on a map above 65,535 provinces (the loader not installed, or its
patches not applied) stores 16-bit ids: rows 65,536 and up wrap to 0, 1, ..., and the colour table's
wrap leaves one colour unknown, appended as the last row (on the 5-copy map: 68,411 rows, the last
`2874;133;98;203;land;false;unknown;0`, 2,874 = 68,410 - 65,536). The next run, with province_limit
active, still loads that copy (definition.csv is unchanged): the extra province has no state and no
continent, and the map fails ("Failed to load the map", error.log `prov 68410 has no continent`). This
happened on 2026-12-05 after a run where the supply patches were not applied (V10.5).

**Fix: a hidden file** (`register_hidden_file`, vfs.cpp, a general building block). A feature registers
a path suffix and a check; for an existing file with that suffix the check gets its path and bytes once
(again after the game opens that path for writing), and if it says hide, the game does not see it: read
opens fail with `ERROR_FILE_NOT_FOUND`, `GetFileAttributesW` / `GetFileAttributesExW` report it missing
(PhysFS's exists and stat use `GetFileAttributesExW`, `0x14259dd60`), and directory listings
(`FindFirstFileW` / `FindFirstFileExW` / `FindNextFileW`) skip it (the game's checksum lists the user
folder and logged "Checksum could not open listed file, hashing name only" without that). Writes and
deletes pass through, so the file stays on disk. The six attribute and listing hooks are only placed
when some feature registered a hidden file.

province_limit registers `map/<definitions>.fixed.csv` only when its big-map patches are applied, and
hides a copy that has exactly one row more than the mod's definition.csv with an "unknown" last row
(the 16-bit wrap); any other copy stays visible. `loader.log`: `province_limit: ...definition.csv.fixed.csv
is the game's 16-bit fix-up of definition.csv from a run without province_limit (68411 rows = definition.csv's
68410 + 1, the last one 2874 "unknown"); hidden from the game, which loads definition.csv instead; the
file stays on disk`. The game then reads definition.csv, finds no errors and writes nothing; the stale
files stay as they are.

When a map above 65,535 provinces gets **no** patches (any site missing), `loader.log` now says so plainly
(`province_limit: NOT ACTIVE: this map has N provinces, but ...; nothing was patched`) and warns that the
game will write that stale copy (`province_limit: WARNING: ...`), with its path.

**Test:** the two stale files put back in the user folder's `map/`: the log shows the hiding, the map
loads (0 unknown colours), a game as Earth E starts, runs, saves and loads; both files are unchanged on
disk. Before the listing hooks, error.log had the checksum line above and the main menu showed checksum
`0521`; with them the line is gone and the menu shows `cdb7`. The "NOT ACTIVE" log is built but not seen
in game (it needs a game build whose code differs).

### V10.5: the 32-byte patch limit

A `Patch` (plugin_province_limit.cpp) held 16 bytes. The flow search's pop is a 22-byte span (the jump to
the placed code and NOPs over the instructions it replaces), so the supply table failed with
"supply_link_slot_...: bad bytes" / "no code for this jump", and the all-or-nothing rule left **every**
province_limit patch out: the run that wrote the stale fix-up of V10.4. `Patch.bytes` is now 32, a
jump's span must be 5 to 32 bytes, and `tools/check_code_shapes.py` flags any change longer than 32
bytes, so a table that does not fit is caught before a game run.

### V10.6: the in-game checklist on the 5-copy map (Earth E, ids above 65,535)

On the 5-copy map only the last 2,874 ids are above 65,535, all in Earth E (the debug tooltip, console
`debug`, shows them; e.g. Acre 66,932, Akhtubinsk 65,879, the Death Star 68,385 to 68,409).

| Check | Result |
|---|---|
| clicking | right: the state view (Acre), the province outlined, the debug tooltip's id, state and owner |
| names | right: provinces, states and victory points above 65,535 |
| borders | right (state and province borders around Acre and Kuopio) |
| map modes | right: states, supply, infrastructure, terrain |
| supply | hubs connected (V10.3); the tooltips' sources right |
| save / load | right: a save at 9 February 1936 (43.7 MB, the autosave too) loads; after it Acre's 66,931 has its name, state and owner, and the game runs on to March |
| moving / fighting | **crash**: hovering or ordering a move to a land province above 65,535 (Akhtubinsk 65,879) with an army selected crashes in the land A* `0x140e9d990` (`+0x689`, `mov r8,[rdx+0xb8]`), as V7.3 expected; the next work item. Fighting not tried (no war, and no land path there) |
| ships | right: the First Space Fleet (based at 67,245) sails into Space Zone 28 (21 provinces, 67,823 to 67,967) and patrols it; Earth E's convoy routes draw |

The Kuopio ids above 65,535 are lakes (impassable as in vanilla: "Unit cannot enter province"), so they
test nothing about paths.

### V10.7: redoing every site table on a new game build

The four tables (`src/province_limit_sites.inc`, `province_limit_borders.inc`, `province_limit_supply.inc`,
and their `SIG` / `CODE` lines in `src/signatures.h`) are found by pattern, so a new hoi4.exe that keeps
the code needs nothing; `loader.log` says which sites are missing when it does not (all or nothing).
To redo them:

1. Copy the new hoi4.exe out of the game folder (never work on the game's own file); import the copy
   into Ghidra with full analysis (V6.1).
2. Dump the listing (`tools/decompiler/DumpListing.java`) and the decompiled C (`DumpAllC.java`).
3. Index map reads: run `IndexMapAccess.java`; then `python tools/province_limit_sites.py <listing>
   <reads> <copy> <out> [extra sites]` (V6.6); check the extra sites (reads through a pointer on the
   stack) by hand.
4. Borders and supply: each spec (`tools/province_limit_borders.txt`, `tools/province_limit_supply.txt`)
   names functions and instructions by address. Find each function in the new build (its strings with
   `tools/function_strings.py`, its callers, the field offsets in the spec's comments), re-derive the
   instructions with the widen list (V10.2), and keep the placed code (`kBorderCaves`, `kSupplyCaves`)
   in step with what the new instructions hold (registers and stack offsets). Then `python
   tools/code_sites.py <listing> <copy> <spec> <out>` and read `review.txt`.
5. Paste the generated SIG / CODE lines and rows; update the expected counts (`kExpectedSites`,
   `kExpectedBorderSites`, `kExpectedSupplySites`) and `tests/run_smoke.sh`'s signature count.
6. `python tools/check_signatures.py <copy>` (every signature once) and `python tools/check_code_shapes.py
   <copy>` (every row's old bytes and shape, spans at most 32 bytes, the jumps).
7. In game: a map within 65,535 provinces (the borders only) and the 5-copy map (everything): the
   loader.log lines of V8 to V10, then the checklist of V10.6.

## V11: the land pathfinder with 32-bit province ids (2026-12-05; 1.20.1 `b6eac19f...`)

Owner (2026-12-05), the new order: the land pathfinder (the one known crash, V10.6, and it blocks the
moving and fighting checks), then the AI search, the rest of supply, the naval node limit, then 6 copies.

`tools/province_limit_paths.txt` -> `src/province_limit_paths.inc` (13 changes, 2 of them jumps to placed
code, `kPathCaves`), above 65,535 provinces only, all or nothing together with the index map and supply.

### V11.1: the A* `0x140e9d990`

**The node array** (0x18 bytes a province, cleared at the start): `+0` own id (uint16, 0 = unvisited),
`+2` parent (uint16), `+4..+7` unused, `+8` f, `+0x10` g. The own id becomes an int at `+0` and the parent
an int at `+4` (the unused bytes), so the array keeps its size. Changes: the start node's own id
(`0x140e9dde6`), the visited test (`e542`, `e548`), the neighbour's id (an int already at `rbp-0x68`,
`e621`), its own id and parent writes (`e626`, `e632`), and a debug assert (`df5e`).

**The open set** `0x140e9ad40` (entries {qword cost, dword id}): its id parameter was cut with `movzx
r15d,r8w` (`0x140e9ad5f`), now `mov r15d,r8d`. The start push `0x140cc9e80` passes a full int already.

**The path rebuild** `0x140e9b530` (walks the parents until 0): the goal's own id (`b599`), its parent
(`b62c`) and the next parent (`b6c9`) read as ints at `+0` / `+4`. Only the A* calls `ad40` and `b530`.

### V11.2: the A*'s two caches

Both are robin-hood maps with a uint32 key (the hash is mixed from the key). Console `pathfind_cache`
toggles them (on by default), `pathfind_stats` prints their counters.

- **Cost cache** `0x140e9c9f0` (find `0x140e9ae80`, slot 0x18): the key was `(province << 16) + country`,
  the country number from `0x140c0a4e0` (tag -> the `[world+0x340]` table). Now `province | country << 18`
  (placed code at `0x140e9ca35`): unique up to 262,143 provinces and 16,383 countries; outside that the
  cost is computed uncached (the function's own uncached path).
- **Move cache** `0x140e9d520` (find `0x140e9b0e0`, slot 0x14, the key cannot grow): the key was
  `(neighbour << 16) + from`. Now `from * 0x300 + neighbour slot`, the slot being the neighbour record's
  offset in the from province's neighbour list (0x30-byte records, `/ 0x10`, so < 0x300 for up to 256
  neighbours; the game asserts fewer than 255). Unique up to 4,194,303 provinces; outside that uncached.
  Callers: the A* (its cases 0, 2 and 3) and `0x140e9d7e0`, which passes its arguments on.

Below 65,536 provinces the patches are not applied, so the vanilla keys stay.

### V11.3: the test switch `HOI4_LOADER_TEST_MISSING_SIGNATURE`

A test-only environment variable: the signature of that name (a row name, e.g. `land_path_140e9dde6`, or
any `SIG` name) counts as not found. `loader.log`: `TEST: HOI4_LOADER_TEST_MISSING_SIGNATURE is set: ...`
once, then `TEST: signature '...' counts as not found`. With a province_limit row named, the big-map
patches are left out (all or nothing), so the "province_limit: NOT ACTIVE" log and its stale-file warning
(V10.4) can be seen in game. `tests/run_smoke.sh` checks it with an engine probe signature.

### V11.4: test (5 copies, Earth E)

On the autosave of 1 March 1936 (Earth E), console `debug` on:

| Check | Result |
|---|---|
| hover with an army selected | Berlin to Vorpommern (66,909): the path and its arrival time show; no crash (before: `0x140e9e019`) |
| move | 12 divisions from Berlin arrive in 66,909 (26 March) |
| paths from above 65,535 | 66,909 to Champagne (43 days); Earth D's divisions in Omsk's 66,198 to 66,207 (102 days, both above 65,535) |
| war and fight | console `setowner PLD 4819`, `no_wargoal`, Earth E declares war on Earth D (diplomacy); `tag PLD`, `tp` (teleport tool), Earth D's 3 divisions into 66,198; `tag PLE`, Earth E's 12 divisions attack 66,198: a battle there (2 to 17 April 1936), Earth E takes the province (9 May) |
| soak | console `observe`, top speed, 19 May 1936 to 9 June 1937 with the AI playing every country (Earth E and Earth D at war): no crash; error.log has only the mod's usual script and asset messages (nothing about provinces, paths or supply) |
| test switch | `HOI4_LOADER_TEST_MISSING_SIGNATURE=land_path_140e9dde6`: `loader.log` has both TEST lines, `province_limit: NOT ACTIVE: ... 1 of 13 land path changes ... not found; nothing was patched` and the WARNING with the fix-up's path; the game then loads the stale 16-bit fix-up of V10.4 (already on disk) and stops with "Failed to load the map". The next normal run hides it again and builds the map (0 unknown colours) |

Console notes (1.20.1, `debug` on): `tp` is a toggle (right-click teleports the selected units; its argument
is ignored); `goto_province <id>` deselects first (the camera centering takes the province as an int,
`0x140278370` -> `0x1402ba7f0`, so its odd jumps are not a 16-bit cut); `war`, `spawn` (developer only)
and inline `effect` scripts do not work; `pathfind_cache` toggles the caches of V11.2, `pathfind_stats`
prints their counts.

## V12: the AI search with 24-bit province ids (2026-12-05; 1.20.1 `b6eac19f...`)

`0x141398580` (from `0x1413a1b30`): the AI's breadth-first search from a province out to 4 steps (it looks
for a province of a given kind near a target, among the country's own and allowed provinces). Its queue
is a ring of 128 four-byte entries on the stack (`rbp-0x50`, head and tail at `rbp+0x1b0` / `+0x1b4`):
{uint16 province `+0`, int16 depth `+2`}. Above 65,535 the start and every pushed province were cut to 16
bits, and the popped id was passed to the province getter (`0x141398ba2`): the search ran around
province n - 65,536 (on the 5-copy map: Earth A) and answered with provinces there. No crash (the getter
takes any id below the count; the "fits" checks are debug-only asserts).

The frame has no room for a wider ring (the entries fill `rbp-0x50` to the head index), so the entry is
re-laid out in place: the province's low 24 bits at `+0..+2` and the depth (0 to 4) as a byte at `+3`.
Province ids fit 24 bits (provinces.bmp colours are 24-bit, so a map cannot have more than 16,777,215
provinces). `tools/province_limit_ai.txt` -> `src/province_limit_ai.inc`, 6 changes:

- the start entry (`0x1413989e4`, 9 bytes): `mov [rbp-0x50],ecx; mov [rbp-0x4d],r11b` (province, then
  depth 0);
- the push (`0x141398d45`, 10 bytes): `mov [..-0x50],ebx; mov [..-0x4d],cl` (province, then depth: the
  order matters, the dword write covers `+3`);
- the depth read (`0x141398d2c`): `movzx ecx, byte [..-0x4d]`;
- the pop (`0x141398ba2`): a jump to placed code (`kAiCaves`): `mov r14d,[rbp+rcx*4-0x50]; and
  r14d,0xffffff`;
- two debug asserts (`movzx eax,cx` / `bx`, "the province fits the entry") read the full register.

The three rewrite tables (supply, land paths, the AI search) now share one routine (`RewriteTable`,
`TablePatches`), all or nothing together with the index map; `loader.log`: `province_limit: AI searches: 11
code changes: ...` (with the railway gun search of V13).

**Test (5 copies):** the autosave of 1 June 1937 (the soak of V11.4) loads, console `observe`, top speed:
the AI plays every country (Earth E and Earth D still at war) to 8 December 1937 without a crash; error.log
as in V11.4. No direct check of the searches' answers (they only steer the AI).

## V13: the rest of supply, what each part does on the 5-copy map (before fixing)

From V7.3, three parts were left. What each does on the 5-copy map (68,410 provinces, ids above 65,535
on Earth E only), read from the code:

| Part | Where | What is 16-bit | On the 5-copy map |
|---|---|---|---|
| Railway gun AI | BFS `0x1415607d0` (from `0x141563560`) | the start province (a `ushort` parameter), the queue entries `CONCAT12(depth, (short)id)`, the visited bits by `id & 0xffff`; the found provinces go into a distribution map (`+0x2c0`) and are matched against the promising locations (`+0x180`) by the cut id | **wrong result**, only for a country with railway guns in provinces above 65,535 (Earth E, if its AI builds them): the search runs on Earth A (n - 65,536), the gun's range counts Earth A's provinces, and provinces above 65,535 never match a promising location. Province 65,536 becomes 0, no real province: a crash there is possible (the getter's result is used without a check). The "Province 0 in railway gun distribution" checks are debug-only asserts |
| Distributed supply | `0x1412ad980` | a supply node's province (the int at node `+4`) cut to 16 bits into a local entry `+0x12`, then into the 16-byte output entries `+0xc` | **nothing seen**: no reader of `+0xc` in the supply code (`0x141280000`-`0x1412d0000` has only writes: here and a constructor `0x1412aa2b0` that zeroes it). If a reader exists elsewhere, it gets province n - 65,536 |
| The 16-byte entries | `0x1412b62d0` (`0x1412b76b0`, `0x1412b77c2`), the same entries `0x1412ad980` reads at `param_3 + 0x30` | `+0` a supply node's index in its country's node array, `+2` a country index (both uint16) | **nothing**: these are node and country indices, not provinces (`[r13]` is the node's index, `[rsp+0x68]` the country's); bounded by the nodes of one country and the number of countries, far below 65,535 |

So only the railway gun AI needs a change; the other two stay as they are.

**The fix** (with the AI search of V12, the same table `tools/province_limit_ai.txt`, prefix `ai_railgun`, 5
changes): the queue entry gets the province's low 24 bits at `+0..+2` and the depth byte at `+3`. The start
entry (`0x141560815`: `mov [rbp+0x50],ebx; mov byte [rbp+0x53],3`; the caller passes a full int) and the
neighbour's entry (`0x141560b44`: `mov [rbp+0x58],r9d; ...; mov [rbp+0x5b],al`) write the province first,
then the depth; the popped depth is read at `+3` (`0x141560a9c`); two jumps to placed code (`kAiCaves`)
mask the popped entry: its visited bit (`0x14156092b`) and the province and depth kept for the rest of the
loop (`0x141560953`: `shr r8d,24`, `r12d = r10d & 0xffffff`). The visited bits were already sized by the
province count and tested with the full id for neighbours.

## V14: the naval distances with up to 65,534 sea nodes (2026-12-05; 1.20.1 `b6eac19f...`)

**What they are.** The map (`[0x1433edb80]`) keeps a matrix of naval distances between its sea nodes,
built at the load ("Precalculating Naval Distances", `0x140ab0770`) or read from `naval_dist.cache` (in the
user folder, with `naval_dist_checksum.cache`):

- `+0x2a0` N, the number of sea nodes;
- `+0x2c0` per province its node (int16, -1 = none), from the province object's `+0xcc`;
- `+0x2a8` the distances, uint16, a triangle with the diagonal: N(N+1)/2 entries, the pair (m, M), m <= M,
  at m(N-1) - m(m-1)/2 + M; 0xffff = unreachable. The cache file is this array as it is: N(N+1) bytes.

**The 16-bit limits.** The builder's entry count `(N-1)N / 2` is signed (`cdq; sub; sar`), and so is the
write's index (`sar eax,1`): above 46,340 nodes they overflow. The five readers (`0x140dd3090`,
`0x140ef1040`, `0x140f1fe80`, and the naval flow `0x14129fe60` / `0x1412a11e0`, two lookups each) read
both nodes with `movsx` and treat a negative one as "none": above 32,767 nodes every distance from or to
a node above 32,767 reads unreachable (the fleets of that part of the map cannot be sent, the AI finds no
route). Only these five and `GetNavalDistance` read the node table (a scan of every `[+0x2c0]` reader).

**The fix** (`tools/province_limit_naval.txt` -> `src/province_limit_naval.inc`, 18 changes, 8 of them
jumps to placed code, `kNavalCaves`): node numbers are uint16, 0xffff = none (65,534 nodes at most):

- the count and the write index: `sar eax,1` -> `shr eax,1` (the products are unsigned);
- each lookup's reads: `movzx` instead of `movsx`, then `cmp a16,-1; je none; cmp b16,-1; jne back;
  none: jmp <the game's unreachable path>` instead of `test; js` (placed code, 20 or 23 bytes each);
- each lookup's index: `sar eax,1` -> `shr eax,1`.

Below 32,768 nodes nothing changes (no node is 0xffff, the indexes are below 2^31). The part applies on
**every** map, like the borders: a map below 65,535 provinces can have more than 32,767 sea nodes. All
or nothing on its own; if a change is missing only it is left out (`loader.log`: `... naval distance
changes not found as analysed ...`), the rest of province_limit stays. `loader.log`: `province_limit:
naval distances: 18 code changes: ...`.

### V14.1: which provinces are sea nodes

A province is a node if it is **sea or coastal land** (definition.csv's type `sea`, or `land` with
`coastal = true`); lakes are not. Nodes are numbered in province id order. Vanilla: 3,133 sea + 2,362
coastal land = 5,495 nodes. 5 copies of the planets test (with the grid space band): 16,707 + 11,898 =
**28,605**. 6 copies with the galaxy band: 21,298 + 14,220 = **35,518**: nodes 32,768 and up are Earth F's
last 246 coastal land provinces (ids 79,899 and up: Lima, Jeddah, the Falklands, Saint Helena and other
ports) and the galaxy band's 2,504 sea provinces. Before this part, every distance from or to one of them
read unreachable: fleets in space could not be sent anywhere.

### V14.2: measured (5 and 6 copies, 1.20.1, this PC)

The time from starting hoi4.exe; the loading screen's stage bar sampled once a second
(scratchpad `loadmon.ps1`), the process's peak working set and peak private bytes.

| | 5 copies (grid space band) | 6 copies (galaxy band) |
|---|---|---|
| provinces | 68,410 | 83,210 |
| sea nodes N | 28,605 | 35,518 |
| `naval_dist.cache` (N(N+1) bytes) | 818,274,630 (780 MiB) | 1,261,563,842 (1.17 GiB) |
| entries 0xffff (unreachable) | 81.4% | 85.1% |
| "Precalculating Naval Distances", fresh map | ~89 s to 101.4 s: **~12 s** | ~75.5 s to 90.5 s: **~15 s** |
| the same stage with the cache on disk | ~2 s (79.6 s to 81 s) | |
| main menu, fresh map | **~110 s** | **~95 to 101 s** |
| main menu, cache on disk | ~85 s | |
| peak working set | 9.2 GB | 10.2 GB |
| peak private bytes | 14.6 GB | 15.8 GB |

(The 6-copy run had its files in the OS cache from generating the map just before, so its load before the
naval stage was faster than the 5-copy one; compare the naval stage, not the totals.) The regenerated
5-copy cache is byte-identical to the one written before this part (below 32,768 nodes nothing changes).

**Unreachable pairs are stored too.** The matrix has an entry for every pair (and the diagonal, 0xffff
too), whether or not a fleet can get from one to the other: 666 MB of the 5-copy file and 1.07 GB of the
6-copy file are 0xffff. Planets do not share seas (each copy's seas, and the galaxy band, are their own
components), so the share grows with the planets: about 1 - 1/copies. The precalculation itself is
fast because it only searches within a component; the size is the matrix's.

### V14.3: estimates

From the counts above: a full copy is 5,495 nodes, a lite copy (`--lite`, NOTES.md V4) 1,783 (1,228 sea,
the groups of up to 3 vanilla seas, + 555 coastal land, each state's land one province); the galaxy band
2,500 sea + 8 hidden ports a planet. Size = N(N+1) bytes, on disk and in memory alike.

| map | N | matrix | 0xffff |
|---|---|---|---|
| vanilla | 5,495 | 30 MB | |
| 6 full + galaxy (measured) | 35,518 | 1.26 GB | 85% |
| 10 full + galaxy | ~57,530 | **~3.3 GB** | ~91% |
| 10 lite + galaxy | ~20,410 | ~0.42 GB | |
| 10 copies, seas grouped but land full (3,590 a copy) + galaxy | ~38,480 | ~1.48 GB | |
| the limit (65,534 nodes) | 11 full planets + galaxy (~63,000); ~35 lite | 4.3 GB | |

- **10 full planets**: about 57,530 nodes, within the limit, but a 3.3 GB matrix in memory and on disk
  (from 0.8 GB at 5 copies), most of it 0xffff. The precalculation grew about 2.5 s a planet here (12 s at
  5, 15 s at 6), so roughly 25 to 30 s, plus writing 3.3 GB. Peak memory grew about 1 GB a planet
  (9.2 -> 10.2 GB working set), so roughly 14 GB working set and 20 GB private bytes: a 32 GB PC.
  The map would be 5632 x ~25,000: not tried (texture sizes past 16,384 rows are untested).
- **Lite copies' grouped seas** save 1,905 nodes a copy (3,133 -> 1,228 sea); with each state's land one
  province, 3,712 (5,495 -> 1,783, two thirds). Since the matrix grows with N², 10 lite planets need
  0.42 GB instead of 3.3 GB (an eighth); grouped seas alone (land kept) 1.48 GB (less than half).
- A matrix that kept only each component's own pairs (block per planet) would need about 10 x 30 MB for
  10 full planets: the game's format does not allow that (not planned).

## V15: 6 copies with the galaxy band, tested (2026-12-05; 1.20.1 `b6eac19f...`)

The planets test with 6 copies of the world (Earth A to Earth F) and the galaxy space band: 83,210
provinces (ids above 65,535: Earth E from 66,931 on and all of Earth F, the band's 2,504 sea provinces),
35,518 sea nodes (V14.1). The same build as V14, everything of province_limit applied (`loader.log`:
index map, borders, scratch buffer, supply, land paths, AI searches, naval distances).

| Check | Result |
|---|---|
| Load | main menu, New Game, country selection, setup map; a game starts (V14.2 has the times) |
| Clicking, names, tooltips | Earth F's provinces and states (ids up to 83,209) open the right state with the right name and owner; the province tooltip (id, state, owner, weather) right |
| Borders | land and sea borders right on Earth F and around the galaxy band |
| Supply | the supply map mode and a province's supply tooltip on Earth F right; hubs connected |
| Ships | a space fleet based above 65,535 sails through the galaxy band (nodes above 32,767; before V14 every route there read unreachable) |
| Moving | a land move order between provinces above 65,535 paths and arrives |
| War | a war between two copies fought above 65,535 (`setowner`, `no_wargoal`, a declaration) |
| Civil war | `civilwar communism` in Earth F: the war is fought, battles around Prague, all above 65,535 |
| Save / load | saves written; Continue loads the 1 Jul 1936 autosave, names and owners above 65,535 right afterwards |
| Soak | observe, top speed, 2 Feb to 31 Jul 1936 without a crash (the game was then closed for other work); later the game ran on into November 1936 (the owner's session) without a crash |

**Memory during the soak.** Working set 12.5 GB at the start, then up about 0.1 GB per 2 minutes, 15.3 GB
after 30 minutes (peak 15.4 GB; reserved 21 GB). The game's own data grows with the war and the
history; not looked at further.

**Lag.** At top speed the main thread sets the pace. During wars most of its extra time went to
rebuilding a country's nearest-building table after each control change (millions of map distances),
and supply's per-province records grew every day above 65,535 (both V17). On this PC OneDrive also synced the user folder (Documents), so
every big file the game writes there was uploaded: the 1.2 GB naval cache, ~47 MB autosaves, about
31,000 CPU-seconds in a few hours, more than the game. Keep the user folder out of a sync, or pause
the sync, while playing maps this big.

**`goto_province`.** On these maps `goto_province <id>` jumps to another province than asked (80068 ->
Saint Helena 80081; on 5 copies 78594 -> southern Africa, Labrador, Angola). The console command passes
the full int on (`0x140278370` -> `0x1402ba7f0` -> `0x140c19360`), so it is not a 16-bit cut. Open, low
priority.

## V16: review list, everything `feature/province-limit` changes (2026-12-05)

For the owner's review before a merge (no merge without the owner's approval).

**What the branch carries.** `git log origin/main..feature/province-limit` had 194 commits on 2026-12-05 (before V17's): the last 26
(from `93b9b20`, NOTES V6) are province_limit; the 168 before them are `feature/galaxy-space` (planets,
globe, space, ship domains, the Death Star, the galaxy band's generator), which is not on main either.
Merging this branch into main merges those too. The branch is also 18 commits behind origin/main (PRs
#36 to #39). The province_limit part alone: `git diff feature/galaxy-space...feature/province-limit`, 38
files.

### V16.1: the game's code, patched in memory (hoi4.exe 1.20.1 only)

521 changes (one or a few instructions each) in 97 functions, 2 replaced functions and 19 jumps to placed code. Each part is
all or nothing: a pattern not found exactly once leaves the whole part out (logged), nothing half-applied.
Nothing on disk changes.

| Part | When | Changes | Where (functions) | What |
|---|---|---|---|---|
| Index map | > 65,535 provinces | 93 (92 reads) + the builder replaced (hook `province_index_build`, `0x140ab2a20`) | 47 functions: the map load (`0x140aaf960`, `0x140ab10a0`), province picking and lookups (`0x141638070`, `0x14163a600`, `0x1412e30f0`, ...), the border builder (`0x141bb61b0`), map modes and tooltips (`0x1417xxxxx`), ... | the per-pixel province index is uint32 instead of uint16; the loader builds it (`src/province_limit_sites.inc`, NOTES V6, V8) |
| Borders | every map | 94, 2 jumps | 7: the border builder `0x141bb61b0` (58), `0x141312930` (20), `0x1413123e0`, `0x14130c900`, `0x141312640`, `0x141a70230`, `0x14130bf10` | area labels, chain slots, border record numbers and the records' province ids 32-bit (NOTES V8, V9) |
| Scratch buffer | every map, if needed | hook `scratch_alloc` (the per-thread allocator) and the size | the startup's size, the buildings loader's allocations | sized from (provinces + states) x building types; a warning past 90% (NOTES V9) |
| Supply | > 65,535 provinces | 292, 4 jumps | 33: the flow search `0x14129fe60` / `0x1412a11e0` (42 each), the connection search `0x141aa2eb0` (64), the connection records, `0x1412b62d0`, the supply areas (`0x14157e400`, `0x14157f950`, 7 more), ... | province ids in supply's searches, records and supply areas 32-bit (NOTES V10, V17) |
| Land paths | > 65,535 provinces | 13, 2 jumps | 5: the A* `0x140e9d990`, its open set `0x140e9ad40`, path rebuild `0x140e9b530`, the two caches `0x140e9c9f0` / `0x140e9d520` | 32-bit ids in the A*, its caches one key per province (NOTES V11) |
| AI searches | > 65,535 provinces | 11, 3 jumps | 2: `0x141398580`, the railway gun AI `0x1415607d0` | 24-bit ids in their queues (NOTES V12, V13) |
| Naval distances | every map | 18, 8 jumps | 6: the builder `0x140ab0770`, readers `0x140dd3090`, `0x140ef1040`, `0x140f1fe80`, `0x14129fe60`, `0x1412a11e0` | sea nodes uint16 (0xffff = none), the matrix index unsigned (NOTES V14) |

Below 65,536 provinces only the borders, the scratch buffer (only when the buildings need more than
4 MiB) and the naval distances apply; for vanilla's map each of them changes nothing in what the game
computes (vanilla's counts fit). Vanilla with the loader was played in V17.1 (a new game, 60 days); the
full in-game regression (a save loaded, borders checked) is still open (V16.5).

Every change is listed with its address, its pattern and its new bytes in `src/province_limit_*.inc`
(generated from the specs `tools/province_limit_*.txt`, which give each change's original instruction in a
comment), the placed code in `src/plugin_province_limit.cpp` (`kBorderCaves`, `kSupplyCaves`,
`kPathCaves`, `kAiCaves`, `kNavalCaves`), the signatures in `src/signatures.h`. `tools/check_code_shapes.py`
checks every row on a copy of the exe (each found once, span inside the pattern, jumps 5 bytes or more).

### V16.2: files

- **Hidden file** (`src/vfs.cpp`, new `register_hidden_file`): while province_limit is active on a map above
  65,535 provinces, the game's stale 16-bit `map/definition.csv.fixed.csv` in the user folder is hidden
  from the game's reads, attribute queries and directory listings (only when its content is that fix-up);
  the file stays on disk. The attribute and listing hooks are placed only when a feature uses this.
- **Virtual file** `common/scripted_triggers/hoi4_loader_feature_province_limit.txt` (the feature's guard
  trigger, as every feature has).

### V16.3: the loader itself

- `src/main.cpp` (`HookQueue`): a hook on a function another feature hooks already is refused and
  logged, and that feature's hook stays (it used to be removed with the failed one, V17.8).
- `src/sigscan.cpp`: the test switch `HOI4_LOADER_TEST_MISSING_SIGNATURE` (one signature counts as not
  found; a no-op when the variable is unset).
- `src/mod_list.cpp/.h`: `WinningFile` and `DefaultMapFile` shared (the mod's definition.csv / default.map
  as the game picks them), used by province_limit and large_map.
- `src/plugin_large_map.cpp`: uses the shared lookups (no behaviour change).
- `src/features.cpp`, `src/loader.h`, `loader_config.ini`: the feature registered (`province_limit`, engine
  tier, on by default like the other engine features; `province_limit = 0` in loader_config.ini turns it
  off), the hidden-file API.
- `CMakeLists.txt`: `src/plugin_province_limit.cpp`.

- `src/plugin_map_distance.cpp`, `src/fixed_sqrt.h` (V17): the feature `map_distance` (engine tier, on by
  default): the game's map distance (`0x1425768b0`) answered from a table of square roots, bit for bit the
  game's results.
- `src/perf_diagnostics.cpp` (V17): under `[diagnostics] game_speed = 1` only, the switches `call_counts`,
  `distance_pairs`, `supply_sizes`; nothing of it is placed when they are off.

### V16.4: tools and tests (not in the DLL)

`tools/code_sites.py` (site tables from a spec), `tools/province_limit_sites.py` (the index map's sites),
`tools/province_limit_*.txt` (specs), `tools/check_code_shapes.py` (+144 lines: the tables' checks),
`tools/border_counts.cpp`, `tools/sqrt_check.cpp` (V17), `tools/crash_trace.py`, `tools/function_strings.py`, `tools/decompiler/*.java`
(Ghidra scripts); `tests/run_smoke.sh` (the signature count, the test switch scenario).

### V16.5: open points

- `goto_province <id>` jumps to another province than asked on the planets maps (80068 -> Saint Helena
  80081, 78594 -> southern Africa). The console command passes a full int on (`0x140278370` ->
  `0x1402ba7f0` -> `0x140c19360`), so not a 16-bit cut; low priority, not looked at further.
- Vanilla regression in game: load, start, a save loaded, borders right (V17.1 only played a new game).
- Untested: maps taller than 15,616 rows; more than 6 copies; another game version (the patches are
  1.20.1's only; on another build province_limit logs `NOT ACTIVE` and leaves everything out).

## V17: measured before optimizing: supply areas above 65,535, map distances from a table (2026-12-06; 1.20.1 `b6eac19f...`)

Measured with `[diagnostics] game_speed = 1` (the real time per 10 in-game days in `loader.log`), console
`observe`, top speed, unpaused, this PC (the same one as V14.2), the game started without the launcher.
A run: load the save (or start a new game), let 10 days pass (the first window includes the map
distance table filling up and the first days' AI setup, left out), then time 60 in-game days (windows
2 to 7). One run per cell, so take differences under about 5% as noise.

### V17.1: timing, 60 in-game days at top speed (real seconds)

| Map | Start | `map_distance = 0` | `map_distance = 1` | Distance calls per day |
|---|---|---|---|---|
| Vanilla, no mods | new game (Germany), 1 Jan 1936 | 30.0 | 29.5 | about 180,000 |
| 4 copies (planets test) | new game, 1 Jan 1936 | - | 52.7 | about 430,000 |
| 5 copies, before V17.2 | `bench5_1936_02` (9 Feb 1936, peace) | 63.7 | 61.1 | 1.0 to 4.5 million, growing |
| 5 copies | the same | 60.2 | 61.3 | about 550,000 |
| 6 copies, before V17.2 | `bench6_1936_11` (1 Dec 1936, wars) | 311.3 (29.6 to 72.8 per 10 days, growing) | 178.9 (18.5 to 41.9, growing) | 36 to 187 million, growing |
| 6 copies | the same | 222.5 (53.1 42.0 30.3 36.3 27.7 33.1) | 165.5 (29.1 29.6 29.3 22.7 26.8 28.0) | 6 to 24 million |

- **Vanilla and 5 copies:** no measurable gain (the distances are a few percent of the time there).
- **6 copies at war:** 26% less over the 60 days with `map_distance`. The gain is largest in the first
  30 days (125 s against 88 s), when many provinces change hands: the main thread's nearest-building
  table (V17.4) is then rebuilt often, and each rebuild measures provinces x buildings distances. Later
  (days 30 to 60) 97 s against 78 s, about 20%.
- **Before V17.2** both columns grew by the day: the supply-area bug (V17.2) piled up entries. With the
  fix the time per day is flat (on) or falls back as the war settles (off).

### V17.2: supply areas above 65,535 (15 changes)

`supply_sizes = 1` (V17.8) showed it: on 5 copies supply's search for a province's cheapest node
(`0x1412af0c0`) walked 4 record entries on average after 10 days and 28 after 80 days, every lookup past
65,535 on a record whose province was another one. A country's supply areas are one record (0xd8 bytes)
per province: a vector at supply +0x58 (count +0x64), the province -> index map at +0x40, the record's
province a uint16 at +0 (+2..+7 padding). `0x14157e400` gets or creates a province's record; the map's
reset `0x14157f950` sets `map[record.province] = -1` for every record before the next pass. With the
province cut to 16 bits the reset cleared the map entry of province n - 65,536, so above 65,535 the old
index stayed: the next pass used the record past the count, or another province's, and appended its
(node, country) entries (`0x14129a290`, no check for a duplicate) to the old ones every day. The
per-province totals (gamestate +0x138) and the node lists (+0xd0) were merged into the province cut to
16 bits too.

Fixed (`tools/province_limit_supply.txt`, prefix `SupplyArea`): the record's province an int (the
creation writes 4 bytes, the reset, the record's move `0x140f408d0` and the vector's assignment
`0x140f42880` read and copy 4 bytes), the merge into the totals (`0x1412ae720`, `0x140f44b90`,
`0x140f50be0`) and the node lists (`0x1412ab950`, `0x14129a150`) read the int. After the fix 5 copies
stay at 4 entries a search after 80 days (0 lookups past the count, 0 on another province's record) and
6 copies run flat (V17.1).

### V17.3: `map_distance`

The game's map distance `0x1425768b0` (called by `0x140ab3de0`, the province distance; `0x140ef0b80`
around it) takes the length of a squared pixel distance in 5-decimal fixed point with a Newton loop of
its own (`0x142579040`, a 64-bit divide in every step; about 36 ns a call). Every input from 1 to
2^31 - 1 needs the root of k x 100,000 for one k below 2^21 (k = the input, or input >> 10 from 2^21 up,
whose result the game shifts left by 5), so a table of 2^21 uint32 (8 MiB) holds every result. A slot
is filled on first use by `src/fixed_sqrt.h`, the game's loop step for step; `tools/sqrt_check.cpp`
compares it with the game's code (run on a copy) for every input: identical. About 3 ns a call once
filled; about 540,000 slots fill on the 5-copy map in the first days, then a few a day.

### V17.4: where the time goes (6 copies, `map_distance` on)

Measured on the 6-copy save with `map_distance` on, no counting.
- **Profile run:** 26 windows (260 in-game days from 1 Dec 1936). Real seconds per 10 days: 32.2 33.9
  28.3 27.0 27.5 28.0 25.0 25.6 while the wars go on (to about day 90), then 16.9 to 18.8.
  `tools/sample_profile.py` took 420 s from window 3 on, so about 230 in-game days, war and calm mixed.
- **Count run:** 12 windows with `call_counts` (26 functions) and `distance_pairs`. The stubs slow it to
  60 to 130 s per 10 days, so its times don't count; its calls per day do.

**Threads.** In the 420 s the main thread ran 399 s (95%). The 11 workers ran 37 to 167 s each, 54 to 72%
of their samples waiting (`ZwWaitForAlertByThreadId` from the job system's `0x14255d2a0`). The main
thread is the critical path: what it does, or waits for, sets the time per day.

**The main thread** (self time, % of its samples; calls per in-game day from the count run):

| # | Function | What | Self | Calls a day | Grows with |
|---|---|---|---|---|---|
| - | `ntdll!ZwDelayExecution` from `0x1401ee510` | `ai_update` (hourly) sleeps until the AI's parallel update is done | 19.1% | hourly | countries (AI on the workers) |
| 1 | `0x14255afb0` | waits for jobs it handed out (spins, helps) | 5.2% | - | - |
| 2 | `0x1412a11e0` | supply's flow search, run by the main thread while it waits for supply's jobs | 4.8% | 120 to 145 | countries x supply's graph (provinces) |
| 3 | `0x1422f5370` | 3D entities: attachment nodes (rendering) | 3.2% | about 110 (once a frame) | units on screen, frames |
| 4 | `0x1416b6910` | walks a province's neighbours and compares controllers; hourly from `0x1416b6030` ("no location for unit") | 3.1% | 210,000 to 242,000, rising | divisions |
| 5 | `0x14163be60` | map icons' positions (from `0x140fc2b80` <- `0x140e8f060`) | 2.4% | about 520 | units and icons on the map, frames |
| 6 | `0x140ef1040` | naval distance lookup (the matrix, NOTES V14) | 2.4% | not counted (no unwind entry) | sea nodes, fleets |
| 7 | `0x140f27070` | one distance of the nearest-building table (below) | 1.6% | 13 to 45 million at war, 270,000 after | provinces x buildings x control changes |
| 8 | `0x1422a8c10` | interface text (rendering) | 1.6% | about 110 (once a frame) | frames |
| 9 | `0x14157e400` | a province's supply area record (V17.2) | 1.4% | about 6 million (p6 run) | provinces x countries |
| 10 | `0x1416c5450` | map update per frame | 1.3% | about 55 | frames |

Inclusive on the main thread:
- the day/hour tick `0x1401f53d0`: 66%;
- the frame (map, interface, 3D): about 30%.

Under the tick:
- waiting for jobs (`0x14255ae80`): 27%. Supply's jobs `0x1412af910` run on the main thread too: 7.3%.
- `ai_update`: 24%, 16% of it sleeping.
- supply's hourly update `0x140f4d4c0`: 19.5%, called 24 times a day. It hands out each country's
  supply jobs (`0x140f50620` -> `0x1412af910` -> `0x1412b06c0` -> `0x1412a11e0`, 168 a day, one per
  country) and waits for them.
- `HourlyCountryComponentUpdate` `0x1401ee990`: 12%.
- the nearest-building table `0x140f1ed90` -> `0x140f1ea50` -> `0x140f24b70`: 8% over the whole
  profile. The earlier profile, taken only at war, had it at 27%.
- the countries' daily update `0x1401eafe0`: 5.5%.

**The workers** (the four busiest; self time without the waiting, % of the thread's samples):

| Thread | Top functions (self) |
|---|---|
| 15948 (167 s; 26% inside a job that waits for sub-jobs, `0x1401cdba0`) | `0x1412a11e0` 3.4, `0x14157e400` 0.9, `0x1412c0970` 0.6, `0x1412ab640` 0.6, `0x1405a63d0` 0.5, `0x140f50be0` 0.5, `0x1412ae9f0` 0.4, `0x14129fd80` 0.3, `0x140204d60` 0.3, `0x14129a290` 0.2 |
| 42892 (112 s; 14% the AI's `CAICore.update_parallel` -> `ai_theatres.daily`) | `0x1412a11e0` 3.7, `0x140f16250` 3.4, `0x140ef1040` 3.1, `0x140d0f510` 2.5, `0x140d59c70` 1.9, `0x14157e400` 1.6, `0x1412b9910` 0.8, `0x1412ab640` 0.8, `0x1405a63d0` 0.5, `0x1401e0970` 0.5 |
| 41548 (94 s) | `0x1412a11e0` 4.3, `0x1412ab640` 1.1, `0x14157e400` 1.0, `0x1405a63d0` 0.6, `0x140ba6870` 0.6, `0x1412ae9f0` 0.5, `0x141aa2eb0` 0.5, `0x140f50be0` 0.5, `0x1412b82a0` 0.4, `0x140cc6090` 0.4 |
| 13272 (92 s) | `0x1412a11e0` 4.8, `0x1412ab640` 0.9, `0x14157e400` 0.8, `0x1405a63d0` 0.6, `0x140f50be0` 0.4, `0x1412ae9f0` 0.4, `0x140ba6870` 0.4, `0x140cc6090` 0.3, `0x141aa2eb0` 0.3, `0x140d0f510` 0.3 |

What they are, with calls per in-game day:

| Function | What | Calls a day | Grows with |
|---|---|---|---|
| `0x1412a11e0`, `0x1412ab640` (its heap), `0x1412ae9f0`, `0x14129fd80`, `0x14129a290`, `0x1412c0970` | supply's flow search and its helpers (V10, V13) | 120 to 145 searches | countries x supply's graph |
| `0x14157e400` | a province's supply area record | about 6 million | provinces x countries |
| `0x140f50be0` | merge into the per-province supply totals | 768 | countries (hourly, staggered) |
| `0x141aa2eb0` | supply's connection search (V10.1) | not counted | provinces |
| `0x1405a63d0` | a modifier value, read by combat, unit stats, production, AI (52 callers in one function) | 12 to 15 million, rising | divisions |
| `0x140d59c70`, `0x140f16250`, `0x140ef1040` | the AI's theatres (`ai_theatres.daily` `0x141146c10` -> `0x1410ea960` -> `0x140d59c70`): a country's item for a province (`0x140f16250`, a hash-map lookup, V18.5) and naval distances | `0x140d59c70` 65,000 to 86,000; `0x1410ea960` about 500 | countries x fronts (the item lists grow with the buildings a country controls) |
| `0x140d0f510`, `0x1412b9910` | a state's resources (AI strategy, tooltips) | `0x1412b9910` about 300,000 | states x countries |
| `0x140ba6870` | province map graphics, from "Update Provinces" `0x140bb03c0` | about 5,200 | provinces in view |

Not counted: `0x140ef1040`, `0x1401e0970`, `0x1412ab640`, `0x140f16250` and `0x140d0f510` are leaf
functions without an unwind entry, so `call_counts` refuses them. `0x140bb03c0` is hooked by another
loader feature already, so it was left out (V17.8).

**Classification.**
- **Grows with provinces:**
  - the nearest-building table (provinces x buildings, at every control change);
  - supply's records and searches (provinces x countries);
  - the map's province graphics.
- **Grows with countries:**
  - the AI's parallel update, which the main thread sleeps for;
  - the hourly country update;
  - supply's per-country jobs (168 a day).
- **Grows with divisions:**
  - `0x1405a63d0` (rising with the armies, 12 to 15 million a day);
  - `0x1416b6910` (rising, 210,000 to 242,000);
  - the 3D units and map icons per frame.

**The nearest-building table** (`0x140f24b70`) is the war-time cost.
- Each country (the objects `0x140f1ed90` walks; about 445, `0x140f1ea50` runs 10,680 times a day) keeps
  a list of the provinces it controls that have one of a list of buildings (`0x140f25760`, level > 0).
  It also keeps a table with each province's nearest one.
- When a province changes controller (`0x140f21fe0`: 3 to 57 a day in this run), that province's item
  moves from the old controller's list to the new one's (removed by swapping in the last). Both
  countries are flagged (+0x129).
- At the next hour the flagged country's whole table is rebuilt: for every province 1..N, every item,
  `0x140f27070` (`<` against the best so far, start 0x1869e7960, so the first item in list order wins
  a tie).
- During the wars that is 1 to 2 rebuilds a day of 13 to 45 million distances. Once the wars end it is
  at most one and 270,000 distances. That matches the drop from about 27 s to 17 s per 10 days: on
  6 copies it is about 1 s of main-thread time per war day.

### V17.5: the province pairs: the same every day?

`distance_pairs = 1`, 6 copies, the main thread and the workers apart (11 windows of 10 days, after the
first):

| Caller | Calls a day | Distinct pairs a day | Calls per pair | Measured the day before too |
|---|---|---|---|---|
| main thread (the nearest-building table) | 0.12 to 25.6 million (mostly 7.8 to 18 million) | 6,000 to 17 million | 1.1 to 2.5 | 0.1 to 71% (mostly 25 to 67%) |
| workers (supply) | 573,000 to 595,000 | 35,000 to 44,000 | 13 to 16 | 54 to 61% |

- **Supply** measures the same pairs again and again: about 37,000 a day, each 15 times, more than half
  of them again the next day. A per-(province, node) cache would remove over 90% of supply's distance
  calls. With `map_distance` those are about 590,000 x 3 ns, about 2 ms a day, so caching supply's
  distances gains nothing measurable. Supply's time is in its flow search (`0x1412a11e0`, above), not in
  distances.
- **The nearest-building table** measures 5 to 17 million distinct pairs a day, mostly once. Only 25 to
  67% of them repeat from the day before, and on some days none: another country's table was rebuilt.
  A pair cache would need tens of millions of entries (hundreds of MB) and would still miss a third or
  more. Don't cache the distances; avoid the rebuild (V17.7).
- The earlier "2.5 million distinct pairs, 1.7% repeated" (before V17.2) was the supply-area bug and
  this table mixed together.

### V17.6: the table under threads and in multiplayer

- **Threads.** The table is filled lazily from every thread that asks (the main thread and the job
  workers). A slot is an aligned uint32, read and written with plain 32-bit moves (volatile, no
  locks): on x64 such a load or store is atomic, so a reader sees either 0 (not filled; no root is 0,
  every k >= 1 gives a result above 0, k = 0 is the game's own input 0 and is not looked up) or the
  whole value. Two threads that fill the same slot at once both compute the same value from the same k
  (the computation reads nothing else) and store it; whichever store lands last, the slot holds that
  value. A thread that reads 0 just computes it itself. No ordering with other memory is needed: the
  slot is the only shared state. The table is allocated before the hook is enabled and never freed.
- **Multiplayer.** The game keeps players in sync by running the same simulation on every machine and
  comparing checksums; a different distance would change supply and AI decisions and desync. The table
  gives the game's own results bit for bit for every possible input (V17.3), so a player with the loader
  and one without compute the same numbers. Nothing else changes: the order of the calls and their
  results are the game's.

### V17.7: next optimizations, by measured gain

In order of measured gain on the 6-copy map. The time per day is set by the main thread.

1. **Update the nearest-building table instead of rebuilding it** (`0x140f24b70`).
   - Gain: up to about 1 s per in-game day while wars go on (13 to 45 million distances a day; war
     days take 2.5 to 3.4 s, calm days 1.7 s), so roughly a third of a war day. On vanilla and 5 copies
     in peace it is rarely rebuilt.
   - When a province with buildings changes controller:
     - for the country that gains it, compare each province's current nearest with the one new item
       (N distances, not N x items);
     - for the country that loses it, rescan only the provinces whose nearest was that item, plus those
       where the item swapped into its place ties the current best. A tie goes to the first item in
       list order, and the swap changes the order.
   - The result must be bit for bit the full rebuild's, for multiplayer. Keep each province's best
     distance beside the table.
   - A test switch can rebuild in full as well and compare the two in game.
   - First find out what the buildings are (the list at +0x148 of `0x140169dd0`'s object) and every
     other place that sets +0x129 or edits the lists.
2. **Supply's hourly update** (`0x140f4d4c0`, 19.5% of the main thread, mostly waiting for supply's jobs):
   - The flow search `0x1412a11e0` is the largest single function on every worker (3.4 to 4.8%) and on
     the main thread (4.8%).
   - Two directions, to be measured first:
     - make the search itself cheaper: its heap `0x1412ab640` and the record lookups `0x14157e400`
       (6 million a day);
     - skip a country's recomputation when nothing it depends on changed since the last one.
   - The second gains more but needs every input known (controllers, hubs, railways, weather,
     ...): a missed one desyncs multiplayer. Measure how many of the 168 searches a day get the same
     result as the day before.
3. **The AI's parallel update**: the main thread sleeps 16% in `ai_update` waiting for it.
   - On the workers the theatre code is `0x140d59c70`, with `0x140f16250` (a hash-map lookup, not a
     linear search: V18.5) and naval distance lookups.
   - Look at what `0x140f16250` searches. If it is the same item lists as item 1, a province -> item map
     makes it constant time.
   - Gain to be measured: the sleep only shrinks if the slowest AI thread gets faster.
4. **Not worth it now:**
   - caching distances (V17.5);
   - more speed in the square root (`map_distance` already answers from a table);
   - the rendering (about 30% of the main thread, about 110 frames per in-game day at top speed; the
     game's own drawing).

### V17.8: diagnostics (`[diagnostics]`, only with `game_speed = 1`)

- `call_counts = <addresses>`: calls per in-game day of up to 32 functions. Each gets a stub with a
  `lock inc` on its counter; the counters sit side by side, so on functions called millions of times a
  day from several threads the stubs fight over one cache line and cost a lot (with 24 counted
  functions on 6 copies about half of the main thread's samples were in the stubs). Count, but time
  without it. A function another feature hooks already (e.g. `0x1425768b0` with `map_distance`) is
  left out with an error in `loader.log`; before this fix the failed hook removed the other feature's
  hook too (`HookQueue` called `MH_RemoveHook` on `MH_ERROR_ALREADY_CREATED`), so `map_distance`
  silently counted 0 calls.
- `distance_pairs = 1`: calls of the province distance per day, the distinct pairs among them, and the
  share of them measured the day before too, the main thread and the workers apart (4 bitmaps of
  32 MiB).
- `supply_sizes = 1`: supply's cheapest-node searches per day, the record entries they walk, lookups
  past the record count or on another province's record.

## V18: the nearest-building table updated, not rebuilt; 6 copies next to vanilla; where the workers wait (2026-12-06; 1.20.1 `b6eac19f...`)

Measured as V17 (`[diagnostics] game_speed = 1`, console `observe`, top speed, the game started without
the launcher, this PC). One run per cell; take differences under about 5% as noise.

### V18.1: `nearest_buildings`

What V17.4 found, completed:
- **The table.** Each country object (about 445, walked hourly by `0x140f1ed90` -> `0x140f1ea50`) has an
  item list at +0x18 (8-byte pointers, count +0x24; an item's province is an int at item +0x10) and a
  table at +0x30 (one item pointer per province, count +0x3c). Items are the provinces the country
  controls that have one of the buildings of the list at +0x148 of `0x140169dd0()`'s object at a level
  above 0 (`0x140f25760`).
- **The build** `0x140f24b70(obj)`: with no items it tail-jumps to the reset `0x140f1f5e0`. Otherwise for
  every province p = 1..count-1: `table[p] = 0`, best = 0x1869e7960, and for each item in list order
  `d = 0x140f27070(&out, p, item province)`; a strictly smaller d takes the entry, so the first item in
  list order wins a tie.
- **The distance** `0x140f27070` reads static map data only: a province flagged at +0xd2 (& 3) uses its
  sea node (+0xc8), and two sea nodes give the naval distance `0x140ef1040`, anything else the map
  distance `0x140ef0b80`.
- **Who changes it.** The controller change `0x140f21fe0` removes the item from the old controller's
  list by swapping the last item into its place, zeroes the old controller's table entries that pointed
  to it, adds it to the new controller's list (`0x140f16250` find, `0x140f164b0` create) and flags both
  (+0x129). The flagged tables are rebuilt at the next hour; `0x140f15ce0`, `0x140f1ae30` and the load's
  parallel job over all countries `0x140f29d30` call the build too.

The hook on `0x140f24b70` (`src/plugin_nearest_buildings.cpp`) keeps, per table, the list as of its last
build (item pointer and province) and one bit per province (no item within the bound). At the next
build:
- Items in both lists (the same pointer and province) are **kept**: their distances have not changed.
  The longest run of kept items whose order did not change (a longest increasing subsequence of their
  old indices) is **unmoved**; every other item (new, or kept but moved by a swap) is a **candidate**.
- A province whose entry is an unmoved kept item B: the nearest is B or a candidate. No kept item can be
  nearer than B; one as near as B came after B in the list and, unmoved, still does. A candidate wins
  if it is nearer, or as near and earlier in the list (the game's tie rule).
- A province with no item before (its bit): only the new items, in list order, strictly nearer.
- Any other province (its item removed or moved, or the entry zeroed): all items, as the game does.
- A cost check builds in full by the game's code when the update would not save at least half; so do a
  changed table array or size, a duplicate item, and the first build after a game is entered (the states
  are cleared on `OnGameEntering`). With no items the game's reset runs.
- The load builds the tables from several threads at once; each table is built by one thread at a time,
  and the per-table states sit in a map behind an SRW lock.

### V18.2: checked in game

`[diagnostics] nearest_check = 1`: every update also runs the game's full build and compares the two
tables entry by entry (the item pointer, so a tie too); differences are logged (`nearest_buildings:
CHECK province ...`), the game's table is kept.

6-copy save `bench6_1936_11` (1 Dec 1936, wars), 12 windows (120 in-game days):

| Window | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Updates checked | 12 | 16 | 14 | 14 | 10 | 4 | 14 | 6 | 8 | 4 | 5 | 0 |
| Differed | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

107 updates, 0 differences. In window 1 two more tables were built in full by the game's code: their
first builds after loading (no state yet). With the check on the windows take as long as without the feature (168.6 s for
windows 2 to 7, against 165.5 s in V17.1): it does both.

### V18.3: timing

The same save, the check off; windows 2 to 7 (60 days, real seconds per 10 days):

| `map_distance` | `nearest_buildings` | Windows 2 to 7 | Sum |
|---|---|---|---|
| 0 | - | 53.1 42.0 30.3 36.3 27.7 33.1 (V17.1) | 222.5 |
| 1 | - | 29.1 29.6 29.3 22.7 26.8 28.0 (V17.1) | 165.5 |
| 1 | 1 | 23.9 23.5 24.2 21.0 21.8 21.4 | **135.8** |

- 18% less than `map_distance` alone, 39% less than neither.
- An update measured 0.5 to 8 million distances per 10 days (6 to 18 updates); the full builds measured
  13 to 45 million a day (V17.4). The rest of a war day is the war itself (supply, AI, combat).
- After about day 90 the wars end and no table changes: windows 10 to 15 take 16.6 16.3 16.0 17.0 16.9
  16.8 s (99.6 s per 60 days), the same as before.
- Vanilla: 6 updates per 10 days at most (from spring 1937), 0.16 million distances; no change in time.

### V18.4: 6 copies next to vanilla, at the same in-game dates

Vanilla (no mods, the loader with every feature on): a new game (Germany), observed from 1 Jan 1936 to
about 10 May 1937; its windows at the 6-copy save's dates. The 6-copy save starts 1 Dec 1936 at war and
is calm from about 1 Mar 1937.

| Period (60 in-game days) | Vanilla | 6 copies | 6 copies / vanilla |
|---|---|---|---|
| Jan to Mar 1936 | 31.0 (V17.1: 30.0, 29.5) | 57.1 (a new game; each planet is still one country, not comparable) | - |
| about 1 Dec 1936 to 30 Jan 1937 (6 copies at war) | 37.1 | 135.8 (165.5 before V18) | **3.7** (4.5 before) |
| about 11 Mar to 30 Apr 1937 (6 copies calm) | 37.6 | 99.6 | **2.6** |

Calm 6 copies are within the 2 to 3 times vanilla aimed for. Vanilla itself is unchanged by V17/V18
(31.0 s against 30.0 to 31.4 s), and its borders, the load of a save and a start are right.

### V18.5: where the main thread waits (6 copies, calm)

`tools/sample_profile.py` with its new raw output (every sample: the round, the thread, the stack), 120 s
from about 30 May 1937 (calm, no table updates), then small scripts that put each round's main-thread
sample next to what the job workers do in the same round (about 55 rounds a second).

**The main thread** (share of its samples):

| Part | Share | What the workers do meanwhile |
|---|---|---|
| frame outside the tick (map, interface, 3D) | 28.9% | - |
| `ai_update` `0x1401ee510`: sleeps | 18.3% | one worker in one country's `ai_theatres.daily` |
| `ai_update`: draws a frame while it waits | 7.0% | the same |
| `ai_update`: own work | 1.4% | |
| supply's hourly update `0x140f4d4c0`: runs a supply job itself | 8.2% | 3.3 of 11 workers on average |
| supply: own work (of it 3.9% waiting in its stage `0x140f39fb0`) | 7.6% | |
| supply: spins for its jobs | 6.2% | 3.3 of 11 on average |
| `HourlyCountryComponentUpdate` `0x1401ee990` | 11.8% | |
| the countries' daily update `0x1401eafe0` | 5.8% | |
| the rest of the tick (weather 0.96%, `0x140cb6cc0` 0.74%, ...) | 1.9% | |
| the nearest tables' hourly walk `0x140f1ed90` (no updates) | 1.6% | |

**The AI.** `ai_update` hands the AI to the job system once an hour as one job; inside it `0x14020cdb0`
is a parallel-for over the countries' AI objects (an atomic counter, chunks), each `CAICore.update_parallel`
(`0x1420d70c0`). A country's AI runs its scheduled parts on hours of its own (the daily part every
24 + random(0..7) hours, the weekly about every 168 + random(0..4), ...). While the job runs, the main
thread draws frames (`0x142297b50`) and yields (`SwitchToThread`). In the 120 s: 242 waits of 7.3
samples on average (about 130 ms; up to 16), and in 89% of their samples exactly one worker is busy,
in `ai_theatres.daily` `0x141146c10` of one country. That worker's time:
- inclusive: `0x1410ea960` -> `0x140d59c70` 59%;
- self: `0x140ef1040` (naval distance, the matrix) 24%, `0x140f16250` 23%, `0x140d0f510` (a state's
  resources) 17%, `0x140d59c70` 11%, `0x1412b9910` 6%.

Correction to V17.4 and V17.7: `0x140f16250` is not a linear search. It is a hash-map lookup (open
addressing with a probe-length byte; 0x18-byte entries, the key an int at +8; the map at +0x28 of the
object at +0x60). Its cost, like the naval matrix's, is cache misses: neither gets much cheaper.

**Supply.** `0x140f4d4c0` runs several parallel-for stages over all of supply's country entries (grain 2
or 1). Its flow-search stage `0x140f39160` searches only for the entries whose index % 24 is the current
hour, about 7 an hour (168 a day). In the samples: 544 batches, each at most a sample or two (about 18
ms); a supply job ran on 1 thread in 43% of the batch samples and on 6 in 36%; 3.3 of 11 workers busy
on average. The hour waits for the largest of its ~7 searches while the other workers are idle.

**Corrected in V20.1:** the flow search does not take index % 24. Counted in game, it runs every hour for
every country that owns a state (168 a day with 7 such countries); only `0x1412bf440` and a 30-slot ring
go by index % 24.

### V18.6: what more the job workers could take (report; nothing built)

Asked: is the main thread waiting on a few big jobs; which of its top items are loops of independent
pieces (read shared data, write only their own result) that could run on the game's job system and be
combined in a fixed order (identical results in multiplayer); the gain and what to patch.

1. **Supply's per-country jobs: a few big ones, but not splittable.** Yes, the main thread waits on the
   largest of about 7 searches an hour (above). Ordering does not help: all of them start at once on 11
   workers. A country's job is one flow search (`0x1412a11e0`, 120 to 145 a day against 168 jobs): a
   single priority-queue search whose result depends on the order it takes equal nodes. Splitting it
   would change ties, so not identical. The lever for supply is fewer searches (V18.7).
2. **The AI's theatre queries: the candidate.** `0x1410ea960` (about 500 calls a day) collects the naval
   base items of the country and its allies (the item lists of V18.1) and, for each, asks `0x140d59c70`
   for the province of a region nearest to the item's province among those the country holds (the
   province getters, the hash lookup `0x140f16250`, naval distances: reads only), then checks the
   answer (`0x140f20210`) and writes the theatre's fields.
   - Independent and read-only, so the queries can be computed as jobs up front and the original loop
     then takes the answers in its own order: the same result.
   - Gain: `0x140d59c70` is 59% of the one busy worker. Spread over about 8 idle workers, that part takes
     about 1/8 of its time, so the job about 50% less, and the main thread's 25% AI wait about half:
     **roughly 10 to 12% less time per calm day on 6 copies**, more at war (more fronts). Vanilla's AI
     wait share is still to be measured.
   - Patch: hook `0x1410ea960` (or redirect its call of `0x140d59c70`): build the same list, run the
     queries with the game's parallel-for (the range `0x142576ac0` and a dispatcher like `0x140f2c5f0`;
     the job system's `0x14255d5d0`, waited for with `0x14255ae80`), then a call-site stub hands the loop
     the precomputed answer for the same arguments and falls back to the call otherwise. A check mode as
     in V18.2.
   - To find out first: whether the loop stops early (then precomputed queries are wasted: count its
     iterations against the list), and that a job may start sub-jobs from inside the AI's job (the game
     does so elsewhere: `0x1401cdba0` waits for sub-jobs inside a job).
3. **The hourly country update** (11.8%):
   - `0x140f8b120` -> `0x140f8ae70` (2.9%): a serial loop over the active countries calling `0x140d1b810`
     (prunes the country's `_ExtraResourceOrigins`, 2.0%) before a parallel stage. Per country, but its
     removals (`0x140d16180`, `0x140d1f460`) may touch the partner's records (trade): independence not
     shown; at most about 1.5%.
   - `0x140760e90` -> `0x140ce6d10` (2.4%): `UpdateUnits()` per country (armies, equipment, combat). Units
     act on each other across countries: no.
   - `0x1401cec70` (2.3%): already a parallel stage (`hourly_parallel`) the main thread waits for.
   - `0x140746e80` -> `0x140f7a8f0` (1.0%): theatre bookkeeping; small.
4. **The daily update** (5.8%): 2.1% already a parallel stage, 1.9% frames drawn inside it, 0.7%
   `country.daily` (events and effects, serial by design): no.
5. **The unit display check** `0x1416b6030` -> `0x1416b6910` (3.9%): runs in the frame's game update
   `0x140bad5c0`, not the tick. Per unit it compares the controllers around the unit's province; probably
   a result per unit, writes not checked yet. At most about 3% of frame time.
6. **Weather** `0x140fa29b0` (0.96%): random-seeded per province, the order matters: no.
7. **The nearest tables' hourly walk** (1.6% in calm: task-force location checks `0x140f18510`,
   `0x140f1a9a0`): small.
8. **Rendering** (28.9% plus the frames drawn inside the waits): the game's drawing, no.

The only sizable candidate is 2 (about 10 to 12% of a calm 6-copy day). Supply's waits are better
attacked by doing fewer searches (V18.7); the two add up (they are different waits).

### V18.7: supply less often for inactive countries: estimate (nothing built)

The owner's idea: a general loader feature by which a mod's script marks countries (or province groups)
as inactive (for example: no human player there, no human ally or enemy), and the loader then updates
their supply less often, e.g. weekly instead of daily. The mark comes from the game state only, so every
machine decides the same and multiplayer stays in sync (all players with the loader and the mod; the
results differ from vanilla's by design).

Estimate from V18.5 (calm 6 copies, 1.66 s per in-game day):
- Supply is 22.1% of the main thread (0.37 s a day). The per-country part (the search batches 14.4%, the
  other stages' waits about 5.5%) is about 20%.
- With 5 of 6 copies inactive and their supply updated 1 day in 7, that part keeps 1 - 5/6 x 6/7 = 29%
  of its work: about 14% of the main thread saved.
- An hour still waits for its largest search: an hour with a big active country stays as long. So
  expect **about 10 to 14% less time per calm day**; at war a smaller share (more of the day is war).
- Vanilla and any mod that marks nothing: no change.

What to patch: the flow-search stage's job (`0x140f39160`'s body, which tests index % 24 against the
hour) and the hourly per-country stages skip a marked country except on its day; the merge into the
per-province totals (`0x140f50be0`) must keep using its last result. Where that result lives and what
else reads it is to be analysed before building.

**Corrected in V20.1:** supply is not updated once a day per country but every hour for every country with
states, so "weekly instead of daily" is weekly instead of hourly, and the whole per-country chain (reset,
fill, build, search) is what a marked country leaves out; V20.2 is the plan built on that.

## V19: the AI's theatre queries computed in parallel (2026-12-06; 1.20.1 `b6eac19f...`)

Measured as V17/V18 (`[diagnostics] game_speed = 1`, console `observe`, top speed, the game started without
the launcher, this PC: 32 logical processors, the game's 11 job workers).

### V19.1: the loop, and the two questions asked first

`0x1410ea960` (one country's theatre update inside `ai_theatres.daily`, V18.5/V18.6 item 2):
- It builds a vector of naval-base items: the country's own (the item list of V18.1, via `0x1407426c0`)
  and its faction allies'. The loop (R15 the iterator, `[RBP-0x61]` the end) takes each item with
  `+0x18 > 0` and asks `0x140d59c70(region = [RSI+0x120], &tag, item province (+0x10), 1)` (the call at
  `0x1410eace4`) for a province; then the province object of the answer and the check
  `0x140f20210(..., 3, ...)`. The first item whose answer passes ends the loop (return 1); with none it
  sets `+0x138 = 1` and returns 0.
- `0x140d59c70` reads only: the region's province list (`+0xb0`, count `+0xbc`), the country's item hash
  (`0x140f16250`, V18.5) and naval distances (`0x140ef1040`, a matrix read). Its only other caller is
  `0x14111a650` (left alone).

**Does the loop stop early (precomputed queries wasted)?** Counted in game: 97% of the loops run to the
end (no answer passes the check). About 520 queries per loop. Batches are kept small at first (16, then
doubling) so an early stop wastes little: queries computed but not asked were 0.08% of those asked.

**Can starting work from inside the AI's job hang?** No, in either design:
- The game's job system: its waiter `0x14255ae80` calls each job's vtable+8 (run it inline if no worker
  took it), then vtable+0x10 (wait; spin in `0x14255afb0`, then `SwitchToThread`). A waiter runs its own
  unstarted jobs, so a job waiting for sub-jobs while every worker is busy runs them itself.
- The design built: own helper threads (min(8, logical processors - 1), started on the first batch, not
  in `DllMain`) take queries from a batch through an atomic index; the calling thread takes them too.
  It waits only for queries a helper has already claimed (they are running), never for unclaimed ones,
  so with every helper busy or asleep it simply computes the batch alone. Own threads rather than the
  game's job workers: the workers are the ones busy with the AI, and the caller's wait never depends on
  them.

### V19.2: `theatre_queries`

`src/plugin_theatre_queries.cpp`:
- The loop's call of `0x140d59c70` is redirected to a thunk next to the game's code that passes the
  loop's position (R15) and end (`[RBP-0x61]`) to the loader's answer function.
- The answer for the item at the loop's position comes from a batch: the next qualifying items
  (`+0x18 > 0`, the loop's own test) from there, 16 the first time in a call, then twice as many up to
  512. A batch is checked against the loop (the item pointer and its province); anything else (another
  flag, a position not in the batch) is asked the game's way.
- A hook on the entry of `0x1410ea960` starts a new call per thread (call number and depth, thread-local):
  a batch is never used outside the call that built it, nor after it returns.
- The loop takes the answers in its own order and runs its own checks, so the result is the game's
  whatever the order the queries were computed in; nothing the queries read is written while the loop
  runs (the AI's parallel update reads game state only).

### V19.3: checked in game

`[diagnostics] theatre_check = 1`: every answer from a batch is also asked the game's way and compared
(`theatre_queries: CHECK ...` on a difference; the game's answer is used).

6-copy save `bench6_1936_11` (1 Dec 1936, wars), 15 windows (150 in-game days):
- 10,843,377 answers checked in 20,869 loops: **0 differed**.
- Per 10 days: 640,000 to 1,020,000 queries in 1,230 to 1,940 loops (97% to the end, 520 queries a loop),
  7,200 to 11,500 batches; computed but not asked 0.08%.
- With the check on, the windows take about as long as without the feature (each query is asked twice):
  windows 2 to 7 129.2 s.

### V19.4: timing

Feature off (`theatre_queries = 0`) against on, the same save, `game_speed` windows of 10 in-game days
(window 1 includes the load and is left out):

| Save | Off | On | |
|---|---|---|---|
| `bench6_1936_11` (wars), windows 2 to 7 | 133.3 s | 137.6 s | no gain (noise) |
| `bench6_1937_05` (1 May 1937, calm), windows 2 to 12, mean | 15.42 s | 14.88 s | **3.5% less** |

- At war the runs part ways: the game is not deterministic across runs (from window 10 or so the
  number of theatre loops and supply searches differs between runs of the same save), so only the
  first windows compare, and those show no difference beyond noise.
- Calm: steady in both runs (144 flow searches a day, about 3,800 theatre loops per 10 days); the on
  run is faster in every window but one.
- Less than V18.5's wait suggested (18% of the main thread asleep while one worker runs a country's
  `ai_theatres.daily`): the queries are 59% of that worker's time, and what remains of the country's
  update (the state resources `0x140d0f510`, the item hash) is still serial.
- Note for measuring: a run whose console `observe` did not register (a human country, research
  popups) was 16% slower and had to be redone; check "Now observing." in the console.

## V20: supply weekly for countries a mod marks inactive (plan, 2026-12-06; 1.20.1 `b6eac19f...`)

The owner's defaults (V18.7 was the estimate):
- **Loader side (general):** a country the mod marks inactive (a country flag set by script) has its supply
  flow search run weekly instead of hourly; everything else unchanged. The decision depends only on game
  state (the flag, the date, the country's index), so every machine decides the same and multiplayer
  stays in sync (all players with the loader and the mod).
- **Mod side (the planets test):** a planet is inactive if no human country, ally of one or enemy of one
  owns states or has units there. Re-checked daily.
- A planet that becomes active again: its countries update supply right away.
- Measure: timing on calm and war 6 copies; play-test that an inactive planet's armies don't have wrong
  supply when you arrive.

### V20.1: supply's hourly update, as it is (corrects V18.5 and V18.7)

V18.5 said the flow search runs for the entries whose index % 24 is the hour. It does not. Counted in game
(`call_counts`, 6-copy save, December 1936):

| Function | Calls per in-game day | What |
|---|---|---|
| `0x140f4d4c0` | 24 | supply's hourly update (from the tick via `0x140f492c0`, `mov dl,1; jmp`) |
| `0x1412b1160` | 10,704 (445 x 24) | resets a country's supply record (800 bytes at supply `+0x120` + index x 800; `+0x1a8 = -1`) |
| `0x1412b10f0` | 10,680 (445 x 24) | the filter: keeps a country that owns a state (`country+0x484`, the count of its state list `+0x478`) |
| `0x1412c1f30` | 168 | builds a kept country's record (its graph; sets `+0x1a8`, the capital's node) |
| `0x1412af910` | 168 | the flow search job (`0x1412b06c0` -> `0x1412a11e0` 138 / its twin `0x14129fe60`) |
| `0x1412bf440` | 7 | expires a country's timed entries, once a day per country (index % 24 == hour) |

The save has 7 countries that own states (6 later, after an annexation). **Every country with land is
rebuilt and searched every hour.** The only once-a-day part is `0x1412bf440` and the 30-slot ring at
`+0x28c` of the per-country object `(supply+0x108)[i]`.

An hour, in order (stage = a parallel-for of the game's job system over a list of country indices):
1. `0x140f3a6d0` -> `0x1412b1160`: every record reset (all 445).
2. `0x140f39620` -> `0x1412b2170(record, ...)`, 3. `0x140f39880` -> `0x1412b51f0(record, supply, entry)`
   (or serially `0x1412aedb0` + `0x1412babe0`): fill the record's supply areas and lists (`+0x40`, `+0x200`).
4. `0x140f39ae0` -> `0x1412b10f0`: drops the countries without states from the list.
5. `0x140f39d50` -> `0x1412c1e20(entry)`: rebuilds the entry's own parts (`+0xa8`, `+0xe8`, `+0x1f8`, `+0x210`).
6. `0x140f39fb0` -> `0x1412c1f30(entry)`: builds the record's graph, arms the search (`+0x1a8`).
7. per-province and other stages (`0x140f3a940`, `0x140f3a470`, `0x140f3aba0`); the sub-items whose id %
   24 is the hour (`0x140f38ca0`).
8. `0x140f38f00` -> `0x1412c0970(record, entry)`.
9. `0x140f39160` -> `0x1412af910(record, supply, entry)`: **the flow search** (V18.5: the hour waits for
   the largest of them).
10. `0x140f3a210` -> `0x140f44ac0`: per province, sums what the countries' records give it.
11. `0x140f393c0` -> `0x1412ae720(record, ...)`: merges the record into the province records (`0xd8` each).
12. serial: `0x1412bf440` and the ring for index % 24 == hour.

### V20.2: the plan

**What is skipped.** For a marked country in an hour that is not its update hour, the whole chain that
recomputes its record is left out: 1 (the reset), 2, 3, 5, 6, 8, 9. Its record keeps the last full
update's result, and 10 and 11 still merge it into the provinces every hour, so its armies keep the supply
of the last full update (not none). Skipping only the search is not possible: 1 empties the record and 3
appends to its `+0x200` list every hour.

**When it runs in full** (all from game state, the same on every machine):
- once a week: the hour where `(days since the start of the calendar + country index) % 7 == 0` and
  `hour == country index % 24` (spread over the week and the day);
- the first hour after the mark is cleared (a planet active again: right away, at the next hour);
- the first hour after the game is loaded or started, and after anything that may have moved the records:
  the record array's address or size changes (a new country), or the country's state count changes since
  its last full update (conquest, annexation, release). A capital moved without a change of states waits
  for the weekly update;
- the country is not marked, or the feature is off.

**The mark.** The country flag `hoi4_loader_supply_inactive` (`set_country_flag` / `clr_country_flag` in
script). Read on the main thread at the start of each hourly update (`0x140f4d4c0` with `dl = 1` from the
tick only; the load's and the tag changes' full updates are never touched): country `+0x110` is its flag
container (`0x140dbf860`: `lea rax,[rcx+0x110]`, the getter `set/modify/has_country_flag` use), the same
layout as the global flags. The skip set is fixed for the hour before the stages start; the per-record
hooks on the workers only read it.

**Hooks:** `0x140f4d4c0` (entry: decide the hour's set; only through the tick's `0x140f492c0`),
`0x1412b1160`, `0x1412b2170`, `0x1412b51f0` (and the serial `0x1412aedb0`, `0x1412babe0`), `0x1412c1e20`,
`0x1412c1f30`, `0x1412c0970`, `0x1412af910`: each returns at once for a record or entry in the set.
Signatures for each; any missing: the feature is off (the game unchanged).

**Checks before trusting it:**
- `loader.log` logs each change of a country's mark; with `[diagnostics] game_speed = 1` the game speed
  line counts the country-hours updated in full and kept.
- In game: a calm planet marked inactive keeps its armies' supply (the supply map mode and the divisions'
  supply status the same as before the mark); a planet that becomes active (a human lands, a human
  declares war) updates within the hour after the daily re-check.
- No exact check mode (as `theatre_check`): the kept record differs from a fresh one by design.

**Mod side (planets test, `tools/make_planets_map.py`):** every state has `hl_planet_<n>` (the generator
already writes it). Once a day (the first country's `on_daily` of the day: `global.hl_supply_day < global.num_days`):
1. `hl_planet_active_<n>` cleared for every planet;
2. every country that is human, or in a faction with a human, or a subject or overlord of one, or at war
   with one (country flag `hl_supply_relevant`): each of its owned states makes its planet active;
3. for each planet still inactive: a division of a human, of a human's ally or of a human's enemy
   standing in a state of that planet (`divisions_count` with `owner`, `allied_with`, `enemy_of`, the
   loader's `military_counts`) makes it active;
4. every country: `hoi4_loader_supply_inactive` set if none of its owned states is on an active planet
   or off the planets (a state without `hl_planet_<n>`, e.g. space), cleared otherwise.
Written as the scripted effect `hl_supply_planets_update` (`common/scripted_effects/
hoi4_loader_planets_supply.txt`) and an `on_daily` that calls it (`common/on_actions/...`).
With no human at all (observe) every planet is inactive.

**Expected gain** (V18.7, corrected by V20.1): supply is about 22% of a calm 6-copy day's main thread, its
per-country part about 20%. With 5 of 6 planets inactive their countries are rebuilt and searched 1 hour
in 168 instead of every hour: about 15% of the main thread saved on a calm day, less at war (supply's share
is smaller there and the war is on the active planet). To be measured.

### V20.3: built (`supply_inactive`), and what differed from the plan

`src/plugin_supply_inactive.cpp`, the hooks of V20.2 plus two (12, all by signature; any missing: the
feature is off). At the hourly entry (tick only, `dl = 1`) the main thread reads every country's mark and
state count and fixes the hour's skip set (per record index, and a sorted list of entry pointers); the
hooks only look it up. A country is updated in full when unmarked, when it has no state, at the first hour
after a load or after the arrays moved or resized, when its state count changed, at the first hour after
its mark appeared or was cleared, and once a week (`(day + index) % 7 == 0` and `hour == index % 24`).

**The country flag container is not at +0x110.** The plan took `FUN_140300ac0` for a country flag effect;
it is a character's (`FUN_14057dbb0` is the scope's character, its handle at scope `+0x50`, as
`kCodeCharacterFlagEval` notes), so the first build read a character-shaped container in the country
object and never saw the mark (the script had set it: `hl_supply: PLA inactive` in game.log, no mark in
loader.log). A probe that searched the country object for the flag's token found it through the pointer
at country `+0x230`, and the code agrees: `0x140276ff6` reads `mov rcx,[rax+0x230]` and calls the flag
lookup `FUN_140d21700(flags, token)` (`kSigCountryFlagsUse` now; the offset is read from it).

**The planets' spaceport docks.** Each planet's country also owns its spaceport dock states (flag
`hl_port_<k>`, no `hl_planet_<k>`); counted as "no planet" they made every country active. The script
now takes `hl_planet_<k>` or `hl_port_<k>` as planet k (the Death Star's states stay "no planet": active).
It logs each planet's and each country's change to game.log (`hl_supply: planet 4 active`, `hl_supply:
PLA inactive`).

**Two more stages had to be left out: the plan's list was not complete.** Measured with the marks
working, the feature was slower than off (22-30 s per 10-day window against 13 s). Two stages that V20.1
did not list also run every hour for every country, and both rely on what the left-out reset does:

- `FUN_1412b62d0(entry, supply + 0x138)` (its own stage, `FUN_140f441b0` / `FUN_140f511e0`): from the
  record's supply areas (`+0xb8`) and the search's result it refills the entry's `+0xe8` and **appends** the
  deliveries to the record's `+0x100` (40-byte items, count `+0x10c`; `FUN_1412b4d10`), which
  `FUN_1412bb870` then enters into their targets' tables, serially on the main thread (`FUN_141aa1090`, a
  sorted insert). The reset empties `+0x100`; with the reset left out the list grew by the same deliveries
  every hour: 255,000 to 2,400,000 items per planet country after a few weeks (about 60 normally), and
  `FUN_1412bb870` / `FUN_141aa1090` took a third of the main thread. Now left out with the rest
  (`kSigSupplyDeliveries`); the list stays at 45-90 items.
- `FUN_1412bc170(entry, supply + 0x120)` (serially from the hourly update, `0x140f4f951`): for each of the
  entry's units (`+0x38`, 16-byte items) its convoy demand in the country's convoy pool (country
  `+0x1200`; `FUN_141bb4c50` -> `FUN_140d1de40` -> `FUN_1410abf40`, which rations through `FUN_1410ab7a0`
  when the demand exceeds the convoys) and its entry in the list of the supply area it stands in (record
  `+0xb8`, area `+0xb8`, 48-byte items by tag). With the records kept and this step still run, the hourly
  update crept up over the months (all planets marked: 1.8 s per 10 days at the start, 2.5 s after 160
  days, against a flat 3.6-3.9 s with nothing left out): late in the run the rationing path was 4.1% of
  the main thread, 0% with nothing left out. Now left out for a kept country too (`kSigSupplyUnits`); the
  hourly update stays at 1.4-1.6 s. Its units keep the convoys of the last full update.

The second one has a consequence for the mod: the step also enters a unit into the supply area of
whoever owns the ground it stands on. A marked country's division on an active country's ground would
miss that entry until its weekly update. So the planets script marks only a country that has no state
**and no division** on an active planet (`any_state = { ... divisions_count = { owner = PREV count > 0 } }`).
MODDING.md says the same for any mod: mark a country only where none of its units stand on active ground.

### V20.4: measured

**How.** The game speed line (`[diagnostics] game_speed = 1`) now also gives the time spent inside the
hourly update per window (`the hourly update 1.55 s`, QueryPerformanceCounter around `FUN_140f4d4c0`).
The baseline was a temporary build that decided and logged the same marks but left nothing out (same mod,
same saves); A and B alternated, nothing else running. Windows are 10 in-game days at top speed; the
first window (loading, first full update) is left out.

| Save, mode | Countries kept | Window, off | Window, on | Hourly update, off | on |
|---|---|---|---|---|---|
| calm `bench6_1937_05`, observe (all 6 planets inactive), windows 2-17 | 99% of country-hours | 15.27 s | **13.33 s (-12.7%)** | 3.88 s | **1.55 s (-60%)** |
| calm, human on planet E (4 of 6 kept), windows 2-11 | 66% | 14.41 s | 14.62 s (noise) | 3.84 s | 3.62 s (-6%) |
| war `bench6_1936_11`, human (4 of 7 kept), windows 2-8 | 57% | 17.86 s | 17.83 s (none) | 3.69 s | 3.41 s (-8%) |

**Why the human runs gain nothing.** V20.2 expected about 15% on a calm day; it took supply's share of the
main thread and scaled it by the countries left out. But the per-country stages are parallel jobs and the
hour waits for the largest of them (V18.5). On the test map each planet is one country (a whole world
copy), so with a human on a planet its country is active and its search is the hour's critical path;
leaving the other four out frees worker time, not main-thread time. Only when the largest countries are
kept too (observe: all of them) does the hour shorten, and then by 60%. On a map with many countries per
planet (more search jobs than cores) leaving the calm ones out should shorten the hour as well; not
measured here.

**Not explained.** In the human runs with the feature on the windows rose by about 1 s over 100 days (13.9
to 15.0 s; three runs) while the hourly update did not (3.4 to 3.8 s, as off), and off stayed flat. Profiles
early and late show no function that grows, on the main thread or the workers; the main thread's samples
where it was not running rose from 1% to 6.5%. Left open.

**Arrival (play-tested, final build).** Calm save, human on planet E, 10 days run (PLA kept for a week),
paused, `tag PLA`, supply map over PLA's ground and two PLA divisions' tooltips (supply 100%, stored
150%). Two days on: the daily script logged `hl_supply: PLA active` and the loader `PLA active again`
(PLE and PLF, now without a human, marked); the supply map differs in 0.10% of its pixels (the animated
routes), the divisions' supply is unchanged. A planet whose countries were kept for a week shows the same
supply when a player arrives as one updated every hour.

## V21: the AI's state resources looked up once per sum (2026-12-07; 1.20.1 `b6eac19f...`)

Measured as V19/V20 (`[diagnostics] game_speed = 1`, top speed, the game started without the launcher, this
PC: 32 logical processors, the game's 11 job workers). Ten read-only agent reviews of the V17 to V20
profiles (2026-12-07) all named this the most certain remaining gain that leaves the game's results exact.

### V21.1: a fresh war profile

`bench6_1936_11` (6 copies, wars), human mode, all current features on, 60 s sampled from window 1
(`raw_war_now.txt`, 3,011 main-thread samples). Windows 2 to 7: 21.4, 19.2, 19.5, 17.3, 17.5, 16.7 s
(1.7 to 2.1 s a day, as V18.4 after later fixes). Main thread, inclusive, the loader's hook frames removed:

| Part | Share | Inside |
|---|---|---|
| the tick `0x1401f53d0` | 57.2% | |
| - hourly update `0x1401ee990` (`preHourlyUpdate`, `hourly_parallel`) | 22.7% | theatre rebuild `0x140f75440` (`theatremanager.endbundle`) 5.8%; frames drawn from inside the tick 5.0%; `UpdateUnits` `0x140760e90` 3.7%; `0x140f8ae70` 2.7% (the prune `0x140d1b810` 1.3%) |
| - supply's hourly update `0x140f4d4c0` | 19.1% | flow search `0x140f39160` 7.2% |
| - `ai_update` `0x1401ee510` | 11.0% | waiting for the AI's jobs (`SwitchToThread`) 5.4%; frames drawn from inside 5.0% |
| - `0x1401eafe0` | 4.1% | |
| frame work outside the tick | about 37% | `0x140e8f060` 13.2% (`0x140bae350` 10.3%), drawing `0x1402b9540` 7.4%, `0x140bad5c0` 6.9% (visibility `0x1416b6b50` 2.7%), `0x1402b6ac0` 3.2% |

While the main thread waits in `ai_update` (175 sampled rounds), about one worker is busy, the rest idle:
the state resource sums (`0x140a26000`: the record scan `0x140d0f510` 0.20 threads, `0x1412b9910` 0.12)
and the theatre queries (0.15). So the AI's longest country job, not the AI's total work, is the wait.

Frames (about 10% drawn from inside the tick, about 37% outside it) are the largest part left at war,
then supply (19%, active countries) and the theatre rebuild (5.8%).

### V21.2: the state resource sum

`0x140a26000(state, sums, tooltip, resource filter)` adds up a state's resources: for each resource type
(from index 1) `0x140a20750(state, &out, resource, 3, base, tooltip)`, then `0x140a25d00`, into `sums`.
`ai_theatres.daily` (`0x141146c10` -> ... -> `0x1410e2bd0`, the call at `0x1410e30ad`) calls it for every
state of an area; it has 10 callers in all.

`0x140a20750`, per resource type:
- `country = 0x140c09940(state + 0xcc)` (the controller), then `rec = 0x140d0f510(*(country + 0x11f8),
  state)` (the call at `0x140a20996`): a leaf, a linear scan of the list at `+0x710` (count `+0x71c`) for
  the pointer whose `+0x80` is the state; null if none.
- with `rec` and flag bit 1: `0x140d0e440(rec, &tmp)` (at `0x140a209b1`): reads `rec + 0x80` (the state),
  `0x141205e60` and a modifier `0x140a25a10`; fixed point, 100000 = 1.
- with `rec` and flag bit 2: `0x140d15ef0(rec, &tmp)` (at `0x140a20ad9`): through the state's controller
  `0x140737440` and `0x1412b9910(x, &v, state)`; `(v > 0 ? a global : 0) + 100000`.

None of the three depends on the resource type, so each sum asks the same three questions once per
resource type. With one country per planet the controller's list is long: in the critical AI worker
`0x140d0f510` was 38% to 42% and `0x1412b9910` 16% to 18% (agent counts on `raw_late2b`/`raw_calm6`).

### V21.3: `ai_state_resources`

`src/plugin_ai_state_resources.cpp`, hooks on the four functions (signatures `kSigAiStateResourceSums`,
`kSigAiStateRecordFind`, `kSigAiStateRecordFactorA/B`):
- The sum's hook keeps a per-thread depth; the outermost call clears the thread's memo on entry and on
  return.
- Inside a sum, each of the three keeps its last answer, keyed by its arguments (list and state; record;
  record), and returns it when asked again with the same arguments. Outside a sum (the other callers of
  the three) they run as before.
- Nothing is kept across sums or shared between threads; within a sum nothing the three read is written
  (the AI's parallel update reads game state only), so the answers are the game's.
- `[diagnostics] ai_resources_check = 1`: every remembered answer is also computed the game's way and
  compared (`ai_state_resources: CHECK ...` on a difference, at most 20 lines; the game's answer is used).
  The game speed line counts sums, lookups and remembered answers.

### V21.4: checked in game

`bench6_1936_11`, check on, 5 windows (50 in-game days): about 600,000 to 830,000 sums and 7.6 to 10.8
million lookups per 10 days, 86% of them remembered; **36,596,160 remembered answers checked, 0
differed**.

### V21.5: timing

Feature on against off (`ai_state_resources = 0`), check off, run one after the other, `game_speed`
windows of 10 in-game days (window 1 includes the load and is left out):

| Save, mode | Off | On | |
|---|---|---|---|
| `bench6_1936_11` (wars), human, windows 2 to 7 | 123.1 s | 105.7 s | 14% less (V21.1's run, built before the feature: 111.6 s) |
| `bench6_1937_05` (calm, every planet marked inactive), `observe`, windows 2 to 12, mean | 14.94 s | 13.53 s | **9.4% less** (median 14.4 against 12.9 s) |

- At war the runs part ways (V19.4), and the off run here was slower than V21.1's run without the
  feature, so the war gain is between 5% and 14%.
- Calm: windows 2 to 7 are 16% less (73.5 against 87.4 s); windows 9 to 12 of the on run were slower
  (15.1 to 16.2 s) together with supply's hourly update (1.45 to 1.92 s), the same in both runs' late
  windows within noise.
- More than the agents' 4% to 7%: the sums are in the AI's longest country job, which the main thread
  waits for (V21.1), so the time saved comes straight off the wait.

What is left, by the war profile: frames (pacing; the largest), supply for active countries, the theatre
rebuild `0x140f75440` (5.8%), the hourly prune `0x140d1b810` (1.3%, exact).

## V22: several in-game hours per frame at the top speed (prototype, 2026-12-08; 1.20.1 `b6eac19f...`)

All ten agent reviews (V21) ranked frame pacing first: at the top speed frames and hours alternate one to
one, and the frame outside the tick is 29% to 37% of the main thread (V21.1).

### V22.1: how the game paces hours

- The in-game update `0x140e44d40` calls `0x1402068d0(game state, frame seconds)` once per frame (at
  `0x140e46aea`). It divides the frame time by the speed's divisor (table `[0x1433ec500]`, count
  `[0x1433ec50c]`; with none the built-in 2.0, 0.5, 0.2, 0.1, 0.0) into the accumulator at game state
  `+0x4b8`, and when it reaches 1 (and `+0x4c0`, paused, is 0) posts a tick command (0x28 bytes, built by
  `0x140f87a20`, queued with `0x1422c79f0`). Game state `+0x4bc` is the speed. At the top speed the divisor
  is 0: a tick every frame.
- The next frame's session update `0x1401b3be0` runs the command pump `0x1422c9c20`, which takes every
  queued command and executes it. The tick's execute `0x140f88c10` (it ignores its `this`) runs the hour
  `0x1401f3670(game state [0x1433e3b30])` unless the session object's `+0x30` (`0x1407774c0`) is `0xb`, then
  the multiplayer lag check (game state `+0xf8` the players, count `+0x104`).
- Inside a long hour the game draws frames itself: `0x1402bacd0`, called between the tick's stages, draws one
  (`0x142297b50` -> `0x140e44d40`) when 0.05 s have passed at the top speed (table `0x1427b8160`).

### V22.2: `ticks_per_frame`

`src/plugin_ticks_per_frame.cpp`, off unless `[ticks_per_frame] budget_ms` is set (`max_ticks`, default 24):
- A hook on the hour `0x1401f3670` (the execute is `engine_events`' `ev_hourly_tick` hook, and the loader
  allows one hook per function; hooking the hour keeps the extra hours inside that window too). After the
  game's hour it runs further hours, one after the other, while less than `budget_ms` have passed since the
  first, up to `max_ticks`, and only while: the game state is the same, not paused, at most one player
  (`+0x104`), the speed's divisor is 0 (the top speed, computed as `0x1402068d0` does) and the session's state
  is not `0xb` (the execute's own check). A frame drawn inside an hour that runs the pump again passes
  through (depth).
- The hours are the game's own, in the game's order; only the frames between them are left out. The frames
  inside the hours (`0x1402bacd0`) stay, so the screen still updates about 20 times a second.
- Signatures: `kSigTickExecuteHour` (the execute, +0x113 from its start; the session, the state call at
  +0x1a and the hour's call at +0x27) and `kSigTickPoster` (the speed table at +0x2f and +0x46).
- The game speed line counts hours and frames.

### V22.3: measured

`budget_ms = 100` against 0, the same build, one run after the other (window 1 includes the load and is
left out):

| Save, mode | Budget 0 | Budget 100 | Hours per frame | |
|---|---|---|---|---|
| `bench6_1937_05` (calm), `observe`, windows 2 to 12, mean | 12.68 s | 10.25 s | 3.6 to 4.0 | **19% less** |
| `bench6_1936_11` (wars), human, windows 2 to 7 | 108.2 s | 96.6 s | 2.2 to 3.0 | **11% less** |

- Calm: 1.03 s per in-game day (vanilla map 0.63 s). In several windows both runs made exactly the same
  number of AI state sums (V21), so the game runs the same and only the frames are fewer.
- At war hours take longer, so fewer fit in the budget.
- Checked by hand (war save, budget 100): space pauses at once (22:00 before the key, 06:00 the next day one
  second later, then still); at speed 4 a whole window was 240 hours in 240 frames (the game's pacing).
- Not yet checked: events that pause the game (with several hours per frame, more than one can fire before
  the pause), autosave, the end of a game, multiplayer (left to the game: never with more than one player).


# Part W: the map generator (`tools/mapgen`, 2026-12-19; 1.20.2.1 `1f8da1cc...`)

`tools/make_random_map.py` (CLI) and `tools/mapgen/` write one new random world as a map mod: geography,
provinces, states, countries, regions, history, the map lists and textures, all from one settings JSON
(`mapgen_settings.json` in the mod; the same seed gives the same map). Generated mods are never committed.

## W1: the width spike (2026-12-19)

- Steam updated the game to 1.20.2.1 on 2026-12-18 (`hoi4.exe` sha256 `1f8da1cc121c...`). The loader only
  knows 1.20.1 (`b6eac19f...`): its engine tier switches itself off ("hash not supported"), so `large_map`
  and `province_limit` do not run. `tools/check_signatures.py` on a copy of 1.20.2.1: 751 ok, 3 fail
  (`kSigConversionCost`, `kSigEvShipSunk`, `kSigProvinceIndexRead_140e957a2`). Maps above vanilla's limits
  wait for that port.
- 7168 x 2048 without the loader stops at Executing History (the 50 MiB map buffer of T8: 7168 * 2048 * 4
  bytes is over it). 7168 x 1792 (51,380,224 bytes, under 50 MiB) with 4,008 provinces and 6 countries:
  loads, the game starts, runs at the top speed (1936.1.1 to 1936.11.29 in about two minutes), borders and
  the strategic regions draw, a division moves along a path the game found, the supply map mode shows hub,
  state and railway supply, and the east-west seam draws joined. Not tested yet: fleets (no navies are
  generated yet). **The width is not limited by the engine below the map buffer.**

## W2: what crashed on the way (all three fixed in the generator)

| Symptom | Cause | Fix |
|---|---|---|
| Access violation at `0x140d59700` when pressing Start | A land province that touches the sea only at a pixel corner. The game counts corner contact (it marks the province coastal), then looks up the sea province of its port (province data `+0xb8` -> `+0xc8`), finds 0 and dereferences the null result. Vanilla has 21 corner-only pairs, 5 land-sea ones, all between provinces that also touch the sea along an edge. | `graph.fix_corners`: every 2x2 block whose four sides all differ gets one pixel of a side neighbour in the block (same land/sea/lake kind preferred, never a province's last pixels), repeated until none are left (225 on the spike map, seam included). |
| Access violation at `0x140a27180` (from `0x141a636a5`, which names `TUT_MOVE_CAMERA` and `STATE`) when the game starts | `tutorial/tutorial.txt` points at state 550 and provinces up to 12856; the game sets the tutorial hints up at every start, tutorial or not, and does not check the state. | The generator writes its own `tutorial/tutorial.txt`: vanilla's with every state set to the first coastal state and every province to that state's provinces. |
| `Failed allocate data buffer` (twice) in error.log | Not the map: the same lines appear with other mods on the vanilla map (crash folders of 2026-12-14). | None needed. The generator's DDS headers now match vanilla's byte for byte anyway (`mapgen/dds.py`: linear size and no bit count for DXT5, one mip level for the uncompressed colormap, the full mip chain for `fow_rgb_waterspec_a`); Pillow's own headers differed. |

Ways in: the crash folder's stack (`PHYSFS_swapULE64 + n`, exported at RVA `0x20f750` in 1.20.2.1) to
addresses; a Ghidra project without analysis on a copy of the exe (`DecompileAt`, `SiteContext`); then a
variant of `tools/crash_trace.py` that reads the registers and memory at the fault.

## W3: sea nodes

As V14.1: a node is a sea province or a coastal land province; lakes are not nodes. Vanilla: 3,133 + 2,362
= 5,495. The generator's estimate and its check against 65,534 count the same way (`sea_nodes` in the
summary), and the naval table is N(N+1) bytes.

## W4: policy for vanilla script content that names states, provinces or tags

**Decision: keep vanilla's scripts (focus trees, events, decisions, on_actions, AI strategies, scripted
triggers) and only check that the game does not crash. Override a vanilla file only where it crashes the
game or measurably costs speed, each such file listed here.**

- Why not neutralize everything: that means empty overrides for thousands of vanilla files (or
  `replace_path` on whole folders the engine also needs for core mechanics); the mod would break on every
  game update, and vanilla content that does not name the map keeps working (generic events, decisions,
  the AI). Vanilla's countries have no land on the map, so their own focus trees and events mostly never
  run.
- What it costs (spike, two minutes at the top speed): error.log grew by about 15,000 lines. 56% is one
  scripted trigger (`ROM_scripted_triggers.txt` `all_claimant`: "Invalid state"), then `CHI_decisions.txt`
  and `PRC.txt` event targets, `is_controlled_by` on missing states, AI strategy parse errors (`state =`,
  `strategic_region =` with unknown ids), portrait files that name vanilla continents.
- Overridden so far: `tutorial/tutorial.txt` (remapped, W2). Planned: continents get vanilla's keys
  (europe, north_america, ...) so the portrait files parse.
- To measure in the speed tests: whether the error spam costs time. If it does, the worst files get empty
  overrides (the generator writes them; nothing is hand-maintained).

## W5: unit stacks

Vanilla's `unitstacks.txt` per province: kinds 0, 9, 10, 21, 38 at the province; per neighbour (in id
order, at most 8) kinds 1..n and 22..21+n, sea provinces also 11..10+n and 30..29+n; coastal land 19 and 20.
12,820 of vanilla's 13,282 provinces follow it exactly (the rest have one or two entries more or fewer). The generator writes that
pattern, the per-neighbour entries half-way to the shared border.

## W6: rivers, lakes, straits, fleets, continents (2026-12-19)

- Vanilla's `rivers.bmp` (palette indices): 255 land, 254 water; 0 a source (317, each with exactly one
  river neighbour), 1 a join (250: a tributary's last pixel, two river neighbours, one of them the river
  it joins), 2 a split (14); widths 3 (narrowest, 35,104 pixels, most sources start on it), 4, 6, 7, 9, 10,
  11 (widest); 5 and 8 unused. River pixels connect at their sides; 598 river ends touch the water with no
  marker; 272 pixels have three river neighbours (junctions). The generator draws rivers along a lattice
  of nodes at least 4 pixels apart (a priority flood from the water gives each land node its downstream
  neighbour; a river is an edge with enough catchment), so two rivers touch only where one joins another.
- Lakes in vanilla: 126 lake provinces, 118 of them inside states. The generator's lakes are small
  enclosed seas and lakes grown in low inland basins; they are in strategic regions but not in states.
- `adjacencies.csv` in vanilla: 151 `sea` lines (straits; the canals are `sea` lines through a land
  province with an adjacency rule), 93 `impassable`, the list closed by `-1;-1;;-1;-1;-1;-1;-1;-1`.
- Fleets: vanilla's Romania is the pattern (`set_naval_oob` chosen with `has_dlc = "Man the Guns"`; with
  it a `create_equipment_variant` of `ship_hull_light_1` in the country history and ships naming
  `version_name`; without it `destroyer_1`). In game (Man the Guns on): the fleet appears docked at the
  naval base, its ships read "Early Destroyer (Mapgen Destroyer)", and it sails to a sea zone.
- The portrait files (`portraits/*.txt`) have a block per continent by vanilla key; a block for a
  continent not in `map/continent.txt` is a parse error ("Unexpected token: continent"; seen for `asia`
  and `middle_east` on a map with three continents). continent.txt now always lists all seven vanilla keys (extra
  continents after them), the generated names replacing their localisation.
- `--validate` on vanilla 1.20.2.1: 0 errors, 4 warnings (21 corner-only pairs, 4 river pixels against
  the rules, 23 sea regions without `naval_terrain`, 8 provinces without unit stacks). It takes about 5 s.
- Rivers: where two tributaries reached the same lattice node, its pixel had four river neighbours (seen
  twice on a 90k map). Now one tributary joins a node; another one there is left out with everything
  above it.
- In game on 1.20.2.1 (no loader): the default 15,103-province map (5632 x 2304) loads to the main menu
  with no portrait or continent errors in error.log; the earlier "Unexpected token: continent" is gone.
  A game as the largest country (162 states) starts; the bookmark lists the seven largest; borders,
  rivers, weather and divisions show. Unpaused at top speed it ran from 1 Jan to 25 Oct 1936 in two
  minutes without a fault. error.log: 3,539 lines, 3,519 of them one vanilla line
  (`common/decisions/PRC.txt`: invalid event target `WTT_communist_china`), the rest the usual mod and
  entity lines; none points at the map (the W4 policy holds).
- Generation times (one core): 15k 50 s, 30k 57 s (8448 x 3072), 90k 199 s (14592 x 5376, validation
  63 s of it). All validate with no errors.

## W7: terrain from relief and climate (2026-12-20)

- Before: land height was a dome per continent (a radial mask plus noise), and terrain was ranked by
  height, so every large continent had a mountain core ringed by hills, and climate was plain noise.
- Now: the coastline is made as before; land height is a small rise inland plus mountain ranges
  (ridged value noise, 4th power, so crests are narrow) masked by low-frequency belts. Temperature:
  latitude (the middle row is the equator) minus height, plus wandering noise. Moisture: a sweep along
  each row in the prevailing wind, refilled over water, lost with distance (length 0.18 x map width)
  and where the land rises (rain shadow), times a latitude band (wet tropics and temperate belts, dry
  subtropics and polar band), plus large-scale noise so deserts and forests are not horizontal stripes.
  Terrain shares are still met by ranking, on scores from these fields.
- Heights against vanilla's heightmap (value by province terrain, median / 90th percentile): vanilla
  plains 102/122, hills 115/139, mountains 129/172; generated (seed 11, 15k) plains 113/118, hills
  121/128, mountains 140/163. The first version had plains at 139 and mountains at 160: a plateau.
- Geography takes 7.8 s instead of 5.6 s on the 15k grid (2816 x 1152). 15k and two 4k maps validate
  with no errors. In game (15k, no loader): the map loads and plays; desert, forest, plains, urban and
  rivers show; error.log has nothing about the map.

## W8: importing Azgaar maps; resources; anarchy and theocracy (2026-12-20)

- Azgaar's Fantasy Map Generator 1.163 full JSON export (`pack`, `grid`, `nameBases`): the owner's map
  Isabelaña, 1878 x 921, 5,663 pack cells (4,075 land), 29 states, 199 provinces (1 to 234 cells,
  median 13), 828 burgs (29 capitals, 66 cities, 515 towns, 216 villages, 2 forts), 205 rivers as cell
  lists, 700 routes (23 roads, 483 trails, 194 sea routes), 71 goods of which deposits in 114 cells (oil
  3, iron 3, coal 4, clay 6, tin 2, copper 2), development 0..45 per cell. Heights 0..100, land from 20,
  metres (h - 18)^2. Only 19 land cells are unowned.
- The cells are too coarse for provinces (4,075 land cells against vanilla's 10,154 land provinces), so
  the cells are drawn onto the coarse grid (ImageDraw polygons on an 'I' image, then a mesh warp of half
  a cell) and provinces are grown as for a generated map, but on keys class + 4 x zone (zone = Azgaar
  province): no province crosses an Azgaar province border, and the HoI4 states (partitions of each
  Azgaar province by `provinces_per_state`) follow Azgaar's borders exactly. Zone pieces smaller than a
  province join the zone they touch most.
- Heights: the first mapping (elev = metres / 3000) gave mountains a mean heightmap value of 170
  (vanilla 129). Piecewise now: 0..400 m to 0..0.1, 400..1,100 m to 0.1..0.2, above that 1/9000 per metre.
  Isabelaña at 15k: plains 101, hills 114, mountains 134 (vanilla 102, 115, 129). Azgaar's relief is
  smooth domes, so hills ringed every range evenly; the hill and mountain thresholds now vary with
  noise (hills by up to about 50%).
- Map size: 15k provinces at Azgaar's aspect rounded to 5376 x 2560 (52.5 MiB, needs `large_map`).
  `config.derive` now takes the largest size near the aspect that stays below the 50 MiB buffer when the
  rounding alone pushed it to or over it (the buffer holds width x height x 4 bytes, T8; the 16 MB
  texture file limit is not reached).
- **A map of exactly 50 MiB crashes.** The first fit allowed equality: 5120 x 2560 (52,428,800 bytes, the
  buffer's size exactly). In game (1.20.2.1, no loader) it crashed 16 s after start, during the database
  load (after the state categories), `EXCEPTION_INT_DIVIDE_BY_ZERO` at PHYSFS_swapULE64+21208028, called
  from a worker thread; error.log had nothing. Bisected: without the new ideology files it still crashed;
  the random 4k map from the same code reached the main menu; the same import at 4864 x 2560 (one step
  smaller, same content) reached the main menu and played. Above the buffer a map only stops at
  "Executing History" (V-part 7168 x 2048), so equality is a case of its own. The fit, the estimate and
  the validator now need width x height x 4 < 50 MiB; Isabelaña's derived size is 5632 x 2304 (49.5 MiB;
  the extra width is ocean at the sides). Not looked into further (address for orientation only).
- In game (the 4864 x 2560 copy, then the user's mod regenerated at 5632 x 2304): the bookmark lists the
  Azgaar states by full name ("Thearchy of Malmia", "Rainaldienese Trade Company"); Malmia shows
  ideology Theocracy, its icon, ruling party Theocracy and Anarchy in the popularity list; the capital
  Passagem is urban with VP 15; Azgaar's province names on the states (Urseira, Herdade de Rodrigo);
  rivers, railways (level 2 in the capital state), infrastructure 4, a resource; five months at speed 5
  in a minute with the AI deploying. error.log: only vanilla scripts about missing countries (PRC
  decisions) and the known `Failed allocate data buffer` pair (T-part).
- Two fixes from the test: leader names had digits ("Fa77a Sha78a"): the name maker appended a number
  once a culture's one-syllable words were used up (29 countries x 20 first names); it now takes a
  syllable more instead (maps that never ran out keep their names). The group descriptions (`<group>_desc`,
  shown as Government) were sentences and overflowed the panel; vanilla has a short regime name there
  ("Totalitarian Regime"): now "Stateless Communes" and "Clerical Regime", the sentences on the leader
  types.
- Result (seed 5, 15k, at the first fit's 5120 x 2560): 14,722 provinces (10,413 land, 4,031 sea, 278
  lake), 1,166 states, 29 countries, 1,442 railway lines (29 from roads at level 2), 86 naval bases, 134
  urban provinces; validator 0 errors, 0 warnings; 80 s. The import is also tested through the page. At
  5632 x 2304 (the user's settings): 13,947 provinces, 45 s.
- Resources (every map): vanilla 1.20's totals per land province and share of states that have each
  (history/states: steel 2,622 in 170 states, chromium 1,435 / 95, coal 1,466 / 153, tungsten 1,357 / 84,
  aluminium 1,205 / 96, oil 1,213 / 85, rubber 1,034 / 45), placed by terrain weights times clusters
  times a random factor; an import's deposits always get theirs. Isabelaña: steel 2,828 in 197 states
  for 10,920 land provinces.
- Ideologies: vanilla has an `anarchism` leader type under neutrality, so the new groups are `anarchy`
  and `theocracy`, each with two leader types, `ai_neutral`, written only when a country has one. The
  icon sprites are `GFX_ideology_<group>_group`; anarchy points at vanilla's anarchism.dds, theocracy at
  a 68 x 64 BGRA picture drawn over vanilla's non-aligned badge. Popularities: ruling party
  100 - 5 x (ideologies - 1), the others 5.

## W9: less like a grid: borders, rivers, relief, trees, cities; fewer resources (2026-12-21)

The owner's look at Isabelaña in game (screenshots): rivers straight or in right angles, cities all
round, a forest ending in a straight line, no trees on open land, the map flat, too many resources,
countries under the main menu's title band, province borders too sharp.

- Province borders: growth counted 4-neighbour steps (plus integrated jitter), so borders were the
  straight and 45-degree runs of the L1 metric. `provinces.grow` now gives each cell the seed nearest in
  straight line in a space bent by noise (`bent_positions`: cell positions moved by 5 octaves, about a
  third of a province at roughness 0.5); labels still spread through 4-neighbours, so a province stays
  connected and inside its class and zone. Azgaar's straight cell edges get a second, finer bend (a
  third of the first tile).
- Rivers: the lattice lines (step 5 px) were drawn as they are. Now the lattice is coarser (step
  sqrt(land px) / 2, at least 8: 10 px), each river (main stems from the water up, then tributaries,
  downstream first) is a curve: lattice points smoothed (1-2-1 three times), Catmull-Rom every half
  pixel, a sideways offset of two waves (amplitude 0.25 to 0.38 of a step, wavelength 2 to 3.2 steps),
  traced into a 4-connected line with loops and touching bends cut out. It ends at the water, or joins
  the first river it touches: through a pixel beside exactly one river pixel (with at most two river
  neighbours, not a marker), or for a diagonal first contact through one connector pixel. A tributary
  whose main river meandered away is led straight to the nearest river pixel within 2.5 steps. Others
  are left out. Isabelaña's test copy: 191 courses, 155 drawn (77 to the water, 78 joins); first try
  98 (85 ended dry, 46 diagonal contacts refused because the connector check counted the target river's
  own diagonal pixels). One join marker touched the tributary's own line (the connector did not check
  it); the validator found it.
- Relief, measured (`|height - 16 px box blur|` mean, per terrain; world_normal R std on land):

  | | plains | forest | hills | mountains | normal map |
  |---|---|---|---|---|---|
  | vanilla | 1.77 | 1.28 | 3.05 | 3.70 | 17.3 |
  | before | 0.28 | 0.23 | 0.38 | 0.71 | 2.4 |
  | now | 1.33 | 1.30 | 2.73 | 4.36 | 17.2 |

  The heightmap adds fbm bumps (6 octaves from w / 40 cells) and ridged noise, both scaled by a
  per-terrain roughness (plains 100 of 255 ... mountains 255); the normal map's slope factor is 11 (was 4
  in effect). The detail pushed some land below the floor, which a hard cut left as flat patches that
  looked like lakes: hollows below 99 are now compressed to a quarter (no land pixel below 96).
- Trees: vanilla's trees.bmp has on forest 6 (64%), 5 (16%), 28 and 29 (7% each), none 6%; on plains
  0.3% clumps (3, 5, 2). Now forests 6 and 5 with about 15% gaps, jungles 28 and 29, and clumps on 3.5% of
  plains, 3% of hills, 6% of marshes. Azgaar biome edges are ragged: a cell takes the biome of a point
  moved by noise (up to 1.6 Azgaar cells).
- Cities: discs before. Now lobes (two or three sine terms of the angle) and a noise edge, by
  population; capitals, cities and the largest fifth of the towns (all towns gave hundreds of spots).
- Resources: setting `resources`, default 0.35 (amounts and the number of states both times it).
  Isabelaña: 177 of 966 states have any.
- Title band: first tried as more ocean at the top (8% of the height, 4% at the bottom). With it the
  derived size needed up to 1.3 times the 50 MiB buffer, past the fit's 1.1 limit: it came out 5120 x
  2816 (57.7 MB, needs `large_map`); the fit now takes up to 1.3 times (provinces up to about 25%
  smaller). In game the band still covered the north: it is the `frame_border_entity` and
  `frame_border_logo_entity` of `map/ambient_object.txt`, which the generator copied from vanilla, at
  z 2190 and 2130 (142 and 82 above vanilla's 2048 rows). On the 2304-row map they stood 114 rows inside
  it. The generator now writes them at the map's height plus vanilla's distance (x scaled by width / 5632,
  ambient water objects dropped: they stand at vanilla's seas) and the margins are 2% again. In game the
  frame is above the map with ocean below it. Isabelaña: 13,913 provinces, 134 rivers, 58 s.
- The default random map (seed 1) then failed: "corner contacts left after 20 passes", 2 fixed in every
  pass. Two neighbouring 2 x 2 blocks undid each other's fix, each pass the same choice. `fix_corners`
  now counts how often a block was fixed and takes its next option when it comes back (the first choice
  is unchanged, so maps without such a pair stay the same), up to 40 passes: 576, 9, 1, 0.
- Times: default random 15k 100 s (was 50; provinces growth and the rivers' tracing), Isabelaña 100 s.
  Default map: 15,097 provinces, 151 rivers, validator 0 errors, 0 warnings.

## W10: smoothed import coasts and borders, island states, lakes as seas, hand edits (2026-12-21)

The owner in game: "the border still look too artificial"; a channel (part of the big lake
Iztatezcapan) with shores in right angles; islands (provinces 9198; 9009 and 8987; 8743 and 8731) part
of mainland states; three straits to remove (Sainte-Jeanne - Terre-Neuve, and the two islands'); a new
state of 5622, 5699 and 5623; the big lakes their own seas; smaller states and provinces.

- Cause of the right angles: Azgaar's cells are Voronoi cells of a jittered square grid, so their edges
  run mostly horizontal and vertical; every coast and border along them is a staircase about a cell
  (about 50 px here) per step. The two bends (half a cell, a sixth) moved the steps but kept the corners.
- Tried, in order (each judged on the lake and on country borders):
  1. Mode filter over 0.6 of a cell on the cells (colours that differ within two steps of the cell graph,
     so the colour names one neighbour): corners rounded, the staircase stays (steps longer than the
     window). Kept for all edges.
  2. Shores: land mask blurred by 0.4 of a cell, cut at half, cores kept. Smooth but blobby.
  3. Fractal noise on the cut: ragged, but long straight runs stayed: the cores (a square MinFilter of
     the mask) fixed the shore within about 4 px. A round core (blur > 80%) did the same and lost
     single-cell islands. Now: a disc round each cell's centre (0.22 cell) plus a line to each neighbour
     on the same side (0.3 cell wide); the shore between is free, noise amplitude 600 on 0..255 (about
     half a cell). Without the lines, a one-cell channel of the lake broke into a string of small lakes.
  4. Borders between Azgaar provinces: mode filter over 0.9 of a cell on province colours (two-step
     distinct), changed pixels take the nearest cell of their new province. Long borders came out
     straight lines (a smoothed staircase in one direction): a broad bend first (1.2 cells, 0.3 of it).
- The islands: a zone's land pieces smaller than a third of provinces_per_state were added to the
  nearest state, across water. Now each connected piece is split on its own (19 one-province states
  on Isabelaña, all islands).
- Lakes as seas: `lake_seas` (default 3 sea provinces' area): connected lake cells of that size become
  sea before the provinces are made; sea regions are per body of water, so they get their own.
  Isabelaña: Iztatezcapan and Tonalan; Degebe (about 2) stays a lake.
- Hand edits: ids change with every generation (smaller provinces renumber all), so `edits` keeps them
  by position: the state as 66 points 4 px apart over the three provinces (now 5 smaller provinces),
  the straits as centroid pairs with 80 px radius. With the new coasts two of the three straits are
  made and left out; the third (island 8743) is not made at all.
- Smaller: 20,000 provinces at a fixed 5632 x 2304 (at the derived size it grew to 6144 x 3072, past
  the 50 MiB buffer) and provinces_per_state 7: 18,305 provinces (land about 278 px, was 371), 1,829
  states (was 1,073). Validator 0 errors, 0 warnings; 62 s.

Follow-up, in game (2026-12-21): the 18,305-province map loads and runs (about four months in 45 s at
top speed, no map errors in error.log); coasts, lake seas and borders look natural. Cities were boxes:
the urban shape was cut by its square window (radius 1.9 r, while lobes and noise reach about 3.4 r);
the window is now 2.7 r with noise 0.6 instead of 1.1, so the shapes are whole. In game a box of
city sprawl stays round each province with terrain urban in definition.csv (about one province's
size, reaching past the urban land of terrain.bmp): drawn by the game itself; the owner finds the
cities good as they are, so it stays.

## W11: sea names, politics by name (scenario), an earlier start date (2026-12-21)

The owner: name the oceans nicely; two factions (Treaty of the West Duchies: Dotenland, Ulrichland; The
Federation of Free Duchies: Heria, Boziya, Koskymaa, Adnania); a state modifier "Suppressed Amilian
Minority" on four states of Heria, uncored from Heria and claimed by Terra Tilosa; opinion -60 from
Terra Tilosa to the Federation ("Humiliation of 1908") and -45 between Bandaganda and Hesiodia (the
owner left the crown's name to me: the Kastron Crown, after Kastron in Hesiodia); a national spirit
"Split Monarchy" for both; start in 1915; remove "the Panama canal".

- Sea names: every sea region was "North Ocean N" or "Outer Ocean N" (Azgaar's ocean name, else a
  fallback) up to 67. seanames.py names a region by its shape and coast: closed in by land (land contact
  over half its outer edge) a gulf or bay, between two landmasses (the second at least a fifth of the
  first's contact) a strait or sound, off an open coast a sea or banks, after the coast's largest state;
  without coast a deep, basin or expanse after a new place name of the nearest coast's culture; inland
  seas after their own water's name. Random maps use the same with their made-up words.
- Start date: setting `start_date` set only the bookmark; a bookmark before the game's START_DATE
  (1936.1.1.12) does not start, so a date other than vanilla's writes `common/defines/mapgen_defines.lua`.
  Technologies, OOB names and the last election follow the year already.
- Factions: 1.20 makes them from templates (`create_faction_from_template`), so the scenario writes a
  template per faction (manifest strength in unity, hidden from the faction menu) and the leader's
  history creates it. Opinions with `add_opinion_modifier` in the country history (as vanilla's Austria).
  The state modifier as a dynamic modifier in the state history (as vanilla's Ethiopia).
- The canal: no canal, adjacency rule or canal building is in the generated files, and no narrow water
  channel through an isthmus stood out on the map; asked the owner where it is.
- A run crashed twice with random errors (an `int` compared with a `cell`, an `int` subscripted) in
  untouched code: stale `__pycache__` after files were rewritten within the same second. Clearing it fixed it.
- Isabelaña: validator 0 errors, 0 warnings; the scenario lines in the history checked by hand.
- In game (1915 start, as Hesiodia, then Utbachland): the bookmark says 1 January 1915; Split Monarchy
  shows its four modifiers and text; Hesiodia's opinion of Bandaganda is -55 (-45 Competing for the
  Kastron Crown, -10 ideology), so `add_opinion_modifier` in a country's history is that country's
  opinion of the target; both factions stand with their members; Terra Tilosa has a very bad opinion of
  Heria; Vicus Metellus shows the Amilian modifier and Terra Tilosa's claim. But Heria still had its
  core although the history no longer gave it: the game gives the owner a core on a state nobody has one
  on (vanilla's Raj states have no add_core_of either). The scenario now also removes it in on_startup;
  then the state is a colony state of Heria (2% manpower, -65% resources, -75% factories).
- Provinces without a victory point of ours showed vanilla's city of the same id ("Chengdu"): the game
  falls back to vanilla's VICTORY_POINTS_<id>. The mod now has its own victory_points_l_english.yml (it
  replaces vanilla's file): vanilla's other keys, none of its province names. In game: "Province: Forest".
- error.log: nothing from the mod.

## W12: scenario buildings; Lenicum and Sainte-Jeanne (2026-12-22)

The owner: Lenicum resents the Oursainian Trade Company ("Humiliation of 1892", -60 chosen as for 1908);
14 states and the old Sainte-Jeanne uncored from the company; the city (province 5282) a cored state of
its own with a modifier "International Port" (recruitable population, defence) and 3 coastal forts.

- The city as an `edits` area (65 points, 2 px apart). It keeps the name Sainte-Jeanne, because it holds
  the Azgaar province's centre town; the remaining four provinces are named Les Sablons.
- New scenario part `buildings`: province buildings at a victory point, merged into the province's block.
- No modifier of the state category raises army defence as such (modifiers_documentation.md); the port has
  coastal_bunker_effectiveness_factor +0.25 and enemy_army_speed_factor -0.25, with
  recruitable_population_factor +0.25.
- Validator 0 errors, 0 warnings (Isabelana and a random map); history checked by script, not yet in game.
- "The Panama canal": the owner no longer finds it either.

## W13: country names in the scenario (2026-12-22)

- New scenario part `names`, applied after the tags are made and before the history is written, so tags do
  not change with a new name. The old names stay valid in the other parts (`old_names` in the Resolver).
- The owner's 29 countries renamed. Same tags, country histories unchanged, no old name left in
  localisation, common or history; validator 0 errors, 0 warnings (Isabelana and a random map). Not yet
  in game.

## W14: treaty and militia spirits for Lentia (2026-12-22)

- Spirits take `rules`, `no_guarantees` and `ends_when` (the idea's cancel). Vanilla's Austrian treaty has the
  same penalties and is the model.
- No rule or modifier forbids guarantees outright, only DIPLOMACY_GUARANTEE_ENABLE_TRIGGER: the mod gets
  the game's diplomacy_scripted_triggers.txt with a has_idea check in front of that trigger.
- Our own ideologies had no name for their daily drift: anarchy_drift and theocracy_drift are now localised.
- The owner's: Lentia cores on the company's 13 states north of the gulf, Tilosia on Damaine, Villevieille
  and Terre-Neuve; Treaty of Colonia, Political Instability, three militias, Street Wars (weekly_manpower -700,
  since the game has no daily one). Countries have no named leader, so Political Instability ends when the
  non-aligned government does.
- Street Wars and the militias have no way out yet: that is the decisions minigame, an HTML mockup so far.
- Checked by validator and script, not in game.

## W15: the Street Wars decision screen (2026-12-22)

- New scenario part `struggles` (tools/mapgen/struggle.py): a decision category with a scripted GUI
  (context_type decision_category; vanilla's list is 502 px wide, so six cards of 78 px fit). Cards, frame and
  danger meter are drawn by the generator; the meter is one sprite with 101 frames. The logos are the game's.
- The groups' spirits are country dynamic modifiers whose values are variables: from a tenth at 20 danger
  to full at 100. Democratic, anarchy and non-aligned start subdued and get theirs at 80.
- Street Wars: -10% construction speed instead of the 700 manpower a week (the owner found that too much).
- Checked by running the generated effects in a small interpreter (growth, spirits, end, AI play: over after 24
  weeks), by checking every text and picture reference, and by the validator. Not yet in game.

## W16: Street Wars with consequences, war reparations (2026-12-22)

- struggle.py: nine actions with cooldowns (country flags with days, checked in `available`) that also cost
  stability, war support, manpower, guns or consumer goods. Arresting the leaders needs less than 10% party
  support, costs as much stability as that support, and locks the group out (its danger stays 0).
- Favors: one of six missions (infrastructure, factory, men, trucks, rifles, support equipment). A mission
  completes as soon as `available` is true, so deliveries are decisions of their own that set a flag. Trucks
  are only asked for when the country has the technology.
- Events (events/mapgen_struggle.txt): eight random ones between two groups, one of them a riot that needs 3
  divisions in a state within 35 days, and two for favors kept or broken.
- New scenario part `reparations` (reparations.py), a decision category of its own that looks the same.
- consumer_goods_factor is bad when positive, so the owner's "-85%" is +0.85.
- Balance by simulating 60 games each: with 2 danger a week a sensible player won 35 of 60 within six years,
  with 1 a week all 60 (median 27 weeks, the AI 36). The owner's setting is now 1.
- The owner's: Koivisto instead of Bozhena in the Federation, "Humiliation of 1892" towards its four members too,
  Lentia cores on 17 states of Aeria, Adria and Koivisto.
- Checked by interpreting the generated scripts, by references and by the validator. Not yet in game.

## W17: rewards, running payments, party popularity (2026-12-22)

- Event windows are light paper: no colour codes in event titles, texts and options (yellow was unreadable).
- A payment is a decision per country with days_remove and a modifier, so the game shows it running; it stays
  visible through a flag that remove_effect clears. The timed ideas are gone.
- `reward` of a group: a lasting spirit for the winner instead of its militia spirit. "Recruitable Population" in
  the game is `conscription` (absolute), not conscription_factor. The owner's rewards keep the +0.1 daily support.
- New scenario part `popularities`. The owner's numbers added up to 101: non-aligned has 31 instead of 32.
- Checked by simulation (60 games each side, always exactly one reward), references and validator.

## W18: civil war out of the Street Wars (2026-12-22)

- `no_flips`: vanilla's fascism/democratic/communism_on_the_rise categories (civil war, referendum) are not
  allowed for the country, through a copy of the game's 00_decision_categories.txt.
- `civil_war` of a struggle: Dangerous and more than 60% support, not ruling: event with a demand. Giving in sets
  the ruling party; refusing starts the civil war (size 0.5). Others that are at least Restless with more than 7.5%
  rise 3 to 9 days later (size 0.12), at war with everybody (declare_war_on type civil_war, as in LAR_Spain.txt).
  Who joins is decided before the war starts, since the war changes the support.
- Rebels get a cosmetic tag with name, colour and a drawn flag. cosmetic.txt is a single file: the game's plus ours.
- Rebels share the original tag, so the decision categories and weekly effects now ask for `tag`, not original_tag.
- Checked by simulation for every group, two governments, before and after a win. Not yet in game: what the game copies
  to the rebels (variables, spirits) and how three or more sides behave are the things to look at first.

## W19: civil war fixes after the owner's test (2026-12-22)

- The first civil war worked in game (1916.7.12, fascists against the non-aligned), but nobody joined. The autosave
  showed why: theocracy had 23% but was subdued (danger 12), anarchy had 16% but was arrested. Joining now depends on
  the support alone (more than 7.5%), as the owner had asked.
- The game leaves the party support of the old country as it was. The rebels' supporters now go: the risen parties fall
  to 0, the government's party gets their share, and rebels start with 100% for their own party.
- `no_flips` also hides the raids, bans and press censorship of political_actions (12 decisions, original_tag), through
  a copy of political_decisions.txt. Worker conditions and the rest stay.
- Reading a save without the game: country variables are in the binary save as name, type, fixed point (100000 = 1).
- Checked by simulation; three and more sides are still not seen in game.

## W20: vanilla's political events (2026-12-22)

- The owner got "Fascism on the Rise" (political.7, from 60% to 70% support): the same range as our own demand.
  `no_flips` now also blocks political.1, 7, 14 (referendums) and 21, 22, 23 (uprisings from 70%), through a
  copy of PoliticalEvents.txt. Left alone: stability.33, a civil war after a failed crackdown on draft dodgers,
  only possible under a democratic, fascist or communist government.

## W21: the later risings are new countries (2026-12-22)

- In game the events of the later risings came, but no countries. error.log: "start_civil_war: not starting a CW as
  the target is already in a CW". The game starts only one civil war in a country at a time.
- The first rising is still `start_civil_war`. The later ones use `create_dynamic_country`, as vanilla does for Vichy
  France: a state with industry and its neighbours (`join_size` of the states, 2 to 12), the country's technology, two
  militia divisions per state, and war of type civil_war with the country and with all others that have risen.
  The country's army is moved out of these states. A rising is skipped if the country has fewer than 5 states or no
  state with industry outside its capital.
- Checked by the validator and the script simulation, which now refuses a second `start_civil_war`. Not seen in game.

## W22: Lentia's army, militia, foreign aid (2026-12-22)

- `armies` replaces a country's generated units file. Border provinces come from the province neighbours and are spread by
  farthest-point sampling. Priority: 0 reserves, 1 normal, 2 elite. Template pictures 44 to 64 are in the
  anniversary pack DLC (the crown is 61).
- The whole civil war starts in one effect: start_civil_war for the first party, then the `rise` effects of the others,
  then `muster`, when all borders are known. Every rebel side gets militia only (army_ratio 0), so the country keeps its
  whole army; its divisions in lost states are moved to the capital. The country gets the volunteers along the front.
- The militia battalion needs the hidden technology militia_tech. Rebels lose the country's own templates.
- `foreign_aid`: a targeted decision; the asked country chooses in an event, weighted by its opinion.
- Checked by the validator (also a random map), the reference check and the script simulation. Not seen in game.

## W23: divisions of different strength (2026-12-22)

- `equipment` and `manpower` in `armies` can be ranges; every division draws both values on its own, the same in every
  generation. Lentia: reserves 70 to 80%, cavalry 80 to 90%, infantry 30 to 45%, the guard full. Not seen in game.

## W24: Norheim and Norse Resistance (2026-12-24)

- New part `releasables`: a country with cores but no states, with its own tag, history, flag, names and an infantry template.
  Its tag is made after the map's own tags, so those don't move.
- `state_modifiers` can end with `gone_under` (the modifier's `remove_trigger`): the resistance goes when Norheim owns the state.
- Norse land was measured from the export: every sampled pixel of a Lentian state takes the culture of the nearest Azgaar
  cell. 22 states are 76% Norse or more, the next one is 45% and stays out. Lentia keeps its cores, so the game's own
  resistance (occupied land only) does nothing there; the modifier uses local_factories, local_manpower and the like.
- Checked by the validator, the reference check and the script simulation. Not seen in game.

## W25: States can be renamed (2026-12-24)

- `names` takes `state` as well as `country`. The other parts find the state by its old or new name; its towns keep their names.
- The state's file is named after it, so a copy of the mod must lose the old file, or the state exists twice.
- First use: the one Capollan state between Cornelia and Alvania is now the Zuntalli Corridor. Not seen in game.

## W26: Lentia's focus tree, script files in the scenario (2026-12-24)

- New part `files`: hand-written script that a new generation keeps, with `[[state:Name]]` and `[[tag:Name]]` as ids. It is
  written last and can't replace a generated file. New part `cosmetic_tags`: names, colours and flags for `set_cosmetic_tag`,
  written after the struggles because both extend the game's one common/countries/cosmetic.txt.
- `reparations`: a payment costs the variable `<key>_cost`, so script can lower it; `<key>_dropped` is set by the first
  dropped debt.
- The tree has 112 focuses. A country tree needs `tag`, not `original_tag`, or the rebels of a civil war get it too. Localisation
  goes to english/replace, because a focus id can also be a text key of the game (march_of_the_eagles).
- A rebel country that wins is ROOT in on_civil_war_end and keeps its own flags; that is how a revolution started by Lentia
  becomes its puppet.
- Seen in game (1.20.2.1): the tree, tooltips, events and decisions; a self-test completed all 112 focuses one after the other
  without an error from these files. Tested with script help: a won revolution gives a puppet (whose neighbours then count),
  a Severian mission succeeds, the purge trial names a general. Not tested: a normal game to the end of a path, and balance.
- This run also put W24's Norheim and W25's corridor on the live map without errors.
