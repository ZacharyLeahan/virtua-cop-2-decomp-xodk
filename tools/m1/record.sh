#!/bin/bash
# usage: record.sh OUTDIR [idle|play|arcade1|arcade2|arcade3|pg] [GAMEPLAY_SECONDS]
# Runs the original game (no replacements) in record mode at real-time pace, driven with xdotool:
#   play     the old tools/wine/play.sh route (title -> Arcade Game menu entry -> how-to pages -> course select
#            -> gameplay with a few clicks; ~2500 ticks, mode 7)
#   arcade1|2|3  title -> Arcade Game -> course select, pick Beginner / Medium / Expert -> closed-loop shooter
#            (tools/m1/drive.py play: aims at the enemy attack rings, reloads, answers CONTINUE? with Start)
#   pg       title -> Proving Ground -> closed-loop shooter (game modes 0xb/0xc)
#   idle     no input (attract demo)
# GAMEPLAY_SECONDS (default 200) is the time spent in the shooter. Writes OUTDIR/input.vc2i, hashes.bin,
# draw.bin, vc2re.log (the log has a live 'game mode X at tick N' timeline) and a few screenshots.
. "$(dirname "$0")/env.sh"
OUT=$1; WHAT=${2:-play}
export VC2RE_MODE=record VC2RE_HOOKS=${VC2RE_HOOKS:-none} VC2RE_DRAWHASH=1
SECS=${3:-200}; DRV="python3 $(dirname "$0")/drive.py"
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
elif [ "$WHAT" = idle ]; then
  sleep 30
else
  $DRV click 320 250; sleep 3; shot title          # attract -> title
  $DRV click 320 400; sleep 3                      # title -> menu (Arcade Game / Proving Ground)
  case $WHAT in
    arcade*) $DRV click 320 398; sleep 1          # Arcade Game -> course select
             $DRV select ${WHAT#arcade}; sleep 8; shot stage;;
    pg)      $DRV click 320 431; sleep 6; shot pgmenu;;
  esac
  $DRV play $SECS > "$OUT/drive.out" 2>&1
  shot end
fi
stop_game
echo "recorded: $(grep -c . "$OUT/vc2re.log") log lines; $(stat -c %s "$OUT/input.vc2i") bytes input"
