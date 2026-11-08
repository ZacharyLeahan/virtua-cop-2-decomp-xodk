#!/usr/bin/env python3
"""vc2i_trunc.py IN OUT TICKS  -- copy the first TICKS ticks (records with tick < TICKS... tick numbers as stored) of an input.vc2i."""
import struct, sys
d = open(sys.argv[1], 'rb').read(); n = int(sys.argv[2+0+1]) if False else int(sys.argv[3])
o = 8
while o + 10 <= len(d):
    t, kind, pres, hr = struct.unpack_from('<IBBi', d, o)
    if t >= n: break
    o += 10
    if kind == 1:
        cnt = struct.unpack_from('<H', d, o + 8)[0]; o += 10 + 2 * cnt
    else:
        o += 16
open(sys.argv[2], 'wb').write(d[:o])
print('kept', o, 'of', len(d), 'bytes')
