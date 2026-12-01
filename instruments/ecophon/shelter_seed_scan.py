"""Ecophon matched-seed Shelter versus original/steady musical characterization.
Uses the frozen native audition fixture; no FM-1 telemetry or subjective claim.
Run: python shelter_seed_scan.py libecof.so new-directory
"""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import wave
from shelter_audition import ARMS, FRAMES, RATE, render, check

SEEDS = (1, 2, 3, 17, 42, 99, 255, 65535, 0xffffffff)


def bind(path):
    lib = C.CDLL(str(path.resolve()))
    ptr = [C.POINTER(C.c_int16), C.POINTER(C.c_uint32)]
    for name, args, result in [('reset', [C.c_uint32, C.c_uint], None),
                               ('panic', [], None), ('step', [C.c_uint]*4+ptr, C.c_int),
                               ('arc_start_score', [C.c_uint], C.c_int), ('arc_step', ptr, C.c_int)]:
        fn = getattr(lib, 'ecof_'+name)
        fn.argtypes, fn.restype = args, result
    return lib


def metrics(pcm, rows, longest):
    return dict(pcm_sha256=hashlib.sha256(pcm).hexdigest(),
                longest_quiet_blocks=longest, empty_blocks=sum(r[0]==0 for r in rows),
                min_living=min(r[0] for r in rows), final_living=rows[-1][0],
                first_3plus_after_drought=next((i+1 for i,r in enumerate(rows) if i>=120 and r[0]>=3),None),
                max_peak=max(r[1] for r in rows))


def scan(lib):
    pairs = []
    for p in range(3):
        for seed in SEEDS:
            original, shelter, steady = (render(lib, seed, p, arm) for arm in ARMS)
            arms = (original, shelter, steady)
            check(all(a[0][:41*FRAMES*2]==original[0][:41*FRAMES*2] and a[1][:40]==original[1][:40] for a in arms), 'matched prefix')
            check(len({a[0] for a in arms})==3, 'no musical contrast')
            pairs.append(dict(preset=p, seed=seed, **{name:metrics(*a) for name,a in zip(ARMS,arms)}))
    return pairs


def delta(row):
    return row['original']['longest_quiet_blocks'] - row['shelter']['longest_quiet_blocks']


def run(library, output):
    if output.exists() or output.is_symlink():
        raise FileExistsError(output)
    lib = bind(library)
    pairs = scan(lib)
    # Select by measured effect, not subjective quality. Deterministic tie-breaking.
    examples = [('least_improvement',min(pairs,key=delta)),('greatest_improvement',max(pairs,key=delta))]
    output.mkdir(parents=True,exist_ok=False)
    selections = []
    for label,row in examples:
        for arm in ('original','shelter'):
            pcm, rows, longest = render(lib,row['seed'],row['preset'],arm)
            check(metrics(pcm,rows,longest)==row[arm], 'selected replay drift')
            name=f'{label}-{arm}.wav'
            with wave.open(str(output/name),'wb') as f:
                f.setparams((1,2,RATE,0,'NONE','not compressed'))
                f.writeframes(pcm)
            selections.append(dict(label=label,arm=arm,seed=row['seed'],preset=row['preset'],file=name,wav_sha256=hashlib.sha256((output/name).read_bytes()).hexdigest()))
    receipt=dict(schema='ecophon-shelter-seed-scan-v1',sample_rate=RATE,frames_per_block=FRAMES,
                 state_source='local native fixture',pairs=pairs,selections=selections)
    (output/'receipt.json').write_text(json.dumps(receipt,sort_keys=True,indent=2)+'\n',encoding='utf-8',newline='\n')
    print('pairs',len(pairs),'shorter/equal/longer',sum(delta(r)>0 for r in pairs),sum(delta(r)==0 for r in pairs),sum(delta(r)<0 for r in pairs))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('library',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    run(args.library,args.output)
