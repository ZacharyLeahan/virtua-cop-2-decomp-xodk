#!/bin/bash
# lane ACT copy of tools/m1/launch.sh with a per-prefix game_pid.
# usage: launch.sh OUTDIR [timeout_s]  -- run PPJ2DD.EXE once with the harness, VC2RE_* taken from the
# environment (MODE, HOOKS, INPUT, MAXTICKS, ...). OUT is set to OUTDIR. Blocks until the game exits
# or the timeout expires (then kills it). Restores the pinned vcop2.ini first so every run starts
# from identical config.
. "$(dirname "$0")/../m1/env.sh"
# per-prefix game_pid: other lanes run PPJ2DD.EXE on the same droplet, and the stock `pgrep -x PPJ2DD.EXE` would make this
# script wait for their games too (until its timeout)
game_pid() { for p in $(pgrep -x PPJ2DD.EXE); do tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -qx "WINEPREFIX=$WINEPREFIX" && { echo $p; return; }; done; }
OUT=$1; T=${2:-600}
mkdir -p "$OUT"; rm -f "$OUT"/hashes.bin "$OUT"/vc2re.log "$OUT"/dump_*.bin
# ini for this run: $M1_INI, else vcop2.ini beside the replayed input (a recording made with game settings such as
# Continue/1PLife; see docs/recordings.md), else the pinned one
INI_SRC=$M1_ROOT/vcop2.ini.pinned
[ -n "${VC2RE_INPUT_UNIX:-}" ] && [ -f "$(dirname "$VC2RE_INPUT_UNIX")/vcop2.ini" ] && INI_SRC=$(dirname "$VC2RE_INPUT_UNIX")/vcop2.ini
[ -n "${M1_INI:-}" ] && INI_SRC=$M1_INI
[ -f "$INI_SRC" ] && cp "$INI_SRC" "$GAMEDIR/vcop2.ini"
ensure_x
stop_game
# Pin the Wine registry too: Wine rewrites *.reg on every run, and a run that changes settings (Device Select in `menus` /
# `rec7-d`) leaked into the startup state of the NEXT run (rec7-d diverged at tick 1 depending on what ran before it).
# The first run in a lane snapshots the registry; every run restores it.
wineserver -w 2>/dev/null
if [ -d "$M1_ROOT/reg.pinned" ]; then cp "$M1_ROOT"/reg.pinned/*.reg "$WINEPREFIX/"
else mkdir -p "$M1_ROOT/reg.pinned" && cp "$WINEPREFIX"/*.reg "$M1_ROOT/reg.pinned/"; fi
export VC2RE_OUT=$(winpath "$OUT")
[ -n "$VC2RE_INPUT_UNIX" ] && export VC2RE_INPUT=$(winpath "$VC2RE_INPUT_UNIX")
cd "$GAMEDIR"
start=$(date +%s.%N)
# Settings go to vc2re.ini next to the EXE, NOT the environment: the EXE's CRT copies every
# environment string into its own heap (16-byte granularity) and keeps pointers in .data, so any
# variable that differs between runs or configurations (SSH_CLIENT, VC2RE_HOOKS=...) changes the state.
# Wine runs with a fixed, minimal environment.
{ printf '[vc2re]\r\n'; env | grep '^VC2RE_' | grep -v '^VC2RE_INPUT_UNIX=' | sed 's/^VC2RE_//; s/$/\r/'; } > "$GAMEDIR/vc2re.ini"
setsid env -i PATH=/usr/bin:/bin HOME=/root USER=root LANG=C DISPLAY="$DISPLAY" WINEPREFIX="$WINEPREFIX" \
  WINEARCH=win32 WINEDEBUG="$WINEDEBUG" WINEDLLOVERRIDES="$WINEDLLOVERRIDES" \
  wine explorer /desktop=vc2re,640x480 PPJ2DD.EXE > "$OUT/wine.log" 2>&1 < /dev/null &
if [ "${LAUNCH_BG:-0}" = 1 ]; then exit 0; fi
sleep 3
while [ -n "$(game_pid)" ]; do
  sleep 0.5
  if [ $(echo "$(date +%s.%N) - $start > $T" | bc) = 1 ]; then echo "timeout: killing game" >&2; break; fi
done
stop_game
echo "run took $(echo "$(date +%s.%N) - $start" | bc) s; $(tail -1 "$OUT/vc2re.log" 2>/dev/null)"
