#!/bin/bash
# droplet only: real-time headless Chrome run of the wasm port, driven by wasm_cdp.js.
# usage: run_wasm_cdp.sh <env=A=1,B=2> <seconds> <outdir> [autoplay-script] [shotEverySecs]
# autoplay-script (host file, lines "<flip> cmd ...", see plat_autoplay.c) is served as /auto.txt and VC2_AUTOPLAY=/auto.txt VC2_SHOT_DIR=/shots are added to the env.
W=${W:-/work/port-wasm}; ENVQ=${1:-VC2_PLAT_LOG=1}; SECS=${2:-60}; OUT=${3:-$W/shots}; AUTO=$4; EVERY=${5:-0}; PORT=${PORT:-8098}; CDP=${CDP:-9223}
NODE=${NODE:-$(ls /work/emsdk/node/*/bin/node | head -1)}
mkdir -p $W/www $OUT && cd $W/www && ln -sfn $W/build/vc2port.js vc2port.js && ln -sfn $W/build/vc2port.wasm vc2port.wasm && cp -f $W/repo/src/port/wasm_shell.html index.html
ln -sfn ${VC2_GAMEDIR_HOST:-/work/game/VCOP2} gamedata
(cd gamedata/ && find . -type f | sed 's|^\./||' | python3 -c 'import sys,json;print(json.dumps(sorted(l.strip() for l in sys.stdin)))') > $W/www/manifest.json
ln -sfn ${VC2_RECS:-/work/recordings} $W/www/recs   # wasm-replay: EXTRAQ="rec=/recs/<rec>/&recfiles=input.vc2i,wmcmd.txt" + env VC2_INPUT=/rec/input.vc2i,VC2_HASHOUT=/out,VC2_HEADLESS=1 replays a recording in the browser
Q="src=/gamedata/${EXTRAQ:+&$EXTRAQ}"
if [ -n "$AUTO" ]; then cp -f "$AUTO" $W/www/auto.txt; Q="$Q&auto=auto.txt"; ENVQ="$ENVQ,VC2_AUTOPLAY=/auto.txt,VC2_SHOT_DIR=/shots"; fi
python3 -m http.server $PORT --bind 127.0.0.1 >/dev/null 2>&1 & SRV=$!
PROF=$(mktemp -d /tmp/vc2chrome.XXXXXX)
$W/chrome/chrome-linux64/chrome --headless=new --no-sandbox --disable-dev-shm-usage --use-gl=angle --use-angle=swiftshader --enable-unsafe-swiftshader --ignore-gpu-blocklist \
  --autoplay-policy=no-user-gesture-required --window-size=800,700 --remote-debugging-port=$CDP --user-data-dir=$PROF about:blank > $OUT/chrome.log 2>&1 & CH=$!
sleep 2
$NODE $W/repo/tools/port/wasm_cdp.js $CDP "http://127.0.0.1:$PORT/index.html?$Q&env=$ENVQ" $SECS $OUT $EVERY
kill $CH $SRV 2>/dev/null; sleep 1; rm -rf $PROF
