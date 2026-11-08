#!/usr/bin/env python3
"""Build/extend a VC2I input file with scripted keyboard/mouse events (see docs/recordings.md, proving-ground)."""
import struct,sys
# gen.py base.vc2i out.vc2i basetick endtick "script"   script: 'a-b:dx,dy,btn;...' applies to ticks a..b (inclusive); keys 'a-b:K<dik>' ; btn bit mask b0..b2 values 0x80 each as list e.g. 1 = b0
def kb(tick,keys):
    return struct.pack('<IBBiiiH',tick,1,1,0,0,0,len(keys))+b''.join(struct.pack('BB',k,0x80) for k in keys)
def ms(tick,dx,dy,b):
    return struct.pack('<IBBi',tick,2,1,0)+struct.pack('<iii4B',dx,dy,0,0x80 if b&1 else 0,0x80 if b&2 else 0,0x80 if b&4 else 0,0)
def build(base,bt,et,events):
    d=open(base,'rb').read(); p=8; end=len(d)
    while p<len(d):
        tick,kind,pr,hr=struct.unpack_from('<IBBi',d,p)
        if tick>bt: end=p;break
        p+=10
        if kind==1: n=struct.unpack_from('<H',d,p+8)[0]; p+=10+2*n
        else: p+=16
    out=bytearray(d[:end])
    for t in range(bt+1,et+1):
        keys=[];dx=dy=0;b=0
        for (a,z,k,v) in events:
            if a<=t<=z:
                if k=='K': keys.append(v)
                else: dx+=v[0];dy+=v[1];b|=v[2]
        out+=kb(t,keys)+ms(t,dx,dy,b)
    return bytes(out)
if __name__=='__main__':
    base,outp,bt,et=sys.argv[1:5]; ev=[]
    for s in filter(None,sys.argv[5].split(';')):
        r,v=s.split(':'); a,z=map(int,r.split('-'))
        if v[0]=='K': ev.append((a,z,'K',int(v[1:])))
        else: dx,dy,b=map(int,v.split(',')); ev.append((a,z,'M',(dx,dy,b)))
    open(outp,'wb').write(build(base,int(bt),int(et),ev))
