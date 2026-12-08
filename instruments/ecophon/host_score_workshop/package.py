"""Build a finite native/optional WASM Ecophon score evaluator; no target firmware."""
import argparse
import hashlib
import html
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile

GOLDEN = (
    (0, 'reference-narrow', '39170ef2292aab3dadfbeb5690aeab887dfcc483ae3ef0d5678d783129a164b5'),
    (0, 'reference-wide', 'e03f7556c08f43c31b8f9a281969b9d89ed3738682a2312aee82ca76ee285506'),
    (1, 'reference-narrow', 'eebecec30e548a0e22b2a8eb6ac24d9064f2f69e238ae6350c3e847b48f817cd'),
    (1, 'reference-wide', 'f518313edf0e22719b21e599679fb6cebfd3ed5940c97e6090b64a90929f9cdf'),
    (1, 'tidal-gardens', 'c31f181f63c246e3acde31337be062e8af12344c470e41764b283f359fe3f5f8'),
    (1, 'archipelago', 'a7e4aa2e7fd9b1c8f72b3f1f780b41f466b81b51235546b6abf22cdaa3458823'),
)
FILES = ('ecophon.c', 'ecophon.h', 'tending_runtime.h', 'patch_choir.h',
         'choir_wasm.c', 'choir_score.c', 'build_choir_score.py',
         'choir_score.template.html', 'choir_score_worker.js', 'package.py', 'package_estuary.py')
SUFFIX = '.exe' if os.name == 'nt' else ''


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(*args):
    subprocess.run([str(x) for x in args], check=True)


def verify(root):
    for line in (root / 'SHA256SUMS.txt').read_text(encoding='utf-8').splitlines():
        expected, name = line.split('  ', 1)
        if digest(root / name) != expected:
            raise RuntimeError('Package hash mismatch: ' + name)
    run(sys.executable, Path(__file__).resolve().parent / 'package_estuary.py', root / 'source', '--verify')
    with tempfile.TemporaryDirectory(prefix='Ecophon extracted scores ') as tmp:
        tmp = Path(tmp)
        for mode, score, expected in GOLDEN:
            exe = root / ('choir-pulse-' + str(mode) + SUFFIX)
            source = root / 'source' / 'scores' / (score + '.txt')
            output = tmp / 'actual.wav'
            run(exe, source, output)
            if digest(output) != expected:
                raise RuntimeError('Extracted PCM mismatch: ' + score)
            with wave.open(str(output), 'rb') as w:
                if (w.getnchannels(), w.getsampwidth(), w.getframerate()) != (2, 2, 24000):
                    raise RuntimeError('Unexpected audio format')
                w.setpos(w.getnframes() - 2400)
                if w.readframes(2400) != bytes(9600):
                    raise RuntimeError('Terminal mute failed')
            result = subprocess.run([str(exe), str(source), str(output)], capture_output=True)
            if result.returncode != 2 or digest(output) != expected:
                raise RuntimeError('Overwrite refusal failed')
            output.unlink()
        bad = tmp / 'invalid.txt'
        bad.write_bytes(b'1 0 1\n0 256 0 0 0 0 0 0\n')
        result = subprocess.run([str(exe), str(bad), str(output)], capture_output=True)
        if result.returncode != 2 or output.exists():
            raise RuntimeError('Invalid score accepted')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive', type=Path, help='new ZIP path; never overwritten')
    p.add_argument('--cc', default='gcc')
    p.add_argument('--wasm-cc', default='clang')
    p.add_argument('--native-only', action='store_true')
    a = p.parse_args()
    archive = a.archive.resolve()
    if archive.exists():
        p.error('archive already exists')
    source = Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory(prefix='Ecophon build package ') as tmp:
        tmp = Path(tmp)
        root = tmp / 'Ecophon Score Workshop'
        src = root / 'source'
        src.mkdir(parents=True)
        (src / 'scores').mkdir()
        (root / 'audio').mkdir()
        for name in FILES:
            shutil.copyfile(source / name, src / name)
        for name in sorted({score for _, score, _ in GOLDEN}):
            shutil.copyfile(source / 'scores' / (name + '.txt'), src / 'scores' / (name + '.txt'))
        run(sys.executable, source / 'package_estuary.py', src)
        for mode in (0, 1):
            exe = root / ('choir-pulse-' + str(mode) + SUFFIX)
            run(a.cc, '-O2', '-std=c11', '-Wall', '-Wextra', '-Werror', '-pedantic',
                '-DECO_SINGLE_PASS_CHOIR', '-DECO_BALANCED_PULSE=' + str(mode),
                src / 'choir_score.c', src / 'ecophon.c', '-o', exe)
        entries = []
        for mode, score, expected in GOLDEN:
            name = 'pulse-' + str(mode) + '-' + score + '.wav'
            output = root / 'audio' / name
            run(root / ('choir-pulse-' + str(mode) + SUFFIX), src / 'scores' / (score + '.txt'), output)
            if digest(output) != expected:
                raise RuntimeError('Factory PCM mismatch: ' + name)
            entries.append('<h2>' + html.escape(name) + '</h2><audio controls preload="none" src="audio/' + name + '"></audio>')
        link = ''
        if not a.native_only:
            run(sys.executable, src / 'build_choir_score.py', root / 'web', '--compiler', a.wasm_cc)
            link = '<p><a href="web/Score%20Workshop.html">Open editable offline Score Workshop</a></p>'
        link += '<p><a href="source/ESTUARY-CANON.txt">Estuary Canon — editable scores and live preparation</a></p>'
        (root / 'START-HERE.html').write_text('<!doctype html><meta charset="utf-8"><title>Ecophon Score Workshop</title><h1>Ecophon Score Workshop</h1>' + link + '<p>Actual-core recordings. Host only; Draft/HOLD. No normalization.</p>' + ''.join(entries), encoding='utf-8')
        (root / 'README.txt').write_text('Ecophon host score evaluator. Open START-HERE.html.\nNative command: choir-pulse-1' + SUFFIX + ' source/scores/tidal-gardens.txt new.wav\nPulse 0 retains original waveform; 1 uses centered pulse. Both use single-pass stereo.\nBuild source/package.py on the desired OS; --native-only omits the WASM editor.\nNo target, physical, companion or human audition qualification.\nSource donor 4237ec16455e811436e5b5dfa162f45231109f08.\n', encoding='utf-8')
        manifest = '\n'.join(digest(f) + '  ' + f.relative_to(root).as_posix() for f in sorted(root.rglob('*')) if f.is_file()) + '\n'
        (root / 'SHA256SUMS.txt').write_text(manifest, encoding='utf-8')
        staged = tmp / 'candidate.zip'
        with zipfile.ZipFile(staged, 'w', zipfile.ZIP_DEFLATED) as z:
            for f in sorted(root.rglob('*')):
                if f.is_file():
                    z.write(f, f.relative_to(root).as_posix())
        extracted = tmp / 'clean extracted package'
        with zipfile.ZipFile(staged) as z:
            z.extractall(extracted)
            if os.name != 'nt':
                for mode in (0, 1):
                    (extracted / ('choir-pulse-' + str(mode))).chmod(0o755)
        verify(extracted)
        with archive.open('xb') as out, staged.open('rb') as inp:
            shutil.copyfileobj(inp, out)
    print('PASS: six factory and extracted WAV hashes, terminal mute, invalid score and overwrite refusal; ' + digest(archive))


if __name__ == '__main__':
    main()
