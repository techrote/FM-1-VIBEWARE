"""Build a standalone, source-pinned Habitat Takes workshop (host only)."""
import argparse, base64, hashlib, json, pathlib, subprocess, tempfile, zipfile
from build_evaluator import PINS, XENO_NAMES, git_blob
HERE = pathlib.Path(__file__).resolve().parent
DONORS = {"takes_worklet.js":"1308447eadef4a7a7fa94a73aba7bde922bbf5ae",
          "takes_replay.js":"cbd3f8480a59f4f961f79e5f9182692186ab472a"}
NAMES = ["ecophon.c","ecophon.h","environment_memory.h","resource_route.h",
         "poly_panel.c","stereo_panel.c","habitat_live.c","habitat_orchestra.c","habitat_takes.c",*XENO_NAMES]
EXPORTS = ["ht_init","ht_command","ht_finish","ht_render","ht_event","ht_info","ht_state"]
def build(output, clang):
    if output.exists(): raise FileExistsError(output)
    with tempfile.TemporaryDirectory(prefix="habitat takes ") as tmp:
        d = pathlib.Path(tmp)
        payload = {}
        for name in NAMES + list(DONORS):
            src = (HERE.parent / "xenoresonator-performance" if name in XENO_NAMES else HERE) / name
            data = src.read_bytes()
            pin = DONORS[name] if name in DONORS else PINS[name]
            if git_blob(data) != pin: raise RuntimeError("source pin mismatch: "+name)
            (d/name).write_bytes(data)
            payload["source/"+name] = data
        (d/"string.h").write_text("#include <stddef.h>\nvoid *memset(void *,int,size_t);\n")
        (d/"memset.c").write_text("#include <stddef.h>\nvoid *memset(void *p,int c,size_t n){unsigned char *q=p;for(size_t i=0;i<n;i++)q[i]=(unsigned char)c;return p;}\n")
        subprocess.run([clang,"--target=wasm32","-std=c11","-O2","-Wall","-Wextra","-Werror",
                        "-ffreestanding","-fno-builtin","-nostdlib","-I"+str(d),
                        "xeno.c","ecophon.c","habitat_takes.c","memset.c","-Wl,--no-entry","-Wl,--export-memory",
                        *["-Wl,--export="+e for e in EXPORTS],"-o","takes.wasm"],cwd=d,check=True)
        wasm = (d/"takes.wasm").read_bytes()
        html = (HERE/"takes_live.html").read_text(encoding="utf-8")
        for marker,data in {"__WASM__":base64.b64encode(wasm).decode("ascii"),
                            "__WORKLET__":(d/"takes_worklet.js").read_text(encoding="ascii"),
                            "__REPLAY__":(d/"takes_replay.js").read_text(encoding="ascii")}.items():
            if html.count(marker)!=1 or "</script" in data.lower(): raise RuntimeError("unsafe template insertion")
            html=html.replace(marker,data)
        payload["Habitat Takes.html"]=html.encode("utf-8")
        payload["takes.wasm"]=wasm
        for name in ("takes_live.html","build_takes.py","build_evaluator.py","render_score.py","test_takes_browser.py"):
            payload["source/"+name]=(HERE/name).read_bytes()
        payload["source/string.h"]=(d/"string.h").read_bytes()
        payload["source/memset.c"]=(d/"memset.c").read_bytes()
        payload["START.txt"]=b"Extract all files; open Habitat Takes.html in Chromium. Start take, toggle notes and controls, Finish, Save JSON or Render. No hardware/firmware. Browser qualification is separate.\n"
        revision=subprocess.check_output(["git","rev-parse","HEAD"],cwd=HERE,text=True).strip()
        payload["SOURCE-REVISION.txt"]=(revision+"\n").encode()
        payload["receipt.json"]=(json.dumps({"source":revision,"wasm_sha256":hashlib.sha256(wasm).hexdigest(),
             "compiler":subprocess.check_output([clang,"--version"],text=True).splitlines()[0],
             "source_pins":{**{n:PINS[n] for n in NAMES},**DONORS}},indent=2)+"\n").encode()
        payload["SHA256SUMS.txt"]="".join(hashlib.sha256(b).hexdigest()+"  "+n+"\n" for n,b in sorted(payload.items())).encode()
        output.parent.mkdir(parents=True,exist_ok=True)
        with zipfile.ZipFile(output,"x",zipfile.ZIP_DEFLATED) as z:
            for n,b in sorted(payload.items()): z.writestr(n,b)
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("output",type=pathlib.Path);p.add_argument("--clang",default="clang")
    a=p.parse_args();build(a.output.resolve(),a.clang)
