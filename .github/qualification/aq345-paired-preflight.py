#!/usr/bin/env python3
"""AQ345 clean-host equivalent of PLATFORM342 raw paired-source preflight.
Used only as a subprocess-scoped post-checkout hook; no product code changes.
"""
import hashlib, json, os, pathlib, stat, subprocess, sys

PIN = 'da4af8cd782eac347b405179eff280a7982d3be0'
TREE = '8f07eaed6cfb5a3903e100e042e3ca906a936654'
ORIGIN = 'https://github.com/techrote/FM-1-CYDaux.git'
ROOTS = ('include', 'src')

def git(root, *args):
    return subprocess.check_output(['git','-C',str(root),*args])

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def verify(root, pin, tree, leaves):
    root = pathlib.Path(root).resolve()
    require(git(root, 'rev-parse','--verify','HEAD').decode().strip() == pin, 'wrong companion HEAD')
    require(git(root, 'rev-parse','HEAD^{tree}').decode().strip() == tree, 'wrong companion tree')
    require(not git(root, 'status','--porcelain=v1','--untracked-files=all','--ignored=matching','--',*ROOTS), 'dirty companion source scope')
    for row in git(root,'ls-files','-v','-z','--',*ROOTS).split(b'\0'):
        require(not row or row[:2] == b'H ', 'nonordinary companion index entry')
    records = []
    for row in git(root,'ls-tree','-r','-z',tree,'--',*ROOTS).split(b'\0'):
        if not row:
            continue
        metadata, name = row.split(b'\t',1)
        mode, kind, oid = metadata.split()
        require(kind == b'blob' and mode in (b'100644',b'100755'), 'nonregular tracked companion input')
        path = root
        parts = pathlib.PurePosixPath(os.fsdecode(name)).parts
        require(parts and parts[0] in ROOTS and all(p not in ('.','..','/') for p in parts),'invalid scoped path')
        for component in parts[:-1]:
            path = path / component
            require(stat.S_ISDIR(path.lstat().st_mode), 'non-directory or symlink ancestor')
        path = path / parts[-1]
        st = path.lstat()
        require(stat.S_ISREG(st.st_mode) and bool(st.st_mode & stat.S_IXUSR) == (mode == b'100755'), 'wrong input type/mode')
        data = path.read_bytes()
        digest = hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()
        require(digest.encode() == oid, 'raw companion input blob mismatch: '+os.fsdecode(name))
        records.append({'path':os.fsdecode(name),'mode':mode.decode(),'blob':digest})
    require(len(records)==leaves, 'unexpected companion source inventory')
    return {'status':'PASS','commit':pin,'tree':tree,'records':records}

def main():
    root=pathlib.Path.cwd()
    # Ignore the other original runner checkouts, not failed companion checks.
    origin=git(root,'remote','get-url','origin').decode().strip()
    if origin != ORIGIN:
        return
    receipt=pathlib.Path(os.environ['AQ345_PAIRED_RECEIPT'])
    require(not receipt.exists(),'duplicate companion checkout; preserve prior receipt')
    result=verify(root,PIN,TREE,18)
    with receipt.open('x',encoding='utf-8') as f:
        json.dump(result,f,indent=2); f.write('\n')
    print('AQ345: exact paired raw source verified before compile')

if __name__=='__main__':
    try: main()
    except Exception as e:
        print('FAIL: AQ345 paired preflight: '+str(e),file=sys.stderr)
        sys.exit(1)
