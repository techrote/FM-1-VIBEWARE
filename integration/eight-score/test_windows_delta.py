"""Host-portable extracted successor gate; run against the exact staged package."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave
import zipfile

root, original = map(lambda x: Path(x).resolve(), sys.argv[1:3])
wrapper = root / 'score_package.py'
manifest = (root / 'manifest.json').read_bytes()
controls = '57 100 128 128 35 180 50'.split()
expected = {'example': (261707, '522f0de51e0524a6a5a8a8febfe91fd72e27fe2a43f785c6b5715726ff41fd36'),
            'alternating-rests': (260448, 'f3c86cad9db5066a38410e05a1a02b3b6fecd8cc8b1a7346e9e6cad5018a69e7')}

def check(condition, label):
    if not condition:
        raise RuntimeError(label)
    print('PASS', label, flush=True)

def run(*args):
    return subprocess.run([sys.executable, str(wrapper), *map(str,args)], cwd=work, capture_output=True, text=True, timeout=240)

def pcm(path):
    with wave.open(str(path), 'rb') as f:
        check((f.getnchannels(), f.getsampwidth(), f.getframerate()) == (1, 2, 24000), 'PCM format '+path.name)
        return f.getnframes(), f.readframes(f.getnframes())

with tempfile.TemporaryDirectory(prefix='unrelated speech cwd ') as td:
    work=Path(td)
    check(run('verify').returncode==0, 'extracted inventory')
    with zipfile.ZipFile(original) as archive:
        gallery = [n for n in archive.namelist() if n.startswith('gallery/') and not n.endswith('/')]
        check(len([n for n in gallery if n.endswith('.wav')])==21 and all((root/n).read_bytes()==archive.read(n) for n in gallery), 'all inherited gallery payloads unchanged')
    for name,(frames,digest) in expected.items():
        out=work/(name+'.wav')
        r=run('score',root/'scores'/(name+'.json'),out)
        check(r.returncode==0, 'score execution '+name+' '+r.stderr)
        receipt=json.loads(r.stdout); n,data=pcm(out)
        check(n==frames and hashlib.sha256(data).hexdigest()==digest==receipt['pcm_sha256'] and not any(data[-24000:]), 'exact cross-platform reference '+name)
        check(out.read_bytes()==(root/'scores'/(name+'.wav')).read_bytes(), 'gallery score parity '+name)
        if name=='alternating-rests':
            check(len(receipt['cues'])==32 and all(not any(data[2*c['start']:2*(c['start']+c['frames'])]) for c in receipt['cues'][1::2]), 'sixteen timed rests')
    for mode,payload,rest in [('text','the machine speaks',False),('phonemes','SIL PAU',True),('phonemes','AA1 SIL UW2',False),('herald','3',False)]:
        out=work/(mode+' '+payload+'.wav')
        args=[payload] if mode=='herald' else [payload,*controls]
        r=run('audition',mode,out,*args)
        check(r.returncode==0,'actual native audition '+mode+' '+r.stderr)
        receipt=json.loads(r.stdout); n,data=pcm(out)
        check(n==receipt['frames'] and hashlib.sha256(data).hexdigest()==receipt['pcm_sha256'] and not any(data[-24000:]) and (not any(data))==rest,'validated audition '+mode+' '+payload)
        saved=out.read_bytes()
        check(run('audition',mode,out,*args).returncode==2 and out.read_bytes()==saved,'exclusive output '+mode+' '+payload)
    bad=work/'bad.wav'
    check(run('audition','herald',bad,'5').returncode==2 and not bad.exists(),'invalid style refusal')
    check(run('audition','text',root/'forbidden.wav','hello',*controls).returncode==2 and not (root/'forbidden.wav').exists(),'immutable package output refusal')
    check(run('build',original,work/'forbidden-build').returncode==2 and not (work/'forbidden-build').exists(),'build-only dispatch refusal')
    check(run('verify').returncode==0 and (root/'manifest.json').read_bytes()==manifest,'unchanged package after extracted execution')
print('SUCCESS extracted score/audition delta')
