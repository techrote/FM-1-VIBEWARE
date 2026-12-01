#!/usr/bin/env python3
"""Independent #58 extracted native/target artifact witness; no flash or wire claim."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import wave
import zipfile

REV = 'c8eb33df7c956abfe6476bf9a603feca6a081cd8'
DIGESTS = (
    '0418af5e13c7b46075a33ec136c4e3904acc7c7b634f6c842011e1ac28025125',
    '6441f9ac3d338cae869856216155acc2b1280db18e7d02c3566ab3eb7e6df035',
    '15d62027792bbad01b0ee4e790c4c5a6bdb2ca1c8e99a4d43bb56a2b2115b8ca',
)
NAMES = [f'chimera-{i}.wav' for i in range(4)] + [f'herald-{i}.wav' for i in range(5)]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def archive(path, expected):
    raw = Path(path).read_bytes()
    assert digest(raw) == expected, 'outer artifact identity'
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        assert len(z.namelist()) == len(set(z.namelist())) and z.testzip() is None
        return {n: z.read(n) for n in z.namelist()}


def pcm(raw):
    with wave.open(io.BytesIO(raw)) as w:
        assert w.getsampwidth() == 2 and w.getcomptype() == 'NONE'
        shape = (w.getnchannels(), w.getframerate(), w.getnframes())
        data = w.readframes(shape[2])
        assert len(data) == 2 * shape[0] * shape[2] and any(data)
        return shape, data


def target(elf, xip, receipt):
    h = struct.unpack_from('<16sHHIIIIIHHHHHH', elf)
    assert h[0][:7] == b'\x7fELF\x01\x01\x01' and h[1:4] == (2, 241, 1)
    assert h[9] == 32 and h[5] + h[9]*h[10] <= len(elf)
    base = 0x02000000
    loads = []
    for i in range(h[10]):
        kind, off, va, pa, size, mem, flags, align = struct.unpack_from('<8I', elf, h[5]+32*i)
        if kind != 1 or not size:
            continue
        assert size <= mem and off + size <= len(elf) and pa >= base
        loads.append((pa, size, off, va, flags))
    loads.sort()
    assert loads and any(va <= h[4] < va+size and flags & 1 for pa,size,off,va,flags in loads)
    assert max(pa+size for pa,size,*_ in loads) - base == len(xip)
    rebuilt = bytearray(b'\xff' * len(xip))
    end = base
    for pa,size,off,va,flags in loads:
        assert pa >= end, 'overlapping file-backed load segments'
        rebuilt[pa-base:pa-base+size] = elf[off:off+size]
        end = pa+size
    assert bytes(rebuilt) == xip, 'ELF/XIP payload mismatch'
    assert receipt['entry'] == hex(h[4]) and receipt['bytes'] == len(xip)
    assert receipt['segments'] == [list(x) for x in loads]
    assert receipt['elf_sha256'] == digest(elf) and receipt['xip_sha256'] == digest(xip)
    assert receipt['purpose'] == 'emulator-only'
    return len(loads)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ('linux', 'windows', 'target'):
        p.add_argument(arg)
    args = p.parse_args()
    linux, windows, virtual = [archive(getattr(args, n), d) for n,d in zip(('linux','windows','target'),DIGESTS)]
    for a in (linux, windows):
        assert a['source-revision.txt'].decode().strip() == REV
        assert sorted(n for n in a if n.endswith('.wav')) == sorted(NAMES)
    assert f'candidate={REV}' in virtual['pins.txt'].decode().splitlines()
    for n in NAMES:
        assert pcm(linux[n]) == pcm(windows[n]), n
    for n in ('population-proposal.json','TTS-INSTRUMENTS-003.md'):
        assert linux[n].replace(b'\r\n',b'\n') == windows[n].replace(b'\r\n',b'\n')
    with tempfile.TemporaryDirectory(prefix='QA 033 extracted ') as tmp:
        root = Path(tmp); out = root/'fresh PCM'; out.mkdir()
        exe = root/'population.exe'; exe.write_bytes((windows if os.name == 'nt' else linux)['population.exe']); exe.chmod(0o700)
        run = subprocess.run([str(exe),str(out)],cwd=root.parent,capture_output=True,timeout=60,check=True)
        assert b'POPULATION_NATIVE_PASS common=17 chimera=4 herald=5' in run.stdout
        assert sorted(x.name for x in out.iterdir()) == sorted(NAMES)
        for n in NAMES:
            assert pcm((out/n).read_bytes()) == pcm(linux[n]), n
    rows = []
    for n in ('chimeravox','semantic_herald'):
        elf = virtual[n+'-target.elf']; xip = virtual[n+'-emulator.xip.bin']; receipt = json.loads(virtual[n+'-xip.json'])
        count = target(elf,xip,receipt)
        # Negative control: deliberately corrupt a loaded byte while keeping the receipt.
        damaged = bytearray(xip); damaged[receipt['segments'][0][0]-0x02000000] ^= 1
        try:
            target(elf,bytes(damaged),receipt)
        except AssertionError as error:
            assert str(error) == 'ELF/XIP payload mismatch'
        else:
            raise AssertionError('corrupted loaded byte was accepted')
        shape,data = pcm(virtual[n+'.wav'])
        assert shape == (2,44100,179456) and not any(data[-88200:])
        assert (shape,data) == pcm(virtual[n+'-repeat.wav'])
        report = json.loads(virtual['audio.json'])[n+'.wav']
        peak = max(abs(s[0]) for s in struct.iter_unpack('<h',data))
        assert report == dict(frames=shape[2],peak=peak,sha256=digest(virtual[n+'.wav']),silent_tail_ms=500)
        rows.append(dict(instrument=n,load_segments=count,frames=shape[2],peak=peak,tail_silent_ms=500))
    print(json.dumps(dict(revision=REV,executed_native=os.name,local_wav_matches=9,cross_os_wav_matches=9,author_target_artifact_checks=rows,corruption_rejections=2),indent=2))


if __name__ == '__main__':
    main()
