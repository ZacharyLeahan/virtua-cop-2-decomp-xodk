#!/bin/bash
# sync to the droplet and build the WASM port in the background (usage: sync_wasm.sh user@build-host [workdir]); log in $W/build.log, "BUILD-DONE" at its end
H=${1:?usage: sync_wasm.sh user@build-host [workdir]}; W=${2:-/work/port-wasm}
cd "$(dirname "$0")/../.." && ssh $H "mkdir -p $W/repo" && rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git --exclude replay-runs ./ $H:$W/repo/ \
 && ssh $H "source /work/emsdk/emsdk_env.sh >/dev/null 2>&1; cd $W/repo && [ -d ../build ] || emcmake cmake -G Ninja -S . -B ../build -DVC2_WASM=ON > ../cfg.log 2>&1; cd ../build; (nohup sh -c 'nice -n 19 ninja -j3 -k 0 > ../build.log 2>&1; echo BUILD-DONE >> ../build.log' >/dev/null 2>&1 </dev/null &) ; echo started"
