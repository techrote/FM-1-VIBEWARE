#!/usr/bin/env python3
"""QA-038: independent #77 archive/source/PCM delta. Python 3 + GCC/Clang.
Usage: python qa038_speech_addon.py ARTIFACT.zip RECEIPTS.zip
Windows executable is authenticated, not executed by this Linux fixture.
"""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave
import zipfile

PINS = {
    'package.py': 'e805634391d8ecac9c3ed2347798108973898792',
    'START-HERE.md': '8be0a527188f94169af10c04630dfbba6d350f36',
    'source/tts_population/speech_audition.c': 'd6c0b38fc8fae19a95450e07d8b60059262afd03',
    'source/tts_population/speech_audition_gallery.py': '4d9a3ba5df0e98fb65998f721ac3693addcbb4e6',
    'source/tts_population/population.c': '648d23fd5ecfc6a2441a9db54129ced05bd4df55',
    'source/tts_population/population.h': '233dffb5bb70c203133a389ddfb23a9c358801df',
    'source/voxform/voxform.c': '5733f00a82d889d63d409c43763485bfacb32fd1',
    'source/voxform/voxform.h': 'f63cbd1df532a452e71e741f7ce8b20ba75a1d69',
    'source/voxform-PROVENANCE.md': '781f3da6acef24f4e59998d26fec81e93eba5a51',
    'source/voxform-README.md': '88837b9a93c12fac0c1c63379e014629bb7f6694',
}

def sha(b):
    return hashlib.sha256(b).hexdigest()


def blob(b):
    b = b.replace(b'\r\n', b'\n')
    return hashlib.sha1(b'blob %d\0' % len(b) + b).hexdigest()


def run(argv, cwd, expected=0):
    p = subprocess.run([str(x) for x in argv], cwd=cwd, capture_output=True, timeout=120)
    assert (p.returncode == 0) == (expected == 0), (argv, p.returncode, p.stdout, p.stderr)
    return p


def main(artifact, receipts):
    a, r = Path(artifact).read_bytes(), Path(receipts).read_bytes()
    assert sha(a) == 'e94d98bf574f47f1a5fb38c3424bb4a02bbb32cfcabb863b565d7eddc28c09f1'
    assert sha(r) == '33df6683088f5cf3b37245b5f8142f93d613662e58064dd612720791e7ec51f2'
    with zipfile.ZipFile(io.BytesIO(a)) as outer, zipfile.ZipFile(io.BytesIO(r)) as evidence:
        assert outer.testzip() is None and evidence.testzip() is None
        assert outer.namelist() == ['VIBEWARE-private-speech-addon-Windows.zip']
        payload = outer.read(outer.namelist()[0])
        assert sha(payload) in evidence.read('package-sha256.txt').decode()
        receipt = json.loads(evidence.read('manifest.json'))
    with zipfile.ZipFile(io.BytesIO(payload)) as z, tempfile.TemporaryDirectory(prefix='QA speech delta ') as td:
        assert z.testzip() is None
        names = [x.filename for x in z.infolist() if not x.is_dir()]
        assert len(names) == len(set(n.casefold() for n in names))
        assert all(not Path(n).is_absolute() and '..' not in Path(n).parts and '\\' not in n for n in names)
        m = json.loads(z.read('manifest.json'))
        assert m == receipt and m['base'] == 'aecf208e64e03a0a5be4406495e2b2ae149a81c4'
        assert m['audition'] == 'a260674e381be2588b5e3121763efc1957e9aa9e'
        assert set(m['files']) == set(names) - {'manifest.json'}
        assert all(sha(z.read(k)) == v for k, v in m['files'].items())
        assert all(blob(z.read(k)) == v for k, v in PINS.items())
        root = Path(td) / 'extracted package'; root.mkdir(); z.extractall(root)
        cwd = Path(td) / 'unrelated cwd'; cwd.mkdir()
        verifier = [sys.executable, root / 'package.py', 'verify']
        run(verifier, cwd)
        gallery = {p.name: p.read_bytes() for p in (root / 'gallery').glob('*.wav')}
        assert len(gallery) == 21
        for name in gallery:
            with wave.open(str(root / 'gallery' / name)) as w:
                assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 24000)
                pcm = w.readframes(w.getnframes()); assert len(pcm) > 24000
                assert pcm[-24000:] == bytes(24000)
        for cc in ('gcc', 'clang'):
            exe = cwd / ('native ' + cc)
            src = root / 'source'
            run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined', '-fno-sanitize-recover=all', src/'tts_population/speech_audition.c', src/'tts_population/population.c', src/'voxform/voxform.c', '-o', exe], cwd)
            out = cwd / ('gallery ' + cc)
            run([sys.executable, src/'tts_population/speech_audition_gallery.py', exe, out], cwd)
            assert {p.name: p.read_bytes() for p in out.glob('*.wav')} == gallery
        # Rehash an altered source: inventory consistency alone must not admit it.
        manifest = root / 'manifest.json'; original = manifest.read_bytes()
        faults = 0
        for name in ('source/tts_population/population.h', 'source/tts_population/speech_audition.c', 'source/voxform/voxform.c'):
            p = root / name; b = p.read_bytes(); p.write_bytes(b + b'\n/* QA fault */\n')
            changed = json.loads(original); changed['files'][name] = sha(p.read_bytes())
            manifest.write_text(json.dumps(changed), encoding='utf-8')
            result = run(verifier, cwd, expected=1); assert b'Source pin mismatch' in result.stderr
            p.write_bytes(b); manifest.write_bytes(original); faults += 1
        for key in ('base', 'audition'):
            changed = json.loads(original); changed[key] = '0'*40
            manifest.write_text(json.dumps(changed), encoding='utf-8')
            run(verifier, cwd, expected=1); manifest.write_bytes(original); faults += 1
        extra = root / 'unexpected.txt'; extra.write_text('QA fault')
        run(verifier, cwd, expected=1); extra.unlink(); faults += 1
        missing = root / 'gallery/events.txt'; b = missing.read_bytes(); missing.unlink()
        run(verifier, cwd, expected=1); missing.write_bytes(b); faults += 1
        run(verifier, cwd)
        assert all(sha((root/k).read_bytes()) == v for k,v in m['files'].items())
        print(json.dumps(dict(payload_sha256=sha(payload), files=len(m['files']), git_blobs=len(PINS), linux_wav_replays=42, manifest_faults=faults, windows_native='NOT RUN'), sort_keys=True))

if __name__ == '__main__':
    main(*sys.argv[1:])
