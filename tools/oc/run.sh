#!/bin/bash
# Run one batch agent with opencode (DeepSeek V4.1 Flash on Fireworks) non-interactively.
#   tools/oc/run.sh LABEL BRIEF.md
# The full transcript goes to extract/oc/LABEL.log. The agent writes its final report to extract/oc/LABEL.report.md.
set -u
LABEL=$1; BRIEF=$2
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
MODEL=${OC_MODEL:-fireworks-ai/accounts/fireworks/models/deepseek-v4p1-flash}
mkdir -p "$ROOT/extract/oc"
PROMPT="$(cat "$BRIEF")

---
Temporary files: use $ROOT/extract/tmp/ (create it), never /tmp; headless opencode rejects paths outside the repo.
Final step (mandatory): write your final report (the format above) to $ROOT/extract/oc/$LABEL.report.md, then stop."
cd "$ROOT"
timeout ${OC_TIMEOUT:-5400} opencode run -m "$MODEL" --title "vc2 $LABEL" "$PROMPT" > "$ROOT/extract/oc/$LABEL.log" 2>&1
rc=$?
echo "opencode $LABEL exited rc=$rc"
[ -f "$ROOT/extract/oc/$LABEL.report.md" ] && cat "$ROOT/extract/oc/$LABEL.report.md" || { echo "(no report; log tail:)"; tail -c 1500 "$ROOT/extract/oc/$LABEL.log"; }
