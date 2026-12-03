"""Build and verify a separate private speech add-on; never modify the accepted collection."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave

HERE = Path(__file__).resolve().parent
BASE = 'aecf208e64e03a0a5be4406495e2b2ae149a81c4'
AUDITION = '5d66ecd35e28abbe76ec8379e24a161e1a741fd0'
CORE = {
    'instruments/tts_population/population.c': '648d23fd5ecfc6a2441a9db54129ced05bd4df55',
    'instruments/tts_population/population.h': '233dffb5bb70c203133a389ddfb23a9c358801df',
    'instruments/voxform/voxform.c': '5733f00a82d889d63d409c43763485bfacb32fd1',
    'instruments/voxform/voxform.h': 'f63cbd1df532a452e71e741f7ce8b20ba75a1d69',
}
ADD = {'speech_audition.c': '82e480d6e1dcfbc6b63a76f7bc34ca1cd1929273',
       'speech_audition_gallery.py': '4d9a3ba5df0e98fb65998f721ac3693addcbb4e6'}
EXE = 'speech_audition.exe' if os.name == 'nt' else 'speech_audition'

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def blob(p):
    data = p.read_bytes().replace(b'\r\n', b'\n')
    if hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest() != PINS[p.name]:
        raise ValueError('Source pin mismatch: ' + str(p))
    return data

PINS = {Path(k).name: v for k, v in CORE.items()} | ADD
LAYOUT = {Path(k).name: Path(k).parent.name + '/' + Path(k).name for k in CORE}
LAYOUT.update({k: 'tts_population/' + k for k in ADD})

def inventory(root):
    return {p.relative_to(root).as_posix(): sha(p) for p in sorted(root.rglob('*'))
            if p.is_file() and p != root / 'manifest.json'}

def run(args, cwd):
    return subprocess.run([str(a) for a in args], cwd=cwd, check=True, timeout=120)

def verify(root):
    m = json.loads((root / 'manifest.json').read_text(encoding='utf-8'))
    if m != dict(base=BASE, audition=AUDITION, files=inventory(root)):
        raise ValueError('Package identity/inventory mismatch')
    for name in PINS:
        blob(root / 'source' / LAYOUT[name])
    print('ADDON_VERIFY_PASS', len(m['files']))

def build(repo, out, cc):
    if out.exists():
        raise FileExistsError(out)
    # Validate all pins before writing anything.
    payload = {Path(k).name: blob(repo / k) for k in CORE}
    payload.update({k: blob(HERE / k) for k in ADD})
    out.mkdir(parents=True)
    src = out / 'source'; src.mkdir()
    for name, data in payload.items():
        dest = src / LAYOUT[name]
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    shutil.copyfile(__file__, out / 'package.py')
    shutil.copyfile(HERE / 'START-HERE.md', out / 'START-HERE.md')
    # Preserve accompanying instrument provenance and control documentation.
    for name in ('PROVENANCE.md', 'README.md'):
        shutil.copyfile(repo / 'instruments/voxform' / name, src / ('voxform-' + name))
    (out / 'compiler.txt').write_text(subprocess.check_output([cc, '--version'], text=True), encoding='utf-8')
    run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
         src / LAYOUT['speech_audition.c'], src / LAYOUT['population.c'], src / LAYOUT['voxform.c'], '-o', out / EXE], out)
    run([sys.executable, src / LAYOUT['speech_audition_gallery.py'], out / EXE, out / 'gallery'], out)
    (out / 'manifest.json').write_text(json.dumps(dict(base=BASE, audition=AUDITION, files=inventory(out)),
                                                 sort_keys=True, indent=2) + '\n', encoding='utf-8')
    verify(out)

def probe(root):
    verify(root)
    with tempfile.TemporaryDirectory(prefix='VIBEWARE speech replay ') as td:
        temp = Path(td); gallery = temp / 'new gallery'
        run([sys.executable, root / 'source' / LAYOUT['speech_audition_gallery.py'], root / EXE, gallery], temp)
        expected = {p.name: sha(p) for p in (root / 'gallery').glob('*.wav')}
        actual = {p.name: sha(p) for p in gallery.glob('*.wav')}
        if len(expected) != 21 or expected != actual:
            raise ValueError('Extracted WAV replay mismatch')
        out = temp / 'custom speech.wav'
        args = [root / EXE, 'text', out, 'hello machine voice', 57, 100, 128, 128, 35, 180, 50]
        run(args, temp); saved = sha(out)
        for bad in (args, [root / EXE, 'herald', temp / 'bad.wav', 5]):
            r = subprocess.run([str(a) for a in bad], cwd=temp, capture_output=True, timeout=60)
            if r.returncode != 2 or sha(out) != saved or (temp / 'bad.wav').exists():
                raise ValueError('Expected refusal or output preservation failed')
        # Valid phonetic rests must retain actual planner timing at nonzero effort.
        for payload in ('SIL', 'PAU', 'SIL SIL', 'pau SIL', 'SIL0'):
            for rate in (50, 100, 200):
                rest = temp / 'timed rest.wav'
                run([root / EXE, 'phonemes', rest, payload, 57, rate,
                     128, 128, 35, 180, 50], temp)
                with wave.open(str(rest), 'rb') as wav:
                    frames = len(payload.split()) * (70 * 24000 * 100 // (1000 * rate))
                    if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(),
                            wav.getnframes()) != (1, 2, 24000, frames + 12000):
                        raise ValueError('Timed-rest format or duration mismatch')
                    if wav.readframes(frames + 12000) != bytes(2 * (frames + 12000)):
                        raise ValueError('Timed-rest PCM not silent')
                rest.unlink()
        for payload in ('', 'INVALID', 'SIL INVALID'):
            bad = temp / 'bad rest.wav'
            result = subprocess.run([str(root / EXE), 'phonemes', str(bad), payload,
                                     '57', '100', '128', '128', '35', '180', '50'],
                                    cwd=temp, capture_output=True, timeout=60)
            if result.returncode != 2 or bad.exists():
                raise ValueError('Invalid rest refusal failed')
        print('TIMED_REST_PROBE_PASS 15 exact silent durations, 3 invalid refusals')
    verify(root)
    print('ADDON_PROBE_PASS 21 exact WAVs, custom text, exclusive output, invalid style')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    s = p.add_subparsers(dest='command', required=True)
    b = s.add_parser('build'); b.add_argument('repo', type=Path); b.add_argument('out', type=Path); b.add_argument('--cc', default='gcc')
    for name in ('verify', 'probe'):
        s.add_parser(name)
    a = p.parse_args()
    if a.command == 'build':
        build(a.repo.resolve(), a.out.resolve(), a.cc)
    elif a.command == 'verify':
        verify(HERE)
    else:
        probe(HERE)

if __name__ == '__main__':
    main()
