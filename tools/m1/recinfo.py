#!/usr/bin/env python3
"""Summarise a vc2re run dir: tick count and the game-mode timeline from hashes.bin.
   recinfo.py RUNDIR [--stage]    prints  ticks=N  and  mode runs  'mode@first-last'"""
import os, struct, sys

def modes(path):
    data = open(path, "rb").read()
    off, out = 12, []
    while off + 32 <= len(data):
        magic, tick, mode, tc, total, nreg, _ = struct.unpack_from("<IIiiQII", data, off)
        if magic != 0x4B434954:
            break
        o = off + 32
        for _ in range(nreg):
            if o + 8 > len(data): o = None; break
            base, np_ = struct.unpack_from("<II", data, o)
            o += 8 + 8 * np_
        if o is None or o > len(data):
            break
        out.append((tick, mode, tc))
        off = o
    return out

if __name__ == "__main__":
    d = sys.argv[1]
    m = modes(os.path.join(d, "hashes.bin"))
    runs = []
    for t, mode, tc in m:
        if runs and runs[-1][0] == mode:
            runs[-1][2] = t
        else:
            runs.append([mode, t, t])
    print("ticks=%d" % len(m))
    print("mode runs: " + " ".join("%#x@%d-%d" % tuple(r) for r in runs))
    hist = {}
    for r in runs:
        hist[r[0]] = hist.get(r[0], 0) + r[2] - r[1] + 1
    print("ticks per mode: " + " ".join("%#x:%d" % kv for kv in sorted(hist.items())))
