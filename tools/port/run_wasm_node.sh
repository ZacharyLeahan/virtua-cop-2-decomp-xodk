#!/bin/bash
# run the WASM build under node on the droplet (usage: run_wasm_node.sh [build-dir] [-- extra node args]); the host game install is mounted at /game by src/port/wasm_pre.js
B=${1:-/work/port-wasm/build}
source /work/emsdk/emsdk_env.sh >/dev/null 2>&1
cd $B && VC2_GAMEDIR_HOST=${VC2_GAMEDIR_HOST:-/work/game/VCOP2} timeout ${TMO:-120} node --stack-size=4000 vc2port.js /game > run.log 2>&1; echo "exit $?" >> run.log; tail -${TAILN:-40} run.log | cut -c1-240
