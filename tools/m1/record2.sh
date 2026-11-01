#!/bin/bash
# usage: record2.sh OUTDIR COURSE(1|2|3) [MAX_SECONDS, default 900]
# Whole-course recording with the memory-reading bot (drive2.py). Free-play settings come from
# $M1_ROOT/vcop2.ini.rec (Continue=10 = free play / unlimited continues, 1PLife=9); the ini is copied to
# OUTDIR/vcop2.ini so launch.sh uses it for every replay of this recording (see docs/recordings.md).
. "$(dirname "$0")/env.sh"
OUT=$1; C=${2:-1}; SECS=${3:-900}; H=$(dirname "$0")
export VC2RE_MODE=record VC2RE_HOOKS=${VC2RE_HOOKS:-none} VC2RE_DRAWHASH=1
mkdir -p "$OUT"; cp "${REC_INI:-$M1_ROOT/vcop2.ini.rec}" "$OUT/vcop2.ini"
M1_INI="$OUT/vcop2.ini" LAUNCH_BG=1 "$H/launch.sh" "$OUT"
sleep 4
# Navigate the title menu to Arcade Game from game memory (robust for a REALTIME=0 max-speed run, where
# fixed-sleep drive.py clicks do not line up).  Course select is left to time out -> FILE 1 (Beginner).
python3 "$H/drive2.py" nav 60 > "$OUT/nav.out" 2>&1
import -window root "$OUT/stage.png"
${BOT:-python3 "$H/drive2.py" play $SECS} > "$OUT/drive.out" 2>&1
import -window root "$OUT/end.png"
stop_game
echo "recorded: $(stat -c %s "$OUT/input.vc2i") bytes input"; python3 "$H/recinfo.py" "$OUT"
