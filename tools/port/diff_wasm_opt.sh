#!/bin/bash
# web-opt: differential proof of an optimised WASM build against the -O0 reference (no Wine baseline needed). Per recording: node replay of the
# reference build and of the candidate build (headless null-HGL mode, state hash + draw hash), then tools/replay_diff.py candidate vs reference.
# usage: tools/port/diff_wasm_opt.sh REC [REC ...]        (runs on the wasm droplet)
# env: REF (default /work/web-opt/b0)  CAND (default /work/web-opt/b2)  OUT (default /work/web-opt/runs)  RECS (/work/recordings)  GAME (/work/game/VCOP2)
#      MAXTICKS (cap)  JOBS (parallel recordings, default 3)  REFONLY=1 / CANDONLY=1 (skip a side, reuse its hashes)  TMO (per-run timeout s)
set -u
REPO=$(cd "$(dirname "$0")/../.." && pwd)
REF=${REF:-/work/web-opt/b0}; CAND=${CAND:-/work/web-opt/b2}; OUT=${OUT:-/work/web-opt/runs}; RECS=${RECS:-/work/recordings}; GAME=${GAME:-/work/game/VCOP2}
EXCL=$REPO/tools/port/port_exclude.txt; JOBS=${JOBS:-3}
source /work/emsdk/emsdk_env.sh >/dev/null 2>&1
mkdir -p "$OUT"
run_one() {  # side build rec
  local side=$1 build=$2 rec=$3 d=$OUT/$3/$1
  rm -rf "$d"; mkdir -p "$d/game/PROJECT"
  ln -s "/host$GAME/BIN" "$d/game/BIN"; ln -s "/host$GAME/SE" "$d/game/SE"
  for f in "$GAME"/PROJECT/*; do [ "$(basename "$f")" = vcop2.ini ] || ln -s "/host$f" "$d/game/PROJECT/"; done
  if [ -f "$RECS/$rec/vcop2.ini" ]; then cp "$RECS/$rec/vcop2.ini" "$d/game/PROJECT/vcop2.ini"; else : > "$d/game/PROJECT/vcop2.ini"; fi
  local t0=$(date +%s.%N)
  ( cd "$d" && env VC2_HEADLESS=1 SDL_AUDIODRIVER=dummy VC2_INPUT=/host$RECS/$rec/input.vc2i VC2_HASHOUT=/host$d VC2_EXCLUDE=/host$EXCL \
      ${MAXTICKS:+VC2_MAXTICKS=$MAXTICKS} nice -n 10 timeout ${TMO:-7200} node --stack-size=4000 $build/vc2port.js /host$d/game >"$d/port.log" 2>&1 )
  echo "$(date +%s.%N) $t0" | awk '{printf "%.1f\n", $1-$2}' > "$d/secs"
}
one_rec() {
  local rec=$1
  [ -n "${CANDONLY:-}" ] || run_one ref "$REF" "$rec"
  [ -n "${REFONLY:-}" ] || run_one cand "$CAND" "$rec"
  [ -n "${REFONLY:-}" ] && return
  python3 "$REPO/tools/replay_diff.py" "$OUT/$rec/ref" "$OUT/$rec/cand" --exclude "$EXCL" --allow-length-mismatch >"$OUT/$rec/diff.txt" 2>&1; local r=$?
  printf "== %-20s %s ref %ss cand %ss  [%s | %s]\n" "$rec" "$([ $r = 0 ] && echo IDENTICAL || echo DIFFERENT)" "$(cat $OUT/$rec/ref/secs)" "$(cat $OUT/$rec/cand/secs)" \
    "$(tail -1 $OUT/$rec/cand/port.log | cut -c1-60)" "$(grep -E '^RESULT|^FIRST_DIVERGENT|^DRAW_FIRST' $OUT/$rec/diff.txt | head -3 | tr '\n' ' ')"
}
export -f run_one one_rec; export REPO REF CAND OUT RECS GAME EXCL
printf '%s\n' "$@" | xargs -P "$JOBS" -I{} bash -c 'one_rec {}'
