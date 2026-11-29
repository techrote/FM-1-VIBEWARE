"""Paired exact-core FM-1 target resource witness; no installable outputs."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'emulator'))
import ci_windows as runner

BASE = '6f6cbee016631eb06557addd232b728079a67388'
CANDIDATE = '752773c9594274ecd3b8ac478666fc79bb08a612'
CASES = {
    'ceramic': '600-700:N3,800-900:SEQ,2200-2300:PLAY,3600-3700:HOME',
    'alien': '600-700:N3,800-900:SEQ,1000-1100:SEQ,1200-1300:SEQ,1400-1500:SEQ,2600-2700:PLAY,3700-3800:HOME',
}
require = runner.require

def live_keys(keys):
    out = []
    for event in keys.split(','):
        times, key = event.split(':')
        start, stop = times.split('-')
        out.extend((start + ':' + key, stop + ':' + key + '^'))
    return ','.join(out)

def measure(raw):
    frames = runner.check_pcm(raw)
    first = last = None
    peak = 0
    for i, (left, right) in enumerate(struct.iter_unpack('<hh', raw)):
        require(left == right, 'unexpected stereo channel divergence')
        mag = abs(left)
        peak = max(peak, mag)
        if mag >= 33:
            if first is None:
                first = i
            last = i
    require(first is not None and first >= 44100, 'no qualifying held strike or non-silent idle')
    require(not any(raw[:44100 * 4]), 'idle prefix is not silent')
    return dict(frames=frames, first=first, last=last, span_frames=last-first+1,
                peak=peak, sha256=hashlib.sha256(raw).hexdigest())

def read_wav(path):
    with wave.open(str(path), 'rb') as f:
        require((f.getnchannels(), f.getsampwidth(), f.getframerate()) == (2, 2, 44100),
                'unexpected WAV format')
        return f.readframes(f.getnframes())

def compare(old, new):
    require(old['frames'] == new['frames'], 'paired capture length mismatch')
    require(abs(old['first']-new['first']) <= 4410, 'paired attack alignment differs')
    require(new['span_frames'] > old['span_frames'], 'no measured decay improvement')
    require(new['sha256'] != old['sha256'], 'candidate PCM aliases baseline')
    return dict(old=old, new=new, span_ratio=new['span_frames']/old['span_frames'])

def capture(work, results, emu, live, image, label, keys):
    headless = []
    for repeat in range(2):
        name = label + '-' + str(repeat)
        cwd = work / name; cwd.mkdir()
        wav = results / (name + '.wav')
        runner.run([emu, '--bin', image, '--entry', '0x02000120', '--ms', '4500',
                    '--keys', keys, '--flash-chip', 'p25q80', '--wav', wav, '--quiet'],
                   cwd, results / (name + '.log'), runner.clean_env(), runner.capture_timeout(4500))
        headless.append(measure(read_wav(wav)))
    require(headless[0] == headless[1], 'headless PCM replay mismatch')
    cwd = work / (label + '-live'); cwd.mkdir()
    raw = cwd / 'bench.raw'
    metrics = results / (label + '-live.json')
    env = dict(runner.clean_env(), FM1_BENCH_KEYS=live_keys(keys), FM1_BENCH_WAV=str(raw),
               FM1_BENCH_JSON=str(metrics), FM1_BENCH_FRAMES='panel frames,1000',
               FM1_BENCH_PANEL='final.ppm')
    runner.run([*runner.live_args(live, image), '--bench', '4500'], cwd,
               results / (label + '-live.log'), env, 300)
    pcm = raw.read_bytes()
    m = json.loads(metrics.read_text())
    runner.check_bench(m, pcm)
    require(m['starvedHalves'] == 0, 'live audio starvation')
    with wave.open(str(results / (label + '-live.wav')), 'wb') as f:
        f.setparams((2, 2, 44100, 0, 'NONE', 'not compressed')); f.writeframes(pcm)
    panel = cwd / 'panel frames'
    paths = [panel / f'{i:06}.ppm' for i in range(5)]
    require(sorted(panel.glob('*.ppm')) == paths, 'incomplete panel timeline')
    paths.append(cwd / 'final.ppm')
    hashes = [runner.panel_digest(p) for p in paths]
    require(hashes[0] != hashes[2] and hashes[3] != hashes[-1],
            'panel lifecycle did not visibly change')
    for i, p in enumerate(paths):
        shutil.copyfile(p, results / f'{label}-panel-{i}.ppm')
    receipt = dict(headless=headless[0], live=measure(pcm), metrics=m, panel_sha256=hashes,
                   keys=keys, panel_review='manual LCD material/settled/mute review required')
    (results / (label + '-receipt.json')).write_text(json.dumps(receipt, indent=2))
    return receipt

def main(results):
    require(os.name == 'nt', 'native Windows target witness required')
    results = results.resolve(); results.mkdir()
    platform = runner.run(['git', 'rev-parse', 'HEAD'], runner.ROOT)
    (results / 'pins.json').write_text(json.dumps(dict(platform=platform, baseline=BASE,
        candidate=CANDIDATE, dinghy=runner.DINGHY, emulator=runner.EMU,
        compiler_archive_sha256=runner.TC), indent=2))
    rows = {}
    with tempfile.TemporaryDirectory(prefix='VIBEWARE paired decay ') as d:
        work = Path(d).resolve()
        dinghy, tc, emu, live = runner.prepare(work, results)
        for arm, pin in [('baseline', BASE), ('candidate', CANDIDATE)]:
            armwork = work / arm; armwork.mkdir()
            armresults = results / arm; armresults.mkdir()
            runner.CORES['xenoresonator'] = ('xenoresonator_core', pin, 'xeno', 'xeno')
            image, identity = runner.build_target('xenoresonator', armwork, dinghy, tc, armresults)
            rows[arm] = dict(identity=identity, cases={})
            for label, keys in CASES.items():
                rows[arm]['cases'][label] = capture(armwork, armresults, emu, live, image, label, keys)
    require(rows['baseline']['identity']['xip_sha256'] != rows['candidate']['identity']['xip_sha256'],
            'candidate executable aliases baseline')
    paired = {}
    for label in CASES:
        a, b = (rows[arm]['cases'][label] for arm in ('baseline', 'candidate'))
        paired[label] = compare(a['headless'], b['headless'])
        paired[label]['live_steady_ratio'] = b['metrics']['steadyRealtime']/a['metrics']['steadyRealtime']
    (results / 'paired.json').write_text(json.dumps(dict(rows=rows, paired=paired,
        scope='Windows virtual target only; LCD review and independent qualification outstanding'), indent=2))
    print(json.dumps(paired, indent=2))

class WitnessTests(unittest.TestCase):
    def test_keys(self):
        self.assertEqual(live_keys('600-700:N3,800-900:SEQ'), '600:N3,700:N3^,800:SEQ,900:SEQ^')
    def test_measure_and_compare(self):
        def raw(n):
            return bytes(44100*4) + struct.pack('<hh', 40, 40)*n + bytes((132300-n)*4)
        a,b = measure(raw(10)), measure(raw(20))
        self.assertEqual(compare(a,b)['span_ratio'], 2)
        with self.assertRaises(ValueError): compare(b,a)
        with self.assertRaises(ValueError): measure(bytes(176400*4))
        with self.assertRaises(ValueError): measure(raw(10)[:-4]+b'1234')
        with self.assertRaises(ValueError): measure(raw(10)[:44100*4]+b'1234'+raw(10)[44100*4+4:])

if __name__ == '__main__':
    if sys.argv[1:] == ['--test']:
        unittest.main(argv=[sys.argv[0]])
    elif len(sys.argv) == 2:
        main(Path(sys.argv[1]))
    else:
        raise SystemExit('usage: xeno_decay_target.py RESULTS | --test')
