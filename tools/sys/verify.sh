#!/bin/bash
# Lane SYS verification, run on the droplet from /work/lane-sys/repo.
#   tools/sys/verify.sh "<hooks>" [recording ...]     (default: arcade-stage1 arcade-stage2 arcade-stage3)
# For each recording: baseline replay with HOOKS=none (cached in $BASE/<rec>), then a replay with the
# given hooks, state + draw-stream comparison via tools/replay_diff.py. Prints one RESULT line per recording.
# The hook list goes through $GAMEDIR/vc2re_hooks.txt (HOOKS=@vc2re_hooks.txt) so vc2re.ini is byte-identical in every run.
# Env: TAG (run dir name prefix, default t), SKIP_DEPLOY=1.
export M1_ROOT=/work/lane-sys M1_DISPLAY=:94
. "$(dirname "$0")/../m1/env.sh"
HOOKS=$1; shift
# "SYS" = every non-test hook in src/game/hooks_sys.inc
[ "$HOOKS" = SYS ] && HOOKS=$(sed -n 's/^HOOK(0x[0-9a-f]*, *\([A-Za-z0-9_]*\), *0).*/\1/p' "$REPO/src/game/hooks_sys.inc" | paste -sd,)
echo "hooks: $HOOKS"
RECS=${*:-arcade-stage1 arcade-stage2 arcade-stage3}
TAG=${TAG:-t}; BASE=$M1_ROOT/base; mkdir -p "$BASE" "$M1_RUNS"
[ "${SKIP_DEPLOY:-0}" = 1 ] || "$REPO/tools/m1/deploy.sh" >/dev/null || exit 1
rc=0
for r in $RECS; do
  IN=$M1_ROOT/recordings/$r/input.vc2i
  if [ ! -f "$BASE/$r/hashes.bin" ]; then
    echo "[$r] baseline"
    echo none > "$GAMEDIR/vc2re_hooks.txt"
    VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN "$REPO/tools/sys/launch_sys.sh" "$BASE/$r" 900 | tail -1
  fi
  O=$M1_RUNS/$TAG-$r; rm -rf "$O"
  printf '%s\n' "$HOOKS" > "$GAMEDIR/vc2re_hooks.txt"
  VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN "$REPO/tools/sys/launch_sys.sh" "$O" 900 | tail -1
  python3 "$REPO/tools/replay_diff.py" "$BASE/$r" "$O" > "$O/diff.txt" 2>&1; s=$?
  echo "[$r] exit=$s $(grep -E '^RESULT' "$O/diff.txt" | head -1) $(grep -c ' COV ' "$O/vc2re.log") functions logged"
  [ $s = 0 ] || { rc=1; grep -E "FIRST|DRAW_FIRST|page|symbol" "$O/diff.txt" | head -12; }
done
exit $rc
