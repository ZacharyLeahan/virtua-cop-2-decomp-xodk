#!/bin/bash
# usage: run.sh OUTDIR RENDERER [timeout_s]
#   RENDERER: d3d | dd | gl (through the HGL_CAP proxy, which grabs the window at $FRAMES)
#             gl-direct | d3d-direct (Dllname=OpenGL / Dllname=Direct 3D straight from vcop2.ini)
# Env: INPUT (a .vc2i recording, default /work/m1/runs/rec_play/input.vc2i), MAXTICKS, FRAMES,
#      MODE (vcop2.ini Mode, default 0 = windowed), GLINI (extra hgl_gl.ini lines), D3DDEV (Devicename)
# Runs the original EXE with the M1 harness in fixed-step replay (REALTIME=0) so every renderer sees
# the same ticks. Leaves *.bmp, hgl_gl.log, hgl_cap.log, vc2re.log and hashes.bin in OUTDIR.
. "$(dirname "$0")/env.sh"
OUT=$1; R=$2; T=${3:-300}
: "${INPUT:=/work/m1/runs/rec_play/input.vc2i}" "${MAXTICKS:=2400}" "${FRAMES:=300,420,700,900,1200,1500,1800,2100,2390}" "${MODE:=0}"
mkdir -p "$OUT"; rm -f "$OUT"/*.bmp "$OUT"/hashes.bin "$OUT"/vc2re.log
ensure_x; stop_game
crlf() { sed 's/$/\r/'; }
case $R in
  d3d|dd|gl) DLL=Capture; DEV= ;;
  gl-direct) DLL=OpenGL; DEV= ;;
  d3d-direct) DLL="Direct 3D"; DEV=${D3DDEV:-} ;;
  *) echo "unknown renderer $R"; exit 2 ;;
esac
TARGET=$( [ $R = d3d ] && echo HGL_D3D.DLL || { [ $R = dd ] && echo HGL_DD.DLL || echo HGL_GL.DLL; } )
# vcop2.ini: take the pinned M1 ini and change only the device lines
sed -e "s/^Dllname=.*/Dllname=$DLL\r/" -e "s/^Devicename=.*/Devicename=$DEV\r/" -e "s/^Mode=.*/Mode=$MODE\r/" \
    /work/m1/vcop2.ini.pinned > "$GAMEDIR/vcop2.ini"
{ echo "[hgl_cap]"; echo "target=$TARGET"; echo "frames=$FRAMES"; echo "out=$(winpath "$OUT")"; echo "prefix=${R%%-*}"; echo "delay=${DELAY:-400}"; } | crlf > "$GAMEDIR/hgl_cap.ini"
{ echo "[hgl_gl]"; echo "dump_frames=$FRAMES"; echo "dump_dir=$(winpath "$OUT")"; echo "timing_csv=1"; echo "stats=300"; printf '%b\n' "${GLINI:-}"; } | crlf > "$GAMEDIR/hgl_gl.ini"
{ echo "[vc2re]"; echo "MODE=replay"; echo "INPUT=$(winpath "$INPUT")"; echo "MAXTICKS=$MAXTICKS"; echo "REALTIME=${REALTIME:-0}"; echo "OUT=$(winpath "$OUT")"; [ -n "${DUMPTICK:-}" ] && echo "DUMPTICK=$DUMPTICK"; } | crlf > "$GAMEDIR/vc2re.ini"
rm -f "$GAMEDIR"/hgl_gl.log "$GAMEDIR"/hgl_cap.log "$GAMEDIR"/hgl_gl_timing.csv
cd "$GAMEDIR"
start=$(date +%s)
setsid env -i PATH=/usr/bin:/bin HOME=/root USER=root LANG=C DISPLAY="$DISPLAY" WINEPREFIX="$WINEPREFIX" \
  WINEARCH=win32 WINEDEBUG="$WINEDEBUG" WINEDLLOVERRIDES="$WINEDLLOVERRIDES" \
  wine explorer /desktop=vc2m2,$M2_DESKTOP PPJ2DD.EXE > "$OUT/wine.log" 2>&1 < /dev/null &
sleep 4
while [ -n "$(game_pid)" ]; do
  sleep 1
  [ $(( $(date +%s) - start )) -gt $T ] && { echo "timeout: killing game" >&2; break; }
done
stop_game
cp -f "$GAMEDIR"/hgl_gl.log "$GAMEDIR"/hgl_cap.log "$GAMEDIR"/hgl_gl_timing.csv "$GAMEDIR/vcop2.ini" "$OUT/" 2>/dev/null
echo "$R: $(( $(date +%s) - start )) s; $(tail -1 "$OUT/vc2re.log" 2>/dev/null)"
