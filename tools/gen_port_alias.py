#!/usr/bin/env python3
"""Generate cmake/port_alias.txt: ELF has no leading underscore on C symbols, the hook build (PE/mingw) does, and the inline asm in
src/game writes `_name` / `.globl _name`. For every global symbol that is referenced as `_X` but defined as `X` (or the reverse) emit a
linker --defsym (cmake/port_alias.txt, read by cmake/port.cmake). Input: `nm` output of the vc2port objects (run on the droplet):
    nm -g --defined-only OBJS > defs.txt ; nm -g -u OBJS > undefs.txt
Usage: tools/gen_port_alias.py defs.txt undefs.txt > cmake/port_alias.txt"""
import re, sys
defs = set(l.split()[-1] for l in open(sys.argv[1]) if re.match(r"^[0-9a-f]+ [A-Za-z] ", l))
undefs = set(l.split()[-1] for l in open(sys.argv[2]) if l.startswith("  ") or re.match(r"^\s+U ", l))
out = []
for u in sorted(undefs):
    if u.startswith("_") and u[1:] in defs and u not in defs: out.append((u, u[1:]))     # asm refers to _X, C defines X
    elif ("_" + u) in defs and u not in defs: out.append((u, "_" + u))                    # C refers to X, asm defines _X
for a, t in out:
    print("%s=%s" % (a, t))
