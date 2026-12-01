#!/usr/bin/env python3
"""Independent #79 timed-rest oracle: full rate sweep, exact segment rounding.
Usage: python qa039.py OLD GCC_FIXED CLANG_FIXED
Actual native CLI binaries only; no hardware, no mock DSP.
"""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

def require(ok, detail):
    if not ok:
        raise RuntimeError(detail)

def render(exe, path, payload, rate, effort):
    p = subprocess.run([str(exe), "phonemes", str(path), payload,
                        "84", str(rate), "255", "0", "255", str(effort), "255"],
                       capture_output=True, timeout=30)
    if p.returncode:
        require(not path.exists(), ("left partial output", payload, rate))
        return p.returncode, None
    with wave.open(str(path), "rb") as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate()) ==
                (1, 2, 24000), "format")
        pcm = w.readframes(w.getnframes())
    data = path.read_bytes()
    path.unlink()
    require(len(data) == 44 + len(pcm), "RIFF size")
    require(not any(pcm[-24000:]), "panic tail")
    return 0, data

def main():
    old, gcc, clang = [Path(x).resolve() for x in sys.argv[1:]]
    digest = hashlib.sha256()
    n = mixed = rejected = 0
    with tempfile.TemporaryDirectory(prefix="QA 039 rest sweep ") as tmp:
        path = Path(tmp) / "fresh output.wav"
        for rate in range(50, 201):
            # 70 ms/segment at 24 kHz, with per-segment integer rounding.
            frames = 168000 // rate
            for payload, count in [("SIL", 1), ("PAU SIL PAU", 3)]:
                rc, _ = render(old, path, payload, rate, 255)
                require(rc == 1, ("old rest unexpectedly accepted", rate, payload))
                rejected += 1
                a, b = [render(exe, path, payload, rate, 255) for exe in (gcc, clang)]
                require(a[0] == b[0] == 0 and a[1] == b[1], ("rest parity", rate, payload))
                require(len(a[1]) == 44+2*(count*frames+12000) and not any(a[1][44:]),
                        ("rest timing/silence", rate, payload))
                digest.update(a[1]); n += 1
            # Audible phrase with internal rest: unchanged bytes, exact silent
            # leading rest, and at least one nonzero sample before panic tail.
            payload = "SIL AA SIL IY PAU"
            a,b,c = [render(exe,path,payload,rate,255) for exe in (old,gcc,clang)]
            require(a[0] == b[0] == c[0] == 0 and a[1] == b[1] == c[1],
                    ("mixed regression",rate))
            require(not any(a[1][44:44+2*frames]) and any(a[1][44+2*frames:-24000]),
                    ("mixed silence/sound",rate))
            digest.update(a[1]); mixed += 1
    print(json.dumps(dict(rest_pairs=n, baseline_refusals=rejected,
                          mixed_triplets=mixed, digest=digest.hexdigest()),sort_keys=True))

if __name__ == "__main__":
    main()
