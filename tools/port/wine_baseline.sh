#!/bin/bash
# Make a Wine (HOOKS=none) baseline whose hashes honour tools/port/port_exclude.txt, for verify_port.sh.
# env: NAME (output dir under $M1_ROOT/runs, default pb-REC)  EXCLUDE_FILE (default tools/port/port_exclude.txt; an empty file = no exclusion, for raw dumps)  RECS
# usage: tools/port/wine_baseline.sh REC [MAXTICKS [DUMPTICK]]  (a dump at tick 1 is always taken: it tells the port where Wine loaded PG_STG*.DLL)  ->  $M1_ROOT/runs/pb-REC   (needs a private Wine prefix; see docs/port.md)
REC=$1
export M1_ROOT=${M1_ROOT:-/work/port-core/m1} M1_DISPLAY=${M1_DISPLAY:-:92}
cd "$(dirname "$0")/../.."; . tools/m1/env.sh
IN=${RECS:-/work/lane-act/recordings}/$REC/input.vc2i
echo none > $GAMEDIR/vc2re_hooks.txt
O=$M1_ROOT/runs/${NAME:-pb-$REC}; rm -rf $O
export VC2RE_EXCLUDE=$(winpath "${EXCLUDE_FILE:-$(pwd)/tools/port/port_exclude.txt}")
VC2RE_MAXTICKS=${2:-0} VC2RE_DUMPTICK=${3:-1} VC2RE_MODE=replay VC2RE_DRAWHASH=1 VC2RE_HOOKS=@vc2re_hooks.txt VC2RE_INPUT_UNIX=$IN tools/m1/launch.sh $O 1800 | tail -1
grep -a "state arena\|PG_STG" $O/vc2re.log | head -2
