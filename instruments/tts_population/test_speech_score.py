"""Executable author fixture for speech_score.py and the actual #73 CLI."""
import json, hashlib, subprocess, sys, tempfile, wave
from pathlib import Path
import speech_score as s


def run(exe, score_path, root):
    cmd = s.load_score(score_path)
    out = root / 'performance.wav'
    receipt = s.render(exe,cmd,out)
    with wave.open(str(out),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate()) == (1,2,s.RATE)
        pcm = w.readframes(w.getnframes())
    assert len(pcm)==2*receipt['frames']
    assert hashlib.sha256(pcm).hexdigest()==receipt['pcm_sha256']
    for i,(mode,args,gap) in enumerate(cmd):
        clip=root/f'reference {i}.wav'
        subprocess.run([str(exe),mode,str(clip),*args],check=True,stdout=subprocess.DEVNULL)
        ref,peak=s.read_pcm(clip)
        row=receipt['cues'][i]
        start,end=row['start']*2,(row['start']+row['frames'])*2
        assert pcm[start:end]==ref and row['peak']==peak
        assert pcm[end:end+gap*2]==b'\0'*(gap*2)
        assert row['pcm_sha256']==hashlib.sha256(ref).hexdigest()
    assert pcm[-s.TAIL*2:]==b'\0'*(s.TAIL*2)
    try: s.render(exe,cmd,out)
    except FileExistsError: pass
    else: raise AssertionError('overwrite allowed')
    assert out.read_bytes()[44:]==pcm
    # Reject malformed/unsupported requests before publication.
    first=json.loads(score_path.read_text())[0]
    invalid=[[],[first]*33,[dict(first,gap_ms=True)],[dict(first,gap_ms=-1)],
             [dict(first,gap_ms=5001)],[dict(first,payload='é')],
             [dict(first,payload='a\0b')],[dict(first,payload='a'*385)],
             [dict(first,controls=[35]+first['controls'][1:])],
             [dict(first,controls=first['controls'][:-1])],[dict(first,extra=0)],
             [{'mode':'herald','style':5,'gap_ms':0}]]
    bad=root/'invalid.json'
    for data in [json.dumps(x) for x in invalid]+['[{"mode":"herald","style":0,"style":1,"gap_ms":0}]',' '*32769]:
        bad.write_text(data)
        try: s.load_score(bad)
        except ValueError: pass
        else: raise AssertionError('invalid score admitted')
    refused=root/'refused.wav'
    for commands in [[('phonemes',['INVALID',*map(str,first['controls'])],0)],
                     [('herald',['0'],120000)]*32]:
        try: s.render(exe,commands,refused)
        except (ValueError,subprocess.CalledProcessError): pass
        else: raise AssertionError('invalid render admitted')
        assert not refused.exists()
    corrupt=root/'corrupt.wav'
    corrupted=bytearray((root/'reference 0.wav').read_bytes()); corrupted[-1]=1
    corrupt.write_bytes(corrupted)
    try: s.read_pcm(corrupt)
    except ValueError: pass
    else: raise AssertionError('non-silent tail admitted')
    return receipt,out.read_bytes()

if __name__=='__main__':
    outputs=[]
    for exe in sys.argv[2:]:
        with tempfile.TemporaryDirectory(prefix='score QA spaces ') as tmp:
            outputs.append(run(Path(exe).resolve(),Path(sys.argv[1]).resolve(),Path(tmp)))
        print(exe, 'PASS: exact cue PCM, gaps, tail, existing output, 17 refusals')
    assert len(outputs)>=2 and all(o==outputs[0] for o in outputs)
    print('Cross-build score WAV and receipts match:',outputs[0][0]['pcm_sha256'])
