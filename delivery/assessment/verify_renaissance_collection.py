#!/usr/bin/env python3
"""Audit the actual downloaded collection, not merely a producer directory."""
import argparse, hashlib, io, json, re, subprocess, sys, tarfile, tempfile, zipfile
from pathlib import Path, PurePosixPath
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"platform/assessment"))
from renaissance_specs import CANDIDATES
from dependencies import DINGHY, MFLASHER, EMU, TC_SHA, SDK_REV, SDK_FILES
from verify_package import verify

def require(ok,why):
    if not ok: raise ValueError(why)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def git(root,*args):
    return subprocess.check_output(["git","-C",str(root),*args])

def safe(name):
    path=PurePosixPath(name)
    require(not path.is_absolute() and ".." not in path.parts and "\\" not in name and ":" not in name
            and path.as_posix()==name,"unsafe archive member: "+name)

def source_archive(data,root,head):
    expected={}
    for entry in git(root,"ls-tree","-r","-z",head).split(b"\0"):
        if not entry: continue
        meta,name=entry.split(b"\t",1)
        mode,typ,blob=meta.decode().split()
        require(typ=="blob" and mode in ("100644","100755"),"unsupported source-tree entry")
        expected[name.decode()]=(mode,blob)
    actual={}
    with tarfile.open(fileobj=io.BytesIO(data),mode="r:gz") as tar:
        for member in tar:
            if member.isdir(): continue
            safe(member.name)
            require(member.isfile() and member.name not in actual,"invalid source archive entry")
            b=tar.extractfile(member).read()
            blob=hashlib.sha1(b"blob "+str(len(b)).encode()+b"\0"+b).hexdigest()
            mode="100755" if member.mode&0o111 else "100644"
            actual[member.name]=(mode,blob)
    require(actual==expected,"corresponding source does not reproduce exact Git tree")
    return len(actual)

def verify_desktop(root,head,repo):
    manifest=json.loads((root/"FILE_SHA256.json").read_text(encoding="utf-8"))
    revision=json.loads((root/"REVISION.json").read_text(encoding="utf-8"))
    require(manifest["revision"]==revision["revision"]==head,"desktop revision mismatch")
    files={p.relative_to(root).as_posix():p for p in root.rglob("*") if p.is_file()}
    require(set(files)==set(manifest["files"])|{"FILE_SHA256.json"},"desktop file set differs")
    for rel,expected in manifest["files"].items():
        require(sha(files[rel].read_bytes())==expected,"desktop hash mismatch: "+rel)
    for rel,expected in revision["source_sha256"].items():
        require(sha((root/"source"/rel).read_bytes())==expected==sha(git(repo,"show",head+":"+rel)),
                "desktop source differs: "+rel)
    for rel in ("server.py","index.html"):
        require((root/rel).read_bytes()==(root/"source/platform/renaissance/audition"/rel).read_bytes(),
                "desktop executed source differs: "+rel)
    libs=json.loads((root/"lib/manifest.json").read_text(encoding="utf-8"))
    require(len(libs["libraries"])==8,"desktop library count")
    for record in libs["libraries"].values():
        require(sha((root/"lib"/record["file"]).read_bytes())==record["sha256"],"native library differs")
    return len(files)

def verify_archive(path,repo):
    head=git(repo,"rev-parse","HEAD").decode().strip()
    tree=git(repo,"rev-parse","HEAD^{tree}").decode().strip()
    with zipfile.ZipFile(path) as z:
        names=z.namelist()
        require(len(names)==len(set(names)),"duplicate ZIP entry")
        for name in names:safe(name)
        require(z.testzip() is None,"ZIP CRC failure")
        sums={}
        for line in z.read("SHA256SUMS").decode().splitlines():
            digest,rel=line.split("  ",1)
            safe(rel)
            require(re.fullmatch("[0-9a-f]{64}",digest) and rel not in sums,"invalid checksum entry")
            sums[rel]=digest
        require(set(names)==set(sums)|{"SHA256SUMS"},"checksum closure differs from ZIP file set")
        for rel,expected in sums.items():
            require(sha(z.read(rel))==expected,"ZIP SHA256 mismatch: "+rel)
        m=json.loads(z.read("manifest.json"))
        require(m["source_commit"]==head and m["source_tree"]==tree and m["physical_acceptance"]=="NOT RUN",
                "collection source or physical status mismatch")
        included={row["instrument"]:row for row in m["candidates"]}
        excluded={row["instrument"]:row for row in m["excluded"]}
        require(included and not set(included)&set(excluded) and set(included)|set(excluded)==set(CANDIDATES),
                "instrument disposition incomplete")
        require(len(included)==len(m["candidates"]) and len(excluded)==len(m["excluded"]),"duplicate disposition")
        require({n for n in names if n.endswith(".fwsc")}=={CANDIDATES[k][0]+".fwsc" for k in included},
                "unqualified or missing package")
        for name,row in included.items():
            label,code,kind,src=CANDIDATES[name]
            require(row["source_commit"]==head and row["source_tree"]==tree and row["engine_kind"]==kind and
                    row["filename"]==label+".fwsc" and row["virtual_target"]=="PASS","package manifest mismatch")
            raw=z.read(row["filename"])
            require(sha(raw)==row["package_sha256"],"package checksum mismatch")
            v=verify(raw,expected_identity=row["identity"])
            p=json.loads(z.read("evidence/firmware/"+name+"/package-verification.json"))
            require(v["application_slot_sha256"]==p["application_slot_sha256"] and
                    v["package_sha256"]==p["package_sha256"]==row["package_sha256"] and
                    p["upstream_mflasher_commit"]==MFLASHER and p["wrong_key_rejection"]=="PASS",
                    "independent package layout disagrees")
            q=json.loads(z.read("evidence/firmware/"+name+"/qualification.json"))
            require(q["status"]=="PASS" and q["source_commit"]==head and q["emulator_commit"]==EMU and
                    all(q[k]==row[k] for k in ("package_sha256","app_sha256","elf_sha256")),
                    "qualification identity mismatch")
            require(sha(z.read("gallery/"+label+".wav"))==q["cases"]["normal"]["pcm"]["wav_sha256"],
                    "gallery does not match executed package")
        source_count=source_archive(z.read("source/FM-1-VIBEWARE-source.tar.gz"),repo,head)
        inputs=json.loads(z.read("source/BUILD-INPUTS.json"))
        require(inputs["source_commit"]==head and inputs["dinghy_commit"]==DINGHY and
                inputs["mflasher_commit"]==MFLASHER and inputs["emulator_commit"]==EMU and
                inputs["sdk_commit"]==SDK_REV and inputs["toolchain_sha256"]==TC_SHA and
                inputs["sdk_files_sha256"]==SDK_FILES,"dependency manifest mismatch")
        for rel,digest in SDK_FILES.items():
            require(sha(z.read("source/JieLi-SDK-inputs/cpu/wl82/tools/"+rel))==digest,
                    "SDK input mismatch: "+rel)
    print(json.dumps({"status":"PASS","archive_sha256":sha(path.read_bytes()),"source_commit":head,
          "files":len(names),"source_blobs":source_count,"included":sorted(included),"excluded":sorted(excluded)},indent=2))
    return head

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive",type=Path)
    p.add_argument("--extract-and-run",action="store_true")
    a=p.parse_args()
    head=verify_archive(a.archive,ROOT)
    if a.extract_and_run:
        with tempfile.TemporaryDirectory(prefix="renaissance-downloaded-") as directory:
            dest=Path(directory)/"extracted"
            with zipfile.ZipFile(a.archive) as z:z.extractall(dest)
            count=verify_desktop(dest/"desktop-windows",head,ROOT)
            subprocess.run([sys.executable,str(dest/"desktop-windows/verify.py")],cwd=directory,check=True)
            print(f"DOWNLOADED_WINDOWS_AUDITION_PASS {count} files; actual-core generation and recovery test executed")
if __name__=="__main__":main()
