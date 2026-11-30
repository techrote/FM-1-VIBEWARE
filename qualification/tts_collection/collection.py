"""Private owner evaluator assembly from immutable Actions archives; Python 3 stdlib."""
import argparse, hashlib, io, json, os, re, shutil, stat, struct, subprocess, tempfile, wave, zipfile
from pathlib import Path, PurePosixPath

PINS = {
    'pair': (15285159484, 'c1ced49ead6dc5593d864a1279525fa8610199cf79673af6b118b8947fcf5642', 19),
    'population': (15310770003, '3fba3b34b60bc24b3913da416aad27f60d342a13d8c8484a0b787e42a79e5dee', 15),
    'pair-target': (15286080046, 'f77b3ccb6252af5a77776fa3f15a5b6da644b0db44bf1f88cd7f75f48957471e', 50),
    'population-target': (15310880232, '4c897e5cd39d6d8b1bb1986211f25b97d97e552aab3564a211d257f27a4e2d9e', 27),
    'pair-linux': (15285064712, '10e65003aafa12e4c2cc835b6205e615e4749188c4278560e3ad7c286db504b6', 19),
    'population-linux': (15309962918, 'c54091ee50eb97dda9cd3f65d29e999a16aa4f2aa0858c5400e7372f9ab9dcf7', 15),
    'companion-qa': (15329481701, '9c3d3a6a4ed3e1fc7be7a5a5433ef7a9395fc24af6bc4a1e1a46918c291ae531', 59),
}
PAIR='7e72c35cdb1b29268d6873d88e94de25f6f7306e'
POP='915e8272029f8b5a2cd9aa4d36b7fe8ed9a49469'
EMU='736aded65c8e2e9d652cf595fca248734483a877'
DINGHY='92f17b28f2d05f2f78fd1b160b58475d518902c8'
TOOLCHAIN='cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990'

def require(ok, message):
    if not ok: raise ValueError(message)

def digest(data): return hashlib.sha256(data).hexdigest()

def checked_archive(directory, key):
    aid, sha, count=PINS[key]
    data=(directory/f'github-actions-artifact-{aid}.zip').read_bytes()
    require(digest(data)==sha, f'{key}: outer digest mismatch')
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        require(len(z.infolist())==count and z.testzip() is None, f'{key}: ZIP integrity')
        files={}; seen=set()
        for info in z.infolist():
            name=info.filename; p=PurePosixPath(name)
            require(not p.is_absolute() and name==p.as_posix() and not info.is_dir() and all(x not in ('','.','..') and re.fullmatch(r'[A-Za-z0-9_.-]+',x) for x in p.parts), f'unsafe path {name}')
            require(name.casefold() not in seen and stat.S_IFMT(info.external_attr>>16) in (0,stat.S_IFREG), f'duplicate or special entry {name}')
            seen.add(name.casefold()); files[name]=z.read(info)
        return files

def pcm(data):
    with wave.open(io.BytesIO(data)) as w:
        n,channels,rate=w.getnframes(),w.getnchannels(),w.getframerate()
        require(w.getsampwidth()==2 and channels in (1,2) and n>1000,'unexpected PCM')
        raw=w.readframes(n); require(len(raw)==n*channels*2,'truncated PCM')
    samples=struct.unpack('<'+'h'*(n*channels),raw)
    peak=max(map(abs,samples)); require(peak>100 and peak<32767,'silent/clipped PCM')
    deltas=[abs(samples[i]-samples[i-channels]) for i in range(channels,len(samples))]
    index=max(range(len(deltas)),key=deltas.__getitem__)
    return dict(frames=n,rate=rate,channels=channels,peak=peak,max_adjacent_delta=deltas[index],max_delta_frame=(index+channels)//channels,steps_over_16000=sum(x>16000 for x in deltas),tail_500ms_zero=not any(samples[-rate*channels//2:]),sha256=digest(data))

def verify_archives(archives):
    data={key:checked_archive(archives,key) for key in PINS}
    for key,revision in [('pair',PAIR),('pair-linux',PAIR),('population',POP),('population-linux',POP)]:
        require(data[key]['source-revision.txt'].decode().strip()==revision, key+' source identity')
    metrics={}
    for key in ('pair','population'):
        wavs={n:v for n,v in data[key].items() if n.endswith('.wav')}
        require(len(wavs)==(6 if key=='pair' else 9),key+' gallery count')
        for name,raw in wavs.items():
            require(raw==data[key+'-linux'][name],name+' OS divergence')
            m=pcm(raw); require((m['rate'],m['channels'])==(24000,1),name+' native format'); metrics[key+'/'+name]=m
    for key,rev,names in [('pair-target',PAIR,('voxform','glossolalia')),('population-target',POP,('chimeravox','semantic_herald'))]:
        source=data[key]; pins=dict(x.split('=',1) for x in source['pins.txt'].decode().splitlines())
        require(all(pins.get(k)==v for k,v in {'candidate':rev,'emu':EMU,'dinghy':DINGHY,'toolchain':TOOLCHAIN}.items()),key+' target pins')
        receipts=json.loads(source['audio.json'])
        for name in names:
            wav=name+'.wav'; m=pcm(source[wav]); require(m['rate']==44100 and m['channels']==2 and m['tail_500ms_zero'],name+' target panic/format')
            require(source[wav]==source[name+'-repeat.wav'] and receipts[wav]['sha256']==m['sha256'] and receipts[wav]['frames']==m['frames'] and receipts[wav]['peak']==m['peak'],name+' target receipt')
            require(source[name+'-target.elf'].startswith(b'\x7fELF') and bool(source[name+'-emulator.xip.bin']),name+' target files')
            metrics[key+'/'+wav]=m
    qa=data['companion-qa']; require(b'da4af8cd782eac347b405179eff280a7982d3be0' in qa['receipts/cydaux-pin.txt'], 'corrected companion pin')
    for n in ('voxform','glossolalia'):
        require(qa['receipts/target-results/'+n+'.wav']==data['pair-target'][n+'.wav'],n+' independent replay mismatch')
    require(len({metrics[k]['sha256'] for k in metrics if '-target/' in k})==4,'target identity alias')
    return data,metrics

def manifest(root):
    return {p.relative_to(root).as_posix(): {'sha256':digest(p.read_bytes()),'size':p.stat().st_size} for p in sorted(root.rglob('*')) if p.is_file() and p.name!='manifest.json'}

def replay(root, os_key):
    pair=root/('pair' if os_key=='windows' else 'pair-linux'); pop=root/('population' if os_key=='windows' else 'population-linux')
    with tempfile.TemporaryDirectory(prefix='TTS replay path ') as d:
        out=Path(d)
        for p in (pair/'voxform.exe',pair/'glossolalia.exe',pop/'population.exe'):
            if os.name!='nt': p.chmod(0o700)
        def run(exe,args):
            return subprocess.run([str(exe.resolve()),*args],cwd=out,check=True,capture_output=True,text=True,timeout=90).stdout
        receipts=[run(pair/'voxform.exe',['--test']),run(pair/'glossolalia.exe',['--test'])]
        receipts.append(run(pair/'voxform.exe',['--text','voxform-intelligible.wav','hello machine voice','57','100','0','128','150','190']))
        receipts.append(run(pair/'glossolalia.exe',['--generate','glossolalia-generated.wav','12345','16','128','52','80','180','35','165']))
        receipts.append(run(pop/'population.exe',['.']))
        expected={p.name:p for folder in (pair,pop) for p in folder.glob('*.wav')}
        require(len(list(out.glob('*.wav')))==11,'replay count')
        for p in out.glob('*.wav'): require(p.read_bytes()==expected[p.name].read_bytes(),p.name+' replay divergence')
        require('POPULATION_NATIVE_PASS common=17 chimera=4 herald=5' in receipts[-1], 'population replay receipt')
        return '\n'.join(receipts)

def assemble(archives, output, run_os=None):
    require(not output.exists(),'destination exists')
    data,metrics=verify_archives(archives)
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='TTS stage ',dir=output.parent) as tmp:
        stage=Path(tmp)/'collection'; stage.mkdir()
        for key,files in data.items():
            if key=='companion-qa': files={n:v for n,v in files.items() if n.startswith('companion/speech-witness/') or n in ('receipts/qa-replay.json','receipts/cydaux-pin.txt')}
            for name,raw in files.items():
                p=stage/key/name; p.parent.mkdir(parents=True,exist_ok=True); p.write_bytes(raw)
        if run_os:
            (stage/f'{run_os}-fresh-replay.txt').write_text(replay(stage,run_os),encoding='utf-8')
        for n in ('collection.py','launch.cmd','README.md'):
            shutil.copyfile(Path(__file__).with_name(n),stage/n)
        (stage/'artifact-pins.json').write_text(json.dumps(PINS,indent=2)+'\n',encoding='utf-8')
        (stage/'audio-audit.json').write_text(json.dumps(metrics,indent=2,sort_keys=True)+'\n',encoding='utf-8')
        (stage/'manifest.json').write_text(json.dumps(manifest(stage),indent=2,sort_keys=True)+'\n',encoding='utf-8')
        stage.rename(output)
    require(json.loads((output/'manifest.json').read_text())==manifest(output),'post-extract manifest')
    print(f'ASSEMBLY PASS: {sum(x[2] for x in PINS.values())} original entries, 15 native WAVs, 4 target WAV/repeat/panic pairs')

if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('archives',type=Path); p.add_argument('output',type=Path); p.add_argument('--replay',choices=['windows','linux']); a=p.parse_args(); assemble(a.archives.resolve(),a.output.resolve(),a.replay)
