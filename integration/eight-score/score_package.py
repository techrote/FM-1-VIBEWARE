"""Staged #77-child package preflight; #75/#79 adoption requires independent QA."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile
import wave
import zipfile

HERE = Path(__file__).resolve().parent
BASE_ZIP = '4b9b7f6aa55c2c1214efee8602b1b4d7444215e2aaff4255e19958caa77f583d'
REVS = {'base': 'aecf208e64e03a0a5be4406495e2b2ae149a81c4',
        'package': '7349318f587a0109a2093132905b5ece889d76c7',
        'score': 'e7dad6f173091e6a4c2239fbb4a068e3cbdd8216',
        'rest': '5d66ecd35e28abbe76ec8379e24a161e1a741fd0'}
PINS = {'tts_population/population.c': '648d23fd5ecfc6a2441a9db54129ced05bd4df55',
        'tts_population/population.h': '233dffb5bb70c203133a389ddfb23a9c358801df',
        'voxform/voxform.c': '5733f00a82d889d63d409c43763485bfacb32fd1',
        'voxform/voxform.h': 'f63cbd1df532a452e71e741f7ce8b20ba75a1d69',
        'tts_population/speech_audition.c': '82e480d6e1dcfbc6b63a76f7bc34ca1cd1929273',
        'tts_population/speech_audition_gallery.py': '4d9a3ba5df0e98fb65998f721ac3693addcbb4e6',
        'tts_population/speech_score.py': '308a234328cb59bf42ac46dd031a3da744fd2164',
        'tts_population/speech_score_example.json': '8b87f80b8dfc14a57605b541c00e624b38989226'}
ADD = ('speech_audition.c', 'speech_score.py', 'speech_score_example.json')
EXE = 'speech_audition.exe' if os.name == 'nt' else 'speech_audition'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inventory(root):
    out = {}
    for p in sorted(root.rglob('*')):
        if p.is_symlink():
            raise ValueError('symlink in package: ' + str(p))
        if p.is_file() and p != root / 'manifest.json':
            out[p.relative_to(root).as_posix()] = digest(p)
    return out


def pin(path, expected):
    data = path.read_bytes().replace(b'\r\n', b'\n')
    if hashlib.sha1(b'blob %d\0' % len(data) + data).hexdigest() != expected:
        raise ValueError('source pin mismatch: ' + str(path))
    return data


def verify(root):
    m = json.loads((root / 'manifest.json').read_text(encoding='utf-8'))
    if m != {'revisions': REVS, 'input_zip_sha256': BASE_ZIP, 'files': inventory(root)}:
        raise ValueError('package identity/inventory mismatch')
    for path, expected in PINS.items():
        pin(root / 'source' / path, expected)
    return m


def external_output(root, output):
    # Resolve the parent (including symlinks/junctions) but do not follow a final link.
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    dest = output.parent.resolve(strict=True) / output.name
    if dest.is_relative_to(root.resolve()):
        raise ValueError('output must be outside package')
    return dest


def invoke(root, score, output):
    script = root / 'source/tts_population/speech_score.py'
    result = subprocess.run([sys.executable, str(script), str(root / EXE), str(score.resolve()), str(output)],
                            cwd=output.parent, check=True, capture_output=True, text=True, timeout=240)
    return json.loads(result.stdout)


def require(condition):
    if not condition:
        raise ValueError("score audio/receipt mismatch")


def check_audio(wav, receipt):
    with wave.open(str(wav), 'rb') as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()) == (1, 2, 24000, receipt['frames']))
        pcm = w.readframes(w.getnframes())
    require(hashlib.sha256(pcm).hexdigest() == receipt['pcm_sha256'])
    cursor = 0
    for cue in receipt['cues']:
        require(cue['start'] == cursor)
        end = cursor + cue['frames']
        require(hashlib.sha256(pcm[2*cursor:2*end]).hexdigest() == cue['pcm_sha256'])
        cursor = end + cue['gap_frames']
        require(not any(pcm[2*end:2*cursor]))
        if cue['peak'] == 0:
            require(not any(pcm[2*cue['start']:2*end]))
    require(receipt['final_silence_frames'] == 12000)
    require(cursor + 12000 == receipt['frames'] and not any(pcm[2*cursor:]))


def check_audition(wav):
    """Check the native CLI's canonical mono PCM and 500 ms panic tail."""
    with wave.open(str(wav), 'rb') as w:
        frames = w.getnframes()
        require((w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getcomptype()) == (1, 2, 24000, 'NONE'))
        require(12000 < frames <= 24000 * 401)
        pcm = w.readframes(frames)
    data = wav.read_bytes()
    require(len(pcm) == frames * 2 and len(data) == len(pcm) + 44)
    require(data[:4] == b'RIFF' and data[36:40] == b'data')
    require(struct.unpack_from('<I', data, 4)[0] == len(data)-8 and struct.unpack_from('<I', data, 40)[0] == len(pcm))
    peak = max(abs(v[0]) for v in struct.iter_unpack('<h', pcm))
    require(peak <= 16000 and not any(pcm[-24000:]))
    return {'rate': 24000, 'frames': frames, 'peak': peak, 'final_silence_frames': 12000,
            'pcm_sha256': hashlib.sha256(pcm).hexdigest()}


def render_external(root, destination, renderer):
    """Render privately; publish only validated output using exclusive creation."""
    before = verify(root)
    dest = external_output(root, destination)
    with tempfile.TemporaryDirectory(prefix='speech output ', dir=dest.parent) as td:
        staging = Path(td) / 'output.wav'
        receipt = renderer(staging)
        if verify(root) != before:
            raise ValueError('package modified during render')
        # Recheck before publishing. Exclusive creation protects competing renders.
        dest = external_output(root, dest)
        created = False
        try:
            with dest.open('xb') as f:
                created = True
                with staging.open('rb') as src:
                    shutil.copyfileobj(src, f)
        except BaseException:
            if created:
                dest.unlink(missing_ok=True)
            raise
    return receipt


def audition(root, mode, args, output):
    if mode == 'herald':
        if len(args) != 1:
            raise ValueError('Herald requires one style (0..4)')
    elif len(args) != 8 or not 1 <= len(args[0]) <= 384 or not args[0].isascii() or '\0' in args[0]:
        raise ValueError('text/phonemes requires bounded ASCII payload and seven controls')
    def renderer(staging):
        result = subprocess.run([str(root / EXE), mode, str(staging), *args], cwd=staging.parent,
                                check=True, capture_output=True, text=True, timeout=60)
        receipt = check_audition(staging)
        require(f"total={receipt['frames']} rate=24000" in result.stdout.splitlines())
        return receipt
    return render_external(root, output, renderer)


def render_score(root, score, output):
    def renderer(staging):
        receipt = invoke(root, score, staging)
        check_audio(staging, receipt)
        return receipt
    return render_external(root, output, renderer)


def build(archive, output, cc):
    if digest(archive) != BASE_ZIP:
        raise ValueError('wrong immutable #77 archive')
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    payload = {name: pin(HERE / 'source' / name, PINS['tts_population/' + name]) for name in ADD}
    # Stage beside destination; publish only after all checks complete.
    with tempfile.TemporaryDirectory(prefix='score staging ', dir=output.parent) as td:
        root = Path(td) / 'package'; root.mkdir()
        # Fixed, SHA256-verified input, not arbitrary user ZIP.
        with zipfile.ZipFile(archive) as z:
            z.extractall(root)
        old = json.loads((root / 'manifest.json').read_text(encoding='utf-8'))
        if old != {'base': REVS['base'], 'audition': 'a260674e381be2588b5e3121763efc1957e9aa9e', 'files': inventory(root)}:
            raise ValueError('original archive inventory mismatch')
        (root / 'manifest.json').unlink()
        (root / 'speech_audition.exe').unlink()
        (root / 'package.py').unlink()
        for name, data in payload.items():
            (root / 'source/tts_population' / name).write_bytes(data)
        for path, expected in PINS.items():
            pin(root / 'source' / path, expected)
        shutil.copyfile(__file__, root / 'score_package.py')
        shutil.copyfile(HERE / 'START-HERE.md', root / 'START-HERE.md')
        (root / 'compiler.txt').write_text(subprocess.check_output([cc, '--version'], text=True), encoding='utf-8')
        src = root / 'source'
        subprocess.run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', str(src/'tts_population/speech_audition.c'),
                        str(src/'tts_population/population.c'), str(src/'voxform/voxform.c'), '-o', str(root/EXE)], check=True, timeout=120)
        scores = root / 'scores'; scores.mkdir()
        shutil.copyfile(src/'tts_population/speech_score_example.json', scores/'example.json')
        controls = [57, 100, 128, 128, 35, 180, 50]
        stress = [{'mode':'phonemes','payload':('SIL PAU' if i%2 else 'AA1 SIL UW2'), 'controls':controls, 'gap_ms':i*7} for i in range(32)]
        (scores/'alternating-rests.json').write_text(json.dumps(stress, indent=2)+'\n',encoding='utf-8')
        for name in ('example','alternating-rests'):
            wav = scores/(name+'.wav')
            receipt = invoke(root, scores/(name+'.json'), wav)
            check_audio(wav, receipt)
            (scores/(name+'.receipt.json')).write_text(json.dumps(receipt,sort_keys=True,indent=2)+'\n',encoding='utf-8')
        (root/'manifest.json').write_text(json.dumps({'revisions':REVS,'input_zip_sha256':BASE_ZIP,'files':inventory(root)},sort_keys=True,indent=2)+'\n',encoding='utf-8')
        verify(root)
        root.rename(output)


def probe(root):
    before = verify(root)
    with tempfile.TemporaryDirectory(prefix='score replay ') as td:
        for name in ('example','alternating-rests'):
            out = Path(td)/(name+'.wav')
            receipt = invoke(root, root/'scores'/(name+'.json'), out)
            check_audio(out, receipt)
            if digest(out) != digest(root/'scores'/(name+'.wav')) or receipt != json.loads((root/'scores'/(name+'.receipt.json')).read_text()):
                raise ValueError('score replay mismatch')
    if verify(root) != before:
        raise ValueError('package modified by replay')


def main():
    p = argparse.ArgumentParser(description=__doc__); sub = p.add_subparsers(dest='cmd',required=True)
    b = sub.add_parser('build'); b.add_argument('archive',type=Path); b.add_argument('output',type=Path); b.add_argument('--cc',default='gcc')
    sub.add_parser('verify'); sub.add_parser('probe')
    s = sub.add_parser('score'); s.add_argument('score',type=Path); s.add_argument('output',type=Path)
    q = sub.add_parser('audition'); q.add_argument('mode', choices=('text','phonemes','herald')); q.add_argument('output',type=Path); q.add_argument('parameters',nargs='+')
    a = p.parse_args()
    try:
        if a.cmd == 'build':
            if (HERE / 'manifest.json').exists():
                raise ValueError('build is source-toolkit only')
            build(a.archive.resolve(), a.output.absolute(), a.cc)
        elif a.cmd == 'verify': print('VERIFY',len(verify(HERE)['files']))
        elif a.cmd == 'probe': probe(HERE); print('SCORE_REPLAY_PASS')
        elif a.cmd == 'audition':
            print(json.dumps(audition(HERE,a.mode,a.parameters,a.output),sort_keys=True,indent=2))
        else:
            print(json.dumps(render_score(HERE,a.score,a.output),sort_keys=True,indent=2))
    except (OSError, ValueError, subprocess.SubprocessError, AssertionError, wave.Error, struct.error, EOFError) as e:
        detail = getattr(e, 'stderr', None)
        p.exit(2, f'package rejected: {e}'+ (f'\n{detail.strip()[:500]}' if detail else '')+'\n')

if __name__ == '__main__': main()
