#!/bin/bash
# Deploy the WASM build + bundled game files to bundled.example.org (public host: the vhost is behind HTTP basic auth,
# an htpasswd file on box; never remove that without the owner's say-so, the game data is not ours to publish).
# usage: tools/port/deploy_box.sh BUILD_DIR GAME_DIR    (same inputs as deploy_pro.sh)
# One rsync connection (box rate-limits ssh: several connections in a row get refused for ~30 s).
set -e
B=$1; G=$2; HOST=${BOX_HOST:host.example.org}; W=/var/www/bundled.example.org
[ -f "$B/vc2port.wasm" ] && [ -f "$G/PROJECT/PPJ2DD.EXE" ] || { echo "usage: $0 BUILD_DIR GAME_DIR"; exit 2; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/site/game"
cp "$B/index.html" "$B/vc2port.js" "$B/vc2port.wasm" "$T/site/"
rsync -a --exclude manifest.json "$G/" "$T/site/game/"
(cd "$T/site/game" && find . -type f ! -name manifest.json | sed 's|^\./||' | sort | python3 -c 'import sys,json; print(json.dumps([l.strip() for l in sys.stdin]))' > manifest.json)
rsync -az --delete "$T/site/" "$HOST:$W/"
echo "deployed: $(python3 -c "import json;print(len(json.load(open('$T/site/game/manifest.json'))))") game files -> https://bundled.example.org/ (basic auth)"
