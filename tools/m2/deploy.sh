#!/bin/bash
# Copy HGL_GL.DLL, HGL_CAP.DLL and the M1 harness (dinput proxy + vc2re.dll) into the M2 prefix.
set -e
. "$(dirname "$0")/env.sh"
B=${BUILD:-$REPO/build}
cp "$B/HGL_GL.DLL" "$B/HGL_CAP.DLL" "$B/vc2re.dll" "$B/dinput.dll" "$GAMEDIR/"
cp "$REPO/tools/m1/vc2re_exclude.txt" "$GAMEDIR/"
echo "deployed to $GAMEDIR"
