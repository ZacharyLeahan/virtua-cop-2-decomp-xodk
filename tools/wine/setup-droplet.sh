#!/bin/bash
# Reproducible Wine setup for Virtua Squad 2 (Virtua Cop 2 PC). Run as root on the Ubuntu 24.04 droplet.
# Expects the CD data track extracted at $GAME (AUTORUN.INF, VCOP2/{PROJECT,BIN,SE}).
set -e
GAME=${GAME:-/work/game}
export WINEPREFIX=${WINEPREFIX:-/work/wine/prefix} WINEARCH=win32 WINEDEBUG=-all
dpkg --add-architecture i386 2>/dev/null || true
apt-get update >/dev/null   # needed after adding i386, or wine32:i386 is "not found"
apt-get install -y mingw-w64 cmake ninja-build python3 rsync >/dev/null
apt-get install -y wine wine32:i386 xvfb xdotool ffmpeg imagemagick x11-apps >/dev/null
mkdir -p "$(dirname "$WINEPREFIX")"
xvfb-run -a wineboot -i
# --- CD drive: D: -> $GAME, type cdrom, label VS2
ln -sfn "$GAME" "$WINEPREFIX/dosdevices/d:"
ln -sfn /dev/null "$WINEPREFIX/dosdevices/d::"
echo -n VS2 > "$GAME/.windows-label"
xvfb-run -a wine reg add 'HKCU\Software\Wine\Drives' /v 'd:' /d cdrom /f
# --- "install" (what SETUP.EXE does): copy VCOP2 tree to C:\vcop2 (loader wants BIN next to PROJECT)
rm -rf "$WINEPREFIX/drive_c/vcop2"; cp -r "$GAME/VCOP2" "$WINEPREFIX/drive_c/vcop2"
chmod -R u+w "$WINEPREFIX/drive_c/vcop2"
# --- install the helper scripts next to the prefix; run.sh writes/edits vcop2.ini (it lives in C:\vcop2\PROJECT, created by the game on first run)
WINEPREFIX=$WINEPREFIX wineserver -w   # let wine flush the registry before the prefix is copied (setup-lanes.sh)
mkdir -p /work/wine; cp "$(dirname "$0")"/{run,play,click,keys,fps}.sh /work/wine/; chmod +x /work/wine/*.sh
echo "setup done. Run: /work/wine/run.sh [dd|d3d] [shot.png]   or   /work/wine/play.sh dd /work/wine/out"
