#!/usr/bin/env python3
"""Rip Red Book audio tracks from a BIN/CUE (MODE1/2352 data + AUDIO) to OGG Vorbis.
Usage: rip_audio.py disc.cue outdir     (needs ffmpeg with libvorbis)
INDEX 01 offsets are relative to the start of the .bin file; PREGAP is not in the file."""
import re, subprocess, sys, os
cue, out = sys.argv[1], sys.argv[2]
binf = os.path.join(os.path.dirname(os.path.abspath(cue)), re.search(r'FILE "([^"]+)"', open(cue).read()).group(1))
size = os.path.getsize(binf); total = size // 2352
tracks = []  # (num, type, sector)
cur = None
for line in open(cue):
    m = re.match(r'\s*TRACK (\d+) (\S+)', line)
    if m: cur = [int(m.group(1)), m.group(2)]
    m = re.match(r'\s*INDEX 01 (\d+):(\d+):(\d+)', line)
    if m and cur:
        mm, ss, ff = map(int, m.groups()); tracks.append((cur[0], cur[1], (mm*60+ss)*75+ff))
os.makedirs(out, exist_ok=True)
with open(binf, 'rb') as f:
    for i, (n, t, s) in enumerate(tracks):
        if t != 'AUDIO': continue
        end = tracks[i+1][2] if i+1 < len(tracks) else total
        f.seek(s*2352); data = f.read((end-s)*2352)
        dst = os.path.join(out, 'track%02d.ogg' % n)
        subprocess.run(['ffmpeg','-y','-loglevel','error','-f','s16le','-ar','44100','-ac','2','-i','-','-c:a','libvorbis','-q:a','5',dst], input=data, check=True)
        print('track%02d: sectors %d-%d  %.1fs' % (n, s, end, (end-s)/75))
