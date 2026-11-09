#!/usr/bin/env python3
"""Make a port-replay near-clip residue file from a hook-build trace (cmake -DCMAKE_C_FLAGS=-DVC2_NCTRACE, run under Wine with HOOKS=all).

usage: nc_residue.py wine_trace.txt > <recording>/nc_residue.txt

Input lines (hex): tick sub_ptr w0..w11 (one per Q1 recursion of R3d_NearClipSubdivide, in call order). Output lines: tick(dec) ordinal(dec) w0..w11 (hex);
ordinal = n-th record of that tick. See docs/port.md "Port replay", near-clip residue."""
import sys
last, ordn = None, 0
for line in open(sys.argv[1]):
    f = line.split()
    if len(f) != 14:
        continue
    t = int(f[0], 16)
    ordn = ordn + 1 if t == last else 0
    last = t
    print(t, ordn, *f[2:])
