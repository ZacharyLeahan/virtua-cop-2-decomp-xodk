#!/bin/bash
# Copy the built DLLs + exclusion list into the game dir of the M1 Wine prefix and pin the ini
# settings the harness relies on (windowed 640x480 DirectDraw, FrameSkip=0).
set -e
. "$(dirname "$0")/env.sh"
B=${BUILD:-$REPO/build}
cp "$B/vc2re.dll" "$B/dinput.dll" "$GAMEDIR/"
cp "$REPO/tools/m1/vc2re_exclude.txt" "$GAMEDIR/"
INI="$GAMEDIR/vcop2.ini"
# Start from the existing pin when there is one: replays that exit through Config_SaveIni (menus, rec7-d) rewrite the live
# ini, and re-pinning that would leak one run's settings into every later run in this lane.
[ -f "$M1_ROOT/vcop2.ini.pinned" ] && cp "$M1_ROOT/vcop2.ini.pinned" "$INI"
setkey() { grep -q "^\[$1\]" "$INI" || printf '[%s]\r\n' "$1" >> "$INI"
  grep -q "^$2=" "$INI" && sed -i "s/^$2=.*/$2=$3\r/" "$INI" || sed -i "/^\[$1\]/a $2=$3\r" "$INI"; }
setkey GraphicDevice Dllname "Direct Draw"; setkey GraphicDevice Devicename ""; setkey GraphicDevice DD 0
setkey GraphicDevice Mode 1; setkey GraphicDevice Width 640; setkey GraphicDevice Height 480; setkey GraphicDevice Color 16
setkey System FrameSkip 0; setkey Secret DebugString OFF
cp "$INI" "$M1_ROOT/vcop2.ini.pinned"            # launch.sh restores this before every run
echo "deployed to $GAMEDIR"
