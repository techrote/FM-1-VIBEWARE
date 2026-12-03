"""Focused host-only qualification of the frozen SYNTH110 graph."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
GRAPH = "instruments/xenoresonator/host_resonance_graph/"
ENGINE = "instruments/xenoresonator-performance/"
PARSER = "instruments/xenoresonator/host_performance_score/"
DONOR = "4561754b8cdf69feeb66e3ccb3f69466a5cc29ed"
PINS = {
    GRAPH+"build_graph.py":"4b1d0a2c681a870e00bcd7e5134e58052d730ec0",
    GRAPH+"graph.h":"dad84096a46bd0303ea681ee15458d2cb22066b6",
    GRAPH+"make_graph_scores.py":"023ed92e028475203d29aa4f8164af2e87e63ef0",
    GRAPH+"test_graph.c":"28b238b8742e16649e104eebd1bf272152bf0f9f",
    PARSER+"performance_score.c":"30f15929f9225360b418757d175ed0d399b60e79",
    ENGINE+"xeno.c":"53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    ENGINE+"xeno.h":"50288565077f9f1ae2a3e4966b7e55338957008c",
    ENGINE+"sympathetic_interval.h":"d3e5523f95c8bf1942d6512fd387afabdf627f17",
    ENGINE+"prepared_performance.h":"5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    ENGINE+"sustained_contact.h":"f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    ENGINE+"resonant_ensemble.h":"e4d10da14d85d4042c5f352128b9c376401d3ba0",
    ENGINE+"resonant_keys.h":"f7d2a0d382252dee1c32b66a1224a330f885a14b",
    ENGINE+"resonant_bridge.h":"2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb",
}
def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)

def run(args, cwd):
    subprocess.run([str(x) for x in args], cwd=cwd, check=True)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def blob(data):
    return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()

def pcm(path, ms):
    with wave.open(str(path),"rb") as f:
        require((f.getnchannels(),f.getsampwidth(),f.getframerate())==(2,2,24000),"WAV format")
        require(f.getnframes()==(ms+300)*24,"WAV duration")
        data=f.readframes(f.getnframes())
    require(len(data)==(ms+300)*96 and any(data[:-28800]) and not any(data[-28800:]),"audible body and panic tail")
    return data

def build(out, cc, sanitize):
    require(not out.exists(),"refuse existing directory")
    out.mkdir(parents=True)
    # Use repository blob bytes rather than platform-dependent checkout EOLs.
    for path, expected in PINS.items():
        data=subprocess.check_output(["git","show","HEAD:"+path],cwd=ROOT)
        require(blob(data)==expected,"source pin mismatch: "+path)
        (out/Path(path).name).write_bytes(data)
    shutil.copyfile(HERE/"build_graph_package.py",out/"build_graph_package.py")
    shutil.copyfile(HERE/"README.md",out/"README.md")
    flags=["-std=c11","-O2","-Wall","-Wextra","-Werror"]
    if sanitize:
        flags+=["-fsanitize=undefined","-fno-sanitize-recover=all"]
    if os.name=="nt":
        flags+=["-static-libgcc"]
    run([sys.executable,"build_graph.py","performance_score.c","graph_score.c"],out)
    for source, exe in [("graph_score.c","graph-score.exe"),("performance_score.c","baseline-score.exe"),("test_graph.c","test-graph.exe")]:
        run([cc,*flags,"-I.","xeno.c",source,"-o",exe],out)
    run([sys.executable,"make_graph_scores.py","scores"],out)
    receipts={}
    with tempfile.TemporaryDirectory(prefix="VIBEWARE graph ") as temp:
        temp=Path(temp)
        archive=temp/"source and executable.zip"
        with zipfile.ZipFile(archive,"w",zipfile.ZIP_DEFLATED) as z:
            for p in sorted(out.rglob("*")):
                if p.is_file():
                    z.write(p,p.relative_to(out))
        dest=temp/"extracted graph"
        with zipfile.ZipFile(archive) as z:
            require(z.testzip() is None,"archive CRC")
            z.extractall(dest)
        for exe in dest.glob("*.exe"):
            if os.name!="nt": exe.chmod(0o755)
        run([dest/"test-graph.exe"],dest)
        def render(score,name,scale,exe="graph-score.exe"):
            run([dest/exe,score,name,scale],dest)
            return dest/name
        for stem,ms in (("tethered-bells",18000),("lattice-drift",19500)):
            graph=dest/"scores"/(stem+"-graph.txt")
            uniform=dest/"scores"/(stem+"-uniform.txt")
            original=(graph.read_bytes(),uniform.read_bytes())
            g=render(graph,stem+"-graph.wav",100)
            u=render(uniform,stem+"-uniform.wav",100)
            zero=render(graph,stem+"-zero.wav",0)
            uz=render(uniform,"uniform-zero.wav",0)
            legacy=render(uniform,"legacy.wav",100,"baseline-score.exe")
            repeat=render(graph,"repeat.wav",100)
            a,b,c=pcm(g,ms),pcm(u,ms),pcm(zero,ms)
            require(a[:760*96]==b[:760*96] and a[760*96:]!=b[760*96:],"graph topology divergence")
            require(a[:760*96]==c[:760*96] and a[760*96:]!=c[760*96:],"graph ablation")
            require(zero.read_bytes()==uz.read_bytes(),"zero scale graph vs uniform")
            require(u.read_bytes()==legacy.read_bytes(),"uniform vs admitted parser")
            require(g.read_bytes()==repeat.read_bytes(),"repeat render")
            for p in (uz,legacy,repeat): p.unlink()
            before=g.read_bytes()
            ret=subprocess.run([str(dest/"graph-score.exe"),str(graph),g.name,"100"],cwd=dest)
            require(ret.returncode!=0 and g.read_bytes()==before,"overwrite refusal")
            require(original==(graph.read_bytes(),uniform.read_bytes()),"input modified")
            for p, data in ((g,a),(u,b),(zero,c)):
                shutil.copyfile(p,out/p.name)
                receipts[p.name]={"frames":len(data)//4,"pcm_sha256":sha(data),"wav_sha256":sha(p.read_bytes())}
        bad=["0 11 -1 1 5 0","0 11 0 0 5 0","0 11 2 1 5 0","0 11 0 4 5 0","0 11 0 1 128 0","0 11 0 1 -1 0","0 11 0 1 5 1","0 11 4 5 5 0","0 12 0 1 5 0","100 11 0 1 5 0","0 11 0 1 5 0 extra","0 11 0 1 5"]
        for i,row in enumerate(bad):
            p=dest/("bad-%d.txt"%i)
            p.write_bytes(("1 2 100 4\n"+row+"\n").encode())
            ret=subprocess.run([str(dest/"graph-score.exe"),p.name,"invalid.wav","100"],cwd=dest)
            require(ret.returncode!=0 and not (dest/"invalid.wav").exists(),"invalid pair accepted: "+str(i))
    (out/"receipt.json").write_text(json.dumps({
        "donor":DONOR,"candidate":subprocess.check_output(["git","rev-parse","HEAD"],cwd=ROOT,text=True).strip(),
        "pins":PINS,"compiler":subprocess.check_output([cc,"--version"],text=True).splitlines()[0],
        "ubsan":sanitize,"performances":receipts,"negative_scores":len(bad),
        "manifest_sha256":{p.relative_to(out).as_posix():sha(p.read_bytes()) for p in sorted(out.rglob("*")) if p.is_file()}
    },indent=2)+"\n",encoding="utf-8")
    print("PASS extracted graph direct regression, six performances, topology/zero/legacy/repeat comparisons, refusal guards")

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("output",type=Path)
    p.add_argument("--cc",default="gcc")
    p.add_argument("--sanitize",action="store_true")
    a=p.parse_args()
    build(a.output.resolve(),a.cc,a.sanitize)
