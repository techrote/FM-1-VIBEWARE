"""Add pinned host-only Resonant Keys to immutable #103 collection."""
import hashlib, json, subprocess, sys, tempfile, wave, zipfile
from pathlib import Path
BASE = 'df9aeac41d935d22e83f0a41ab7ce3a0e1624224'
BASE_ZIP = '4b798cbe6f0838d41ec220ae2e62ca42bb346aa3c4bf235d18b5e21e6c7994f1'
PIN = 'caaf0908edbc948d27b70bd8b247c636e36c7663'
REFERENCE = '6f4594b3deeca6775a8e371976bd2df90c91de17ca2388e11939bd1d9542cad6'
BLOBS = {'keys_score.c':'36827a2c3a7b1a190a1f86f80b22e7235dd88086',
         'keys_score_example.txt':'6e1792a601e21a55258ff18c72202672e717a723',
         'resonant_keys.h':'f7d2a0d382252dee1c32b66a1224a330f885a14b'}
DEPS = ('xeno.c','xeno.h','sympathetic_interval.h','prepared_performance.h',
        'sustained_contact.h','resonant_ensemble.h','ensemble_score.c')
EXE = 'keys-score.exe' if sys.platform == 'win32' else 'keys-score'
def require(ok, msg):
    if not ok: raise ValueError(msg)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def blob(data): return hashlib.sha1(b'blob %d\0'%len(data)+data).hexdigest()
def inventory(root):
    return {p.relative_to(root).as_posix():sha(p) for p in sorted(root.rglob('*'))
            if p.is_file() and p!=root/'manifest.json' and '__pycache__' not in p.parts}
def run(args,cwd,ok=True):
    p=subprocess.run([str(x) for x in args],cwd=cwd,capture_output=True,text=True,timeout=120)
    require((p.returncode==0)==ok,str(args)+'\n'+p.stdout+p.stderr)
    print(p.stdout.strip())
def check_audio(p,frames):
    with wave.open(str(p),'rb') as w:
        require((w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(1,2,24000,frames),'WAV format')
        pcm=w.readframes(frames)
    require(any(pcm[:-14400]) and not any(pcm[-14400:]),'Activity/panic tail')
def extract(z,root):
    with zipfile.ZipFile(z) as f:
        require(f.testzip() is None,'CRC failure'); f.extractall(root)
def build(base,out,source):
    require(not out.exists() and sha(base)==BASE_ZIP,'Wrong base or existing output')
    with tempfile.TemporaryDirectory(prefix='VIBEWARE keys build ') as td:
        root=Path(td)/'collection'; extract(base,root)
        m=json.loads((root/'manifest.json').read_text(encoding='utf-8')); before=inventory(root)
        require(before==m['files'],'Base inventory mismatch')
        w=root/'keys'; w.mkdir()
        for n in DEPS:
            data=(root/'ensemble'/n).read_bytes()
            require(blob(data)==m['ensemble']['blobs'][n],'Dependency blob mismatch: '+n)
            (w/n).write_bytes(data)
        for n,b in BLOBS.items():
            data=(source/n).read_bytes(); require(blob(data)==b,'Keys blob mismatch: '+n); (w/n).write_bytes(data)
        run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','xeno.c','keys_score.c','-o',EXE],w)
        run([w/EXE,w/'keys_score_example.txt',w/'pedal.wav',256],w)
        check_audio(w/'pedal.wav',355200); require(sha(w/'pedal.wav')==REFERENCE,'Reference PCM drift')
        (w/'START-HERE.txt').write_text('Resonant Keys: optional HOST score renderer; not live MIDI or firmware.\nListen to pedal.wav (14.8 seconds). Copy the example to a separate workspace before editing.\nPowerShell from collection root:\n  New-Item -ItemType Directory ../MyKeys\n  Copy-Item keys/keys_score_example.txt ../MyKeys/edited.txt\n  notepad ../MyKeys/edited.txt\n  & ./keys/keys-score.exe ../MyKeys/edited.txt ../MyKeys/fresh.wav 256\nHeader: seed material duration_ms voices (1..4). Rows: ms op a b, ordered.\n0 note-on (36..84, velocity 0..127); 1 note-off (note,0); 2 pedal (0/1,0); 3 panic (0,0).\n4 slot/material (0..3); 5 slot/interval (-12..12); 6 slot/contact (0..127 both bodies). Slot -1 broadcasts preparation.\nSame-pitch overlaps unsupported; repeated note retriggers. Hard steals, no smoothing.\nRebuild in separate copy: gcc -std=c11 -O2 xeno.c keys_score.c -o keys-score.exe\nSource '+PIN+'\n',encoding='utf-8')
        guide=root/'START-HERE.md'; guide.write_text('# Optional Resonant Keys\n\nListen to keys/pedal.wav and see keys/START-HERE.txt for editable note and sustain scores. Existing instruments and Ensemble are unchanged.\n\n'+guide.read_text(encoding='utf-8'),encoding='utf-8')
        after=inventory(root); require(set(before)<=set(after) and {n for n in before if before[n]!=after[n]}=={'START-HERE.md'},'Unexpected base change')
        require(set(after)-set(before)=={'keys/'+p.name for p in w.iterdir()},'Unexpected addition')
        m.update(keys={'source':PIN,'base':BASE,'base_zip_sha256':BASE_ZIP,'blobs':BLOBS,'scope':'host-only score','platform':sys.platform},files=after)
        (root/'manifest.json').write_text(json.dumps(m,sort_keys=True,indent=2)+'\n',encoding='utf-8')
        with zipfile.ZipFile(out,'x',compression=zipfile.ZIP_DEFLATED) as z:
            for p in sorted(root.rglob('*')):
                if p.is_file(): z.write(p,p.relative_to(root).as_posix())
        print('ASSEMBLY_PASS',len(before)-1,'preserved entries',len(after),'total',sha(out))
def probe(archive):
    with tempfile.TemporaryDirectory(prefix='VIBEWARE keys owner path ') as td:
        root=Path(td)/'collection'; extract(archive,root); w=root/'keys'; projects=Path(td)/'My Keys'; projects.mkdir()
        run([sys.executable,root/'launch.py','verify'],projects)
        for n,b in BLOBS.items(): require(blob((w/n).read_bytes())==b,'Extracted source drift')
        if sys.platform != "win32": (w/EXE).chmod(0o755)
        for chunk in (1,37,256):
            out=projects/f'replay {chunk}.wav'; run([w/EXE,w/'keys_score_example.txt',out,chunk],projects)
            require(sha(out)==REFERENCE,'Partition drift')
        # Matched pedal vs dry note lifecycle, deliberately below voice capacity.
        for pedal in (0,1):
            score=projects/f'pedal {pedal}.txt'; score.write_text(f'42 2 1000 2\n0 6 -1 86\n0 2 {pedal} 0\n0 0 60 100\n100 1 60 0\n900 3 0 0\n',encoding='utf-8')
            out=projects/f'pedal {pedal}.wav'; run([w/EXE,score,out,256],projects); check_audio(out,31200)
            if pedal==0: dry=out.read_bytes()
            else: require(out.read_bytes()!=dry,'Pedal no effect')
        before=sha(out); run([w/EXE,score,out,256],projects,False); require(sha(out)==before,'Overwrite mutation')
        bad=projects/'bad.txt'; bad.write_text('42 2 1000 2\n0 0 90 100\n',encoding='utf-8')
        run([w/EXE,bad,projects/'bad.wav',256],projects,False); require(not (projects/'bad.wav').exists(),'Malformed score output')
        run([sys.executable,root/'launch.py','verify'],projects)
        print('KEYS_EXTRACTED_PASS exact reference, 3 partitions, pedal contrast, malformed/overwrite refusal')
if __name__=='__main__':
    if len(sys.argv)==5 and sys.argv[1]=='build': build(*(Path(x).resolve() for x in sys.argv[2:]))
    elif len(sys.argv)==3 and sys.argv[1]=='probe': probe(Path(sys.argv[2]).resolve())
    else: raise SystemExit('build BASE.zip OUTPUT.zip SOURCE_DIR | probe OUTPUT.zip')
