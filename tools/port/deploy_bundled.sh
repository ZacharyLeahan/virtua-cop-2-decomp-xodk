#!/bin/bash
# Publish the WASM build together with your own game files, so the page offers "Play" without asking for a folder.
# For a private host only (your LAN, or a vhost behind authentication): the game data is SEGA's, never put it on an open server.
# usage: tools/port/deploy_bundled.sh BUILD_DIR GAME_DIR DEST
#   BUILD_DIR has index.html vc2port.js vc2port.wasm; GAME_DIR has PROJECT/ BIN/ SE/ (and optionally MUSIC/)
#   DEST is a web root: a local directory (/var/www/vc2) or an rsync target (user@host:/var/www/vc2)
# The page finds game/manifest.json and offers "Play"; without it (GitHub Pages) it asks for the player's folder instead.
set -e
B=$1; G=$2; D=$3
[ -n "$D" ] && [ -f "$B/vc2port.wasm" ] && [ -f "$G/PROJECT/PPJ2DD.EXE" ] || { echo "usage: $0 BUILD_DIR GAME_DIR DEST"; exit 2; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/site/game"
cp "$B/index.html" "$B/vc2port.js" "$B/vc2port.wasm" "$T/site/"
rsync -a --exclude manifest.json "$G/" "$T/site/game/"
(cd "$T/site/game" && find . -type f ! -name manifest.json | sed 's|^\./||' | sort | python3 -c 'import sys,json; print(json.dumps([l.strip() for l in sys.stdin]))' > manifest.json)
rsync -az --delete "$T/site/" "$D/"      # one connection
echo "deployed: $(python3 -c "import json;print(len(json.load(open('$T/site/game/manifest.json'))))") game files -> $D"
