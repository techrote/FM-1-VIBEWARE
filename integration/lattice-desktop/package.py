"""Pinned optional host-only Sympathetic Lattice workshop, no target changes."""
import hashlib, json, subprocess, sys, tempfile, wave, zipfile
from pathlib import Path
BASE = '42a12cc319f80826a0158acb6323fdb86a437c37'
BASE_ZIP = '7852e892b6f696d4a26d5920194245a4852d73a3f29e802afc9e7cd86865eda8'
PIN = '818a9e03b3ebb8b515b1d21933cd699df33cadc4'
NEW = {'bridge_score.c':'32f05fcf428e8a4017fe28951036cf40003d32df','bridge_score_example.txt':'b3912cf4c7b06c36bd8333f1058a97d79ed64a75','resonant_bridge.h':'2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb'}
DEPS = {'xeno.c':'53083864e01d585205e0d1fb11e16e8d2c6f6b58','xeno.h':'50288565077f9f1ae2a3e4966b7e55338957008c','sympathetic_interval.h':'d3e5523f95c8bf1942d6512fd387afabdf627f17','prepared_performance.h':'5b0061bf22da42d7d9d6c8a1921e6ba2573c6180','sustained_contact.h':'f257c5c2c5786871491a6ecfe796bd48ef7b52f4','resonant_ensemble.h':'e4d10da14d85d4042c5f352128b9c376401d3ba0','ensemble_score.c':'a1f2fda36690b65ef5635bc21deb382cd3872a87','resonant_keys.h':'f7d2a0d382252dee1c32b66a1224a330f885a14b'}
MODES = {'hard':(0,0,'a29516bad69defdafc576b577fbb0da4cfc3a0c26e0a2d67a887cc6181bde3de'),'smooth':(1,0,'6e5ed6f6ab216480b0a8c0810524dba006daf93a457a9d42daa2c37560aa8fdc'),'lattice':(1,127,'835f55527cfdc66cd11f212f2887e5f61450b0cbe7283a04a0596cd9d6be0168')}
EXE = 'bridge-score.exe' if sys.platform == 'win32' else 'bridge-score'
def require(ok, msg):
    if not ok: raise ValueError(msg)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def blob(data): return hashlib.sha1(b'blob %d\0'%len(data)+data).hexdigest()
def inventory(root):
    return {p.relative_to(root).as_posix():sha(p) for p in sorted(root.rglob('*')) if p.is_file() and p!=root/'manifest.json' and '__pycache__' not in p.parts}
def run(args,cwd,ok=True):
    p=subprocess.run([str(x) for x in args],cwd=cwd,capture_output=True,text=True,timeout=120)
    require((p.returncode==0)==ok,str(args)+'\n'+p.stdout+p.stderr)
    print(p.stdout.strip())
def audio(p,frames):
    with wave.open(str(p),'rb') as w:
        require((w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(1,2,24000,frames),'WAV format')
        pcm=w.readframes(frames)
    require(any(pcm[:-14400]) and not any(pcm[-14400:]),'Activity/panic tail')
def extract(z,root):
    with zipfile.ZipFile(z) as f:
        require(f.testzip() is None,'CRC failure'); f.extractall(root)
def build(base,out,source):
    require(not out.exists() and sha(base)==BASE_ZIP,'Wrong base or existing output')
    with tempfile.TemporaryDirectory(prefix='VIBEWARE lattice build ') as td:
        root=Path(td)/'collection'; extract(base,root)
        m=json.loads((root/'manifest.json').read_text(encoding='utf-8')); before=inventory(root)
        require(before==m['files'],'Base inventory mismatch')
        w=root/'lattice'; w.mkdir()
        for directory,blobs in ((root/'keys',DEPS),(source,NEW)):
            for n,b in blobs.items():
                data=(directory/n).read_bytes(); require(blob(data)==b,'Source blob mismatch: '+n); (w/n).write_bytes(data)
        flags=['-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic']
        if sys.platform!='win32': flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
        run(['gcc',*flags,'xeno.c','bridge_score.c','-o',EXE],w)
        for n,(smooth,coupling,expected) in MODES.items():
            p=w/(n+'.wav'); run([w/EXE,w/'bridge_score_example.txt',p,256,smooth,coupling],w)
            audio(p,448800); require(sha(p)==expected,'Reference drift '+n)
        (w/'listen.html').write_text('<!doctype html><meta charset="utf-8"><title>Sympathetic Lattice</title><h1>Sympathetic Lattice</h1><p>Matched unnormalized performances.</p>'+''.join(f'<h2>{n}</h2><audio controls src="{n}.wav"></audio>' for n in MODES),encoding='utf-8')
        (w/'START-HERE.txt').write_text('Optional host-only workshop. Open listen.html for matched 18.7s recordings. Copy the example into a separate workspace before editing.\nPowerShell from collection root: & ./lattice/bridge-score.exe ../MyLattice/edited.txt ../MyLattice/new.wav 256 1 127\nArguments: score, new WAV, block size 1..256, smoothing 0/1, coupling 0..127. Score syntax matches Keys (see ../keys/START-HERE.txt). Smoothing is a 2 ms held-sample fade, not a retained old voice.\nRebuild in separate copy: gcc -std=c11 -O2 xeno.c bridge_score.c -o bridge-score.exe\nSource '+PIN+'\nNo live MIDI, browser studio, target or physical qualification. Private evaluation only.\n',encoding='utf-8')
        guide=root/'START-HERE.md'; guide.write_text('# Optional Sympathetic Lattice\n\nOpen lattice/listen.html and see lattice/START-HERE.txt for editable coupled-resonator performances. Existing instruments and workshops unchanged.\n\n'+guide.read_text(encoding='utf-8'),encoding='utf-8')
        after=inventory(root); require(set(before)<=set(after) and {n for n in before if before[n]!=after[n]}=={'START-HERE.md'},'Unexpected base change')
        require(set(after)-set(before)=={'lattice/'+p.name for p in w.iterdir()},'Unexpected addition')
        m.update(lattice={'source':PIN,'base':BASE,'base_zip_sha256':BASE_ZIP,'blobs':NEW|DEPS,'scope':'host-only score','platform':sys.platform},files=after)
        (root/'manifest.json').write_text(json.dumps(m,sort_keys=True,indent=2)+'\n',encoding='utf-8')
        with zipfile.ZipFile(out,'x',compression=zipfile.ZIP_DEFLATED) as z:
            for p in sorted(root.rglob('*')):
                if p.is_file(): z.write(p,p.relative_to(root).as_posix())
        print('ASSEMBLY_PASS',len(before)-1,'preserved',len(after),'total',sha(out))
def probe(archive):
    with tempfile.TemporaryDirectory(prefix='VIBEWARE lattice owner path ') as td:
        root=Path(td)/'collection'; extract(archive,root); w=root/'lattice'; projects=Path(td)/'My Lattice'; projects.mkdir()
        run([sys.executable,root/'launch.py','verify'],projects)
        for n,b in (NEW|DEPS).items(): require(blob((w/n).read_bytes())==b,'Extracted source drift')
        if sys.platform!='win32': (w/EXE).chmod(0o755)
        for n,(smooth,coupling,expected) in MODES.items():
            out=projects/(n+'.wav'); run([w/EXE,w/'bridge_score_example.txt',out,37,smooth,coupling],projects)
            require(sha(out)==expected and sha(w/(n+'.wav'))==expected,'Partition/reference drift')
        score=projects/'edited.txt'; score.write_text('42 2 1000 2\n0 6 -1 86\n0 0 60 100\n0 0 67 100\n500 1 60 0\n900 3 0 0\n',encoding='utf-8')
        for coupling in (0,127):
            out=projects/f'edited {coupling}.wav'; run([w/EXE,score,out,19,1,coupling],projects); audio(out,31200)
            if coupling==0: dry=sha(out)
            else: require(sha(out)!=dry,'Coupling no effect')
        before=sha(out); run([w/EXE,score,out,19,1,127],projects,False); require(sha(out)==before,'Overwrite mutation')
        bad=projects/'bad.txt'; bad.write_text('42 2 1000 2\n0 0 90 100\n',encoding='utf-8')
        run([w/EXE,bad,projects/'bad.wav',256,1,127],projects,False); require(not (projects/'bad.wav').exists(),'Malformed score output')
        run([w/EXE,score,projects/'bad.wav',256,1,128],projects,False); require(not (projects/'bad.wav').exists(),'Invalid coupling output')
        run([sys.executable,root/'launch.py','verify'],projects)
        print('LATTICE_EXTRACTED_PASS three exact modes, partition replay, edited coupling contrast, refusal')
if __name__=='__main__':
    if len(sys.argv)==5 and sys.argv[1]=='build': build(*(Path(x).resolve() for x in sys.argv[2:]))
    elif len(sys.argv)==3 and sys.argv[1]=='probe': probe(Path(sys.argv[2]).resolve())
    else: raise SystemExit('build BASE.zip OUTPUT.zip SOURCE_DIR | probe OUTPUT.zip')
