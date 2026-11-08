#!/bin/bash
# Lane ACT verification, run on the droplet from /work/lane-act/repo (copy of tools/sys/verify.sh).
#   tools/act/verify.sh "<hooks>" [recording ...]
#   (default recordings: arcade-stage1..3 freeplay-beginner freeplay-all proving-ground -- the standard 6-recording set, ~30 min)
# <hooks>: a comma list, or ACT = every enabled hook in hooks_act.inc, or all = every enabled hook of all lanes
# (hooks.inc + hooks_*.inc, skipping `#if 0` blocks and // lines).
# For each recording: baseline replay with HOOKS=none (cached in $BASE/<rec>; delete $BASE after EVERY rebuild), then a
# replay with the given hooks, state + draw-stream comparison via tools/replay_diff.py. One RESULT line per recording.
# The hook list goes through $GAMEDIR/vc2re_hooks.txt (HOOKS=@vc2re_hooks.txt) so vc2re.ini is byte-identical in every run.
# Env: TAG (run dir name prefix, default t), SKIP_DEPLOY=1, M1_ROOT / M1_DISPLAY (lane workspace).
: "${M1_ROOT:=/work/lane-act}" M1_DISPLAY=${M1_DISPLAY:-:93}
export M1_ROOT M1_DISPLAY
. "$(dirname "$0")/../m1/env.sh"
HOOKS=$1; shift
hooklist() { awk '/^#if 0/{skip=1} /^#endif/{skip=0} !skip && /^HOOK\(0x[0-9a-fA-F]*, *[A-Za-z0-9_]* *, *0\)/{sub(/^HOOK\(0x[0-9a-fA-F]*, */,""); sub(/ *,.*/,""); print}' "$@" | paste -sd,; }
G=$REPO/src/game
[ "$HOOKS" = ACT ] && HOOKS=$(hooklist "$G/hooks_act.inc")
[ "$HOOKS" = all ] && HOOKS=$(hooklist "$G/hooks.inc" "$G"/hooks_*.inc)   # every lane file, incl. hooks_misc.inc
echo "hooks ($(echo "$HOOKS" | tr , '\n' | grep -c .)): $(echo "$HOOKS" | cut -c1-200)"
RECS=${*:-arcade-stage1 arcade-stage2 arcade-stage3 freeplay-beginner freeplay-all proving-ground}
TAG=${TAG:-t}; BASE=$M1_ROOT/base; mkdir -p "$BASE" "$M1_RUNS"
[ "${SKIP_DEPLOY:-0}" = 1 ] || "$REPO/tools/m1/deploy.sh" >/dev/null || exit 1
rc=0
for r in $RECS; do
  IN=$M1_ROOT/recordings/$r/input.vc2i
  if [ ! -f "$BASE/$r/hashes.bin" ]; then
    echo "[$r] baseline"
    echo none > "$GAMEDIR/vc2re_hooks.txt"
    VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN "$REPO/tools/act/launch_act.sh" "$BASE/$r" 900 | tail -1
  fi
  O=$M1_RUNS/$TAG-$r; rm -rf "$O"
  printf '%s\n' "$HOOKS" > "$GAMEDIR/vc2re_hooks.txt"
  VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN "$REPO/tools/act/launch_act.sh" "$O" 900 | tail -1
  python3 "$REPO/tools/replay_diff.py" "$BASE/$r" "$O" > "$O/diff.txt" 2>&1; s=$?
  echo "[$r] exit=$s $(grep -E '^RESULT' "$O/diff.txt" | head -1) $(grep -c ' COV ' "$O/vc2re.log") COV lines: $(grep -o 'COV [A-Za-z0-9_]*' "$O/vc2re.log" | cut -d' ' -f2 | sort -u | paste -sd' ')"
  [ $s = 0 ] || { rc=1; grep -E "FIRST|DRAW_FIRST|page|symbol" "$O/diff.txt" | head -12; }
done
exit $rc
