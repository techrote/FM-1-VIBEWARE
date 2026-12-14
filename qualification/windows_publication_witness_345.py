"""Author-only Windows publication kernel prerequisite. Not a production implementation."""
import ctypes as C
from ctypes import wintypes as W
import hashlib, json, os, pathlib, struct, subprocess, sys, tempfile

BASE = "2389c616426952e4def9a1215df6a2d800c5e3b2"
ADAPTER = "703bdda15dcf182c787b785f2a54637a9b2c4699"
WF = ".github/workflows/windows-publication-witness-345.yml"
TEST = "qualification/windows_publication_witness_345.py"
root = pathlib.Path.cwd()
receipt = root / "windows-publication-346.json"
results = {"scope": "Windows author DACL and backup namespace witness, no production or independent acceptance", "base": BASE, "rows": []}
def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()
def record(name, ok, **details):
    results["rows"].append({"name": name, "expected_observation": bool(ok), **details})
    print(json.dumps(results["rows"][-1]), flush=True)
def sha(data):
    return hashlib.sha256(data).hexdigest()
def read(p):
    return p.read_bytes() if p.exists() else None
def hx(data):
    return data.hex() if data is not None else None

def structure(data):
    # Ordinary self-relative allow/deny DACLs only. Reject unsupported layouts.
    if len(data) < 20:
        raise ValueError("short descriptor")
    revision, _, control, _, _, _, offset = struct.unpack_from("<BBHIIII", data)
    if revision != 1 or not control & 0x8000:
        raise ValueError("unsupported descriptor")
    flags = control & 0x150c
    if not flags & 4 or not offset:
        return {"control":flags,"acl": "null" if flags & 4 else "absent"}
    if offset < 20 or offset % 4 or offset+8 > len(data):
        raise ValueError("invalid ACL offset")
    rev, _, size, count, _ = struct.unpack_from("<BBHHH",data,offset)
    if rev not in (2,4) or size < 8 or offset+size > len(data):
        raise ValueError("invalid ACL")
    at = offset+8
    aces=[]
    for _ in range(count):
        if at+8 > offset+size:
            raise ValueError("truncated ACE")
        typ, fl, n, mask = struct.unpack_from("<BBHI",data,at)
        if typ not in (0,1) or n < 16 or n%4 or at+n > offset+size:
            raise ValueError("unsupported ACE")
        sid=data[at+8:at+n]
        if sid[0] != 1 or len(sid) != 8+4*sid[1] or sid[1] > 15:
            raise ValueError("unsupported SID")
        aces.append({"type":typ,"flags":fl,"mask":mask,"sid":sid.hex()})
        at+=n
    return {"control":flags,"revision":rev,"aces":aces}
def describe(data):
    if data is None:
        return None
    item={"raw":data.hex(),"sha256":sha(data)}
    try:
        item["structure"]=structure(data)
    except ValueError as e:
        item["unsupported"]=str(e)
    return item
def equal(a,b):
    return a is not None and b is not None and "structure" in a and "structure" in b and a["structure"] == b["structure"]
def main():
    assert os.name == "nt", "Actual Windows host required"
    subprocess.run(["git", "merge-base", "--is-ancestor", BASE, "HEAD"], check=True)
    assert git("rev-parse", BASE + "^{tree}") == "165bc2a36fdcdf156ea69a116afdbed5d6b7f0c3"
    assert set(git("diff", "--name-only", BASE, "HEAD").splitlines()) == {WF, TEST}
    header = root / "instruments/voxform/audition_wav.h"
    raw = header.read_bytes().replace(b"\r\n", b"\n")
    assert hashlib.sha1(("blob %d\0" % len(raw)).encode() + raw).hexdigest() == ADAPTER
    results["head"] = git("rev-parse", "HEAD")
    results["tree"] = git("rev-parse", "HEAD^{tree}")
    results["adapter_blob"] = ADAPTER
    k = C.WinDLL("kernel32", use_last_error=True)
    a = C.WinDLL("advapi32", use_last_error=True)
    k.MoveFileExW.argtypes = [W.LPCWSTR, W.LPCWSTR, W.DWORD]
    k.MoveFileExW.restype = W.BOOL
    k.ReplaceFileW.argtypes = [W.LPCWSTR, W.LPCWSTR, W.LPCWSTR, W.DWORD, W.LPVOID, W.LPVOID]
    k.ReplaceFileW.restype = W.BOOL
    k.CreateFileW.argtypes = [W.LPCWSTR,W.DWORD,W.DWORD,W.LPVOID,W.DWORD,W.DWORD,W.HANDLE]
    k.CreateFileW.restype = W.HANDLE
    k.CloseHandle.argtypes = [W.HANDLE]
    k.CloseHandle.restype = W.BOOL
    a.GetFileSecurityW.argtypes = [W.LPCWSTR, W.DWORD, W.LPVOID, W.DWORD, C.POINTER(W.DWORD)]
    a.GetFileSecurityW.restype = W.BOOL
    def dacl(path):
        n = W.DWORD()
        a.GetFileSecurityW(str(path), 4, None, 0, C.byref(n))
        assert n.value > 0
        b = C.create_string_buffer(n.value)
        if not a.GetFileSecurityW(str(path), 4, b, n, C.byref(n)):
            raise C.WinError(C.get_last_error())
        return bytes(b.raw[:n.value])
    original = b"original recording"
    complete = b"complete new recording"
    with tempfile.TemporaryDirectory(prefix="FM1 Windows metadata ") as td:
        p = pathlib.Path(td)
        for mode in ("inherited-backup", "explicit-backup", "share-denied-backup", "new-parent-semantics"):
            case = p / mode
            case.mkdir()
            dst = case / "destination.wav"
            stage_dir = case / "stage"
            stage_dir.mkdir()
            stage = stage_dir / "pending.wav"
            backup = stage_dir / "original-backup.wav"
            existing = mode != "new-parent-semantics"
            reference = case / "ordinary.wav"
            if existing:
                dst.write_bytes(original)
            else:
                reference.write_bytes(complete)
            if mode == "explicit-backup":
                subprocess.run(["icacls",str(dst),"/inheritance:d"],check=True,capture_output=True)
            before = describe(dacl(dst if existing else reference))
            with stage.open("xb") as f:
                f.write(complete)
                f.flush()
                os.fsync(f.fileno())
            stage_before = describe(dacl(stage))
            handle = None
            if mode == "share-denied-backup":
                handle = k.CreateFileW(str(dst),0x80000000,3,None,3,0,None)
                if handle == C.c_void_p(-1).value: raise C.WinError(C.get_last_error())
            try:
                C.set_last_error(0)
                if existing:
                    ok = bool(k.ReplaceFileW(str(dst),str(stage),str(backup),0,None,None))
                else:
                    ok = bool(k.MoveFileExW(str(stage),str(dst),8))
                error = C.get_last_error()
            finally:
                if handle is not None: k.CloseHandle(handle)
            got = read(dst)
            saved = read(backup)
            after = describe(dacl(dst)) if dst.exists() else None
            backup_acl = describe(dacl(backup)) if backup.exists() else None
            refused = mode == "share-denied-backup"
            expected = (not ok and got == original and saved in (None, original)) if refused else (ok and got == complete and not stage.exists() and (saved == original if existing else saved is None))
            record(mode, expected, api_success=ok, winerror=error, destination=hx(got),
                   backup=hx(saved), stage=hx(read(stage)), before=before,
                   after=after, stage_before=stage_before, backup_acl=backup_acl,
                   destination_dacl_structural_equal=equal(before,after),
                   backup_dacl_structural_equal=equal(before,backup_acl) if existing else None,
                   classification="namespace observation only; DACL mismatch is retained adverse evidence")
    assert len(results["rows"]) == 4
    assert all(row["expected_observation"] for row in results["rows"]), "Unexpected namespace observations; inspect retained evidence"

if __name__ == "__main__":
    try:
        main()
        results["execution_completed"] = True
    except BaseException as e:
        results["execution_completed"] = False
        results["exception"] = repr(e)
        raise
    finally:
        receipt.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
