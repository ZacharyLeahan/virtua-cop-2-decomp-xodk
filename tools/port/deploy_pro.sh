#!/bin/bash
# Deploy the WASM build + the user's own game files to web.example.org (private host, LAN/VPN only; never a public host).
# usage: tools/port/deploy_pro.sh BUILD_DIR GAME_DIR      (BUILD_DIR has index.html vc2port.js vc2port.wasm; GAME_DIR has PROJECT/ BIN/ SE/)
# The page finds game/manifest.json and offers "Play"; without it (GitHub Pages) it asks for the player's folder instead.
set -e
B=$1; G=$2; W=/var/www/web.example.org
[ -f "$B/vc2port.wasm" ] && [ -f "$G/PROJECT/PPJ2DD.EXE" ] || { echo "usage: $0 BUILD_DIR GAME_DIR"; exit 2; }
sudo mkdir -p "$W/game" && sudo chown -R "$USER:$USER" "$W"
cp "$B/index.html" "$B/vc2port.js" "$B/vc2port.wasm" "$W/"
rsync -a --delete --exclude manifest.json "$G/" "$W/game/"
(cd "$W/game" && find . -type f ! -name manifest.json | sed 's|^\./||' | sort | python3 -c 'import sys,json; print(json.dumps([l.strip() for l in sys.stdin]))' > manifest.json)
echo "deployed: $(python3 -c "import json;print(len(json.load(open('$W/game/manifest.json'))))") game files -> https://web.example.org/"
