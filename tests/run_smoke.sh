#!/bin/sh
# Out-of-game smoke test for hoi4_loader. Run from Git Bash after building:
#   cmake --build build --config Release
#   sh tests/run_smoke.sh [build-dir]
#
# Runs build/smoke/{sig,nosig}/hoi4.exe (stand-ins that load version.dll like the game does)
# through every scenario and checks both their results and the loader log lines. The hash
# cache goes to an isolated %LOCALAPPDATA% and the loader's user folder (loader.log, generated
# docs, dlc_load.json) to an isolated HOI4_LOADER_USER_DIR, both under the build dir, so the
# game's own loader.log in Documents is never touched. Note: scenario 3 touches and scenario 8 appends a byte to
# the stand-in executables; that only affects the test binaries.
BUILD="$(cd "${1:-$(dirname "$0")/../build}" && pwd)"
SIG="$BUILD/smoke/sig"
NOSIG="$BUILD/smoke/nosig"
LA="$BUILD/smoke/localappdata"
CACHE="$LA/hoi4_loader/hash_cache.ini"
DOCS="$BUILD/smoke/userdir"
rc=0

echo "===== 0) native script API core (fake engine backend)"
out=$("$BUILD/tests/native_script_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|PASSED|FAILED'
[ "$trc" = 0 ] || rc=1

echo "===== 0a) countrystateview.gui patch (province_building_removal)"
out=$("$BUILD/tests/gui_patch_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|gui_patch_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a2) air scenario definitions, mod list, matching (air_scenarios)"
out=$("$BUILD/tests/air_scenarios_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|air_scenarios_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a2b) equipment designer definitions, tank_designer_view.gui patch (equipment_designers)"
out=$("$BUILD/tests/equipment_designers_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|equipment_designers_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a2c) production tab definitions (production_tabs)"
out=$("$BUILD/tests/production_tabs_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|production_tabs_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a2d) equipment consumption definitions and arithmetic (equipment_consumption)"
out=$("$BUILD/tests/equipment_consumption_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|equipment_consumption_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a2e) naval reinforcement definitions and who enters (naval_reinforcements)"
out=$("$BUILD/tests/naval_reinforcements_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|naval_reinforcements_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0a3) shader patterns: stitching, the mod shaders' compile check (attention_area)"
out=$("$BUILD/tests/shader_patterns_test.exe"); trc=$?
echo "$out" | grep -E 'FAIL|note:|shader_patterns_test:'
[ "$trc" = 0 ] || rc=1

echo "===== 0b) test mod stub clears every feature flag; MODDING.md lists every feature; docs links"
SRC="$(cd "$(dirname "$0")/.." && pwd)"
STUB="$SRC/mod/hoi4_loader_test/common/scripted_effects/hoi4_loader_detect.txt"
for f in $(sed -n 's/^    {"\([a-z_]*\)", Tier::.*/\1/p' "$SRC/src/features.cpp"); do
    if grep -q "clr_global_flag = hoi4_loader_plugin_$f\b" "$STUB"; then echo "  ok   stub clears hoi4_loader_plugin_$f"
    else echo "  FAIL stub does not clear hoi4_loader_plugin_$f"; rc=1; fi
    if grep -q "^| \`$f\` |" "$SRC/MODDING.md"; then echo "  ok   MODDING.md lists $f"
    else echo "  FAIL MODDING.md feature table lacks $f"; rc=1; fi
    if grep -q "hoi4_loader_feature_$f\.txt" "$SRC/MODDING.md"; then echo "  ok   MODDING.md stub table lists $f"
    else echo "  FAIL MODDING.md stub table lacks hoi4_loader_feature_$f.txt"; rc=1; fi
done
if grep -q '^\*\*Disclaimer:\*\* hoi4_loader is an unofficial tool' "$SRC/README.md"; then echo "  ok   README.md starts with the disclaimer"
else echo "  FAIL README.md lacks the disclaimer"; rc=1; fi
if [ "$(grep -c . "$SRC/PLAYERS.md")" = 1 ] && grep -q '(README.md)' "$SRC/PLAYERS.md"; then echo "  ok   PLAYERS.md only points to README.md"
else echo "  FAIL PLAYERS.md should be a one-line pointer to README.md"; rc=1; fi
for doc in README.md MODDING.md DEVELOPING.md; do
    for target in $(grep -o '](\([^)#:]*\))' "$SRC/$doc" | sed 's/^](\(.*\))$/\1/' | sort -u); do
        if [ -e "$SRC/$target" ]; then echo "  ok   $doc links $target"
        else echo "  FAIL $doc links missing file $target"; rc=1; fi
    done
done
echo "===== 0c) stub pack (stubs/) matches src/features.cpp"
if stubout=$(python -I "$SRC/tools/make_stubs.py" --check); then echo "  ok   every stub present and current"
else echo "$stubout" | grep FAIL; rc=1; fi
echo "===== 0d) git tracks no executables, debug files or analysis projects"
if tracked=$(git -C "$SRC" ls-files 2>/dev/null); then
    bad=$(echo "$tracked" | grep -iE '\.(exe|dll|pdb|ilk|obj|lib|exp|dmp|mdmp|i64|idb|id[0-2]|nam|til|gpr|gzf|backup|bak)$|\.rep/|ghidra|(^|/)(build|out|release)/')
    if [ -z "$bad" ]; then echo "  ok   nothing of that kind tracked"
    else echo "$bad" | sed 's/^/  FAIL tracked: /'; rc=1; fi
else echo "  skip not a git checkout"; fi

for d in "$SIG" "$NOSIG"; do
    [ -f "$d/hoi4.exe" ] && [ -f "$d/version.dll" ] || { echo "missing $d/hoi4.exe or version.dll; build first"; exit 2; }
done
rm -rf "$LA" "$DOCS"; mkdir -p "$LA" "$DOCS"

newest_log() { ls -t "$DOCS"/loader.log "$DOCS"/loader.*.log 2>/dev/null | head -1; }
expect_log() {  # expect_log <description> <fixed string>
    if grep -qF -- "$2" "$(newest_log)"; then echo "  ok   log: $1"; else echo "  FAIL log: $1 (missing: $2)"; rc=1; fi
}
expect_no_log() {  # expect_no_log <description> <fixed string>
    if grep -qF -- "$2" "$(newest_log)"; then echo "  FAIL log: $1 (unexpected: $2)"; rc=1; else echo "  ok   log: $1"; fi
}
run() {  # run <dir> <engine|file> <title>
    echo "===== $3"
    (cd "$1" && LOCALAPPDATA="$(cygpath -w "$LA")" HOI4_LOADER_USER_DIR="$(cygpath -w "$DOCS")" ./hoi4.exe "$2") || rc=1
}
hash_of() { sha256sum "$1/hoi4.exe" | cut -d' ' -f1; }
ini_listed() { printf '[supported_hashes]\n; comment\nother = %064d\nsmoke_build = %s ; test build\n' 0 "$(hash_of "$1" | tr a-f A-F)" > "$1/loader_config.ini"; }
ini_unlisted() { printf '[supported_hashes]\nother = %064d\n' 0 > "$1/loader_config.ini"; }

ini_listed "$SIG"
run "$SIG" engine "1) supported hash + signatures present -> engine tier active (first run, no cache)"
expect_log "label of matching entry" "Supported hoi4.exe build: smoke_build"
expect_log "cache miss, no entry" "cache not used: no entry for this path"
expect_log "engine_probe active" "Feature engine_probe (engine tier): active"
expect_log "signature resolved" "Signature 'physfs_platformOpenRead' -> hoi4.exe+0x"
expect_log "lifecycle fails safe without its signatures" "Feature lifecycle (engine tier): FAILED, left inactive"
expect_log "region_names skipped without lifecycle" "Feature region_names (engine tier): DISABLED, requires lifecycle"
expect_log "game_loaded skipped without lifecycle" "Feature game_loaded (engine tier): DISABLED, requires lifecycle"
expect_no_log "no signature report on a listed build" "Signature report"

run "$SIG" engine "2) same exe again -> hash from cache"
expect_log "cache hit" "(from hash cache,"

printf '[diagnostics]\nsignature_scan = 1\n' >> "$SIG/loader_config.ini"
run "$SIG" engine "2b) listed build with [diagnostics] signature_scan = 1 -> read-only report, engine tier still on"
expect_log "report requested" "Signature report ([diagnostics] signature_scan = 1): read-only"
expect_log "signature count" "signatures and anchors match exactly once"
expect_log "physfs signature counted" "FAILS kSigGameEntered: matches 0 times"
expect_log "code shape count" "code shapes match where the resolver checks them"
expect_no_log "no reporting instructions on a listed build" "To report this game version"
expect_log "engine tier still on" "Feature engine_probe (engine tier): active"
ini_listed "$SIG"

touch "$SIG/hoi4.exe"
run "$SIG" engine "3) exe last-write time changed -> rehash"
expect_log "cache invalidated by mtime" "cache not used: last-write time changed"

python -I -c "import sys,re;p=sys.argv[1];s=open(p,encoding='utf-16').read();open(p,'w',encoding='utf-16').write(re.sub(r'sha256=[0-9a-f]+','sha256=nothex',s))" "$CACHE"
run "$SIG" engine "4) corrupt cache entry -> rehash"
expect_log "corrupt entry detected" "cache not used: entry is corrupt"

ini_unlisted "$SIG"
run "$SIG" file "5) unknown hash -> file tier only, engine tier disabled"
expect_log "engine feature disabled" "Feature engine_probe (engine tier): DISABLED, hoi4.exe hash not supported"
expect_log "summary of disabled features" "Engine-tier features disabled: engine_probe"
expect_log "file tier summary" "File-tier features stay active: core detection"
expect_log "ini line printed" "my_build = $(hash_of "$SIG")"
expect_log "unlisted: read-only report" "Signature report (unlisted hoi4.exe build): read-only, nothing is hooked or patched"
SIGNATURES=$(grep -cE '^(SIG|ANCHOR)\(' "$SRC/src/signatures.h")  # counted, so that branches adding some don't conflict here
expect_log "unlisted: present signatures counted" "Signature report: 2/$SIGNATURES signatures and anchors match exactly once"
expect_log "unlisted: failing signature named" "FAILS kSigGameEntered: matches 0 times"
expect_log "unlisted: code shapes summarised" "code shapes match where the resolver checks them"
expect_log "unlisted: unreachable shape named" "NOT CHECKED kCodeTriggerFactory"
expect_log "unlisted: reporting instructions" "To report this game version, send these files"
expect_no_log "unlisted: resolver did not fault" "the resolver faulted"

rm -f "$SIG/loader_config.ini"
run "$SIG" file "6) no loader_config.ini -> file tier only"
expect_log "missing ini warned" "loader_config.ini not found"
expect_log "engine feature disabled" "Engine-tier features disabled: engine_probe"

ini_listed "$NOSIG"
run "$NOSIG" file "7) supported hash but signatures missing -> feature fails safe"
expect_log "signature miss logged" "signature 'physfs_doOpen' matched 0 time(s), expected exactly 1"
expect_log "feature left inactive" "Feature engine_probe (engine tier): FAILED, left inactive"

printf 'X' >> "$NOSIG/hoi4.exe"
run "$NOSIG" file "8) exe size changed -> rehash, hash now unknown"
expect_log "cache invalidated by size" "cache not used: size changed"
expect_log "engine feature disabled" "Engine-tier features disabled: engine_probe"

rm -f "$DOCS"/loader.[0-9]*.log
echo "OVERALL: $([ $rc = 0 ] && echo PASSED || echo FAILED)"
exit $rc
