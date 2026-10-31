#!/bin/bash
# M1 end-to-end: build -> deploy -> record (unless INPUT given) -> replay original twice -> replay with
# all replacements -> replay with a deliberately broken replacement -> diffs (+ byte-level dump diff
# at the first divergent tick). Run on the droplet from the repo root:
#   tools/m1/m1.sh [RUNDIR] [INPUT.vc2i]
# Env: BROKEN=<test hook name> (default Mot_SelectTable_BROKEN), SKIP_BUILD=1.
set -u
. "$(dirname "$0")/env.sh"
R=${1:-$M1_RUNS/m1-$(date +%Y%m%d-%H%M%S)}; INPUT=${2:-}
BROKEN=${BROKEN:-Mot_SelectTable_LATE}
H="$REPO/tools/m1"; D="python3 $REPO/tools/replay_diff.py"
mkdir -p "$R"; exec > >(tee "$R/m1.log") 2>&1
step() { echo; echo "=== $* ==="; }
replay() { # name hooks [extra env...]
  local n=$1 hk=$2; shift 2
  env VC2RE_MODE=replay VC2RE_HOOKS="$hk" VC2RE_INPUT_UNIX="$INPUT" "$@" "$H/launch.sh" "$R/$n" 900; }

if [ "${SKIP_BUILD:-0}" != 1 ]; then
  step build
  cmake -G Ninja -S "$REPO" -B "$REPO/build" -DCMAKE_TOOLCHAIN_FILE="$REPO/cmake/toolchain-i686-mingw.cmake" >/dev/null || exit 1
  ninja -C "$REPO/build" || exit 1
fi
step deploy; "$H/deploy.sh" || exit 1
if [ -z "$INPUT" ]; then
  step "record (original code, real time, xdotool play route)"
  "$H/record.sh" "$R/rec" play; INPUT=$R/rec/input.vc2i
fi
step "replay original #1";        replay orig1 none
step "replay original #2";        replay orig2 none
step "replay all replacements";   replay all all
step "replay broken ($BROKEN)";   replay broken "all,$BROKEN"

step "(a) original vs original";             $D "$R/orig1" "$R/orig2"; A=$?
step "(b) original vs all replacements";     $D "$R/orig1" "$R/all";   B=$?
step "(b') record run vs replay";            $D "$R/rec" "$R/orig1" --allow-length-mismatch 2>/dev/null | tail -4
step "(c) original vs broken";               $D "$R/orig1" "$R/broken" > "$R/broken.diff"; C=$?
cat "$R/broken.diff"
T=$(sed -n 's/^FIRST_DIVERGENT_TICK=//p' "$R/broken.diff")
if [ -n "$T" ]; then
  step "(c) byte-level diff at tick $T"
  replay orig1_dump none VC2RE_DUMPTICK=$T VC2RE_MAXTICKS=$T
  replay all_dump all VC2RE_DUMPTICK=$T VC2RE_MAXTICKS=$T
  echo "-- original vs all replacements at tick $T (expect no difference):"
  $D "$R/orig1_dump" "$R/all_dump" --dumps "$T" | tail -1
  echo "-- original vs broken at tick $T:"
  replay broken_dump "all,$BROKEN" VC2RE_DUMPTICK=$T VC2RE_MAXTICKS=$T
  grep -h "$BROKEN(" "$R/broken/vc2re.log"
  $D "$R/orig1_dump" "$R/broken_dump" --dumps "$T" | sed -n '/byte diff/,$p'
fi
step summary
echo "(a) determinism original/original: $([ $A = 0 ] && echo IDENTICAL || echo DIVERGENT)"
echo "(b) original/all replacements:     $([ $B = 0 ] && echo IDENTICAL || echo DIVERGENT)"
echo "(c) broken replacement detected:   $([ $C = 1 ] && echo "YES at tick $T" || echo NO)"
echo "results in $R"
