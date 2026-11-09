#!/bin/bash
# wasm-replay: instrument stale-stack bodies in a COPY of the repo (droplet) with port_stale() oracle calls (see core_replay.c "stale-stack oracle"). Not applied to the shared tree:
# usage: wasm_stale_sites.sh <repo copy>.  Sites: 1 StageObj_InitPartModels_body (misc_b2.c).
R=${1:?repo copy}
python3 - "$R" <<'PY'
import sys
r=sys.argv[1]
def edit(p,a,b):
    s=open(r+'/'+p).read()
    if b in s: return
    assert a in s,(p,a); open(r+'/'+p,'w').write(s.replace(a,b,1))
edit('src/game/misc_b2.c','    uint32_t mask = stale & 0xffffff00u;','#ifdef VC2_PORT\n    { extern uint32_t port_stale(int, uint32_t); stale = port_stale(1, stale); }\n#endif\n    uint32_t mask = stale & 0xffffff00u;')
PY
