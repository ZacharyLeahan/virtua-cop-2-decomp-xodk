#!/bin/bash
# usage: record.sh OUTDIR [idle|play]  -- run the original game (no replacements) in record mode at
# real-time pace and drive it with xdotool: 'play' = the tools/wine/play.sh route (attract -> title ->
# Proving Ground how-to pages -> field select -> gameplay with shooting), 'idle' = no input (attract).
# Writes OUTDIR/input.vc2i, OUTDIR/hashes.bin, OUTDIR/vc2re.log.
. "$(dirname "$0")/env.sh"
OUT=$1; WHAT=${2:-play}
export VC2RE_MODE=record VC2RE_HOOKS=${VC2RE_HOOKS:-none}
LAUNCH_BG=1 "$(dirname "$0")/launch.sh" "$OUT"
click() { # X Y : DInput needs real motion events before a held press (see docs/running-under-wine.md)
  for i in 1 2 3; do xdotool mousemove $(($1-20)) $(($2-10)); sleep 0.15; xdotool mousemove $1 $2; sleep 0.15; done
  xdotool mousedown 1; sleep 0.4; xdotool mouseup 1; }
shot() { import -window root "$OUT/$1.png"; }
sleep 15
if [ "$WHAT" = play ]; then
  click 320 250; sleep 3; shot title           # attract -> title
  click 320 398; sleep 4; shot menu            # Proving Ground how-to
  for i in 1 2 3 4; do click 320 300; sleep 4; done
  shot field
  click 320 300; sleep 8                       # field select -> game
  for i in 1 2 3 4 5 6; do click $((200+i*60)) $((150+i*20)); done
  shot game1
  for i in 1 2 3 4 5 6 7 8; do click $((140+i*45)) $((200+(i%3)*40)); sleep 0.5; done
  shot game2
  sleep 3
else
  sleep 30
fi
stop_game
echo "recorded: $(grep -c . "$OUT/vc2re.log") log lines; $(stat -c %s "$OUT/input.vc2i") bytes input"
