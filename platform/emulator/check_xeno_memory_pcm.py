"""Check actual target captures; self-test uses synthetic fixtures only."""
import json
import sys
import wave
from pathlib import Path

RATE = 44100
FRAME = 4
MIN_FRAMES = 4 * RATE
PREFIX = 2 * RATE
TAIL = RATE // 2


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def read(path):
    with wave.open(str(path), 'rb') as wav:
        require((wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getcomptype()) ==
                (2, 2, RATE, 'NONE'), f'{path}: wrong PCM format')
        n = wav.getnframes()
        require(n >= MIN_FRAMES, f'{path}: truncated duration')
        pcm = wav.readframes(n)
    require(len(pcm) == n * FRAME, f'{path}: truncated PCM')
    require(not any(pcm[:PREFIX * FRAME]), f'{path}: sound before explicit PLAY')
    require(not any(pcm[-TAIL * FRAME:]), f'{path}: HOME tail not silent')
    require(any(pcm[PREFIX * FRAME:-TAIL * FRAME]), f'{path}: first strike missing')
    return pcm


def verify(paths):
    require(len(paths) == 4, 'expected empty recall, repeat, saved recall, repeat')
    a, ar, b, br = [read(p) for p in paths]
    require(len(a) == len(ar) == len(b) == len(br), 'capture length mismatch')
    require(a == ar and b == br, 'nondeterministic repeat')
    start = PREFIX * FRAME
    stop = len(a) - TAIL * FRAME
    changed = sum(a[i:i+FRAME] != b[i:i+FRAME] for i in range(start, stop, FRAME))
    require(changed > 0, 'saved and empty slot recalls alias')
    return dict(silent_prefix_frames=PREFIX, post_frames=(stop-start)//FRAME,
                changed_stereo_frames=changed, silent_tail_frames=TAIL,
                deterministic_pairs=2)


if __name__ == '__main__':
    print(json.dumps(verify([Path(p) for p in sys.argv[1:]]), sort_keys=True))
