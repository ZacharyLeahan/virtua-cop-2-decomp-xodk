#!/bin/bash
# usage: click.sh X Y [outfile.png [wait]]  -- DInput needs real motion first, then a held press
export DISPLAY=:99
for i in 1 2 3; do xdotool mousemove $(($1-20)) $(($2-10)); sleep 0.15; xdotool mousemove $1 $2; sleep 0.15; done
xdotool mousedown 1; sleep 0.4; xdotool mouseup 1
[ -n "$3" ] && { sleep ${4:-3}; import -window root "$3"; }
