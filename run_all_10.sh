#!/bin/sh
# run_all_10.sh -- (1.0) run_all_08.sh + step 12 (mc_test10). Was: every host proof of Media Center 0.8 = run_all_06.sh (0.6 .. 0.7d,
# steps 1-9 UNCHANGED) + steps 10-12 for 0.8. MC_VARIANT_G3=0|1 in the environment
# (default 0) is handed to the steps that compile the variant (4 syntax, 10, 12).
#   MC_VARIANT_G3=0 sh run_all_08.sh CLIPDIR [BASE_0.7b_MediaCenter.c]
# CLIPDIR: base.mp4 end.mp4 high.mp4 other.mp4 big.mp4 (recipe in
# mediacenter/BUILD_NOTES_02.md; the e2e reads base.mp4). Needs gcc with
# -m32 multilib, powerpc-linux-gnu-gcc, qemu-ppc, python3 + PIL, ffmpeg (clips).
# (M70-F4) every step fails LOUDLY: a suite that does not build, exits
# non-zero, prints nothing where a result line is expected, or reports a
# failure ("N failed" with N > 0, FAIL, Sanitizer, runtime error) gets a
# "### FAILED: <step>" line, the rest still runs, and the script exits 1.
T=$(cd "$(dirname "$0")" && pwd)
CLIPS=${1:?CLIPDIR}
BASE=${2:-$T/../../base/b24-mediacenter-0.5u/mediacenter/MediaCenter.c}
NFAIL=0
# (F11 F6) per-variant default ports: back-to-back G3=0 / G3=1 runs must not meet sockets of the previous run
if [ "${MC_VARIANT_G3:-0}" = 1 ]; then DEF_BASE=23643; DEF_PROXY=23080; else DEF_BASE=22643; DEF_PROXY=22080; fi
TMPO=$(mktemp /tmp/run_all_06.XXXXXX)
trap 'rm -f "$TMPO"' EXIT
# step NAME FILTER NEED cmd...   FILTER: egrep of the lines to show ("" = all,
# "tail1" = last line); NEED: egrep that must match somewhere ("" = none)
step() {
  _n=$1; _f=$2; _need=$3; shift 3
  "$@" >"$TMPO" 2>&1; _rc=$?
  case "$_f" in
    "") cat "$TMPO" ;;
    tail1) tail -1 "$TMPO" ;;
    *) grep -E "$_f" "$TMPO" ;;
  esac
  _bad=""
  [ $_rc -ne 0 ] && _bad="exit code $_rc"
  if [ -n "$_need" ] && ! grep -qE "$_need" "$TMPO"; then _bad="$_bad; no line matching '$_need'"; fi
  if grep -qE '(^|[^0-9])[1-9][0-9]* failed|^FAIL|[ :]FAIL |Sanitizer|runtime error|### FAILED' "$TMPO"; then
    _bad="$_bad; the suite reported failures"
    grep -E '(^|[^0-9])[1-9][0-9]* failed|^FAIL|[ :]FAIL |Sanitizer|runtime error' "$TMPO" | head -5
  fi
  if [ -n "$_bad" ]; then
    echo "### FAILED: $_n ($_bad)"
    NFAIL=$((NFAIL + 1))
  fi
}
echo "### 1. controller (mc_ui.c): x86-64 ASan+UBSan and qemu-ppc"
step "1 controller" "" "pass" sh $T/mediacenter/test06/run_ui_test.sh
echo "### 2. skin proofs (U1b run_proof, moved): key map, tiled==full, golden, ppc, PNGs, dumps"
step "2 skin proofs" "^==|checks|FAIL" "checks" env OUT=${OUT:-$T/host_png} sh $T/mediacenter/test06/run_proof.sh
echo "### 3. 0.5u suites (mc_core/mc_fetch changed: stutter note, progress callback)"
step "3a run_tests" "passed" "passed" sh $T/mediacenter/run_tests.sh
step "3b test05t" "tail1" "pass" sh $T/mediacenter/test05t/run_test_mcn.sh
step "3c test05" "tail1" "pass" sh $T/mediacenter/test05/run_mc05_unit.sh
echo "### 4. MediaCenter.c 0.7b against the Toolbox stubs"
step "4 syntax_mc06" "" "" env MC_VARIANT_G3=${MC_VARIANT_G3:-0} sh $T/tls18/host/syntax_mc06.sh "$BASE"
echo "### 5. whole-app streaming e2e (mc05_host, the app's fetch/stream/proxy code)"
rm -rf $T/tls18/host/build-asan
# fresh ports: back-to-back runs on 19643/18080 flaked here (sockets of the
# previous run still bound); 0.5u and 0.6 both give 59/0 on unused ports
step "5 mc05 e2e" "tail1" "passed" env BASE_PORT=${BASE_PORT:-$DEF_BASE} PROXY_PORT=${PROXY_PORT:-$DEF_PROXY} \
  sh $T/tls18/host/run_mc05_tests.sh "$CLIPS"
echo "### 6. (0.7a) source providers: registry, archive.org == 0.6.1 through the vtable, fixture provider (x86-64 + qemu-ppc) and its e2e"
step "6 test07a" "passed|FAIL" "passed" env BASE_PORT=$(( ${BASE_PORT:-$DEF_BASE} + 10 )) PROXY_PORT=$(( ${PROXY_PORT:-$DEF_PROXY} + 10 )) \
  sh $T/mediacenter/test07a/run_test07a.sh "$CLIPS"
echo "### 7. (0.7b) PeerTube provider: SepiaSearch + instance fixtures (x86-64 + qemu-ppc), moov verdicts of the recorded heads, e2e through mc05_host"
step "7 test07b" "passed|FAIL" "passed" env BASE_PORT=$(( ${BASE_PORT:-$DEF_BASE} + 20 )) PROXY_PORT=$(( ${PROXY_PORT:-$DEF_PROXY} + 20 )) \
  sh $T/mediacenter/test07b/run_test07b.sh "$CLIPS"
echo "### 8. (0.7c/0.7b-F4) YouTube provider: innertube WEB search + ANDROID player fixtures, long-URL sink, deepSkip, config file (x86-64 + qemu-ppc), e2e through mc05_host (POST endpoints, googlevideo, 403 renewal, 302 node redirect, refusal retry)"
step "8 test07c" "passed|FAIL" "passed" env BASE_PORT=$(( ${BASE_PORT:-$DEF_BASE} + 30 )) PROXY_PORT=$(( ${PROXY_PORT:-$DEF_PROXY} + 30 )) \
  sh $T/mediacenter/test07c/run_test07c.sh "$CLIPS"
echo "### 9. (0.7d) Archive Collections (sub-source API, collection:<id> search, override file, hook words) + NASA Image and Video Library (SYNTHETIC fixtures, NEEDS-GUEST): unit x86-64 + qemu-ppc, e2e through mc05_host"
step "9 test07d" "passed|FAIL" "passed" env BASE_PORT=$(( ${BASE_PORT:-$DEF_BASE} + 40 )) PROXY_PORT=$(( ${PROXY_PORT:-$DEF_PROXY} + 40 )) \
  sh $T/mediacenter/test07d/run_test07d.sh "$CLIPS"
echo "### 10. (0.8) variant + CPU notes, options/prefs lines, depth state machine, Depth Switch helpers, smooth-first order (IA, NASA, PeerTube, YouTube), YouTube mark, LCD hint (x86-64 + qemu-ppc)"
step "10 test08" "passed|FAIL" "passed" sh $T/mediacenter/test08/run_test08.sh ${MC_VARIANT_G3:-0}
echo "### 11. (0.8) Mac-only files against the Toolbox stubs: MediaCenter.c (both variants), mc_depth_mac.c, DepthSwitch.c (no -m32: see syntax_mc08.sh)"
step "11 syntax_mc08" "" "MediaCenter.c errors 0" sh $T/tls18/host/syntax_mc08.sh
echo "### 12. (1.0) posters state machine + URLs, durations, details lines, prefs round-trip + 0.8 compatibility, provisional G3 verdict (Pismo table), 640x460 layout (x86-64 ASan+UBSan + qemu-ppc)"
step "12 test10" "passed|FAIL|memory|predicted" "passed" sh $T/mediacenter/test10/run_test10.sh ${MC_VARIANT_G3:-0}
echo "### 13. (0.9.1) YouTube's separate picture + sound: mc_frag.c (joins, fuzz, no memory; x86 ASan+UBSan + qemu-ppc), e2e through mc05_host"
step "13 test091" "passed|FAIL" "e2e: [0-9]+ passed" env BASE_PORT=$(( ${BASE_PORT:-$DEF_BASE} + 50 )) PROXY_PORT=$(( ${PROXY_PORT:-$DEF_PROXY} + 50 )) \
  sh $T/mediacenter/test091/run_test091.sh "$T/tls18/host"
if [ $NFAIL -ne 0 ]; then echo "### FAILED: $NFAIL step(s)"; exit 1; fi
echo "### all steps passed"
