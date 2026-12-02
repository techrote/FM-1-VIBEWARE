#!/usr/bin/env python3
"""Execute actual Renaissance cores and retain source/PCM evidence."""
import argparse, hashlib, json, os, struct, subprocess, sys, wave
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
TESTS = {
 "xenoresonator": ["xenoresonator/xeno_m2.c", "xenoresonator/test_m2.c"],
 "chronomorph": ["chronomorph/chrono_m2.c", "chronomorph/test_m2.c"],
 "ecophon": ["ecophon/eco_m2.c", "ecophon/test_m2.c"],
 "grimoire": ["grimoire/orbit_m2.c", "grimoire/test_orbit_m2.c"],
 "ferrophase": ["ferrophase/ferrophase.c", "ferrophase/test.c"],
 "reservoir": ["reservoir/reservoir.c", "reservoir/test.c"],
 "vocal": ["voxform/voxform.c", "voxform/mouth.c", "tts_population/population.c",
           "chimeravox/renaissance.c", "chimeravox/test_renaissance.c"],
}
RUNTIMES = [
 ("xenoresonator",["xenoresonator/xeno_m2.c"]),
 ("chronomorph",["chronomorph/chrono_m2.c"]),
 ("ecophon",["ecophon/eco_m2.c"]),
 ("grimoire",["grimoire/orbit_m2.c"]),
 ("ferrophase",["ferrophase/ferrophase.c"]),
 ("reservoir",["reservoir/reservoir.c"]),
 ("voxform",["voxform/voxform.c","voxform/mouth.c"]),
 ("chimeravox",["voxform/voxform.c","voxform/mouth.c","chimeravox/renaissance.c"]),
]
def run(command, log, env=None):
    r = subprocess.run(list(map(str,command)),cwd=ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    log.write_text(r.stdout,encoding="utf-8")
    if r.returncode:
        print(r.stdout,file=sys.stderr)
        raise RuntimeError(f"exit {r.returncode}: {command}")
    return r.stdout
def analyze(path):
    with wave.open(str(path),"rb") as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(1,2,24000)
        frames=w.getnframes();raw=w.readframes(frames)
    pcm=struct.unpack("<%dh"%(len(raw)//2),raw)
    assert len(pcm)==frames and frames>=24000
    peak=max(map(abs,pcm));assert peak>0,(path,"silent capture")
    assert not any(pcm[-2400:]),(path,"panic tail")
    return {"sha256":hashlib.sha256(path.read_bytes()).hexdigest(),"frames":frames,
        "rate":24000,"peak":peak,"mean":sum(pcm)/len(pcm),
        "rms":(sum(x*x for x in pcm)/len(pcm))**.5,
        "max_delta":max(abs(a-b) for a,b in zip(pcm,pcm[1:])),
        "full_scale_samples":sum(abs(x)>=32767 for x in pcm)}
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc",default="gcc");p.add_argument("--out",required=True,type=Path)
    p.add_argument("--sanitizer",choices=["undefined","address,undefined"])
    args=p.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
    flags=[args.cc,"-std=c11","-O2","-Wall","-Wextra","-Werror","-pedantic"]
    if args.sanitizer:flags += ["-O1","-g","-fsanitize="+args.sanitizer,"-fno-sanitize-recover=all"]
    env=os.environ.copy()
    if args.sanitizer=="address,undefined":env.setdefault("ASAN_OPTIONS","detect_leaks=0")
    sources=set((ROOT/"instruments").rglob("*.c"))|set((ROOT/"instruments").rglob("*.h"))
    sources.update(ROOT/p for p in ["platform/renaissance/engine.h","platform/renaissance/runtime.h",
        "platform/renaissance/test_runtime.c","platform/renaissance/native.py","platform/emulator/rate.h",
        "instruments/chronomorph/render_renaissance.py"])
    def source_hashes():
        return {f.relative_to(ROOT).as_posix():hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(sources)}
    inputs=source_hashes()
    revision=subprocess.check_output(["git","rev-parse","HEAD"],cwd=ROOT,text=True).strip()
    from prepare_checkout import tracked_source_differences
    dirty=tracked_source_differences()
    assert not dirty,"exact committed source mismatch: "+repr(dirty)
    git_status=subprocess.check_output(["git","status","--porcelain"],cwd=ROOT,text=True).splitlines()
    results={}
    for name,files in TESTS.items():
        paths=[ROOT/"instruments"/f for f in files];sources.update(paths)
        exe=out/(name+(".exe" if os.name=="nt" else ".test"))
        run(flags+paths+["-o",exe],out/(name+"-compile.log"))
        cmd=[exe,out] if name=="vocal" else [exe]
        output=run(cmd,out/(name+"-test.log"),env)
        results[name]={"status":"PASS","output":output};print(name+": PASS")
    for kind,(name,files) in enumerate(RUNTIMES):
        paths=[ROOT/"instruments"/f for f in files]+[ROOT/"platform/renaissance/test_runtime.c"]
        sources.update(paths)
        exe=out/(name+"-runtime"+(".exe" if os.name=="nt" else ".test"))
        run(flags+[f"-DREN_KIND={kind}"]+paths+["-o",exe],out/(name+"-runtime-compile.log"))
        output=run([exe],out/(name+"-runtime-test.log"),env)
        results[name+"-runtime"]={"status":"PASS","output":output};print(name+" runtime: PASS")
    for name in ("ferrophase","reservoir"):
        paths=[ROOT/"instruments"/name/(name+".c"),ROOT/"instruments"/name/"render.c"]
        sources.update(paths);exe=out/(name+"-render"+(".exe" if os.name=="nt" else ""))
        run(flags+paths+["-o",exe],out/(name+"-render-compile.log"))
        run([exe,out/(name+".wav")],out/(name+"-render.log"),env)
    existing=out/"existing";existing.mkdir(exist_ok=True)
    run([sys.executable,ROOT/"instruments/chronomorph/render_renaissance.py","--out",existing,"--cc",args.cc],out/"existing-gallery.log",env)
    grimoire=out/"grimoire";grimoire.mkdir(exist_ok=True)
    paths=[ROOT/"instruments/grimoire"/f for f in ["orbit.c","orbit_m2.c","render_m2.c"]]
    exe=out/("grimoire-render"+(".exe" if os.name=="nt" else ""));sources.update(paths)
    run(flags+paths+["-o",exe],out/"grimoire-render-compile.log")
    run([exe,grimoire],out/"grimoire-render.log",env)
    sources.update((ROOT/"instruments").rglob("*.h"))
    sources.update(ROOT/p for p in ["platform/renaissance/engine.h","platform/renaissance/runtime.h","platform/renaissance/native.py","platform/emulator/rate.h"])
    sources.update(ROOT/"instruments"/f for f in ["xenoresonator/xeno.c","chronomorph/chrono.c","ecophon/ecophon.c","chronomorph/audition_renaissance.c","chronomorph/render_renaissance.py"])
    compiler=run([args.cc,"--version"],out/"compiler.txt")
    assert source_hashes()==inputs,"source changed during native qualification"
    assert not tracked_source_differences(),"tracked source changed during native qualification"
    receipt={"status":"PASS","source_revision":revision,"source_dirty":dirty,"git_status_diagnostic":git_status,"compiler":compiler,
        "sanitizer":args.sanitizer,"asan_options":env.get("ASAN_OPTIONS"),
        "scope":"cloud native cores; no hardware, listening or target timing claim",
        "source_sha256":inputs,
        "tests":results,"audio":{f.relative_to(out).as_posix():analyze(f) for f in sorted(out.rglob("*.wav"))}}
    assert len(receipt["audio"])==53,"incomplete Renaissance gallery"
    (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
    print("RENAISSANCE_CORE_PASS")
if __name__=="__main__":main()
