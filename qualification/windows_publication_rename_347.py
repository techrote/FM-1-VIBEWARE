"""Disposable author witness: exact DACL preflight, hard-link backup, rename.
No production adoption, privacy, concurrent-namespace or general metadata claim.
"""
import ctypes as C
from ctypes import wintypes as W
import json, os, pathlib, subprocess, tempfile
from windows_publication_witness_345 import BASE, ADAPTER, git, describe, equal, read, hx

ROOT=pathlib.Path.cwd()
RECEIPT=ROOT/"windows-publication-347.json"
TEST="qualification/windows_publication_rename_347.py"
OLD="qualification/windows_publication_witness_345.py"
WF=".github/workflows/windows-publication-witness-345.yml"
OUT={"scope":"completed synthetic stage only; no privacy or full metadata acceptance","rows":[]}

def main():
    import hashlib
    assert os.name=="nt"
    assert git("rev-parse",BASE+"^{tree}")=="165bc2a36fdcdf156ea69a116afdbed5d6b7f0c3"
    subprocess.run(["git","merge-base","--is-ancestor",BASE,"HEAD"],check=True)
    assert set(git("diff","--name-only",BASE,"HEAD").splitlines())=={TEST,OLD,WF}
    raw=(ROOT/"instruments/voxform/audition_wav.h").read_bytes().replace(b"\r\n",b"\n")
    assert hashlib.sha1(("blob %d\0"%len(raw)).encode()+raw).hexdigest()==ADAPTER
    OUT.update(head=git("rev-parse","HEAD"),tree=git("rev-parse","HEAD^{tree}"),base=BASE,adapter=ADAPTER)
    k=C.WinDLL("kernel32",use_last_error=True)
    a=C.WinDLL("advapi32",use_last_error=True)
    k.MoveFileExW.argtypes=[W.LPCWSTR,W.LPCWSTR,W.DWORD]
    k.MoveFileExW.restype=W.BOOL
    k.CreateFileW.argtypes=[W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
    k.CreateFileW.restype=W.HANDLE
    k.CloseHandle.argtypes=[W.HANDLE]
    k.CloseHandle.restype=W.BOOL
    a.GetFileSecurityW.argtypes=[W.LPCWSTR,W.DWORD,W.LPVOID,W.DWORD,C.POINTER(W.DWORD)]
    a.GetFileSecurityW.restype=W.BOOL
    a.SetFileSecurityW.argtypes=[W.LPCWSTR,W.DWORD,W.LPVOID]
    a.SetFileSecurityW.restype=W.BOOL
    def acl(p):
        if not p.exists(): return None
        n=W.DWORD()
        a.GetFileSecurityW(str(p),4,None,0,C.byref(n))
        if not n.value: raise C.WinError(C.get_last_error())
        b=C.create_string_buffer(n.value)
        if not a.GetFileSecurityW(str(p),4,b,n,C.byref(n)): raise C.WinError(C.get_last_error())
        return describe(bytes(b.raw[:n.value]))
    def inherited(d):
        return any(x["flags"]&16 for x in d.get("structure",{}).get("aces",[]))
    def icacls(*args):
        subprocess.run(["icacls",*map(str,args)],check=True,capture_output=True)
    old=b"original synthetic recording"
    new=b"completed synthetic recording"
    with tempfile.TemporaryDirectory(prefix="FM1 rename prerequisite ") as td:
        for mode in ("ordinary","genuinely-inherited","protected","mismatch-refusal","share-denied"):
            p=pathlib.Path(td)/mode
            p.mkdir()
            if mode in ("genuinely-inherited","mismatch-refusal","share-denied"):
                icacls(p,"/grant","*S-1-5-32-545:(OI)(CI)(RX)")
            dst=p/"destination.wav"
            stage=p/"completed-stage.wav"
            backup=p/"original-backup.wav"
            dst.write_bytes(old)
            if mode=="protected": icacls(dst,"/inheritance:d")
            before=acl(dst)
            row={"mode":mode,"before":before,"genuine_inheritance":inherited(before)}
            OUT["rows"].append(row)
            if mode in ("genuinely-inherited","mismatch-refusal","share-denied") and not inherited(before):
                row["outcome"]="FIXTURE_INHERITANCE_NOT_ESTABLISHED"
                row["safe"]=read(dst)==old
                continue
            # The payload is synthetic. This deliberately does NOT claim stage privacy.
            with stage.open("xb") as f:
                f.write(new); f.flush(); os.fsync(f.fileno())
            if mode=="mismatch-refusal": icacls(stage,"/inheritance:d")
            row["initial_stage"]=acl(stage)
            if not equal(before,row["initial_stage"]) and mode!="mismatch-refusal" and "structure" in before:
                flag=0x80000000 if before["structure"]["control"]&0x1000 else 0x20000000
                b=C.create_string_buffer(bytes.fromhex(before["raw"]))
                C.set_last_error(0)
                row["set_dacl_success"]=bool(a.SetFileSecurityW(str(stage),flag|4,b))
                row["set_dacl_error"]=C.get_last_error()
            prepared=acl(stage)
            row["prepared_stage"]=prepared
            row["preflight_equal"]=equal(before,prepared)
            if not row["preflight_equal"] or mode=="mismatch-refusal":
                row.update(outcome="SAFE_PREFLIGHT_REFUSAL",safe=read(dst)==old and equal(before,acl(dst)) and not backup.exists(),destination=hx(read(dst)),after=acl(dst))
                continue
            h=None
            if mode=="share-denied":
                h=k.CreateFileW(str(dst),0x80000000,3,None,3,0,None)
                if h==C.c_void_p(-1).value: raise C.WinError(C.get_last_error())
            try:
                try:
                    os.link(dst,backup)
                    row["backup_same_file"]=os.path.samefile(dst,backup)
                except OSError as e:
                    row["backup_error"]=repr(e)
                # Never call replacement unless backup is a verified original link.
                if row.get("backup_same_file") and read(backup)==old and equal(before,acl(backup)) and read(dst)==old and equal(before,acl(dst)):
                    C.set_last_error(0)
                    row["replacement_called"]=True
                    row["api_success"]=bool(k.MoveFileExW(str(stage),str(dst),1|8))
                    row["winerror"]=C.get_last_error()
                else:
                    row["replacement_called"]=False
            finally:
                if h is not None: k.CloseHandle(h)
            after=acl(dst); ba=acl(backup)
            row.update(destination=hx(read(dst)),backup=hx(read(backup)),stage=hx(read(stage)),after=after,backup_acl=ba,
                       destination_dacl_equal=equal(before,after),backup_dacl_equal=equal(before,ba))
            if row.get("api_success"):
                row["outcome"]="EXACT_DACL_RENAME" if read(dst)==new and not stage.exists() and read(backup)==old and equal(before,after) and equal(before,ba) else "ADVERSE_POST_RENAME"
                row["safe"]=row["outcome"]=="EXACT_DACL_RENAME" and mode!="share-denied"
            else:
                row["outcome"]="SAFE_NAMESPACE_REFUSAL" if read(dst)==old and equal(before,after) and (not backup.exists() or (read(backup)==old and equal(before,ba))) else "ADVERSE_NAMESPACE"
                row["safe"]=row["outcome"]=="SAFE_NAMESPACE_REFUSAL"
    assert len(OUT["rows"])==5
    assert all(r["safe"] for r in OUT["rows"]), "adverse publication observation"
    assert OUT["rows"][3]["outcome"]=="SAFE_PREFLIGHT_REFUSAL" and not OUT["rows"][3]["preflight_equal"], "negative preflight not demonstrated"
    assert OUT["rows"][1]["genuine_inheritance"], "genuine inherited case missing"

if __name__=="__main__":
    try:
        main()
        OUT["execution_completed"]=True
    except BaseException as e:
        OUT["execution_completed"]=False
        OUT["exception"]=repr(e)
        raise
    finally:
        RECEIPT.write_text(json.dumps(OUT,indent=2)+"\n",encoding="utf-8")
        for row in OUT["rows"]: print(row["mode"],row.get("outcome"),row.get("safe"),flush=True)
