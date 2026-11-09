#!/bin/bash
# wasm-replay: replay proof for the WASM build (runs on the wasm droplet). Per recording: per-run install copy (the recording's vcop2.ini), node replay of
# build/vc2port.js in headless mode (VC2_HEADLESS=1: null HGL backend, draw calls only hashed), tools/replay_diff.py against the Wine baseline.
# usage: tools/port/verify_wasm.sh REC [REC ...]
# env: REPO (default: this checkout)  W (work dir, default /work/port-wasm)  BUILD (default $W/build)  RECS (default /work/recordings)  GAME (/work/game/VCOP2)
#      BASES (baselines root: pb-<rec>)  NCRES (nc_residue root: <rec>/nc_residue.txt)  M1_ROOT (for vcop2.ini.pinned)  EXCL  OUT (default $W/wruns)
#      MAXTICKS  NOBUILD=1 (default: ninja is run)  DUMPS=n  FIRST=1 (print the first divergent state/draw tick of replay_diff)  PORTC=1 compares nothing, only sets the label
set -u
REPO=${REPO:-$(cd "$(dirname "$0")/../.." && pwd)}; W=${W:-/work/port-wasm}; BUILD=${BUILD:-$W/build}
RECS=${RECS:-/work/recordings}; GAME=${GAME:-/work/game/VCOP2}; EXCL=${EXCL:-$REPO/tools/port/port_exclude.txt}
BASES=${BASES:-$W/base/runs}; NCRES=${NCRES:-$W/base/nc}; M1_ROOT=${M1_ROOT:-$W/base/nc}; OUT=${OUT:-$W/wruns}
source /work/emsdk/emsdk_env.sh >/dev/null 2>&1
mkdir -p "$OUT"
if [ -z "${NOBUILD:-}" ]; then
  ninja -C "$BUILD" >"$OUT/build.log" 2>&1 || { echo "BUILD FAILED, see $OUT/build.log"; exit 2; }
fi
rc=0
for rec in "$@"; do
  base=$BASES/pb-$rec
  d=$OUT/$rec; rm -rf "$d"; mkdir -p "$d/game/PROJECT"
  ln -s "/host$GAME/BIN" "$d/game/BIN"; ln -s "/host$GAME/SE" "$d/game/SE"   # targets resolve inside the emscripten fs (NODEFS mount of / at /host)
  for f in "$GAME"/PROJECT/*; do [ "$(basename "$f")" = vcop2.ini ] || ln -s "/host$f" "$d/game/PROJECT/"; done
  ini=$RECS/$rec/vcop2.ini; [ -f "$ini" ] || ini=$M1_ROOT/vcop2.ini.pinned; cp "$ini" "$d/game/PROJECT/vcop2.ini"
  pgb=${PGBASES:-$(python3 "$REPO/tools/port/pgbases.py" "$base/dump_1.bin" 2>/dev/null)}
  t0=$(date +%s.%N)
  ( cd "$d" && env VC2_HEADLESS=1 SDL_AUDIODRIVER=dummy VC2_INPUT=/host$RECS/$rec/input.vc2i VC2_HASHOUT=/host$d VC2_EXCLUDE=/host$EXCL \
      ${pgb:+VC2_PGBASES=$pgb} ${NCRES:+VC2_NCRESIDUE=/host$NCRES/$rec/nc_residue.txt} ${MAXTICKS:+VC2_MAXTICKS=$MAXTICKS} ${EXTRAENV:-} \
      nice -n 19 timeout ${TMO:-3000} node --stack-size=4000 $BUILD/vc2port.js /host$d/game >"$d/port.log" 2>&1 )
  t1=$(date +%s.%N)
  echo "== $rec: $(tail -1 "$d/port.log") ($(echo "$t1 - $t0" | bc | cut -c1-6) s)"
  python3 "$REPO/tools/replay_diff.py" "$base" "$d" --exclude "$EXCL" --allow-length-mismatch ${DUMPS:+--dumps $DUMPS} >"$d/diff.txt" 2>&1; r=$?
  grep -E "^RESULT|^FIRST_DIVERGENT|^DRAW_FIRST" "$d/diff.txt" | head -5
  [ $r -ne 0 ] && rc=1
done
exit $rc
