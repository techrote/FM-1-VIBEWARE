#!/usr/bin/env python3
"""Execute actual .fwsc assessment packages on both virtual FM-1 flash parts."""
import argparse, array, json, math, os, re, subprocess, sys, time, wave
from pathlib import Path
from dependencies import ROOT, EMU, run, checkout, digest
from renaissance_specs import CANDIDATES
sys.path.insert(0, str(ROOT / 'platform/renaissance'))
from target_evidence import COUNTERS, case_evidence, resource_evidence
BASE = "600-700:N5,900-950:PLAY,2800-2850:PLAY,3600-3650:HOME"
# Use the actual FM-1 panel names recognized by the pinned model.
STRESS = ("600-700:N5,900-950:PLAY,1300:K1:+127,1450:K2:-127,1600:K3:+127,"
          "1800-1850:SCL,2000-2050:GLO,2200-2250:EDIT,2400:K1:-127,"
          "2550:K2:+127,2700:K3:-127,2900-2950:PLAY,3200-3250:N0,3600-3650:HOME")
RECOVERY = ("600-700:N5,900-950:PLAY,1500-1550:HOME,2300-2400:N5,"
            "3000-3050:ENV,3500-3550:PLAY,4200-4250:HOME")
MIDI = ("600:midi:903464,1000:midi:903464,1300:midi:b0107f,1500:midi:b01100,"
        "1700:midi:b0127f,1800:midi:903464,2000:midi:b07800,2600:midi:903964,"
        "3150:midi:803900,3400:midi:903900,3600:midi:b07b00")
METRICS = ["vw_audio_callback_count", "vw_audio_last_us", "vw_audio_worst_us", "vw_audio_over_budget"]
def require(ok, reason):
 if not ok: raise ValueError(reason)
def pcm(path, sounding):
 with wave.open(str(path), "rb") as w:
  require((w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,44100),"WAV format")
  frames=w.getnframes()
  raw=w.readframes(frames)
 require(frames>=(4*44100 if sounding else 44100),"truncated capture")
 samples=array.array("h",raw)
 if sys.byteorder!="little": samples.byteswap()
 left=samples[::2]
 require(left==samples[1::2],"stereo channels disagree")
 if sounding:
  require(any(left),"expected sound missing")
  require(not any(left[-22050:]),"HOME did not leave a silent final 500 ms")
 else: require(not any(left),"startup was not silent")
 peak=max((abs(x) for x in left),default=0)
 require(peak<32767,"full-scale output")
 return {"frames":frames,"peak_pcm":peak,"rms_pcm":math.sqrt(sum(x*x for x in left)/max(1,len(left))),
         "mean_pcm":sum(left)/max(1,len(left)),"wav_sha256":digest(path)},raw
def parse_dump(text,addresses):
 words={}
 for line in text.splitlines():
  match=re.match(r"\s*(0x[0-9a-f]+): ((?:[0-9a-f]{8}(?: |$))+)",line)
  if match:
   start=int(match.group(1),16)
   for offset,word in enumerate(match.group(2).split()): words[start+offset*4]=int(word,16)
 require(all(addresses[name] in words for name in METRICS),"callback telemetry dump missing")
 data={name:words[addresses[name]] for name in METRICS}
 require(data[METRICS[0]]>0,"audio callback never ran")
 require(data[METRICS[3]]==0,"callback exceeded simulated 256-frame budget")
 return data
def main():
 p=argparse.ArgumentParser()
 p.add_argument("--build",type=Path,required=True)
 p.add_argument("--deps",type=Path,required=True)
 p.add_argument("--output",type=Path,required=True)
 p.add_argument("--instrument",choices=CANDIDATES,required=True)
 a=p.parse_args()
 build,deps,out=a.build.resolve(),a.deps.resolve(),a.output.resolve()
 out.mkdir(parents=True,exist_ok=True)
 name,source=a.instrument,build/a.instrument
 manifest=json.loads((source/"manifest.json").read_text())
 head=run(["git","-C",ROOT,"rev-parse","HEAD"]).strip()
 require(manifest["source_commit"]==head,"build/qualification source mismatch")
 package=source/manifest["filename"]
 require(digest(package)==manifest["package_sha256"],"package checksum changed")
 emu=deps/"fm1-emu"
 checkout("https://github.com/joakimeriksson/fm1-emu.git",EMU,emu)
 run(["rustup","toolchain","install","1.95.0","--profile","minimal"],timeout=300)
 run(["rustup","run","1.95.0","cargo","build","--release","--locked","-p","fm1-emu",
      "--manifest-path",emu/"Cargo.toml"],timeout=900,log=out/"emulator-build.log")
 executable=emu/"target/release/fm1-emu"
 symbols={}
 for line in (source/"symbols.txt").read_text().splitlines():
  parts=line.split()
  if len(parts)>=3 and parts[-1] in (*METRICS, *COUNTERS): symbols[parts[-1]]=int(parts[0],16)
 require(set(symbols)==set((*METRICS, *COUNTERS)),"compiled telemetry symbols absent")
 low,high=min(symbols.values()),max(symbols.values())
 require(high-low<16384,"telemetry symbols unexpectedly dispersed")
 symbol_text=(source/"symbols.txt").read_text()
 resources=resource_evidence((source/"size.txt").read_text(),symbol_text)
 cases=[("boot","p25q80","",2000,False),
        ("normal","p25q80",BASE,4500,True),
        ("repeat","p25q80",BASE,4500,True),
        ("alternate-flash","uc25hq80",BASE,4500,True),
        ("controls-extreme","p25q80",STRESS.replace("2000-2050:GLO","1900-1950:REC,2000-2050:GLO").replace("2550:K2:+127","2500-2550:SEQ,2550:K2:+127") if name=="grimoire" else STRESS,4500,True),
        ("recovery","p25q80",RECOVERY,5200,True),
        ("recovery-repeat","p25q80",RECOVERY,5200,True),
        ("midi","p25q80",MIDI,4500,True)]
 reports,captures={},{}
 for case,flash,keys,ms,sounding in cases:
  work=out/case
  (work/"work").mkdir(parents=True)
  wav=work/"output.wav"
  command=[str(executable),"--fwsc",str(package),"--ms",str(ms),"--flash-chip",flash,
           "--wav",str(wav),"--snap","1200","--dump",hex(low),str((high-low)//4+1),"--quiet"]
  if keys: command+=["--keys",keys]
  env=dict(os.environ,FM1_LCD_TIMED="1",FM1_FWSC_XIP=str(work/"package.xip.bin"))
  env.pop("FM1_STRICT",None)
  start=time.monotonic()
  process=subprocess.run(command,cwd=work,env=env,stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT,text=True,timeout=720)
  (work/"run.log").write_text(process.stdout)
  print(process.stdout,flush=True)
  require(process.returncode==0,case+" target halted or failed")
  metrics,raw=pcm(wav,sounding)
  telemetry=parse_dump(process.stdout,symbols)
  target=case_evidence(process.stdout,symbol_text)
  counters=target["counter_values"]
  require(target["callback_within_model_period"], "actual Renaissance callback exceeds modeled period")
  require(counters["target_input_rejected"]==0,"valid input rejected")
  if sounding:
   require(counters["target_events_processed"]>0 and counters["target_audio_peak"]>0,"target did not process sounding events")
  app_path=source/(name+".app.bin")
  require(digest(app_path)==manifest["app_sha256"],"linked app identity changed")
  app=app_path.read_bytes()
  xip=(work/"package.xip.bin").read_bytes()
  require(xip[0x120:0x120+len(app)]==app,"executed package code differs from linked app")
  require((work/"work/lcd_1200.bmp").is_file(),"timed LCD snapshot missing")
  captures[case]=raw
  reports[case]={"flash_part":flash,"emulated_ms":ms,"host_elapsed_s":time.monotonic()-start,
                "pcm":metrics,"callback":telemetry,"renaissance_callback":target,
                "executed_app_sha256":manifest["app_sha256"],"executed_xip_sha256":digest(work/"package.xip.bin"),
                "command":command}
  (out/"progress.json").write_text(json.dumps(reports,indent=2)+"\n")
 require(captures["normal"]==captures["repeat"],"non-deterministic same-package playback")
 require(captures["normal"]==captures["alternate-flash"],"flash-model PCM mismatch")
 require(captures["normal"]!=captures["controls-extreme"],"controls did not change PCM")
 require(captures["recovery"]==captures["recovery-repeat"],"nondeterministic recovery sequence")
 def window(raw,ms,begin,end):
  frames=len(raw)//4; offset=ms-frames*1000/44100
  lo=max(0,int((begin-offset)*44.1)); hi=int((end-offset)*44.1)
  require(0<=lo<hi<=frames,"invalid observation window")
  return raw[lo*4:hi*4]
 rec=captures["recovery"]
 require(not any(window(rec,5200,1750,2200)),"HOME failed before fresh note")
 require(any(window(rec,5200,2280,2850)),"fresh panel note after HOME silent")
 require(not any(window(rec,5200,3200,3400)),"ENV restore not silent")
 require(any(window(rec,5200,3480,4100)),"PLAY after factory restore silent")
 midi=captures["midi"]
 require(not any(window(midi,4500,2200,2550)),"MIDI panic not silent")
 require(any(window(midi,4500,2575,3140)),"MIDI fresh-note recovery silent")
 result={"source_commit":head,"instrument":name,"package_sha256":digest(package),
         "emulator_commit":EMU,"emulator_binary_sha256":digest(executable),
         "app_sha256":manifest["app_sha256"],"elf_sha256":manifest["elf_sha256"],
         "linked_resources":resources,"cases":reports,"status":"PASS",
         "scope":"actual packaged AC791N code on virtual hardware; timed LCD",
         "timing_limit":"Instruction timing model; callback excludes rest of ISR and is not physical CPU qualification.",
         "physical_acceptance":"NOT RUN"}
 (out/"qualification.json").write_text(json.dumps(result,indent=2)+"\n")
 print(json.dumps(result,indent=2))
if __name__=="__main__": main()
