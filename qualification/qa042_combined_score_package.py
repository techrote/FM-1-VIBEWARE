#!/usr/bin/env python3
"""Independent #83 extracted score/audition wrapper witness (Linux derivative).
Usage: python qa042_combined_score_package.py ORIGINAL_ACTIONS_ZIP
Never alters the original archive or claims Windows-native execution.
"""
import concurrent.futures
import hashlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile

OUTER = '65fcd9241dd19813730d7b053efccd18df7f6c128c81290d42734f55d5925196'
INNER = '64ea7b53decaba757a0f291074428813998b3c1e9f930a05a4a0f1ab32e53a46'
PINS = {
    'score_package.py': '30385cbb482339043c1e7416abf839729c47e13b',
    'source/tts_population/speech_audition.c': '82e480d6e1dcfbc6b63a76f7bc34ca1cd1929273',
    'source/tts_population/speech_score.py': '308a234328cb59bf42ac46dd031a3da744fd2164',
    'source/tts_population/speech_score_example.json': '8b87f80b8dfc14a57605b541c00e624b38989226',
    'source/tts_population/population.c': '648d23fd5ecfc6a2441a9db54129ced05bd4df55',
    'source/tts_population/population.h': '233dffb5bb70c203133a389ddfb23a9c358801df',
    'source/voxform/voxform.c': '5733f00a82d889d63d409c43763485bfacb32fd1',
    'source/voxform/voxform.h': 'f63cbd1df532a452e71e741f7ce8b20ba75a1d69',
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pcm(path):
    with wave.open(str(path), 'rb') as w:
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 24000)
        data = w.readframes(w.getnframes())
    assert len(data) > 24000 and not any(data[-24000:])
    return data


def run(archive):
    raw = archive.read_bytes()
    assert sha(raw) == OUTER
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        assert z.namelist() == ['VIBEWARE-private-speech-score-Windows.zip']
        inner = z.read(z.namelist()[0])
    assert sha(inner) == INNER
    with tempfile.TemporaryDirectory(prefix='QA042 space ') as td:
        work = Path(td)
        original = work / 'original package'
        with zipfile.ZipFile(io.BytesIO(inner)) as z:
            assert z.testzip() is None and len(set(z.namelist())) == len(z.namelist())
            z.extractall(original)
        for path, expected in PINS.items():
            b = (original / path).read_bytes().replace(b'\r\n', b'\n')
            assert hashlib.sha1(b'blob %d\0' % len(b) + b).hexdigest() == expected, path
        manifest = json.loads((original / 'manifest.json').read_text())
        assert manifest['files'] == {p.relative_to(original).as_posix(): sha(p.read_bytes())
                                     for p in original.rglob('*') if p.is_file() and p.name != 'manifest.json'}
        subprocess.run([sys.executable, str(original / 'score_package.py'), 'verify'], cwd=work, check=True)
        results = []
        for cc in ('gcc', 'clang'):
            root = work / (cc + ' native derivative')
            shutil.copytree(original, root)
            exe = root / 'speech_audition'
            src = root / 'source'
            subprocess.run([cc, '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined',
                            '-fno-sanitize-recover=all', str(src/'tts_population/speech_audition.c'),
                            str(src/'tts_population/population.c'), str(src/'voxform/voxform.c'), '-o', str(exe)], check=True)
            m = json.loads((root/'manifest.json').read_text())
            m['files'][exe.name] = sha(exe.read_bytes())
            (root/'manifest.json').write_text(json.dumps(m))
            def call(*args):
                return subprocess.run([sys.executable, str(root/'score_package.py'), *map(str,args)],
                                      cwd=work, capture_output=True, text=True, timeout=120)
            assert call('probe').returncode == 0
            controls = [57, 137, 128, 128, 35, 180, 50]
            cues = [{'mode':'phonemes','payload':'SIL PAU','controls':controls,'gap_ms':13},
                    {'mode':'herald','style':3,'gap_ms':17},
                    {'mode':'text','payload':'voices change','controls':controls,'gap_ms':0}]
            score = work/'custom score.json'; score.write_text(json.dumps(cues))
            expected = bytearray(); starts = []
            for i,cue in enumerate(cues):
                clip = work/f'{cc} direct {i}.wav'
                args = [str(cue['style'])] if cue['mode']=='herald' else [cue['payload'], *map(str,controls)]
                subprocess.run([str(exe),cue['mode'],str(clip),*args], cwd=work, check=True, stdout=subprocess.DEVNULL)
                starts.append(len(expected)//2)
                expected.extend(pcm(clip)[:-24000]); expected.extend(bytes(cue['gap_ms']*48))
            expected.extend(bytes(24000))
            out = work/f'{cc} score.wav'; p = call('score',score,out)
            assert p.returncode == 0, p.stderr
            receipt = json.loads(p.stdout)
            assert pcm(out) == expected and receipt['pcm_sha256'] == sha(expected)
            assert [c['start'] for c in receipt['cues']] == starts
            bad = work/'bad score.json'
            for i, text in enumerate(('[{"mode":"herald","style":0,"style":1,"gap_ms":0}]',
                                       json.dumps(cues+[{'mode':'phonemes','payload':'INVALIDPHONEME','controls':controls,'gap_ms':0}]),
                                       json.dumps(cues+[{'mode':'herald','style':True,'gap_ms':0}]))):
                bad.write_text(text); dest=work/f'{cc} rejected {i}.wav'
                assert call('score',bad,dest).returncode != 0 and not dest.exists()
            alias=work/f'{cc} package alias'; alias.symlink_to(root, target_is_directory=True)
            assert call('score',score,alias/'forbidden.wav').returncode != 0 and not (root/'forbidden.wav').exists()
            assert call('score',score,out).returncode != 0 and pcm(out)==expected
            audition=work/f'{cc} herald.wav'; assert call('audition','herald',audition,3).returncode==0
            dest=work/f'{cc} shared.wav'
            args=[('score',score,dest),('audition','herald',dest,3)]*3
            with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
                replies=list(pool.map(lambda a:call(*a),args))
            wins=[i for i,p in enumerate(replies) if p.returncode==0]
            assert len(wins)==1 and all(p.returncode==2 for i,p in enumerate(replies) if i!=wins[0])
            assert dest.read_bytes()==(out if wins[0]%2==0 else audition).read_bytes()
            assert call('verify').returncode==0
            results.append({'compiler':cc,'frames':len(expected)//2,'pcm_sha256':sha(expected),'winner_mode':args[wins[0]][0], 'refusals':5})
        assert results[0]['pcm_sha256']==results[1]['pcm_sha256']
        print(json.dumps(results,indent=2))


if __name__ == '__main__':
    run(Path(sys.argv[1]))
