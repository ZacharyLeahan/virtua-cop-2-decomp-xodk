#!/bin/bash
# sync this checkout to the port droplet work dir and rebuild (usage: sync_build.sh [host] [workdir])
H=${1:-root@203.0.113.12}; W=${2:-/work/port-core}
cd "$(dirname "$0")/../.." && rsync -a --delete --exclude extract --exclude build --exclude 'build*' --exclude .git --exclude replay-runs ./ $H:$W/repo/ \
 && ssh $H "cd $W/repo && find src cmake tools -type f -exec touch {} + ; cd $W/build && nice -n 19 ninja > ../build.log 2>&1; grep -E 'error|FAILED' ../build.log | head; echo built"
