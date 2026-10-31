# Shared settings for the M1 harness scripts (sourced). Override any of these in the environment.
: "${M1_ROOT:=/work/m1}"                         # work dir on the droplet
: "${WINEPREFIX:=$M1_ROOT/prefix}"               # private copy of /work/wine/prefix
: "${M1_DISPLAY:=:98}"                           # private Xvfb display
: "${M1_RUNS:=$M1_ROOT/runs}"
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
GAMEDIR="$WINEPREFIX/drive_c/vcop2/PROJECT"
export WINEPREFIX WINEARCH=win32 DISPLAY=$M1_DISPLAY
export WINEDEBUG=${WINEDEBUG:--all}
export WINEDLLOVERRIDES="dinput=n,b"             # load our dinput.dll proxy from the game dir
winpath() { echo "Z:${1//\//\\}"; }               # /work/x -> Z:\work\x
ensure_x() { pgrep -f "Xvfb $M1_DISPLAY " >/dev/null || { Xvfb $M1_DISPLAY -screen 0 1024x768x24 >/dev/null 2>&1 & sleep 2; }; }
game_pid() { pgrep -x PPJ2DD.EXE | head -1; }
stop_game() { wineserver -k 2>/dev/null; sleep 1; }
