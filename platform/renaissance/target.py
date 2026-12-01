#!/usr/bin/env python3
"""Pinned pi32v2 builds and actual FM-1 emulator qualification, never flash images."""
import argparse, hashlib, io, json, os, shutil, struct, subprocess, tarfile, urllib.request, wave
from pathlib import Path
from target_evidence import dump_args,case_evidence,resource_evidence
ROOT=Path(__file__).resolve().parents[2]
DINGHY="92f17b28f2d05f2f78fd1b160b58475d518902c8"
EMU="736aded65c8e2e9d652cf595fca248734483a877"
TC_SHA="cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990"
TC_URL="https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.5-2/pi32v2-llvm-23.1.5-2-linux-x64.tar.xz"
SPECS={
 "xenoresonator":(0,["xenoresonator/xeno_m2.c"]),
 "chronomorph":(1,["chronomorph/chrono_m2.c"]),
 "ecophon":(2,["ecophon/eco_m2.c"]),
 "grimoire":(3,["grimoire/orbit_m2.c"]),
 "voxform":(6,["voxform/voxform.c","voxform/mouth.c"]),
 "chimeravox":(7,["voxform/voxform.c","voxform/mouth.c","chimeravox/renaissance.c"]),
 "ferrophase":(4,["ferrophase/ferrophase.c"]),
 "reservoir":(5,["reservoir/reservoir.c"]),
}
def call(cmd,log=None,cwd=None,env=None,timeout=1200):
    r=subprocess.run(list(map(str,cmd)),cwd=cwd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=timeout)
    if log:log.write_text(r.stdout,encoding="utf-8")
    if r.returncode:raise RuntimeError(f"exit {r.returncode}: {cmd}\n{r.stdout[-12000:]}")
    return r.stdout
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def source_identity(name):
    paths=["platform/renaissance/app.c","platform/renaissance/engine.h","platform/renaissance/runtime.h",
           "platform/emulator/rate.h","platform/emulator/elf_xip.py","platform/renaissance/target.py",
           "platform/renaissance/target_evidence.py"]
    for source in SPECS[name][1]:
        paths.extend(["instruments/"+source,"instruments/"+source[:-2]+".h"])
    return {p:sha(ROOT/p) for p in sorted(set(paths))}
def checkout(url,path,pin):
    if not (path/".git").exists():
        path.mkdir(parents=True,exist_ok=True);call(["git","init",path])
        call(["git","-C",path,"remote","add","origin",url])
        call(["git","-C",path,"fetch","--depth=1","origin",pin])
        call(["git","-C",path,"checkout","--detach","FETCH_HEAD"])
    assert call(["git","-C",path,"rev-parse","HEAD"]).strip()==pin
    assert not call(["git","-C",path,"status","--porcelain","--untracked-files=normal"]),"modified pinned dependency"
def toolchain(cache):
    archive=cache/"tc.tar.xz";tc=cache/"tc"
    if not archive.exists():
        with urllib.request.urlopen(TC_URL,timeout=180) as src,archive.open("wb") as dst:shutil.copyfileobj(src,dst)
    assert sha(archive)==TC_SHA,"compiler archive identity"
    if not (tc/"bin/clang").exists():
        tc.mkdir(exist_ok=True)
        call(["tar","-xJf",archive,"-C",tc,"--strip-components=1"])
    return tc/"bin"
def audio(path):
    with wave.open(str(path),"rb") as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,44100)
        frames=w.getnframes();raw=w.readframes(frames)
    pcm=struct.unpack("<%dh"%(len(raw)//2),raw)
    assert frames>=44100*4,"truncated capture"
    assert any(pcm),"silent actual target"
    assert not any(pcm[-44100:]),"last 500 ms not silent"
    return {"sha256":sha(path),"frames":frames,"peak":max(map(abs,pcm)),"rms":(sum(x*x for x in pcm)/len(pcm))**.5,"silent_tail_frames":22050},raw
def build(name,cache,out,tc):
    kind,sources=SPECS[name];dinghy=cache/"dinghy";work=cache/("build-"+name)
    work.mkdir(parents=True,exist_ok=True)
    flags=["-target","pi32v2","-mcpu=ac791n","-Os","-ffunction-sections","-fno-builtin"]
    includes=["-I"+str(dinghy/p) for p in ["firmware/hal","firmware/src","firmware/gen"]]
    includes += ["-I"+str(ROOT/p) for p in ["platform/renaissance","platform/emulator","platform/emulator/include"]]
    app=work/"app.o"
    call([tc/"clang",*flags,"-Wall","-Wno-unused-function",*includes,
          '-DAPP_VER="renaissance"','-DFELUCCA_ID="FM-1_990"',f"-DREN_KIND={kind}",
          "-c",ROOT/"platform/renaissance/app.c","-o",app],out/"app-compile.log")
    objects=[app]
    for i,source in enumerate(sources):
        obj=work/(f"core-{i}.o");objects.append(obj)
        call([tc/"clang",*flags,"-ffreestanding","-Wall","-Wextra","-Werror",*includes,
              "-c",ROOT/"instruments"/source,"-o",obj],out/(f"core-{i}-compile.log"))
    for source in ["firmware/crt0.S","firmware/hal/fm1_vec.S","firmware/hal/fm1_isr.S"]:
        obj=work/(Path(source).stem+".o");objects.append(obj)
        call([tc/"clang","-target","pi32v2","-mcpu=ac791n","-c",dinghy/source,"-o",obj])
    elf=work/(name+".elf");image=work/(name+".xip.bin")
    call([tc/"ld.lld","--gc-sections","-e","_start","-T",dinghy/"firmware/app.ld",
          "-Map="+str(out/"target.map"),*objects,"-o",elf],out/"link.log")
    undefined=call([tc/"llvm-nm","-u",elf],out/"undefined.txt");assert not undefined.strip()
    call([tc/"llvm-size","-A",elf],out/"size.txt")
    call([tc/"llvm-nm","-n",elf],out/"symbols.txt")
    call([tc/"llvm-readelf","-h","-l",elf],out/"elf.txt")
    import sys
    image.unlink(missing_ok=True) # Regenerate only this disposable derived image.
    call([sys.executable,ROOT/"platform/emulator/elf_xip.py",elf,image],out/"image.json")
    resources=resource_evidence((out/"size.txt").read_text(),(out/"symbols.txt").read_text())
    return image,{"elf_sha256":sha(elf),"xip_sha256":sha(image),"xip_bytes":image.stat().st_size,"resources":resources,
                  "core_sources":{p:sha(ROOT/"instruments"/p) for p in sources}}
def execute(name,image,exe,out,cache):
    patterns={
      "panel":"600-700:N5,900-950:PLAY,2800-2850:PLAY,3600-3650:HOME",
      "panel-repeat":"600-700:N5,900-950:PLAY,2800-2850:PLAY,3600-3650:HOME",
      "intervention":"600-700:N5,900-950:PLAY,1700-1750:SCL,2350-2400:EDIT,2800-2850:PLAY,3600-3650:HOME",
      "midi":"600:midi:903464,1000:midi:903464,1800:midi:903464,2000:midi:b07800,2600:midi:903964,3150:midi:803900,3400:midi:903900,3600:midi:b07b00",
      "midi-controls":"600:midi:903464,1000:midi:903464,1300:midi:b0107f,1500:midi:b01100,1700:midi:b0127f,1800:midi:903464,2000:midi:b07800,2600:midi:903964,3150:midi:803900,3400:midi:903900,3600:midi:b07b00",
    }
    rows={};raws={};env=os.environ.copy();env["FM1_LCD_TIMED"]="1";env.pop("FM1_STRICT",None)
    symbols_text=(out/"symbols.txt").read_text()
    for case,keys in patterns.items():
        run=cache/(name+"-"+case);run.mkdir(exist_ok=True)
        (run/"work").mkdir(exist_ok=True)
        wav=out/(case+".wav")
        current_env=env.copy()
        snapshots=["--snap","1200,2400"] if case=="panel" else []
        log=call([exe,"--bin",image,"--entry","0x02000120","--ms","4500","--keys",keys,
              "--flash-chip","p25q80","--wav",wav,*snapshots,*dump_args(symbols_text),"--quiet"],out/(case+".log"),cwd=run,env=current_env,timeout=600)
        rows[case],raws[case]=audio(wav)
        rows[case]["model_evidence"]=case_evidence(log,symbols_text)
        counters=rows[case]["model_evidence"]["counter_values"]
        assert counters["target_input_rejected"]==0,"valid target performance was rejected"
        assert counters["target_events_processed"]>0,"target did not process performance events"
        if case.startswith("midi"):
            assert counters["target_events_processed"] >= (9 if case=="midi-controls" else 6),"MIDI notes, releases or macro events missing"
        assert counters["target_audio_peak"]>0,"target peak telemetry did not observe sound"
        assert rows[case]["model_evidence"]["callback_within_model_period"],"callback exceeded the modeled period"
        if case=="panel":
            for ms in (1200,2400):
                picture=run/"work"/(f"lcd_{ms}.bmp")
                assert picture.exists() and picture.stat().st_size>1000,"missing panel snapshot"
                shutil.copy2(picture,out/picture.name)
    assert raws["panel"]==raws["panel-repeat"],"nondeterministic target panel"
    assert raws["panel"][:44100*4]==raws["intervention"][:44100*4],"matched prefix differs"
    assert raws["panel"][92610*4:132300*4]!=raws["intervention"][92610*4:132300*4],"intervention had no effect"
    def window(raw,begin,end):
        frames=len(raw)//4;offset=4500-frames*1000/44100
        lo=max(0,int((begin-offset)*44.1));hi=int((end-offset)*44.1)
        assert 0<=lo<hi<=frames
        return raw[lo*4:hi*4]
    for case in ("midi","midi-controls"):
        raw=raws[case]
        assert any(window(raw,900,1200)),"MIDI-only first sound missing"
        assert not any(window(raw,2200,2550)),"MIDI CC120 did not mute"
        # Include the fresh strike at 2600 ms: a shortest-decay percussion
        # voice need not sustain until 2900 ms. End before the 3150 release.
        assert any(window(raw,2575,3140)),"MIDI fresh-note recovery missing"
    assert window(raws["midi"],600,1200)==window(raws["midi-controls"],600,1200),"MIDI matched prefix"
    # Both scores retrigger at 1800 ms, after the three live macro edits.
    assert window(raws["midi"],1775,1975)!=window(raws["midi-controls"],1775,1975),"MIDI CC macros had no effect"
    return rows
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--name",choices=SPECS,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--cache",type=Path,required=True)
    p.add_argument("--emulator",type=Path)
    p.add_argument("--build-only",action="store_true")
    args=p.parse_args();out=args.out.resolve();cache=args.cache.resolve()
    out.mkdir(parents=True,exist_ok=True);cache.mkdir(parents=True,exist_ok=True)
    checkout("https://github.com/zvenson/dinghy.git",cache/"dinghy",DINGHY)
    tc=toolchain(cache);compiler=call([tc/"clang","--version"],out/"compiler.txt")
    revision=call(["git","rev-parse","HEAD"],cwd=ROOT).strip()
    dirty=call(["git","status","--porcelain"],cwd=ROOT).splitlines()
    inputs=source_identity(args.name)
    image,identity=build(args.name,cache,out,tc)
    assert source_identity(args.name)==inputs,"source changed while target was compiling"
    identity["source_sha256"]=inputs
    rows={}
    if not args.build_only:
        checkout("https://github.com/joakimeriksson/fm1-emu.git",cache/"emu",EMU)
        if args.emulator:exe=args.emulator.resolve()
        else:
            call(["rustup","toolchain","install","1.95.0","--profile","minimal"],out/"rust-install.log")
            call(["rustup","run","1.95.0","cargo","build","--release","--locked","-p","fm1-emu",
                  "--manifest-path",cache/"emu/Cargo.toml"],out/"emulator-build.log")
            exe=cache/"emu/target/release/fm1-emu"
        version=call([exe,"--version"],out/"emulator.txt")
        identity["emulator_binary_sha256"]=sha(exe)
        identity["emulator_version"]=version
        identity["emulator_build_route"]="supplied executable, source pin separately checked" if args.emulator else "fresh --locked Rust 1.95.0 build from checked pin"
        rows=execute(args.name,image,exe,out,cache)
    receipt={"status":"BUILD_PASS" if args.build_only else "VIRTUAL_TARGET_PASS","instrument":args.name,
        "source_revision":revision,"source_dirty":dirty,"dinghy":DINGHY,"emulator":EMU,"compiler_archive":TC_SHA,
        "compiler":compiler,"identity":identity,"cases":rows,
        "scope":"actual pi32v2 cloud execution; instruction-clock with timed LCD. Strict cost/alignment/cache model NOT RUN; no physical or M-Flasher evidence"}
    (out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(receipt,indent=2))
if __name__=="__main__":main()
