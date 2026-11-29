"""Independent inspection of the frozen Chronomorph score target evidence."""
import hashlib
import io
import json
from pathlib import Path
import sys
import wave
import zipfile

PINS = dict(platform='0a14d6864d8cbc0b5e69525349e5cc275d1b2757',
            dinghy='92f17b28f2d05f2f78fd1b160b58475d518902c8',
            mhac='cc132a43b27c1d9f23bf50bca224567af49e208e',
            emu='736aded65c8e2e9d652cf595fca248734483a877',
            core='03102e8d82148a6dba871024f5944246e0c913e2',
            ecophon_core='acdc41839665271372cd69df1d09f5550556c87e',
            chronomorph_core='b637b5a797689b3f0853e7b6727e87524462e000',
            toolchain_archive_sha256='cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990')
ARCHIVE = '83e516c9f16d7c893b8abc9acc7cd70a4ee63d2262024ed8f6a02efa478719a5'
XIP = '531ae2c925858deca1eaa76870d9649145eb73c3bcd2852a637f443587396991'
RATE = 44100


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pcm(read, name):
    raw = read(name + '.wav')
    with wave.open(io.BytesIO(raw), 'rb') as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getcomptype()) == (2, 2, RATE, 'NONE')
        n = w.getnframes()
        data = w.readframes(n)
    assert len(data) == n * 4 and n >= 4 * RATE
    frames = list(memoryview(data).cast('I'))
    assert any(frames) and not any(frames[-RATE // 2:]), name
    return frames, sha(raw)


def inspect(read):
    pins = dict(line.split('=', 1) for line in read('pins.txt').decode().splitlines())
    assert pins == PINS
    xip = json.loads(read('chronomorph-xip.json'))
    assert (xip['purpose'], xip['bytes'], xip['xip_sha256']) == ('emulator-only', 56536, XIP)
    assert read('chronomorph.map').strip() and b'.bss' in read('chronomorph-size.txt')
    names = ('low', 'low-repeat', 'warp', 'preset', 'preset-repeat', 'tempo', 'score', 'score-natural')
    samples, hashes = {}, {}
    for name in names:
        samples[name], hashes[name] = pcm(read, 'chrono-' + name)
    assert hashes['low'] == hashes['low-repeat'] and hashes['preset'] == hashes['preset-repeat']
    base = samples['low']
    changed = {}
    for name in ('warp', 'preset', 'tempo', 'score'):
        alt = samples[name]
        assert len(base) == len(alt)
        assert alt != base
        if name != 'warp':
            assert base[:RATE] == alt[:RATE], name
            changed[name] = sum(a != b for a, b in zip(base[92610:132300], alt[92610:132300]))
            assert changed[name] > 1000, name
    natural = samples['score-natural']
    assert len(natural) >= 13 * RATE + RATE // 2
    cues = [sum(x != 0 for x in natural[t * RATE:(t + 2) * RATE]) for t in (1, 5, 9)]
    assert min(cues) > RATE // 2
    assert not any(natural[13 * RATE:])
    assert not any(natural[:RATE // 4])
    return dict(pins=pins, xip=XIP, wav_sha256=hashes, changed_frames=changed,
                natural_cues=cues, natural_silent_frames=len(natural) - 13 * RATE)


def main():
    original = Path(sys.argv[1])
    assert sha(original.read_bytes()) == ARCHIVE
    with zipfile.ZipFile(original) as z:
        assert len(z.namelist()) == len(set(z.namelist())) and z.testzip() is None
        a = inspect(z.read)
    if len(sys.argv) == 3:
        rebuilt = Path(sys.argv[2])
        assert a == inspect(lambda name: (rebuilt / name).read_bytes()), 'fresh reproduction differs'
    print(json.dumps(a, sort_keys=True))


if __name__ == '__main__':
    main()
