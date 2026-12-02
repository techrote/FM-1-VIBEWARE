"""Shared Linux/Windows evidence gate for the standalone Grimoire target.

No emulator launch or transport here: use the existing pinned platform runner.
"""
import json
from pathlib import Path
import sys
import unittest
import tempfile
import wave

CORE_PIN = 'a08c66afd7471f0c320d415cde730a0abf422c36'
BASE = '600-700:N3,900-1000:PLAY,3600-3700:HOME'
RIBBON = '600-700:N3,900-1000:PLAY,1800-1900:SEQ,3600-3700:HOME'
CASES = (('orbit-ribbon', RIBBON), ('orbit-ribbon-repeat', RIBBON))
CONTROLS = 'PLAY gate, note keys pitch, K1 material, SEL preset, SEQ gesture, EDIT resume, HOME mute'
FRAME_BYTES = 4
RATE = 44100


def require(ok, message):
    if not ok:
        raise ValueError(message)


def pcm(path):
    with wave.open(str(path), 'rb') as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getcomptype()) == (2, 2, RATE, 'NONE'), 'unexpected PCM format')
        n = w.getnframes()
        raw = w.readframes(n)
    require(n >= 4 * RATE and len(raw) == n * FRAME_BYTES, 'truncated stereo PCM')
    require(any(raw[:-RATE * 2]), 'no active audio')
    require(not any(raw[-RATE * 2:]), 'HOME tail is not silent')
    return raw


def verify(root):
    root = Path(root)
    baseline = pcm(root / 'orbit-n3.wav')
    ribbon = pcm(root / 'orbit-ribbon.wav')
    repeat = pcm(root / 'orbit-ribbon-repeat.wav')
    require((root / 'orbit-ribbon.wav').read_bytes() == (root / 'orbit-ribbon-repeat.wav').read_bytes(), 'Ribbon WAV repeat mismatch')
    require(len(baseline) == len(ribbon) == len(repeat), 'capture duration mismatch')
    require(baseline[:RATE * FRAME_BYTES] == ribbon[:RATE * FRAME_BYTES], 'pre-intervention PCM mismatch')
    changed = sum(baseline[i:i+4] != ribbon[i:i+4] for i in range(92610*4, 132300*4, 4))
    require(changed > 1000, 'insufficient autonomous gesture PCM contrast')
    receipt = {'unchanged_prefix_frames': RATE, 'changed_stereo_frames': changed}
    (root / 'orbit-ribbon-intervention.json').write_text(json.dumps(receipt) + '\n', encoding='utf-8')
    return receipt


class Tests(unittest.TestCase):
    def test_witness(self):
        with tempfile.TemporaryDirectory(prefix='VIBEWARE gesture fixture ') as d:
            root = Path(d)
            baseline = b'\x01\x00\x02\x00' * (4 * RATE - RATE//2) + bytes(RATE * 2)
            ribbon = baseline[:92610*4] + b'\x03\x00\x04\x00' * 39690 + baseline[132300*4:]
            def write(name, raw, rate=RATE):
                with wave.open(str(root / name), 'wb') as w:
                    w.setparams((2, 2, rate, 0, 'NONE', 'not compressed'))
                    w.writeframes(raw)
            def setup():
                write('orbit-n3.wav', baseline)
                write('orbit-ribbon.wav', ribbon)
                write('orbit-ribbon-repeat.wav', ribbon)
            setup()
            self.assertEqual(verify(root), {'unchanged_prefix_frames': RATE, 'changed_stereo_frames': 39690})
            for bad in (baseline, ribbon[:-4], b'\x04' + ribbon[1:], ribbon[:-4] + b'\x01\x00\x00\x00', bytes(len(ribbon))):
                setup()
                write('orbit-ribbon.wav', bad)
                write('orbit-ribbon-repeat.wav', bad)
                with self.assertRaises(ValueError):
                    verify(root)
            setup()
            write('orbit-ribbon-repeat.wav', baseline)
            with self.assertRaises(ValueError):
                verify(root)
            setup()
            write('orbit-ribbon.wav', ribbon, 24000)
            with self.assertRaises(ValueError):
                verify(root)
            setup()
            p = root / 'orbit-ribbon-repeat.wav'
            p.write_bytes(p.read_bytes() + b'x')
            with self.assertRaises(ValueError):
                verify(root)


if __name__ == '__main__':
    if sys.argv[1:] == ['--test']:
        unittest.main(argv=[sys.argv[0]], verbosity=2)
    elif len(sys.argv) == 2:
        print(json.dumps(verify(Path(sys.argv[1]))))
    else:
        raise SystemExit('usage: grimoire_gesture_witness.py <evidence-dir> | --test')
