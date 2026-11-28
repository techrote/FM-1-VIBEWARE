#!/usr/bin/env python3
import hashlib, json, struct, sys, wave
from pathlib import Path

def analyze(path: Path):
    with wave.open(str(path), 'rb') as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 24000), path
        frames = w.getnframes()
        raw = w.readframes(frames)
    values = struct.unpack('<%dh' % frames, raw)
    peak = max((abs(v) for v in values), default=0)
    nonzero = sum(v != 0 for v in values)
    max_delta = max((abs(b-a) for a,b in zip(values, values[1:])), default=0)
    assert frames > 1000 and nonzero > 1000 and 500 < peak < 32767, (path, frames, nonzero, peak)
    return {
        'frames': frames,
        'seconds': frames / 24000.0,
        'peak': peak,
        'nonzero': nonzero,
        'max_delta': max_delta,
        'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
    }

def main(root: Path):
    expected = [
        'voxform-intelligible.wav', 'voxform-whisper.wav', 'voxform-morph.wav',
        'glossolalia-generated.wav', 'glossolalia-melodic-speech.wav', 'glossolalia-phonetic-morph.wav'
    ]
    rows = {name: analyze(root / name) for name in expected}
    assert len({v['sha256'] for v in rows.values()}) == len(rows), 'gallery aliasing'
    (root / 'receipt.json').write_text(json.dumps({
        'status': 'PASS',
        'scope': 'synthetic regression only; no human intelligibility claim',
        'sampleRate': 24000,
        'files': rows,
    }, indent=2, sort_keys=True) + '\n')
    print(json.dumps(rows, indent=2, sort_keys=True))

if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('usage: tts_native.py <evidence-dir>')
    main(Path(sys.argv[1]))
