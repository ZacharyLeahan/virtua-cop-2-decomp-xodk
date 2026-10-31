#!/bin/bash
# usage: fps.sh [seconds]  -- grab the game area at 60 Hz, count frames whose pixels differ from the previous one
S=${1:-10}
ffmpeg -nostdin -loglevel error -f x11grab -framerate 60 -video_size 640x460 -i :99+0,20 -t $S -f framemd5 - 2>/dev/null \
 | grep -v '^#' | awk -F', *' '{print $NF}' | awk -v s=$S 'NR==1||$1!=p{c++} {p=$1; n++} END{printf "grabbed %d, distinct %d => %.1f unique frames/s\n", n, c, c/s}'
