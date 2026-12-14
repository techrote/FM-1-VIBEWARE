"""Author Windows actual three-renderer candidate qualification. No independent acceptance."""
import ctypes as C
from ctypes import wintypes as W
import hashlib,json,os,pathlib as P,subprocess as S,tempfile,sys
ROOT=P.Path.cwd()
BASE="2389c616426952e4def9a1215df6a2d800c5e3b2"
OUT={"scope":"actual Windows candidate renderers, baseline PCM, sharing refusal/retry; not independent qualification","rows":[]}
def run(args,cwd=ROOT):
    return S.run(list(map(str,args)),cwd=cwd,capture_output=True,text=True,timeout=120)
def git(*args):
    return S.check_output(["git",*args],text=True).strip()
def row(name,ok,**kw):
    OUT["rows"].append({"name":name,"pass":bool(ok),**kw})
    print(name,ok,flush=True)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    assert os.name=="nt"
    OUT.update(head=git("rev-parse","HEAD"),tree=git("rev-parse","HEAD^{tree}"))
    k=C.WinDLL("kernel32",use_last_error=True)
    k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE];k.CreateFileW.restype=W.HANDLE
    k.CloseHandle.argtypes=[W.HANDLE];k.CloseHandle.restype=W.BOOL
    specs=[
        ("xeno",["instruments/xenoresonator/xeno.c","instruments/xenoresonator/render.c"],lambda p:[p,"2","76","12","90","48","110","phrase"]),
        ("vox",["instruments/voxform/voxform.c","instruments/voxform/audition.c"],lambda p:["--text",p,"hello machine voice","57","100","0","128","128","180"]),
        ("gloss",["instruments/voxform/voxform.c","instruments/glossolalia/gloss.c","instruments/glossolalia/audition.c"],lambda p:["--generate",p,"12345","16","128","52","90","180","40","170"])]
    with tempfile.TemporaryDirectory(prefix="FM1 actual Windows renderers ") as t:
        t=P.Path(t); b=t/"baseline"; b.mkdir()
        # Extract only original source, no checkout mutation.
        archive=t/"base.zip"
        S.run(["git","archive","--format=zip","-o",str(archive),BASE,"instruments"],check=True)
        import zipfile
        with zipfile.ZipFile(archive) as z: z.extractall(b)
        for label,src,args in specs:
            exes=[]
            for scope,root in [("baseline",b),("candidate",ROOT)]:
                exe=t/(label+"-"+scope+".exe"); exes.append(exe)
                q=run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror",*[root/s for s in src],"-ladvapi32","-o",exe])
                row(label+" "+scope+" compile",q.returncode==0,code=q.returncode,stdout=q.stdout,stderr=q.stderr)
            if not all(e.exists() for e in exes): continue
            orig=t/(label+" baseline.wav"); dst=t/(label+" candidate.wav")
            q=run([exes[0],*args(orig)])
            row(label+" baseline render",q.returncode==0 and orig.exists(),code=q.returncode,stderr=q.stderr)
            if not orig.exists(): continue
            q=run([exes[1],*args(dst)])
            row(label+" new publication",q.returncode==0 and dst.exists() and sha(dst)==sha(orig),code=q.returncode,stderr=q.stderr,destination_exists=dst.exists(),destination_sha=sha(dst) if dst.exists() else None,expected_sha=sha(orig))
            # Existing ordinary destination; test actual replacement, not a no-op.
            dst.write_bytes(b"prior original recording")
            q=run([exes[1],*args(dst)])
            row(label+" ordinary replacement",q.returncode==0 and sha(dst)==sha(orig),code=q.returncode,stderr=q.stderr,original_preserved=dst.read_bytes()==b"prior original recording",destination_sha=sha(dst),expected_sha=sha(orig))
            dst.write_bytes(b"protected original recording")
            h=k.CreateFileW(str(dst),0x80000000,0,None,3,0,None)
            assert h!=C.c_void_p(-1).value
            try: q=run([exes[1],*args(dst)])
            finally: assert k.CloseHandle(h)
            row(label+" sharing refusal",q.returncode!=0 and dst.read_bytes()==b"protected original recording",code=q.returncode,stderr=q.stderr)
            q=run([exes[1],*args(dst)])
            row(label+" retry",q.returncode==0 and sha(dst)==sha(orig),code=q.returncode,stderr=q.stderr)
            # Alternate stream: supported original bytes and named stream must survive.
            dst.write_bytes(b"ordinary stream original"); ads=P.Path(str(dst)+":fm1-adverse"); ads.write_bytes(b"named stream")
            q=run([exes[1],*args(dst)])
            row(label+" ADS refusal",q.returncode!=0 and dst.read_bytes()==b"ordinary stream original" and ads.read_bytes()==b"named stream",code=q.returncode,stderr=q.stderr)
            ads.unlink()
            row(label+" no abandoned staging",not list(t.glob(".fm1-wav-*.tmp")),remaining=[str(p) for p in t.glob(".fm1-wav-*.tmp")])
    assert len(OUT["rows"])==27 and all(r["pass"] for r in OUT["rows"])
if __name__=="__main__":
    try: main(); OUT["execution_completed"]=True
    except BaseException as e: OUT.update(execution_completed=False,exception=repr(e)); raise
    finally: P.Path("windows-publication-349b.json").write_text(json.dumps(OUT,indent=2)+"\n",encoding="utf-8")
