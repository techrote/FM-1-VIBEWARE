"""Offline monophonic speech score using the actual #73 native audition CLI.
Each cue starts a fresh process (reset voice/context); no live ingress or mixing.
Usage: python speech_score.py speech_audition score.json new.wav > receipt.json
Score: [{"mode":"text","payload":"hello","controls":[57,100,128,128,35,180,50],"gap_ms":150}, ...]
Herald cue: {"mode":"herald","style":4,"gap_ms":150}. Gap follows cue.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

RATE = 24000
TAIL = RATE // 2
LIMIT = RATE * 120
BOUNDS = [(36,84),(50,200)] + [(0,255)] * 5


def integer(value, lo, hi):
    if type(value) is not int or not lo <= value <= hi:
        raise ValueError('integer outside allowed range')
    return value


def unique(pairs):
    result = {}
    for k, v in pairs:
        if k in result:
            raise ValueError('duplicate score key')
        result[k] = v
    return result


def load_score(path):
    with path.open('rb') as f:
        raw = f.read(32769)
    if len(raw) > 32768:
        raise ValueError('score exceeds 32 KiB')
    score = json.loads(raw, object_pairs_hook=unique)
    if not isinstance(score, list) or not 1 <= len(score) <= 32:
        raise ValueError('expected 1..32 cues')
    commands = []
    for cue in score:
        if not isinstance(cue, dict):
            raise ValueError('cue must be an object')
        mode = cue.get('mode')
        gap = integer(cue.get('gap_ms'), 0, 5000) * 24
        if mode == 'herald' and set(cue) == {'mode','style','gap_ms'}:
            args = [str(integer(cue['style'], 0, 4))]
        elif mode in ('text','phonemes') and set(cue) == {'mode','payload','controls','gap_ms'}:
            p, c = cue['payload'], cue['controls']
            if not isinstance(p, str) or not 1 <= len(p) <= 384 or not p.isascii() or '\0' in p:
                raise ValueError('payload must be nonempty bounded ASCII')
            if not isinstance(c, list) or len(c) != 7:
                raise ValueError('expected seven controls')
            args = [p] + [str(integer(v, *b)) for v, b in zip(c, BOUNDS)]
        else:
            raise ValueError('unknown cue shape')
        commands.append((mode, args, gap))
    return commands


def read_pcm(path):
    size = path.stat().st_size
    if not 44 + 2 * TAIL < size <= 44 + 2 * (LIMIT + TAIL):
        raise ValueError('invalid cue WAV size')
    data = path.read_bytes()
    with wave.open(str(path), 'rb') as w:
        n = w.getnframes()
        if (w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getcomptype()) != (1,2,RATE,'NONE'):
            raise ValueError('unexpected cue format')
        pcm = w.readframes(n)
    if len(pcm) != 2*n or size != 44 + 2*n or data[36:40] != b'data' or struct.unpack_from('<I',data,4)[0] != size-8 or struct.unpack_from('<I',data,40)[0] != len(pcm):
        raise ValueError('invalid cue RIFF lengths')
    if any(pcm[-2*TAIL:]):
        raise ValueError('cue panic tail is not silent')
    peak = max(abs(x[0]) for x in struct.iter_unpack('<h',pcm))
    if peak > 16000:
        raise ValueError('cue exceeds CLI headroom')
    return pcm[:-2*TAIL], peak


def render(exe, commands, output):
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    result, rows, cursor = bytearray(), [], 0
    with tempfile.TemporaryDirectory(prefix='VIBEWARE score ') as tmp:
        for i, (mode, args, gap) in enumerate(commands):
            clip = Path(tmp) / f'cue {i}.wav'
            subprocess.run([str(exe),mode,str(clip),*args], check=True, timeout=60,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            pcm, peak = read_pcm(clip)
            frames = len(pcm)//2
            if cursor + frames + gap + TAIL > LIMIT:
                raise ValueError('score exceeds 120 seconds including final silence')
            rows.append(dict(cue=i,start=cursor,frames=frames,gap_frames=gap,peak=peak,
                             pcm_sha256=hashlib.sha256(pcm).hexdigest()))
            result.extend(pcm)
            result.extend(b'\0' * (gap*2))
            cursor += frames + gap
    result.extend(b'\0' * (TAIL*2))
    with output.open('xb') as f:
        with wave.open(f,'wb') as w:
            w.setparams((1,2,RATE,0,'NONE','not compressed'))
            w.writeframes(result)
    return dict(rate=RATE,frames=cursor+TAIL,final_silence_frames=TAIL,
                pcm_sha256=hashlib.sha256(result).hexdigest(),cues=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable',type=Path)
    parser.add_argument('score',type=Path)
    parser.add_argument('output',type=Path)
    a = parser.parse_args()
    try:
        print(json.dumps(render(a.executable.resolve(),load_score(a.score),a.output),indent=2,sort_keys=True))
    except (ValueError, OSError, subprocess.SubprocessError, wave.Error, struct.error) as e:
        parser.exit(2,f'score rejected: {e}\n')


if __name__ == '__main__':
    main()
