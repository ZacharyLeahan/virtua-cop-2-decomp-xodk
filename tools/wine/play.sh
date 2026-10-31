#!/bin/bash
# usage: play.sh [dd|d3d] outprefix   -- launch, (d3d: switch via Device menu), click through attract/title/menu into Proving Ground gameplay,
# shooting around, with screenshots outprefix-N.png and an fps measurement during gameplay.
R=${1:-dd}; O=${2:-/work/wine/play-$R}
export DISPLAY=:99 WINEPREFIX=${WINEPREFIX:-/work/wine/prefix}
H=$(dirname "$0")
wineserver -k 2>/dev/null; sleep 2
sed -i 's/^DD=1/DD=0/' "$WINEPREFIX/drive_c/vcop2/PROJECT/vcop2.ini" 2>/dev/null
"$H/run.sh" dd; sleep 15
if [ "$R" = d3d ]; then "$H/keys.sh" alt+d; sleep 1; "$H/keys.sh" Return; sleep 8; fi   # Device > Direct 3D (ini selection is ignored at startup)
"$H/click.sh" 320 250; sleep 3                 # attract -> title (needs motion+click)
import -window root $O-title.png
"$H/click.sh" 320 398; sleep 4; import -window root $O-menu.png   # Proving Ground how-to
for i in 1 2 3 4; do "$H/click.sh" 320 300; sleep 4; done          # page through to field select / game
import -window root $O-field.png
"$H/click.sh" 320 300; sleep 8
for i in 1 2 3 4 5 6; do "$H/click.sh" $((200+i*60)) $((150+i*20)); done
import -window root $O-game1.png
"$H/fps.sh" 10
import -window root $O-game2.png
