# Save as cydaux_qa_replay.py outside the clean detached companion checkout.
# python cydaux_qa_replay.py desktop CHECKOUT ARCHIVES OUTPUT  # Windows and Linux
# python cydaux_qa_replay.py speech CHECKOUT ARCHIVES OUTPUT   # clean Ubuntu
import hashlib,json,os,re,subprocess,sys,tempfile,zipfile,shutil
from pathlib import Path,PurePosixPath
H='96c9d04137d9dd6554d70d848854f2571af7369a'
T='ace690bce7319c7081d4064722cc26b3dd566b81'
D={15303674494:'8f21d8d97c7ba9e79a5308d1392a38e0e72a26a8c75b951c9fd15519c1119c45',15303837236:'e8a3f8c4d5a9993f17e0d890ea6f8a062754241be1938fcb32ae257f02015fa3',15302674694:'3e62fbbf57c7ad2063a16cf28fb46a1c94857e0e75f4f4f5d38617694fb0d1ec',15303593669:'f791cd7e11e4396ce0ae2e3db073de4baf18bbf26da72cfd87cd7dce2e2a2df9',15303088906:'dddae855a837da64255ce836300c16637cb78697563d4a0a85e09049820346c3'}
mode,root,archives,out=sys.argv[1:]
root,archives,out=map(lambda p:Path(p).resolve(),(root,archives,out))
def require(ok,msg):
    if not ok: raise RuntimeError(msg)
def git(*args): return subprocess.check_output(['git','-C',str(root),*args]).decode().strip()
def sha(b): return hashlib.sha256(b).hexdigest()
def archive(i):
    p=archives/f'{i}.zip'
    require(sha(p.read_bytes())==D[i],'outer digest')
    z=zipfile.ZipFile(p); names=z.namelist()
    require(len(names)==len(set(n.casefold() for n in names)) and z.testzip() is None,'archive integrity')
    for n in names:
        q=PurePosixPath(n)
        require(not q.is_absolute() and '..' not in q.parts and chr(92) not in n and ':' not in n and not n.endswith('/'),'unsafe archive path')
    return z
require(git('rev-parse','HEAD')==H and git('rev-parse','HEAD^{tree}')==T and not git('status','--porcelain'),'frozen clean source')
require(not out.is_relative_to(root),'output outside source')
out.mkdir(parents=True,exist_ok=False)
if mode=='desktop':
    w=os.name=='nt'
    pkg,qual=(15303593669,15303837236) if w else (15303088906,15302674694)
    ids=[pkg,qual]
    with archive(pkg) as z,archive(qual) as q,tempfile.TemporaryDirectory(prefix='QA original evaluator ') as tmp:
        m=json.loads(z.read('manifest.json'))
        require(m['source_commit']==H and m['source_tree']==T and m['source_dirty'] is False and m['platform']==('windows' if w else 'linux'),'manifest provenance')
        require(set(m['files'])==set(z.namelist())-{'manifest.json'},'manifest set')
        for n,i in m['files'].items():
            b=z.read(n); require(len(b)==i['size'] and sha(b)==i['sha256'],'manifest hash '+n)
        z.extractall(tmp)
        for n,extra in [('extracted-package.json',[])]+([('extracted-standalone.json',['--standalone'])] if w else []):
            dest=out/n
            subprocess.run([sys.executable,str(root/'simulator/qualify_extracted.py'),tmp,'--output',str(dest),*extra],cwd=root,check=True)
            a,b=json.loads(dest.read_bytes()),json.loads(q.read(n))
            for r in (a,b):
                require(r['result']=='PASS' and r['source_commit']==H and r['physical_qualification'] is False and re.fullmatch('[0-9a-f]{64}',r['archive_sha256']),'receipt gate')
            # Only runner-local re-pack timestamp digest may differ. Outer original ZIP digest was checked above.
            require({k:v for k,v in a.items() if k!='archive_sha256'}=={k:v for k,v in b.items() if k!='archive_sha256'},'fresh receipt mismatch')
            if not extra:
                t=a['transition_matrix']
                require(t['result']=='PASS' and t['physical']=='NOT RUN' and t['binary_sha256']==sha(z.read('fm1-simulator.exe' if w else 'fm1-simulator')),'binary binding')
                require(len(t['arms']['registry'])==81 and len(t['arms']['editors'])==38,'case count')
            else:
                require(a['launcher']=='standalone' and a['python_and_compilers_removed_from_path'] is True,'standalone gate')
elif mode=='speech':
    ids=[15303674494]
    f='.github/workflows/speech-target-witness.yml'
    require(sys.platform.startswith('linux') and git('rev-parse','HEAD:'+f)=='537e7227b1a035aff670fbc3e01e903a4153fea7','workflow pin')
    require(not any(Path(p).exists() for p in ['/tmp/cyd-build','/tmp/vibeware','/tmp/emu','/tmp/speech-adapter']) and not (root/'speech-witness').exists(),'fresh runner required')
    raw=subprocess.check_output(['git','-C',str(root),'show','HEAD:'+f]).decode()
    blocks=re.findall(r'^        run: \|\n((?:^          [^\n]*\n)+)',raw,re.M)
    require(len(blocks)==4,'unexpected run steps')
    for block in blocks:
        subprocess.run(['bash','-e','-o','pipefail','-c','\n'.join(s[10:] for s in block.splitlines())+'\n'],cwd=root,check=True)
    shutil.copytree('/tmp/vibeware/tts-target-results',out/'target-results')
    for n in ('cydaux-pin.txt','target-pins.txt','voxform.json','glossolalia.json'):
        shutil.copy2(root/'speech-witness'/n,out/n)
    with archive(ids[0]) as z:
        for n in ('cydaux-pin.txt','target-pins.txt','voxform.json','glossolalia.json'):
            b=(root/'speech-witness'/n).read_bytes(); (out/n).write_bytes(b)
            require(b==z.read(n),'fresh actual target receipt mismatch '+n)
else: raise RuntimeError('invalid mode')
(out/'qa-replay.json').write_text(json.dumps(dict(result='PASS',execution=mode,source=H,tree=T,original_artifacts={str(i):D[i] for i in ids},physical='NOT RUN',acceptance='QA owner disposition required',run_id=os.environ.get('GITHUB_RUN_ID')),indent=2))
