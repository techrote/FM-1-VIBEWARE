"""Windows private-at-creation stage, completed ACL transition, bounded metadata gate.
Disposable synthetic author witness only. No production or adversarial-race claim.
"""
import ctypes as C
from ctypes import wintypes as W
import csv, hashlib, json, os, pathlib, struct, subprocess, tempfile
from windows_publication_witness_345 import BASE, ADAPTER, git, describe, read, hx

OUT={"scope":"synthetic private-at-creation DACL and completed-stage metadata preflight; SACL, concurrent namespace, physical durability and separate-user access NOT TESTED","rows":[]}
RECEIPT=pathlib.Path("windows-publication-348.json")
TEST="qualification/windows_publication_private_348.py"
OLD="qualification/windows_publication_witness_345.py"
PREV="qualification/windows_publication_rename_347.py"
WF=".github/workflows/windows-publication-witness-345.yml"

def main():
    assert os.name=="nt"
    assert git("rev-parse",BASE+"^{tree}")=="165bc2a36fdcdf156ea69a116afdbed5d6b7f0c3"
    assert set(git("diff","--name-only",BASE,"HEAD").splitlines())=={TEST,OLD,PREV,WF}
    raw=pathlib.Path("instruments/voxform/audition_wav.h").read_bytes().replace(b"\r\n",b"\n")
    assert hashlib.sha1(("blob %d\0"%len(raw)).encode()+raw).hexdigest()==ADAPTER
    OUT.update(head=git("rev-parse","HEAD"),tree=git("rev-parse","HEAD^{tree}"),base=BASE,adapter=ADAPTER)
    k=C.WinDLL("kernel32",use_last_error=True)
    a=C.WinDLL("advapi32",use_last_error=True)
    class SA(C.Structure):
        _fields_=[("nLength",W.DWORD),("lpSecurityDescriptor",W.LPVOID),("bInheritHandle",W.BOOL)]
    class STREAM(C.Structure):
        _fields_=[("size",C.c_longlong),("name",W.WCHAR*296)]
    def api(d,n,args,rest=W.BOOL):
        f=getattr(d,n); f.argtypes=args; f.restype=rest; return f
    def check(ok):
        if not ok: raise C.WinError(C.get_last_error())
    invalid=C.c_void_p(-1).value
    create=api(k,"CreateFileW",[W.LPCWSTR,W.DWORD,W.DWORD,C.POINTER(SA),W.DWORD,W.DWORD,W.HANDLE],W.HANDLE)
    close=api(k,"CloseHandle",[W.HANDLE])
    move=api(k,"MoveFileExW",[W.LPCWSTR,W.LPCWSTR,W.DWORD])
    localfree=api(k,"LocalFree",[W.HLOCAL],W.HLOCAL)
    cv=api(a,"ConvertStringSecurityDescriptorToSecurityDescriptorW",[W.LPCWSTR,W.DWORD,C.POINTER(W.LPVOID),C.POINTER(W.DWORD)])
    getsec=api(a,"GetFileSecurityW",[W.LPCWSTR,W.DWORD,W.LPVOID,W.DWORD,C.POINTER(W.DWORD)])
    setsec=api(a,"SetFileSecurityW",[W.LPCWSTR,W.DWORD,W.LPVOID])
    getattrs=api(k,"GetFileAttributesW",[W.LPCWSTR],W.DWORD)
    gettime=api(k,"GetFileTime",[W.HANDLE,C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME)])
    settime=api(k,"SetFileTime",[W.HANDLE,C.POINTER(W.FILETIME),C.POINTER(W.FILETIME),C.POINTER(W.FILETIME)])
    first=api(k,"FindFirstStreamW",[W.LPCWSTR,C.c_int,C.POINTER(STREAM),W.DWORD],W.HANDLE)
    nextstream=api(k,"FindNextStreamW",[W.HANDLE,C.POINTER(STREAM)])
    findclose=api(k,"FindClose",[W.HANDLE])
    # Current user SID, no localized account-name dependency.
    user=list(csv.reader(subprocess.check_output(["whoami","/user","/fo","csv","/nh"],text=True).strip().splitlines()))[0][1]
    parts=user.split("-"); assert parts[0]=="S" and int(parts[1])==1
    sid=(bytes([1,len(parts)-3])+int(parts[2]).to_bytes(6,"big")+b"".join(int(x).to_bytes(4,"little") for x in parts[3:])).hex()
    def security(p):
        n=W.DWORD(); getsec(str(p),7,None,0,C.byref(n)); assert n.value>0
        b=C.create_string_buffer(n.value); check(getsec(str(p),7,b,n.value,C.byref(n)))
        raw=b.raw[:n.value]; d=describe(raw)
        def sid_at(off):
            assert off>=20 and off+8<=len(raw)
            end=off+8+4*raw[off+1]; assert end<=len(raw) and raw[off]==1
            return raw[off:end].hex()
        d.update(owner=sid_at(struct.unpack_from("<I",raw,4)[0]),group=sid_at(struct.unpack_from("<I",raw,8)[0]))
        return d
    def key(d):
        return (d.get("structure"),d["owner"],d["group"])
    def private(d):
        s=d.get("structure",{}); aces=s.get("aces",[])
        return bool(s.get("control",0)&0x1000) and len(aces)==1 and aces[0]=={"type":0,"flags":0,"mask":0x1f01ff,"sid":sid}
    def stage_create(p,data):
        ptr=W.LPVOID(); check(cv("D:P(A;;FA;;;"+user+")",1,C.byref(ptr),None))
        try:
            sa=SA(C.sizeof(SA),ptr,False)
            h=create(str(p),0xC0000000,0,C.byref(sa),1,0x80,None)
            if h==invalid: raise C.WinError(C.get_last_error())
            check(close(h))
        finally: localfree(ptr)
        initial=security(p)
        assert private(initial) and p.stat().st_size==0,"private descriptor not established before payload"
        with p.open("r+b") as f:
            f.write(data); f.flush(); os.fsync(f.fileno())
        assert private(security(p)) and read(p)==data
        return initial
    def time(p,value=None):
        h=create(str(p),0x100 if value is not None else 0x80,7,None,3,0,None)
        if h==invalid: raise C.WinError(C.get_last_error())
        try:
            t=W.FILETIME()
            if value is not None:
                t.dwLowDateTime=value&0xffffffff; t.dwHighDateTime=value>>32
                check(settime(h,C.byref(t),None,None))
            check(gettime(h,C.byref(t),None,None))
            return t.dwLowDateTime | (t.dwHighDateTime<<32)
        finally: check(close(h))
    def streams(p):
        s=STREAM(); h=first(str(p),0,C.byref(s),0)
        if h==invalid: raise C.WinError(C.get_last_error())
        try:
            out=[s.name]
            while nextstream(h,C.byref(s)): out.append(s.name)
            assert C.get_last_error()==38
            return sorted(out)
        finally: check(findclose(h))
    def meta(p):
        return {"security":security(p),"attributes":getattrs(str(p)),"creation":time(p),"streams":streams(p)}
    def same(a,b,creation=True):
        return (a["security"].get("structure") is not None and key(a["security"])==key(b["security"]) and a["attributes"]==b["attributes"] and a["streams"]==b["streams"] and (not creation or a["creation"]==b["creation"]))
    def supported(m):
        return m["attributes"] in (0x20,0x80) and m["streams"]==["::$DATA"] and m["security"].get("structure") is not None
    old=b"original synthetic recording"; new=b"completed private synthetic recording"
    with tempfile.TemporaryDirectory(prefix="FM1 private publication ") as td:
        for mode in ("new","ordinary","inherited","protected","alternate-stream"):
            p=pathlib.Path(td)/mode; p.mkdir()
            if mode=="inherited":
                subprocess.run(["icacls",str(p),"/grant","*S-1-5-32-545:(OI)(CI)(RX)"],check=True,capture_output=True)
            dst=p/"destination.wav"; ref=p/"ordinary-reference.wav"; stage=p/"pending.wav"; backup=p/"private-original.wav"
            existing=mode!="new"
            target=dst if existing else ref
            target.write_bytes(old)
            if mode=="protected":
                subprocess.run(["icacls",str(dst),"/inheritance:d"],check=True,capture_output=True)
            if mode=="alternate-stream": pathlib.Path(str(dst)+":fm1-adverse").write_bytes(b"retain stream")
            before=meta(target)
            row={"mode":mode,"before":before}; OUT["rows"].append(row)
            if mode=="inherited": assert any(x["flags"]&16 for x in before["security"]["structure"]["aces"])
            row["private_empty_descriptor"]=stage_create(stage,new)
            row["private_completed"]=meta(stage)
            assert private(row["private_completed"]["security"])
            assert key(before["security"])!=key(row["private_completed"]["security"]),"fixture must exercise different stage ACL"
            if supported(before):
                d=before["security"]; b=C.create_string_buffer(bytes.fromhex(d["raw"]))
                flag=0x80000000 if d["structure"]["control"]&0x1000 else 0x20000000
                C.set_last_error(0); row["set_dacl_success"]=bool(setsec(str(stage),flag|4,b)); row["set_dacl_error"]=C.get_last_error()
                if existing: time(stage,before["creation"])
                prepared=meta(stage); row["prepared"]=prepared
                row["preflight_equal"]=same(before,prepared,existing)
            else: row["preflight_equal"]=False
            if not row["preflight_equal"]:
                row["outcome"]="SAFE_METADATA_REFUSAL"
                row["safe"]=read(target)==old and same(before,meta(target)) and (existing or not dst.exists())
                if mode=="alternate-stream":
                    row["safe"] &= pathlib.Path(str(dst)+":fm1-adverse").read_bytes()==b"retain stream"
                assert row["safe"]; continue
            if existing:
                row["backup_private_descriptor"]=stage_create(backup,old)
                row["independent_backup"]=not os.path.samefile(dst,backup) and read(backup)==read(dst)==old
                assert row["independent_backup"] and same(before,meta(dst))
            C.set_last_error(0)
            row["api_success"]=bool(move(str(stage),str(dst),8|(1 if existing else 0)))
            row["winerror"]=C.get_last_error()
            if row["api_success"]:
                row["after"]=meta(dst)
                row["safe"]=read(dst)==new and not stage.exists() and same(before,row["after"],existing) and (not existing or read(backup)==old)
                row["outcome"]="EXACT_SCOPED_METADATA_PUBLICATION" if row["safe"] else "ADVERSE_POST_PUBLICATION"
            else:
                row["safe"]=(read(dst)==old and same(before,meta(dst)) and read(backup)==old) if existing else not dst.exists()
                row["outcome"]="SAFE_NAMESPACE_REFUSAL" if row["safe"] else "ADVERSE_NAMESPACE"
            assert row["safe"]
    assert len(OUT["rows"])==5 and OUT["rows"][-1]["outcome"]=="SAFE_METADATA_REFUSAL"
if __name__=="__main__":
    try:
        main(); OUT["execution_completed"]=True
    except BaseException as e:
        OUT.update(execution_completed=False,exception=repr(e)); raise
    finally:
        RECEIPT.write_text(json.dumps(OUT,indent=2)+"\n",encoding="utf-8")
        for row in OUT["rows"]: print(row["mode"],row.get("outcome"),row.get("safe"),flush=True)
