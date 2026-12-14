#!/usr/bin/env python3
import hashlib, io, json, struct, sys, wave
from pathlib import Path

def require_aligned_data(payload, path):
    # Match wave's first-data-chunk selection, including RIFF odd-chunk padding.
    # wave.getnframes() floors the data length; reject the discarded partial frame.
    if payload[:4]!=b'RIFF' or payload[8:12]!=b'WAVE':
        raise AssertionError((path,'format'))
    end=min(len(payload),8+struct.unpack_from('<I',payload,4)[0])
    offset=12
    while offset+8<=end:
        kind,size=struct.unpack_from('<4sI',payload,offset)
        if kind==b'data':
            if size%4:
                raise AssertionError((path,'partial stereo PCM frame',size))
            return
        offset+=8+size+(size&1)
    raise AssertionError((path,'missing PCM data chunk'))

def analyze(path):
    p=Path(path)
    payload=p.read_bytes()
    with wave.open(io.BytesIO(payload),'rb') as w:
        if (w.getnchannels(),w.getsampwidth(),w.getframerate())!=(2,2,44100):
            raise AssertionError((p,'format'))
        n=w.getnframes(); raw=w.readframes(n)
    require_aligned_data(payload,p)
    if n<44100*4:
        raise AssertionError((p,'truncated'))
    if len(raw)!=n*4:
        raise AssertionError((p,'truncated PCM payload',n*4,len(raw)))
    vals=struct.unpack('<%dh'%(len(raw)//2),raw)
    active=vals[:-44100]
    tail=vals[-44100:]
    if not any(active):
        raise AssertionError((p,'no active audio'))
    if any(tail):
        raise AssertionError((p,'HOME tail not silent'))
    peak=max(abs(v) for v in vals)
    return dict(frames=n,peak=peak,sha256=hashlib.sha256(payload).hexdigest(),silent_tail_ms=500)

if __name__=='__main__':
    out={Path(p).name:analyze(p) for p in sys.argv[1:]}
    print(json.dumps(out,sort_keys=True,indent=2))
