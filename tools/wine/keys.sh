#!/bin/bash
# usage: keys.sh key... ; focus game window then send keys with small delays
export DISPLAY=:99
W=$(xdotool search --name "VirtuaSquad 2" | head -1)
xdotool windowfocus $W 2>/dev/null
for k in "$@"; do xdotool key --delay 100 $k; sleep 0.4; done
