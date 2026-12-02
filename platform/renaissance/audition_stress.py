#!/usr/bin/env python3
"""Run actual extracted native libraries at original gain; no synthetic audio."""
import argparse, array, hashlib, importlib.util, json, math, sys
from pathlib import Path
sys.dont_write_bytecode=True

def metrics(samples):
    left=samples[::2]
    if not left: raise ValueError("empty PCM")
    assert left==samples[1::2],"stereo disagreement"
    n=len(left)
    return {"frames":n,"peak":max(map(abs,left)),"mean":sum(left)/n,
            "rms":math.sqrt(sum(v*v for v in left)/n),
            "full_scale":sum(abs(v)>=32767 for v in left)}

def capture(engine,blocks):
    pcm=array.array("h")
    for _ in range(blocks):pcm.frombytes(engine.render(8192))
    if sys.byteorder!="little":pcm.byteswap()
    return metrics(pcm)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--bundle",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    bundle=a.bundle.resolve()
    spec=importlib.util.spec_from_file_location("renaissance_actual",bundle/"server.py")
    m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
    assert m.verified(bundle/"lib",bundle/"source"),"unverified library bytes"
    revision=json.loads((bundle/"REVISION.json").read_text())["revision"]
    E=m.EVENTS; rows=[]
    for kind,info in enumerate(m.INFO):
        engine=m.Native(m.library_path(bundle/"lib",kind),kind)
        scenes=[]
        for scene,name in enumerate(info["scenes"]):
            engine.reset();assert not any(engine.render(8192)),(kind,scene,"startup")
            assert engine.event(E["scene"],scene);engine.render(256)
            assert engine.event(E["note"],48,100)
            normal=capture(engine,12)
            assert normal["peak"] and not normal["full_scale"],(kind,scene,"normal output")
            corners=[]
            for values in ((127,127,127),(0,0,0),(127,0,127),(0,127,0)):
                for i,value in enumerate(values):assert engine.event(E["parameter"],i,value)
                assert engine.event(E["note"],55,127)
                result=capture(engine,6)
                assert result["peak"] and not result["full_scale"],(kind,scene,values,"extreme output")
                corners.append({"macros":values,"pcm":result})
            assert engine.event(E["panic"]) and not any(engine.render(8192))
            assert engine.event(E["reset"]) and not any(engine.render(8192))
            assert engine.event(E["note"],48,100) and any(engine.render(8192))
            assert engine.event(E["panic"]) and not any(engine.render(8192))
            assert engine.state()["overflows"]==engine.state()["rejected"]==0
            scenes.append({"scene":name,"normal":normal,"corners":corners})
        # About 44 seconds of continuous engine callbacks, with bounded,
        # deterministic performer interventions every ~5.9 seconds. For
        # clocks/ecology do not repeatedly reset populations or transport.
        engine.reset();assert engine.event(E["note"],48,100)
        duration=[]
        for block in range(8):
            for i in range(3):
                assert engine.event(E["parameter"],i,(block*37+i*43)%128)
            if kind not in (1,2) and block:
                assert engine.event(E["note"],48+block,90)
            result=capture(engine,32)
            assert not result["full_scale"],(kind,block,"extended full scale")
            duration.append(result)
        assert any(x["peak"] for x in duration),(kind,"extended silence")
        assert engine.event(E["panic"]) and not any(engine.render(8192))
        assert engine.state()["overflows"]==engine.state()["rejected"]==0
        rows.append({"instrument":info["name"],"scenes":scenes,"extended":duration})
        print(f"ACTUAL_CORE_STRESS_PASS {kind} {info['name']} {len(scenes)} scenes",flush=True)
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_text(json.dumps({"status":"PASS","source_revision":revision,
        "scope":"actual native adapter PCM; original digital gain; short-window mean is not a DC-bias proof; internal limiter counts not measured",
        "sample_rate":44100,"rows":rows},indent=2)+"\n",encoding="utf-8")
if __name__=="__main__":main()
