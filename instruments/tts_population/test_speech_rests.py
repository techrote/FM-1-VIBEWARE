"""Host-only regression: original and two corrected actual-core CLI builds.
Usage: python test_speech_rests.py OLD GCC_FIXED CLANG_FIXED [--score SCORE_SCRIPT]
All executables must be built from the same pinned cores; only the CLI differs.
"""
import argparse
import hashlib
import itertools
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave

RATE = 24000
PHONES = 'AA AE AH EH IH IY AO UH UW OW P B T D K G F V TH DH S Z SH ZH HH M N NG L R W Y CH J'.split()


def invoke(exe, out, payload, rate, effort):
    run = subprocess.run([str(exe), 'phonemes', str(out), payload, '57',
                          str(rate), '128', '128', '35', str(effort), '50'],
                         capture_output=True, timeout=30)
    if run.returncode:
        assert not out.exists(), (exe, payload, 'failed render left file')
        return run.returncode, None, None
    with wave.open(str(out), 'rb') as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, RATE)
        frames = w.getnframes()
        pcm = w.readframes(frames)
    assert frames > RATE // 2 and len(pcm) == frames * 2
    assert not any(pcm[-RATE:]), (exe, payload, 'panic tail')
    data = out.read_bytes()
    out.unlink()
    return 0, data, pcm[:-RATE]


def run(old, fixed, score):
    cases = [(p, r, e) for p, r, e in itertools.product(
        ['SIL', 'PAU', 'SIL SIL', 'pau SIL', 'SIL0'], (50, 100, 200), (0, 1, 180, 255))]
    audible = [(p, r, e) for p, r, e in itertools.product(
        PHONES + ['SIL AA1', 'AA1 SIL', 'SIL HH SIL'], (50, 100, 200), (0, 1, 255))]
    newly_admitted = unchanged = 0
    digest = hashlib.sha256()
    with tempfile.TemporaryDirectory(prefix='speech rest regression ') as tmp:
        root = Path(tmp)
        out = root / 'clip.wav'
        for payload, rate, effort in cases + audible:
            rest = (payload, rate, effort) in cases
            before = invoke(old, out, payload, rate, effort)
            a, b = [invoke(exe, out, payload, rate, effort) for exe in fixed]
            assert a == b and a[0] == 0, (payload, rate, effort, a[0], b[0])
            if rest:
                expected_frames = len(payload.split()) * (70 * RATE * 100 // (1000 * rate))
                assert len(a[2]) == 2 * expected_frames and not any(a[2])
            else:
                assert bool(any(a[2])) == bool(effort), (payload, rate, effort)
            if rest and effort:
                assert before == (1, None, None)
                newly_admitted += 1
            else:
                assert before == a, (payload, rate, effort, 'existing PCM changed')
                unchanged += 1
            digest.update(a[1])
        # Nonempty valid plan requirement and exclusive output remain intact.
        for exe in fixed:
            for invalid in ('', 'INVALID', 'SIL INVALID'):
                assert invoke(exe, out, invalid, 100, 180) == (2, None, None)
            out.write_bytes(b'do not overwrite')
            p = subprocess.run([str(exe), 'phonemes', str(out), 'SIL', '57', '100', '128',
                                '128', '35', '180', '50'], capture_output=True, timeout=30)
            assert p.returncode == 2 and out.read_bytes() == b'do not overwrite'
            out.unlink()
        if score:
            controls = [57, 100, 128, 128, 35, 180, 50]
            cues = [dict(mode='phonemes', payload=p, controls=controls, gap_ms=0)
                    for p in ('AA1', 'SIL SIL', 'HH')]
            spec = root / 'score.json'
            spec.write_text(json.dumps(cues), encoding='utf-8')
            for i, exe in enumerate([old, *fixed]):
                p = root / f'score {i}.wav'
                r = subprocess.run([sys.executable, str(score), str(exe), str(spec), str(p)],
                                   capture_output=True, timeout=60)
                if i == 0:
                    assert r.returncode == 2 and not p.exists()
                else:
                    assert r.returncode == 0, r.stderr
                    receipt = json.loads(r.stdout)
                    row = receipt['cues'][1]
                    assert row['frames'] == 3360 and row['peak'] == 0
                    assert not any(p.read_bytes()[44+2*row['start']:44+2*(row['start']+row['frames'])])
            assert (root/'score 1.wav').read_bytes() == (root/'score 2.wav').read_bytes()
    return dict(newly_admitted=newly_admitted, unchanged=unchanged,
                cases=len(cases)+len(audible), cross_compiler_digest=digest.hexdigest(),
                refusals=8, score_rest=bool(score))


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('old', type=Path)
    ap.add_argument('fixed', type=Path, nargs=2)
    ap.add_argument('--score', type=Path)
    a = ap.parse_args()
    print(json.dumps(run(a.old.resolve(), [p.resolve() for p in a.fixed],
                         a.score.resolve() if a.score else None), sort_keys=True))
