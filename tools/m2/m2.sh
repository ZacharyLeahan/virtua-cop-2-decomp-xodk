#!/bin/bash
# M2 pipeline: build -> deploy -> replay the same recording with HGL_D3D and HGL_GL (and HGL_DD) under
# the M1 fixed-step harness -> grab the same frames -> side-by-side PNGs + metrics + state-hash check.
# usage: m2.sh [OUTDIR] [INPUT.vc2i]      env: SKIP_BUILD=1, MAXTICKS, FRAMES, RENDERERS="d3d gl dd"
set -e
. "$(dirname "$0")/env.sh"
OUT=${1:-$M2_RUNS/m2}; export INPUT=${2:-/work/m1/runs/rec_play/input.vc2i}
: "${RENDERERS:=d3d gl}"
export MAXTICKS=${MAXTICKS:-2400} FRAMES=${FRAMES:-300,420,700,900,1200,1500,1800,2100,2390}
[ "${SKIP_BUILD:-0}" = 1 ] || { cmake -G Ninja -B "$REPO/build" -S "$REPO" -DCMAKE_TOOLCHAIN_FILE="$REPO/cmake/toolchain-i686-mingw.cmake" >/dev/null; ninja -C "$REPO/build"; }
"$(dirname "$0")/deploy.sh"
mkdir -p "$OUT"
for r in $RENDERERS; do "$(dirname "$0")/run.sh" "$OUT/$r" $r 900; done
set +e
for r in $RENDERERS; do [ $r = d3d ] && continue
  echo "== d3d vs $r"; "$(dirname "$0")/compare.sh" "$OUT/d3d" d3d "$OUT/$r" $r "$OUT/cmp_$r"
  echo "== game state, d3d vs $r (renderer must not change the game; g_hglInfo differs by design)"
  python3 "$REPO/tools/replay_diff.py" "$OUT/d3d" "$OUT/$r" | tail -12
done
