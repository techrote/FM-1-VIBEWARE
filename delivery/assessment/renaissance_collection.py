#!/usr/bin/env python3
"""Assemble only exact, independently repeat-built and model-qualified images."""
import argparse, hashlib, json, os, shutil, subprocess, sys, zipfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"platform/assessment"))
from renaissance_specs import CANDIDATES
from dependencies import DINGHY, MFLASHER, EMU, TC_SHA, SDK_REV, SDK_FILES, digest
from verify_renaissance_collection import verify_archive, verify_desktop, require

def load(path):
    return json.loads(path.read_text(encoding="utf-8"))

def write(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(json.dumps(data,indent=2)+"\n",encoding="utf-8")

def cp(src,dest):
    dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,dest)

def git(*args):
    return subprocess.check_output(["git","-C",str(ROOT),*args])

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("firmware","failures","native","windows","linux","desktop-evidence","browser","output"):
        p.add_argument("--"+key,type=Path,required=True)
    a=p.parse_args()
    head=git("rev-parse","HEAD").decode().strip()
    tree=git("rev-parse","HEAD^{tree}").decode().strip()
    require(not git("status","--porcelain","--untracked-files=no"),"tracked source dirty")
    out=a.output.resolve()
    require(not out.exists(),"collection destination exists")
    out.mkdir(parents=True)
    # Native parity must already have passed; verify all three source and PCM
    # receipts again after download instead of inferring provenance from names.
    native_rows=[]
    for path in sorted(a.native.glob("*/receipt.json")):
        row=load(path)
        require(row["status"]=="PASS" and row["source_revision"]==head,"native revision/status mismatch")
        require(not row["source_dirty"],"native source was dirty")
        for rel,sha in row["source_sha256"].items():
            require(hashlib.sha256(git("show",head+":"+rel)).hexdigest()==sha,"native source mismatch: "+rel)
        require(len(row["audio"])==53,"native gallery incomplete")
        for rel,rec in row["audio"].items():
            require(digest(path.parent/rel)==rec["sha256"],"native WAV mismatch: "+rel)
        native_rows.append(row)
        cp(path,out/"evidence/native"/(path.parent.name+".json"))
    require(len(native_rows)==3,"three native compiler/platform receipts required")
    base=native_rows[0]
    require(all(r["source_sha256"]==base["source_sha256"] and
                {k:v["sha256"] for k,v in r["audio"].items()}=={k:v["sha256"] for k,v in base["audio"].items()} for r in native_rows),"native source/PCM evidence differs")
    for desktop in (a.windows,a.linux):
        verify_desktop(desktop,head,ROOT)
    stress_paths=sorted(a.desktop_evidence.rglob("actual-core-stress.json"))
    require(len(stress_paths)==2,"missing Windows/Linux actual-core stress receipts")
    for path in stress_paths:
        stress=load(path)
        require(stress["status"]=="PASS" and stress["source_revision"]==head and len(stress["rows"])==8,
                "desktop stress identity/status mismatch")
    shutil.copytree(a.windows,out/"desktop-windows")
    shutil.copytree(a.desktop_evidence,out/"evidence/desktop")
    shutil.copytree(a.browser,out/"evidence/browser")
    receipts=[]; excluded=[]; source_build=None
    for name,(label,code,kind,sources) in CANDIDATES.items():
        job=a.firmware/("renaissance-firmware-"+name)
        if not job.is_dir():
            failure=a.failures/("renaissance-qualification-failure-"+name)
            reasons=[]
            if failure.is_dir():
                for summary in failure.rglob("build-summary.json"):
                    reasons.extend(str(v) for v in load(summary).get("failures",{}).values())
                for log in failure.rglob("*.log"):
                    cp(log,out/"evidence/excluded"/name/log.relative_to(failure))
                for report in failure.rglob("*.json"):
                    cp(report,out/"evidence/excluded"/name/report.relative_to(failure))
            excluded.append({"instrument":name,"reason":"; ".join(reasons) or "No successful exact-package qualification artifact; inspect CI job and retained diagnostic evidence."})
            continue
        build=job/"assessment-build"
        record_dir=job/"virtual-evidence"/name
        summary=load(build/"build-summary.json")
        require(summary["source_commit"]==head and not summary["failures"] and len(summary["candidates"])==1,
                name+": build summary mismatch")
        m=summary["candidates"][0]
        require(m==load(build/name/"manifest.json"),name+": manifest differs from summary")
        require(m["source_commit"]==head and m["source_tree"]==tree and m["instrument"]==name and
                m["engine_kind"]==kind and m["filename"]==label+".fwsc",name+": wrong candidate identity")
        require(m["dinghy_commit"]==DINGHY and m["mflasher_commit"]==MFLASHER and
                m["compiler_archive_sha256"]==TC_SHA and m["sdk_commit"]==SDK_REV and
                m["sdk_files_sha256"]==SDK_FILES,name+": dependency mismatch")
        require(m["target_build"]=="PASS" and m["package_checks"]=="PASS",name+": build gate failed")
        for rel,sha in m["engine_sources"].items():
            require(sha==hashlib.sha256(git("show",head+":instruments/"+rel)).hexdigest(),name+": engine source mismatch")
        require(set(m["engine_sources"])==set(sources),name+": engine source set mismatch")
        for file,key in ((m["filename"],"package_sha256"),(name+".app.bin","app_sha256"),(name+".elf","elf_sha256")):
            require(digest(build/name/file)==m[key],name+": changed "+file)
        repeat=load(build/"reproducibility.json")
        require(repeat["status"]=="PASS" and repeat["source_commit"]==head and
                repeat["checks"]==[{"instrument":name,"package_sha256":m["package_sha256"],"result":"IDENTICAL"}],
                name+": repeat-build evidence mismatch")
        verify=load(build/name/"package-verification.json")
        require(verify["package_sha256"]==m["package_sha256"] and verify["identity"]==m["identity"] and
                verify["python_app_layout"]=="PASS" and verify["wrong_key_rejection"]=="PASS" and
                verify["boot_and_factory_preservation_simulation"]=="PASS" and
                verify["upstream_mflasher_commit"]==MFLASHER and verify["upstream_mflasher_check"],
                name+": independent package evidence mismatch")
        q=load(record_dir/"qualification.json")
        require(q["status"]=="PASS" and q["source_commit"]==head and q["instrument"]==name and
                q["emulator_commit"]==EMU and all(q[k]==m[k] for k in ("package_sha256","app_sha256","elf_sha256")),
                name+": model execution identity/status mismatch")
        expected={"boot","normal","repeat","alternate-flash","controls-extreme","recovery","recovery-repeat","midi"}
        require(set(q["cases"])==expected,name+": missing model cases")
        for case,report in q["cases"].items():
            wav=record_dir/case/"output.wav"
            require(digest(wav)==report["pcm"]["wav_sha256"] and
                    report["executed_app_sha256"]==m["app_sha256"],name+": captured image or PCM mismatch")
            require(digest(record_dir/case/"package.xip.bin")==report["executed_xip_sha256"],name+": XIP mismatch")
            require(report["renaissance_callback"]["callback_within_model_period"] and
                    not report["callback"]["vw_audio_over_budget"],name+": callback budget failure")
        cp(build/name/m["filename"],out/m["filename"])
        # Keep application bytes only in restricted CI evidence, not the owner
        # install directory; the complete source and verified package accompany it.
        cp(record_dir/"normal/output.wav",out/"gallery"/(label+".wav"))
        for path in (build/name/"package-verification.json",build/name/"manifest.json",
                     build/name/"size.txt",build/"reproducibility.json",record_dir/"qualification.json",
                     build/"hardware-runtime-gcc.txt",build/"hardware-runtime-clang.txt"):
            cp(path,out/"evidence/firmware"/name/path.name)
        for case in ("normal","controls-extreme"):
            cp(record_dir/case/"work/lcd_1200.bmp",out/"evidence/firmware"/name/(case+"-lcd.bmp"))
        receipts.append(dict(m,virtual_target="PASS",physical_boot_audio_controls_timing="NOT RUN"))
        if source_build is None: source_build=build
        else:
            require(digest(build/"corresponding-source/FM-1-VIBEWARE-source.tar.gz")==
                    digest(source_build/"corresponding-source/FM-1-VIBEWARE-source.tar.gz"),"source archive differs between jobs")
    require(receipts,"no qualified package; no owner collection")
    shutil.copytree(source_build/"corresponding-source",out/"source")
    shutil.copytree(source_build/"LICENSES",out/"LICENSES")
    cp(source_build/"NOTICES.txt",out/"NOTICES.txt")
    guide=(ROOT/"delivery/assessment/RENAISSANCE-OWNER-GUIDE.md").read_text(encoding="utf-8")
    (out/"OWNER-GUIDE.md").write_text(guide.replace("{{SOURCE_COMMIT}}",head),encoding="utf-8")
    filenames="\n".join(m["filename"] for m in receipts)
    (out/"START-HERE.txt").write_text(
        "FM-1 VIBEWARE Renaissance Assessment 002 — Draft/HOLD\n\n"
        "Read OWNER-GUIDE.md first. Confirm the independent REC recovery route and retain a whole-flash backup.\n"
        "Use only M-Flasher Install firmware (.fwsc), with the verified bootloader-preserving layout.\n"
        "Never override model, integrity, key or layout refusals. Start with low MASTER; PLAY sounds, HOME mutes.\n"
        "Windows audition: desktop-windows/START.cmd (Python 3.12+, no compiler).\n\n"
        "Included qualified candidates:\n"+filenames+"\n\n"
        "Excluded instruments, if any, are recorded in manifest.json. Physical acceptance NOT RUN.\n",
        encoding="utf-8")
    write(out/"manifest.json",{"mission":"INSTRUMENT-RENAISSANCE-DELIVERY-001","source_commit":head,
          "source_tree":tree,"candidates":receipts,"excluded":excluded,
          "physical_acceptance":"NOT RUN","workflow_run_url":
          os.environ.get("GITHUB_SERVER_URL","https://github.com")+"/"+os.environ.get("GITHUB_REPOSITORY","techrote/FM-1-VIBEWARE")+
          "/actions/runs/"+os.environ.get("GITHUB_RUN_ID","")})
    files=sorted(p for p in out.rglob("*") if p.is_file())
    (out/"SHA256SUMS").write_text("".join(digest(p)+"  "+p.relative_to(out).as_posix()+"\n" for p in files),encoding="utf-8")
    archive=out.with_suffix(".zip")
    with zipfile.ZipFile(archive,"w",zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for path in sorted(out.rglob("*")):
            if path.is_file(): z.write(path,path.relative_to(out).as_posix())
    verify_archive(archive,ROOT)
    print(json.dumps({"archive":str(archive),"sha256":digest(archive),"source_commit":head,
                      "included":len(receipts),"excluded":excluded},indent=2))
if __name__=="__main__":main()
