#!/usr/bin/env python3
"""Stage corresponding source, then assemble only qualified assessment artifacts."""
import argparse, hashlib, json, os, shutil, subprocess, sys, tarfile, zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"platform/assessment"))
from dependencies import DINGHY,MFLASHER,EMU,TC_URL,TC_SHA,SDK_TAG,SDK_FILES,CANDIDATES,digest,run

def require(ok,why):
 if not ok: raise ValueError(why)
def stage(build,deps):
 build.mkdir(parents=True,exist_ok=True)
 source=build/"corresponding-source"
 source.mkdir(exist_ok=True)
 head=run(["git","-C",ROOT,"rev-parse","HEAD"]).strip()
 run(["git","-C",ROOT,"archive","--format=tar.gz","-o",source/"FM-1-VIBEWARE-source.tar.gz",head])
 # Do not redistribute Dinghy's separately reserved logo artwork.
 run(["git","-C",deps/"dinghy","archive","--format=tar.gz","-o",source/"Dinghy-source.tar.gz",DINGHY,
      "firmware","tools","tests","build.sh","LICENSE","LICENSING.md","README.md","assets/fonts"])
 sdk=deps/"sdk"
 sdk_dest=source/"JieLi-SDK-inputs"
 for rel in ["LICENSE",*("cpu/wl82/tools/"+p for p in SDK_FILES)]:
  target=sdk_dest/rel
  target.parent.mkdir(parents=True,exist_ok=True)
  shutil.copyfile(sdk/rel,target)
 license_dir=build/"LICENSES"
 license_dir.mkdir(exist_ok=True)
 for original,label in [(deps/"dinghy/LICENSE","GPL-3.0-only.txt"),
   (deps/"dinghy/assets/fonts/Terminus-LICENSE.txt","Terminus-OFL-1.1.txt"),
   (deps/"dinghy/firmware/src/screen_mirror/LICENSE","screen-mirror-MIT.txt"),
   (sdk/"LICENSE","JieLi-Apache-2.0.txt")]:
  shutil.copyfile(original,license_dir/label)
 sdk_revision=run(["git","-C",sdk,"rev-parse","HEAD"]).strip()
 inputs={"source_commit":head,"dinghy_commit":DINGHY,"mflasher_commit":MFLASHER,
   "emulator_commit":EMU,"toolchain_url":TC_URL,"toolchain_sha256":TC_SHA,
   "sdk_tag":SDK_TAG,"sdk_commit":sdk_revision,"sdk_files_sha256":SDK_FILES}
 (source/"BUILD-INPUTS.json").write_text(json.dumps(inputs,indent=2)+"\n")
 (build/"NOTICES.txt").write_text(
  "FM-1 VIBEWARE owner-assessment candidate distribution\n\n"
  "The compiled runtime incorporates Dinghy/Felucca/SLOOP GPL-3.0-only code. "
  "These combined assessment firmwares and their corresponding source are distributed "
  "under GPL-3.0-only, with the included OFL/MIT/Apache components under their stated "
  "licenses. Exact corresponding source accompanies this bundle. The "
  "VIBEWARE source archive contains the original instrument code, explicit "
  "runtime patch, build scripts, package verification and assessment tests. "
  "This delivery does not add a repository-wide license declaration.\n\n"
  "Dinghy source pin: "+DINGHY+"\n"
  "Runtime authors and lineage: see Dinghy LICENSING.md in the source archive. "
  "Terminus font: SIL OFL 1.1. Screen mirror: MIT. Three unmodified JieLi SDK "
  "packaging inputs: Apache-2.0. License texts are in LICENSES. Dinghy's "
  "separately reserved logo artwork is excluded.\n\n"
  "No M-VAVE stock firmware, owner backup, account credential, device-specific "
  "factory data or owner-specific key is included. The key 0x980F is the "
  "standard compatibility value in the pinned upstream projects.\n\n"
  "Release status: owner-assessment candidate. Physical owner acceptance is pending.\n")
 print("Source and notices staged for "+head)

def assemble(build,virtual,evidence,out):
 summary=json.loads((build/"build-summary.json").read_text())
 require(not summary["failures"],"failed production candidate")
 head=summary["source_commit"]
 repeat=json.loads((build/"reproducibility.json").read_text())
 require(repeat["status"]=="PASS" and repeat["source_commit"]==head,"repeat-build qualification missing")
 manifests=summary["candidates"]
 require({m["instrument"] for m in manifests}==set(CANDIDATES),"incomplete selected portfolio")
 require(not out.exists(),"bundle destination already exists")
 (out/"firmware").mkdir(parents=True)
 (out/"evidence").mkdir()
 receipts=[]
 for m in manifests:
  name=m["instrument"]
  original=build/name/m["filename"]
  require(digest(original)==m["package_sha256"],"changed firmware bytes")
  record=json.loads((virtual/name/"qualification.json").read_text())
  require(record["status"]=="PASS" and record["source_commit"]==head and
          record["package_sha256"]==m["package_sha256"],"qualification identity/status mismatch")
  shutil.copyfile(original,out/"firmware"/m["filename"])
  receipt=dict(m,virtual_target="PASS",physical_boot_audio_controls_timing="NOT RUN")
  receipt["virtual_qualification"]=record
  receipts.append(receipt)
  shutil.copyfile(build/name/"package-verification.json",out/"evidence"/(name+"-package.json"))
  shutil.copyfile(virtual/name/"qualification.json",out/"evidence"/(name+"-virtual.json"))
  shutil.copyfile(build/name/"size.txt",out/"evidence"/(name+"-size.txt"))
 shutil.copyfile(build/"reproducibility.json",out/"evidence"/"reproducibility.json")
 for cc in ("gcc","clang"):
  shutil.copyfile(build/("hardware-runtime-"+cc+".txt"),out/"evidence"/("hardware-runtime-"+cc+".txt"))
 for p in sorted(evidence.glob("*.json")): shutil.copyfile(p,out/"evidence"/p.name)
 baseline=ROOT/"qualification/owner_assessment_dsp/ecophon_dc_baseline.json"
 if baseline.exists(): shutil.copyfile(baseline,out/"evidence"/baseline.name)
 shutil.copytree(build/"corresponding-source",out/"source")
 shutil.copytree(build/"LICENSES",out/"LICENSES")
 shutil.copyfile(build/"NOTICES.txt",out/"NOTICES.txt")
 guide=(ROOT/"delivery/assessment/OWNER-GUIDE.md").read_text().replace("{{SOURCE_COMMIT}}",head)
 (out/"OWNER-GUIDE.md").write_text(guide)
 (out/"START-HERE.txt").write_text(
  "FM-1 VIBEWARE OWNER ASSESSMENT\n\n"
  "1. Read OWNER-GUIDE.md (or open it as text).\n"
  "2. Verify your m-bootloader REC recovery path and make a whole-flash backup in M-Flasher.\n"
  "3. Use M-Flasher > Install firmware (.fwsc), selecting the numbered firmware files.\n"
  "4. Try Reference, Grimoire, Chronomorph, then Ecophon.\n"
  "5. PLAY starts sound; use low MASTER initially. HOME mutes.\n\n"
  "Source: "+head+"\n"
  "Build/package/virtual checks passed. Physical owner acceptance is pending.\n"
  "No development toolchain or command-line flasher is needed for assessment.\n")
 result={"mission":"OWNER-ASSESSMENT-READINESS-001","source_commit":head,"candidates":receipts,
  "assessment_order":list(CANDIDATES),"physical_acceptance":"NOT RUN",
  "workflow_run_url":os.environ.get("GITHUB_SERVER_URL","https://github.com")+"/"+
    os.environ.get("GITHUB_REPOSITORY","techrote/FM-1-VIBEWARE")+"/actions/runs/"+os.environ.get("GITHUB_RUN_ID","")}
 (out/"manifest.json").write_text(json.dumps(result,indent=2)+"\n")
 (out/"REBUILD.txt").write_text(
  "Rebuild from the exact source commit named in manifest.json:\n"
  "git clone https://github.com/techrote/FM-1-VIBEWARE.git\n"
  "cd FM-1-VIBEWARE\n"
  "git checkout --detach "+head+"\n"
  "python3 platform/assessment/build.py --deps /tmp/fm1-deps --output /tmp/fm1-build\n"
  "The workflow .github/workflows/owner-assessment.yml records the matching host, "
  "package, virtual and bundle commands. Dependencies and all three SDK files "
  "are pinned and verified. Complete source snapshots and notices are in source/ "
  "and LICENSES/. The workflow never flashes hardware.\n")
 files=sorted(p for p in out.rglob("*") if p.is_file())
 sums="".join(digest(p)+"  "+p.relative_to(out).as_posix()+"\n" for p in files)
 (out/"SHA256SUMS").write_text(sums)
 archive=out.with_suffix(".zip")
 with zipfile.ZipFile(archive,"w",zipfile.ZIP_DEFLATED,compresslevel=9) as z:
  for p in sorted(out.rglob("*")):
   if p.is_file(): z.write(p,p.relative_to(out).as_posix())
 # Inspect the delivered ZIP independently of the source directories.
 with zipfile.ZipFile(archive) as z:
  require(z.testzip() is None,"ZIP CRC failure")
  for line in sums.splitlines():
   expected,path=line.split("  ",1)
   require(hashlib.sha256(z.read(path)).hexdigest()==expected,"archive digest mismatch: "+path)
  require(len([n for n in z.namelist() if n.endswith(".fwsc")])==4,"wrong firmware count")
 print(json.dumps({"bundle":str(archive),"sha256":digest(archive),"source_commit":head,
                   "files":len(files)+1,"candidates":len(receipts)},indent=2))
def main():
 p=argparse.ArgumentParser()
 s=p.add_subparsers(dest="command",required=True)
 x=s.add_parser("stage")
 x.add_argument("--build",type=Path,required=True)
 x.add_argument("--deps",type=Path,required=True)
 x=s.add_parser("assemble")
 x.add_argument("--build",type=Path,required=True)
 x.add_argument("--virtual",type=Path,required=True)
 x.add_argument("--evidence",type=Path,required=True)
 x.add_argument("--output",type=Path,required=True)
 a=p.parse_args()
 if a.command=="stage": stage(a.build.resolve(),a.deps.resolve())
 else: assemble(a.build.resolve(),a.virtual.resolve(),a.evidence.resolve(),a.output.resolve())
if __name__=="__main__": main()
