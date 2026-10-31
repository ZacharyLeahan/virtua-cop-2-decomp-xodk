#!/bin/bash
# M1 end-to-end: build -> deploy -> record (unless INPUT given) -> replay original twice -> replay with
# all replacements -> replay with a deliberately broken replacement -> diffs (+ byte-level dump diff
# at the first divergent tick). Run on the droplet from the repo root:
#   tools/m1/m1.sh [RUNDIR] [INPUT.vc2i | RECORDING-NAME]
# RECORDING-NAME is a directory under $M1_ROOT/recordings (see docs/recordings.md), e.g. arcade-stage1;
# with no input it records the old xdotool play route first. Every replay also hashes the HGL draw-call
# stream (draw.bin) and every comparison reports state and draw divergences separately.
# Env: BROKEN=<test hook name> (default Math_SinLut_BROKEN, a state bug that every recording with 3D hits; Mot_SelectTable_LATE needs motion table 2, which only the legacy route selects), BROKEN_DRAW=<test hook>
# (default Gfx_SetBackColor_DRAWONLY, a draw-only bug), DRAWHASH=0 to disable draw hashing, SKIP_BUILD=1,
# SKIP_BROKEN=1 (only the original/original, original/all and record/replay checks).
set -u
. "$(dirname "$0")/env.sh"
R=${1:-$M1_RUNS/m1-$(date +%Y%m%d-%H%M%S)}; INPUT=${2:-}
if [ -n "$INPUT" ] && [ ! -f "$INPUT" ]; then          # a recording name
  [ -f "$M1_ROOT/recordings/$INPUT/input.vc2i" ] || { echo "no such input or recording: $INPUT" >&2; exit 2; }
  REC=$M1_ROOT/recordings/$INPUT; INPUT=$REC/input.vc2i
elif [ -n "$INPUT" ]; then REC=$(dirname "$INPUT"); fi
BROKEN=${BROKEN:-Math_SinLut_BROKEN}; BROKEN_DRAW=${BROKEN_DRAW:-Gfx_SetBackColor_DRAWONLY}
H="$REPO/tools/m1"; D="python3 $REPO/tools/replay_diff.py"
mkdir -p "$R"; exec > >(tee "$R/m1.log") 2>&1
step() { echo; echo "=== $* ==="; }
replay() { # name hooks [extra env...]
  local n=$1 hk=$2; shift 2
  env VC2RE_MODE=replay VC2RE_DRAWHASH=${DRAWHASH:-1} VC2RE_HOOKS="$hk" VC2RE_INPUT_UNIX="$INPUT" "$@" "$H/launch.sh" "$R/$n" 900; }

if [ "${SKIP_BUILD:-0}" != 1 ]; then
  step build
  cmake -G Ninja -S "$REPO" -B "$REPO/build" -DCMAKE_TOOLCHAIN_FILE="$REPO/cmake/toolchain-i686-mingw.cmake" >/dev/null || exit 1
  ninja -C "$REPO/build" || exit 1
fi
step deploy; "$H/deploy.sh" || exit 1
if [ -z "$INPUT" ]; then
  step "record (original code, real time, xdotool play route)"
  "$H/record.sh" "$R/rec" play; INPUT=$R/rec/input.vc2i; REC=$R/rec
fi
step "replay original #1";        replay orig1 none
step "replay original #2";        replay orig2 none
step "replay all replacements";   replay all all
[ "${SKIP_BROKEN:-0}" = 1 ] || { step "replay broken ($BROKEN)";   replay broken "all,$BROKEN"
  step "replay draw-only broken ($BROKEN_DRAW)"; replay brokendraw "all,$BROKEN_DRAW"; }

step "(a) original vs original";             $D "$R/orig1" "$R/orig2"; A=$?
step "(b) original vs all replacements";     $D "$R/orig1" "$R/all";   B=$?
step "(b') record run vs replay";            $D "$REC" "$R/orig1" --allow-length-mismatch 2>/dev/null | grep -E "^(RESULT|FIRST|identical)" 
C=0; E=0; T=; DT=
if [ "${SKIP_BROKEN:-0}" != 1 ]; then
step "(c) original vs broken (state bug)";   $D "$R/orig1" "$R/broken" > "$R/broken.diff"; C=$?
cat "$R/broken.diff"
T=$(sed -n 's/^FIRST_DIVERGENT_TICK=//p' "$R/broken.diff")
fi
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
if [ "${SKIP_BROKEN:-0}" != 1 ]; then
step "(d) original vs draw-only broken ($BROKEN_DRAW)"; $D "$R/orig1" "$R/brokendraw" > "$R/brokendraw.diff"; E=$?
cat "$R/brokendraw.diff"
DT=$(sed -n 's/^DRAW_FIRST_DIVERGENT_TICK=//p' "$R/brokendraw.diff")
if [ -n "$DT" ]; then
  step "(d) field-level draw diff at tick $DT"
  replay orig1_ddump none VC2RE_DRAWDUMP=$DT VC2RE_MAXTICKS=$DT
  replay brokendraw_ddump "all,$BROKEN_DRAW" VC2RE_DRAWDUMP=$DT VC2RE_MAXTICKS=$DT
  $D "$R/orig1_ddump" "$R/brokendraw_ddump" --draw-dump "$DT" | sed -n '/draw-call dump/,/^DRAW_FIRST/p'
fi
fi
step summary
echo "(a) determinism original/original: $([ $A = 0 ] && echo IDENTICAL || echo DIVERGENT)"
echo "(b) original/all replacements:     $([ $B = 0 ] && echo IDENTICAL || echo DIVERGENT)"
if [ "${SKIP_BROKEN:-0}" != 1 ]; then
echo "(c) state bug detected:            $([ $C = 1 ] && echo "YES at tick $T" || echo NO)"
echo "(d) draw-only bug detected:        $([ $E = 1 ] && echo "YES at draw tick $DT; state hash identical: $(grep -q '(state identical)' "$R/brokendraw.diff" && echo yes || echo NO)" || echo NO)"
fi
echo "results in $R"
