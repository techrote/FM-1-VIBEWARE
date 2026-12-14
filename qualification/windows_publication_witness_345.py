"""Author-only Windows publication kernel prerequisite. Not a production implementation."""
import ctypes as C
from ctypes import wintypes as W
import hashlib, json, os, pathlib, subprocess, sys, tempfile

BASE = "2389c616426952e4def9a1215df6a2d800c5e3b2"
ADAPTER = "703bdda15dcf182c787b785f2a54637a9b2c4699"
WF = ".github/workflows/windows-publication-witness-345.yml"
TEST = "qualification/windows_publication_witness_345.py"
root = pathlib.Path.cwd()
receipt = root / "windows-publication-345.json"
results = {"scope": "Windows author component and kernel witness, no production or independent acceptance", "base": BASE, "rows": []}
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
    partial = b"partial"
    complete = b"complete new recording"
    with tempfile.TemporaryDirectory(prefix="FM1 Windows publication ") as td:
        p = pathlib.Path(td)
        probe = p / "probe.c"
        probe.write_text('#include <stdio.h>\n#include "audition_wav.h"\nint main(int argc,char **argv){SpeechWav s;if(argc!=2)return 9;FILE*f=speech_wav_open(&s,argv[1]);if(!f)return 8;if(fwrite("partial",1,7,f)!=7){(void)speech_wav_finish(&s,f,0);return 7;}return speech_wav_finish(&s,f,0)?6:0;}\n', encoding="ascii")
        exe = p / "probe.exe"
        subprocess.run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-I",str(header.parent),str(probe),"-o",str(exe)], check=True)
        for existing in (False, True):
            dst = p / ("baseline existing.wav" if existing else "baseline new.wav")
            if existing: dst.write_bytes(original)
            rc = subprocess.run([str(exe),str(dst)]).returncode
            got = read(dst)
            record("baseline cancellation " + str(existing), rc == 0 and got == partial,
                   returncode=rc, destination=hx(got), protected=(got == original if existing else got is None),
                   classification="known adverse direct-output observation, not a product pass")
        # Prototype only: controlled trusted directory, same-volume staging;
        # no concurrency, ACL privacy, crash or general metadata claims.
        for mode in ("abort-new","abort-existing","publish-new","replace-existing",
                     "replace-explicit-dacl","replace-share-denied","new-name-collision"):
            case = p / mode
            case.mkdir()
            dst = case / "destination.wav"
            stage_dir = case / "stage"
            stage_dir.mkdir()
            stage = stage_dir / "pending.wav"
            existing = mode in ("abort-existing","replace-existing","replace-explicit-dacl","replace-share-denied")
            if existing: dst.write_bytes(original)
            if mode == "replace-explicit-dacl":
                subprocess.run(["icacls",str(dst),"/inheritance:d"],check=True,capture_output=True)
            before = dacl(dst) if existing else None
            with stage.open("xb") as f:
                f.write(partial if mode.startswith("abort") else complete)
                f.flush()
                os.fsync(f.fileno())
            if mode.startswith("abort"):
                stage.unlink()
                got = read(dst)
                record(mode, got == (original if existing else None), destination=hx(got), stage_present=stage.exists())
                continue
            if mode == "new-name-collision": dst.write_bytes(original)
            handle = None
            if mode == "replace-share-denied":
                handle = k.CreateFileW(str(dst),0x80000000,3,None,3,0,None)
                if handle == C.c_void_p(-1).value: raise C.WinError(C.get_last_error())
            try:
                C.set_last_error(0)
                if existing:
                    ok = bool(k.ReplaceFileW(str(dst),str(stage),None,0,None,None))
                else:
                    ok = bool(k.MoveFileExW(str(stage),str(dst),8))
                error = C.get_last_error()
            finally:
                if handle is not None: k.CloseHandle(handle)
            got = read(dst)
            after = dacl(dst) if existing and dst.exists() else None
            refused = mode in ("replace-share-denied","new-name-collision")
            expected = (not ok and got == original) if refused else (ok and got == complete and not stage.exists())
            if mode == "replace-explicit-dacl": expected = expected and before == after
            record(mode, expected, api_success=ok, winerror=error, destination=hx(got), stage_present=stage.exists(),
                   dacl_before=sha(before) if before else None,dacl_after=sha(after) if after else None,
                   exact_dacl=before==after if existing else None)
            if stage.exists(): stage.unlink()
    assert len(results["rows"]) == 9
    assert all(row["expected_observation"] for row in results["rows"]), "Unexpected or adverse prototype observations"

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
