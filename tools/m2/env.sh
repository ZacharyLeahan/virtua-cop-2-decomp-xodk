# Shared settings for the M2 renderer scripts (sourced). Separate prefix, display and run dir from M1.
: "${M2_ROOT:=/work/m2}"
: "${WINEPREFIX:=$M2_ROOT/prefix}"               # private copy of the M1 prefix
: "${M2_DISPLAY:=:97}"
: "${M2_RUNS:=$M2_ROOT/runs}"
: "${M2_DESKTOP:=800x600}"                       # Wine virtual desktop; the game window is 640x480 + frame
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
GAMEDIR="$WINEPREFIX/drive_c/vcop2/PROJECT"
export WINEPREFIX WINEARCH=win32 DISPLAY=$M2_DISPLAY
export WINEDEBUG=${WINEDEBUG:--all}
export WINEDLLOVERRIDES="dinput=n,b"
winpath() { echo "Z:${1//\//\\}"; }
ensure_x() { pgrep -f "Xvfb $M2_DISPLAY " >/dev/null || { Xvfb $M2_DISPLAY -screen 0 1024x768x24 >/dev/null 2>&1 & sleep 2; }; }
game_pid() { pgrep -f "PPJ2DD.EXE" | while read p; do [ "$(tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -c "^WINEPREFIX=$WINEPREFIX$")" = 1 ] && echo $p; done | head -1; }
stop_game() { WINEPREFIX=$WINEPREFIX wineserver -k 2>/dev/null; sleep 1; }
