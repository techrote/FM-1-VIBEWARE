#!/usr/bin/env python3
import hashlib, json, struct, sys, wave
from pathlib import Path

def analyze(path):
    p=Path(path)
    with wave.open(str(p),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,44100), (p,'format')
        n=w.getnframes(); raw=w.readframes(n)
    assert n>=44100*4, (p,'truncated')
    vals=struct.unpack('<%dh'%(len(raw)//2),raw)
    active=vals[:-44100]
    tail=vals[-44100:]
    assert any(active), (p,'no active audio')
    assert not any(tail), (p,'HOME tail not silent')
    peak=max(abs(v) for v in vals)
    return dict(frames=n,peak=peak,sha256=hashlib.sha256(p.read_bytes()).hexdigest(),silent_tail_ms=500)

if __name__=='__main__':
    out={Path(p).name:analyze(p) for p in sys.argv[1:]}
    print(json.dumps(out,sort_keys=True,indent=2))
