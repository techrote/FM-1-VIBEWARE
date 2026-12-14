"""Actual Windows post-rename recovery fault witness; no production source changes."""
import ctypes as C
from ctypes import wintypes as W
import hashlib, json, os, pathlib as P, struct, subprocess as S, tempfile, zipfile

HEAD="4a153ddd3caf8818e293255cbd1356e5a7bfd0ff"
BLOB="6b010bdac5a6313571bd9ee2c733ce64c232000a"
ROOT=P.Path.cwd()
E=ROOT/"windows-recovery-350"
OUT={"scope":"author Windows real renderers with explicit post-rename fault injection, not independent or unmodified runtime recovery","rows":[]}
def digest(b): return hashlib.sha256(b).hexdigest()
def git(*a): return S.check_output(["git",*a],text=True).strip()
def call(a):
    return S.run(list(map(str,a)),capture_output=True,text=True,timeout=120)
def row(name,ok,**details):
    OUT["rows"].append(dict(name=name,passed=bool(ok),**details))
    print(name,ok,flush=True)
def main():
    assert os.name=="nt"
    OUT.update(head=git("rev-parse","HEAD"),tree=git("rev-parse","HEAD^{tree}"),product=HEAD,adapter=BLOB)
    assert git("rev-parse",HEAD+":instruments/voxform/audition_wav.h")==BLOB
    assert git("rev-parse","HEAD:instruments/voxform/audition_wav.h")==BLOB
    k=C.WinDLL("kernel32",use_last_error=True)
    a=C.WinDLL("advapi32",use_last_error=True)
    a.GetFileSecurityW.argtypes=[W.LPCWSTR,W.DWORD,W.LPVOID,W.DWORD,C.POINTER(W.DWORD)]
    a.GetFileSecurityW.restype=W.BOOL
    k.GetFileAttributesW.argtypes=[W.LPCWSTR]; k.GetFileAttributesW.restype=W.DWORD
    def sd(p):
        n=W.DWORD()
        a.GetFileSecurityW(str(p),7,None,0,C.byref(n)); assert n.value
        b=C.create_string_buffer(n.value)
        assert a.GetFileSecurityW(str(p),7,b,n.value,C.byref(n))
        return b.raw[:n.value]
    specs=[
        ("xeno",["instruments/xenoresonator/xeno.c","instruments/xenoresonator/render.c"],lambda p:[p,"2","76","12","90","48","110","phrase"]),
        ("vox",["instruments/voxform/voxform.c","instruments/voxform/audition.c"],lambda p:["--text",p,"hello machine voice","57","100","0","128","128","180"]),
        ("gloss",["instruments/voxform/voxform.c","instruments/glossolalia/gloss.c","instruments/glossolalia/audition.c"],lambda p:["--generate",p,"12345","16","128","52","90","180","40","170"])]
    with tempfile.TemporaryDirectory(prefix="FM1 recovery fault ") as temp:
        t=P.Path(temp); src=t/"src"; src.mkdir()
        archive=t/"source.zip"
        S.run(["git","archive","--format=zip","-o",str(archive),HEAD,"instruments"],check=True)
        with zipfile.ZipFile(archive) as z: z.extractall(src)
        adapter=src/"instruments/voxform/audition_wav.h"
        archived=adapter.read_bytes()
        raw=S.check_output(["git","cat-file","blob",BLOB])
        OUT["archive_adapter_sha256"]=digest(archived)
        OUT["exact_adapter_sha256"]=digest(raw)
        # git archive can apply checkout line-ending conversion on Windows.
        # Compile the exact raw pinned Git blob rather than normalizing it.
        adapter.write_bytes(raw)
        assert hashlib.sha1(b"blob "+str(len(raw)).encode()+b"\0"+raw).hexdigest()==BLOB
        needle=b"if(!fm1_win_meta_path(s->stage,s->dst,&after)||"
        assert raw.count(needle)==1
        replacement=b'fprintf(stderr,"FM1 injected post-rename check failure\\n");\n    if(1||!fm1_win_meta_path(s->stage,s->dst,&after)||'
        injected=raw.replace(needle,replacement)
        OUT["injected_adapter_sha256"]=digest(injected)
        OUT["injection"]="forced false post-rename metadata verdict only, after real successful handle rename"
        for label,files,args in specs:
            exe=t/(label+"-clean.exe"); fault=t/(label+"-fault.exe")
            for binary,content,kind in [(exe,raw,"clean"),(fault,injected,"fault")]:
                adapter.write_bytes(content)
                q=call(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror",*[src/f for f in files],"-ladvapi32","-o",binary])
                row(label+" "+kind+" compile",q.returncode==0,code=q.returncode,stderr=q.stderr)
            adapter.write_bytes(raw)
            if not (exe.exists() and fault.exists()): continue
            p=t/(label+".wav")
            q=call([exe,*args(p)])
            if q.returncode or not p.exists():
                row(label+" clean fixture render",False,code=q.returncode,stderr=q.stderr); continue
            expected=p.read_bytes()
            assert expected[:4]==b"RIFF" and len(expected)>64
            # Distinct original WAV bytes, never owner audio. Preserve prepublication identity externally.
            original=expected[:-1]+bytes([expected[-1]^1]); p.write_bytes(original)
            descriptor=sd(p); before=p.stat().st_ctime_ns
            creation=before//100+116444736000000000
            attrs=k.GetFileAttributesW(str(p))
            (E/(label+"-original.wav")).write_bytes(original)
            (E/(label+"-original.sd")).write_bytes(descriptor)
            pre={"length":len(original),"sha256":digest(original),"descriptor_sha256":digest(descriptor),"creation_filetime":creation,"attributes":attrs}
            (E/(label+"-pre.json")).write_text(json.dumps(pre,indent=2)+"\n")
            q=call([fault,*args(p)])
            (E/(label+"-stderr.txt")).write_text(q.stderr,encoding="utf-8")
            backups=list(t.glob(".fm1-wav-recovery-*.tmp"))
            stage=list(t.glob(".fm1-wav-stage-*.tmp"))
            post=p.read_bytes() if p.exists() else b""
            (E/(label+"-destination.wav")).write_bytes(post)
            row(label+" actual post-rename error reported",q.returncode!=0 and "FM1 injected post-rename check failure" in q.stderr and "original recovery retained" in q.stderr and post==expected and not stage,code=q.returncode,stderr=q.stderr,after_sha256=digest(post),expected_sha256=digest(expected),stage_count=len(stage),recovery_count=len(backups))
            if len(backups)!=1:
                row(label+" recovery container unique",False,count=len(backups)); continue
            b=backups[0]; data=b.read_bytes()
            (E/(label+"-actual.fm1rec")).write_bytes(data)
            b.unlink() # disposable fixture only; published artifact remains.
            if len(data)<24 or data[:8]!=b"FM1REC1\n":
                row(label+" original recovery",False,invalid_header=True); continue
            n,ft,at=struct.unpack_from("<IQI",data,8)
            d,payload=data[24:24+n],data[24+n:]
            good=(0<n<=len(data)-24 and len(payload)==pre["length"] and digest(payload)==pre["sha256"] and payload==original and d==descriptor and ft==creation and at==attrs)
            row(label+" actual original recovery",good,original=pre,recovered_length=len(payload),recovered_sha256=digest(payload),descriptor_sha256=digest(d),creation_filetime=ft,attributes=at,container_sha256=digest(data))
    assert len(OUT["rows"])==12 and all(r["passed"] for r in OUT["rows"])
if __name__=="__main__":
    E.mkdir(exist_ok=False)
    try:
        main(); OUT["execution_completed"]=True
    except BaseException as e:
        OUT.update(execution_completed=False,exception=repr(e)); raise
    finally:
        (E/"receipt.json").write_text(json.dumps(OUT,indent=2)+"\n",encoding="utf-8")
