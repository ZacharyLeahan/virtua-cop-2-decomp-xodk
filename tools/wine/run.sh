#!/bin/bash
# Usage: run.sh [dd|d3d] [screenshot.png] [seconds-to-wait]
# Starts Xvfb :99 (if needed) and PPJ2DD.EXE under Wine in a 640x480 Wine virtual desktop
# (full-screen mode change fails on Xvfb: "Set DisplayMode" dialog). Selects renderer + debug FPS in vcop2.ini.
R=${1:-dd}; SHOT=$2; WAIT=${3:-20}
export DISPLAY=:99 WINEPREFIX=${WINEPREFIX:-/work/wine/prefix} WINEARCH=win32 WINEDEBUG=${WINEDEBUG:-err+all,fixme-all}
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1024x768x24 >/dev/null 2>&1 & sleep 2; }
D="$WINEPREFIX/drive_c/vcop2/PROJECT"; INI="$D/vcop2.ini"
[ -f "$INI" ] || printf '[GraphicDevice]\r\nMode=1\r\nWidth=640\r\nHeight=480\r\nColor=16\r\n[System]\r\n' > "$INI"
setkey() { # section key value
  grep -q "^\[$1\]" "$INI" || printf '[%s]\r\n' "$1" >> "$INI"
  grep -q "^$2=" "$INI" && sed -i "s/^$2=.*/$2=$3\r/" "$INI" || sed -i "/^\[$1\]/a $2=$3\r" "$INI"; }
case $R in
  dd)  setkey GraphicDevice Dllname "Direct Draw"; setkey GraphicDevice Devicename "";;
  d3d) setkey GraphicDevice Dllname "Direct 3D"; setkey GraphicDevice Devicename "Direct3D HAL";;
esac
[ "${DEBUG:-1}" = 1 ] && setkey Secret DebugString ON
setkey System FrameSkip ${FRAMESKIP:-1}
cd "$D"
wine explorer /desktop=vc,640x480 PPJ2DD.EXE > /work/wine/run-$R.log 2>&1 &
if [ -n "$SHOT" ]; then sleep "$WAIT"; import -window root "$SHOT"; fi
