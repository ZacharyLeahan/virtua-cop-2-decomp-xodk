#!/bin/bash
# Port replay verification (runs on a droplet): build-port + replay each recording in vc2port + replay_diff against a Wine baseline.
# usage: tools/port/verify_port.sh REC [REC ...]        (REC = recording dir name, e.g. arcade-stage1)
# The baseline for a recording is $BASE/<rec> (hashes.bin + draw.bin from a HOOKS=none Wine replay). The hash covers the whole of .data, so
# environment bytes must be excluded in BOTH runs: tools/port/port_exclude.txt (see docs/port.md "Port replay"). Make a matching baseline with
#   tools/port/wine_baseline.sh REC       (Wine run with VC2RE_EXCLUDE=port_exclude.txt, into $BASE)
# env: REPO (this checkout)  RECS (recordings root)  BASE (baselines, default /work/port-core/m1/runs/pb-<rec>)  GAME (install, default /work/game/VCOP2)
#      EXCL (exclusion list, default tools/port/port_exclude.txt)  OUT (default $REPO/../runs)  DISPLAY (:96)  MAXTICKS  NOBUILD=1  DUMPS=n (also byte-diff dump_n.bin; run the port with VC2_DUMPTICK=n)  NCRES=dir (per-recording <rec>/nc_residue.txt, default beside the input)  PGBASES=a,b,c (Wine's PG_STG load addresses of that baseline)
set -u
REPO=${REPO:-$(cd "$(dirname "$0")/../.." && pwd)}
RECS=${RECS:-/work/lane-act/recordings}; GAME=${GAME:-/work/game/VCOP2}
EXCL=${EXCL:-$REPO/tools/port/port_exclude.txt}
OUT=${OUT:-$REPO/../runs}; BUILD=${BUILD:-$REPO/../build}; export DISPLAY=${DISPLAY:-:96}
mkdir -p "$OUT"
if [ -z "${NOBUILD:-}" ]; then
  [ -f "$BUILD/build.ninja" ] || cmake -G Ninja -S "$REPO" -B "$BUILD" -DVC2_PORT=ON >/dev/null || exit 2
  ninja -C "$BUILD" >"$OUT/build.log" 2>&1 || { echo "BUILD FAILED, see $OUT/build.log"; exit 2; }
fi
pgrep -f "Xvfb $DISPLAY" >/dev/null || { Xvfb $DISPLAY -screen 0 640x480x24 >/dev/null 2>&1 & sleep 2; }
rc=0
for rec in "$@"; do
  base=${BASE:-${BASES:-/work/port-core/m1/runs}/pb-$rec}
  d=$OUT/$rec; rm -rf "$d"; mkdir -p "$d/game/PROJECT"
  # per-run install: BIN/SE shared, PROJECT symlinked except vcop2.ini (the recording's own, else the pinned one the baselines used)
  ln -s "$GAME/BIN" "$d/game/BIN"; ln -s "$GAME/SE" "$d/game/SE"
  for f in "$GAME"/PROJECT/*; do [ "$(basename "$f")" = vcop2.ini ] || ln -s "$f" "$d/game/PROJECT/"; done
  ini=$RECS/$rec/vcop2.ini; [ -f "$ini" ] || ini=${INI:-${M1_ROOT:-/work/port-core/m1}/vcop2.ini.pinned}; cp "$ini" "$d/game/PROJECT/vcop2.ini"
  pgb=${PGBASES:-$(python3 "$REPO/tools/port/pgbases.py" "$base/dump_1.bin" 2>/dev/null)}
  ( cd "$d" && env SDL_AUDIODRIVER=dummy VC2_INPUT=$RECS/$rec/input.vc2i VC2_HASHOUT=$d VC2_EXCLUDE=$EXCL \
      ${pgb:+VC2_PGBASES=$pgb} ${NCRES:+VC2_NCRESIDUE=$NCRES/$rec/nc_residue.txt} ${MAXTICKS:+VC2_MAXTICKS=$MAXTICKS} nice -n 19 timeout 1800 "$BUILD/vc2port" "$d/game" >"$d/port.log" 2>&1 )
  echo "== $rec: $(tail -1 "$d/port.log")"
  python3 "$REPO/tools/replay_diff.py" "$base" "$d" --exclude "$EXCL" --allow-length-mismatch ${DUMPS:+--dumps $DUMPS} >"$d/diff.txt" 2>&1; r=$?
  grep -E "^RESULT|^FIRST_DIVERGENT|^DRAW_FIRST" "$d/diff.txt" | head -5
  [ $r -ne 0 ] && rc=1
done
exit $rc
