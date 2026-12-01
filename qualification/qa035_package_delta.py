#!/usr/bin/env python3
"""QA-035: verify frozen #61 vs #71 exact archive delta and launcher gate.
Run: python qa035_package_delta.py OLD_OUTER NEW_OUTER RECEIPTS_OUTER
No Windows executable is invoked; valid commands tested are list/verify only.
"""
import hashlib, io, json, pathlib, struct, subprocess, sys, tempfile, zipfile

SHA = ('9b74c3f1b407bf584a81a32a7ca51b1d8aa76c8849bb942526a4b852ae2cfd5a',
       '02f87af59ac54ff0b15a4db8ab42905147e719405a23083687b1915874d013ed',
       '333e08fce42420505df07668f7f9ac8db8ca315b0cc2c89d555f8ee4cd814d37')
SOURCE='c886d776a18b16aa794ceb61c4a30afd40a0450a'
TOOLING='aecf208e64e03a0a5be4406495e2b2ae149a81c4'
TREE='743f4423f658db163a717e1af75903b75355d9a3'

def sha(b): return hashlib.sha256(b).hexdigest()
def git_blob(b):
    b=b.replace(b'\r\n', b'\n')
    return hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest()
def check_zip(z):
    names=z.namelist()
    assert len(names)==len(set(names)) and z.testzip() is None
    for n in names:
        p=pathlib.PurePosixPath(n)
        assert not p.is_absolute() and '..' not in p.parts and '\\' not in n and ':' not in n
    assert len({n.casefold() for n in names})==len(names)
def inner(outer):
    assert len(outer.namelist())==1
    return zipfile.ZipFile(io.BytesIO(outer.read(outer.namelist()[0])))
def manifest(z):
    m=json.loads(z.read('manifest.json'))
    assert m['source']==SOURCE and m['tree']==TREE
    files={i.filename:sha(z.read(i)) for i in z.infolist() if not i.is_dir() and i.filename!='manifest.json'}
    assert files==m['files']
    return files

def pe_normalize(raw):
    # Only COFF timestamp, optional header CheckSum and IMAGE_EXPORT_DIRECTORY timestamp.
    # Everything else, including debug, import and executable data, must compare byte-for-byte.
    b=bytearray(raw)
    assert b[:2]==b'MZ'
    pe=struct.unpack_from('<I',b,60)[0]; assert b[pe:pe+4]==b'PE\0\0'
    nsec=struct.unpack_from('<H',b,pe+6)[0]; opt=pe+24
    sz=struct.unpack_from('<H',b,pe+20)[0]; assert struct.unpack_from('<H',b,opt)[0]==0x20b
    assert sz>=120
    export,size=struct.unpack_from('<II',b,opt+112)
    ranges=[(pe+8,4),(opt+64,4)]
    if export:
        assert size>=40
        matches=[]
        for i in range(nsec):
            s=opt+sz+40*i
            va=struct.unpack_from('<I',b,s+12)[0]; length,ptr=struct.unpack_from('<II',b,s+16)
            if va<=export and export-va+40<=length:
                matches.append(ptr+export-va+4)
        assert len(matches)==1
        ranges.append((matches[0],4))
    for start,length in ranges:
        assert start+length<=len(b)
        b[start:start+length]=b'\0'*length
    return bytes(b)

def main(paths):
    raw=[pathlib.Path(p).read_bytes() for p in paths]
    assert tuple(map(sha,raw))==SHA
    a0,b0,r=[zipfile.ZipFile(io.BytesIO(x)) for x in raw]
    for z in (a0,b0,r): check_zip(z)
    a,b=inner(a0),inner(b0)
    for z in (a,b): check_zip(z)
    ma,mb=manifest(a),manifest(b)
    assert set(ma)==set(mb)
    assert r.read('manifest.json')==b.read('manifest.json')
    assert r.read('package-sha256.txt').decode().split()[0]==sha(b0.read(b0.namelist()[0]))
    assert r.read('source-revision.txt').decode().strip()==SOURCE
    assert r.read('tooling-revision.txt').decode().strip()==TOOLING
    assert git_blob(a.read('launch.py'))=='39e5e0ad704674c0174a14b3170ed54671563e4b'
    assert git_blob(b.read('launch.py'))=='8c2f2775ad770b724cfe93ebf63652fe61553dd4'
    changed={k for k in ma if ma[k]!=mb[k]}
    pe={k for k in ma if k.endswith(('.exe','.dll'))}
    assert len(pe)==7 and changed==pe|{'launch.py','START-HERE.md','tooling-revision.txt'}
    gallery=[k for k in ma if k.startswith('speech/gallery/') and k.endswith('.wav')]
    assert len(gallery)==11 and all(ma[k]==mb[k] for k in gallery)
    for k in sorted(pe):
        assert pe_normalize(a.read(k))==pe_normalize(b.read(k)), k
        print('PE_METADATA_ONLY', k)
    print('MANIFEST',len(ma),len(mb),'UNCHANGED',len(ma)-len(changed),'GALLERY',len(gallery))
    with tempfile.TemporaryDirectory(prefix='QA035 unrelated cwd ') as td:
        td=pathlib.Path(td); root=td/'extracted owner path with spaces'; root.mkdir()
        b.extractall(root)
        def call(cmd):
            return subprocess.run([sys.executable,str(root/'launch.py'),cmd],cwd=td,capture_output=True,text=True,timeout=30)
        def inv(): return {p.relative_to(root).as_posix():sha(p.read_bytes()) for p in root.rglob('*') if p.is_file()}
        initial=inv()
        for cmd in ('list','verify'):
            p=call(cmd); assert p.returncode==0 and 'PACKAGE_INTEGRITY_PASS' in p.stdout,(cmd,p.stderr)
        p=call('render'); assert p.returncode==2 and 'invalid choice' in p.stderr
        assert inv()==initial
        commands=('list','verify','probe','xenoresonator','ecophon','chronomorph','grimoire','voxform','glossolalia','chimeravox','semantic-herald')
        # Corrupt a harmless gallery byte; all dispatch branches must fail before native calls.
        g=root/gallery[0]; original=g.read_bytes(); g.write_bytes(original[:-1]+bytes([original[-1]^1]))
        mutated=inv()
        for cmd in commands:
            p=call(cmd); assert p.returncode!=0 and 'Package source or file manifest mismatch' in p.stderr,(cmd,p.stdout,p.stderr)
        assert inv()==mutated; g.write_bytes(original)
        m=root/'manifest.json'; original=m.read_bytes(); m.unlink()
        for cmd in commands:
            p=call(cmd); assert p.returncode!=0 and 'FileNotFoundError' in p.stderr,(cmd,p.stdout,p.stderr)
        p=call('render'); assert p.returncode==2 and 'invalid choice' in p.stderr
        m.write_bytes(original)
        p=call('verify'); assert p.returncode==0 and inv()==initial
        print('DISPATCH PASS 2 valid, 2 render refusal, 11 corrupt-gallery refusal, 11 missing-manifest refusal, 1 restored verify; no mutation')
    print('QA035 PASS: metadata and Python dispatch only; Windows PE not independently executed')
if __name__=='__main__': main(sys.argv[1:])
