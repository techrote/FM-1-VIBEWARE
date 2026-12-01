"""Matched offline native score audition; no device telemetry or transport."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import struct
import wave

FRAMES, RATE = 2400, 24000
ORIGINS = ((180, 200, 40), (100, 20, 150), (230, 90, 85))
ARMS = ('original', 'shelter', 'steady')


def check(ok, why):
    if not ok:
        raise RuntimeError(why)


def render(lib, seed, preset, arm):
    lib.ecof_reset(seed, preset)
    samples, snap = (C.c_int16 * FRAMES)(), (C.c_uint32 * 56)()
    raw, rows = bytearray(), []
    quiet = longest = 0
    origin = ORIGINS[preset]
    check(lib.ecof_step(*origin, 0, samples, snap) == 56, 'prelude')
    raw.extend(struct.pack('<2400h', *samples))
    if arm != 'steady':
        check(lib.ecof_arc_start_score(ARMS.index(arm)) == 1, 'score arm')
    for n in range(1, 241):
        if arm == 'steady':
            # Hold the same first four seconds as both score arms.
            v = tuple((x * (40-n) + y*n)//40 for x, y in zip(origin, ORIGINS[0])) if n <= 40 else ORIGINS[0]
            check(lib.ecof_step(*v, 0, samples, snap) == 56, 'steady step')
        else:
            check(lib.ecof_arc_step(samples, snap) == n, 'score cursor')
        s = list(snap)
        living = sum(s[16::5])
        check(s[0] == (n+1)*10 and s[6:9] == [preset, 0, 0], 'state clock')
        check(living == 5+s[1]-s[2] and 0 <= living <= 8, 'population')
        peak = max(map(abs, samples))
        check(peak <= 24000, 'headroom')
        quiet = quiet+1 if sum(v*v for v in samples) <= 1024*FRAMES else 0
        longest = max(longest, quiet)
        raw.extend(struct.pack('<2400h', *samples))
        rows.append([living, peak, *s[9:12]])
    check(lib.ecof_arc_step(samples, snap) == 0, 'completed cursor')
    lib.ecof_panic()
    check(lib.ecof_step(*rows[-1][2:], 0, samples, snap) == 56 and not any(samples), 'panic tail')
    raw.extend(struct.pack('<2400h', *samples))
    return bytes(raw), rows, longest


def run(library, output, seed):
    lib = C.CDLL(str(library.resolve()))
    ptr = [C.POINTER(C.c_int16), C.POINTER(C.c_uint32)]
    for name, args, result in [('reset', [C.c_uint32, C.c_uint], None),
                               ('panic', [], None), ('step', [C.c_uint]*4+ptr, C.c_int),
                               ('arc_start_score', [C.c_uint], C.c_int), ('arc_step', ptr, C.c_int)]:
        fn = getattr(lib, 'ecof_'+name)
        fn.argtypes, fn.restype = args, result
    output.mkdir(parents=True, exist_ok=False)
    receipt = {'schema': 'ecophon-shelter-audition-v1', 'state_source': 'local native fixture',
               'seed': seed, 'sample_rate': RATE, 'frames_per_block': FRAMES, 'regimes': {}}
    for preset in range(3):
        result = {arm: render(lib, seed, preset, arm) for arm in ARMS}
        prefix = result['original'][0][:41*FRAMES*2]
        for arm, (pcm, rows, longest) in result.items():
            check(pcm[:len(prefix)] == prefix and rows[:40] == result['original'][1][:40], 'matched prefix')
            check(render(lib, seed, preset, arm) == result[arm], 'repeat drift')
            path = output / f'{preset}-{arm}.wav'
            with wave.open(str(path), 'wb') as f:
                f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
                f.writeframes(pcm)
            receipt['regimes'].setdefault(str(preset), {})[arm] = {
                'wav_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                'pcm_sha256': hashlib.sha256(pcm).hexdigest(), 'longest_quiet_blocks': longest,
                'final_living': rows[-1][0], 'max_peak': max(r[1] for r in rows), 'blocks': rows}
        check(len({r[0] for r in result.values()}) == 3, 'no musical contrast')
    (output/'receipt.json').write_bytes((json.dumps(receipt, sort_keys=True, separators=(',', ':'))+'\n').encode())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library', type=Path)
    parser.add_argument('output', type=Path, help='new output directory')
    parser.add_argument('--seed', type=int, default=42)
    args = parser.parse_args()
    if not 0 <= args.seed <= 0xffffffff:
        parser.error('seed must be uint32')
    run(args.library, args.output, args.seed)
