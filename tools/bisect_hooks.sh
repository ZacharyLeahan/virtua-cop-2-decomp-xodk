#!/bin/bash
# Find the hook(s) that make a recording diverge, by bisection. Run on the droplet from a repo copy.
#   tools/bisect_hooks.sh RECORDING MAXTICKS [HOOKLIST_FILE]
# Uses the tools/act/verify.sh workspace conventions (M1_ROOT, M1_DISPLAY; default /work/lane-sys, :94).
# Baselines are cached per (recording, maxticks). Prints the culprit set at the end. Assumes the build is deployed.
set -u
REC=$1; MAX=$2
: "${M1_ROOT:=/work/lane-sys}" "${M1_DISPLAY:=:94}"; export M1_ROOT M1_DISPLAY
. "$(dirname "$0")/m1/env.sh"
G=$REPO/src/game
hooklist() { awk '/^#if 0/{skip=1} /^#endif/{skip=0} !skip && /^HOOK\(0x[0-9a-fA-F]*, *[A-Za-z0-9_]* *, *0\)/{sub(/^HOOK\(0x[0-9a-fA-F]*, */,""); sub(/ *,.*/,""); print}' "$@"; }
ALL=$(if [ $# -ge 3 ]; then cat "$3"; else hooklist "$G/hooks.inc" "$G"/hooks_*.inc; fi)
IN=$M1_ROOT/recordings/$REC/input.vc2i
B=$M1_ROOT/bisect/base-$REC-$MAX; mkdir -p "$M1_ROOT/bisect"
run() { # $1 out dir, $2 hooks (comma list or none)
  rm -rf "$1"; printf '%s\n' "$2" > "$GAMEDIR/vc2re_hooks.txt"
  VC2RE_MAXTICKS=$MAX VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN \
    "$REPO/tools/act/launch_act.sh" "$1" 1800 >/dev/null 2>&1
}
[ -f "$B/hashes.bin" ] || run "$B" none
# KEEP (env, optional file): hooks always enabled and never bisected, e.g. a mode handler plus the callees
# that depend on its stack frame, so that subsets never split such a pair.
KEEPL=$( [ -n "${KEEP:-}" ] && cat "$KEEP" )
[ -n "$KEEPL" ] && ALL=$(echo "$ALL" | grep -vxF -f <(echo "$KEEPL"))
n=0
bad() { # returns 0 if the hook set diverges
  n=$((n+1)); local O=$M1_ROOT/bisect/t$n; run "$O" "$(printf '%s\n%s\n' "$KEEPL" "$1" | grep . | paste -sd,)"
  python3 "$REPO/tools/replay_diff.py" "$B" "$O" > "$O/diff.txt" 2>&1; local s=$?
  echo "  test $n: $(echo "$1" | wc -l) hooks -> $( [ $s = 0 ] && echo ok || grep -m1 -E 'FIRST DIVERGENT|STOPPED' "$O/diff.txt" | cut -c1-90)" >&2
  # MATCH (env, optional regex): only count a divergence as "bad" if the diff output matches it, e.g.
  # MATCH='DRAW TICK: 10951' to chase one specific divergence while ignoring others caused by breaking stack-layout pairs.
  [ $s != 0 ] && { [ -z "${MATCH:-}" ] || grep -qE "$MATCH" "$O/diff.txt"; }
}
# Note: a subset can diverge EARLIER than the full set when it splits a stack-layout pair
# (e.g. a mode handler and the replaced callees that rely on its frame); use MATCH to stay on target.
# Classic delta debugging for a minimal failing subset (handles interacting pairs).
ddmin() {
  local set="$1" k=2
  while [ "$(echo "$set" | wc -l)" -ge 2 ]; do
    local total; total=$(echo "$set" | wc -l); local size=$(( (total + k - 1) / k )) found=0
    for ((i=0; i<k; i++)); do
      local chunk; chunk=$(echo "$set" | sed -n "$((i*size+1)),$(((i+1)*size))p"); [ -z "$chunk" ] && continue
      if bad "$chunk"; then set="$chunk"; k=2; found=1; break; fi
      local rest; rest=$(echo "$set" | grep -vxF -f <(echo "$chunk"))
      if [ -n "$rest" ] && bad "$rest"; then set="$rest"; k=$(( k>2 ? k-1 : 2 )); found=1; break; fi
    done
    if [ $found = 0 ]; then [ $k -ge "$total" ] && break; k=$(( k*2 > total ? total : k*2 )); fi
  done
  echo "$set"
}
echo "bisect $REC max=$MAX over $(echo "$ALL" | wc -l) hooks"
bad "$ALL" || { echo "full set does not diverge within $MAX ticks"; exit 0; }
echo "CULPRITS: $(ddmin "$ALL" | paste -sd' ')"
