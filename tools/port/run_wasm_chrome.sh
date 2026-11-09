#!/bin/bash
# droplet only: serve the wasm build + the host game install over http and load it in headless Chrome (software GL).
# usage: run_wasm_chrome.sh [env=A=1,B=2] [seconds]   output: $W/chrome.log (console), $W/shot.png
W=${W:-/work/port-wasm}; ENVQ=${1:-VC2_MAXTICKS=400}; SECS=${2:-60}; PORT=${PORT:-8098}
mkdir -p $W/www && cd $W/www && ln -sfn $W/build/vc2port.js vc2port.js && ln -sfn $W/build/vc2port.wasm vc2port.wasm && cp -f $W/repo/src/port/wasm_shell.html index.html
ln -sfn ${VC2_GAMEDIR_HOST:-/work/game/VCOP2} gamedata
(cd gamedata/ && find . -type f | sed 's|^\./||' | python3 -c 'import sys,json;print(json.dumps(sorted(l.strip() for l in sys.stdin)))') > $W/www/manifest.json
python3 -m http.server $PORT --bind 127.0.0.1 >/dev/null 2>&1 & SRV=$!
rm -f $W/shot.png
timeout $((SECS+30)) $W/chrome/chrome-linux64/chrome --headless=new --no-sandbox --disable-dev-shm-usage --use-gl=angle --use-angle=swiftshader --enable-unsafe-swiftshader --ignore-gpu-blocklist \
  --autoplay-policy=no-user-gesture-required --enable-logging=stderr --v=0 --window-size=800,700 --virtual-time-budget=$((SECS*1000)) --run-all-compositor-stages-before-draw \
  --screenshot=$W/shot.png "http://127.0.0.1:$PORT/index.html?src=/gamedata/&env=$ENVQ" > $W/chrome.log 2>&1
kill $SRV 2>/dev/null
grep -a "CONSOLE\|ERROR" $W/chrome.log | grep -av "dbus\|gpu_\|vaapi\|angle_platform" | sed 's/.*CONSOLE[^"]*"//' | tail -${TAILN:-40} | cut -c1-240
