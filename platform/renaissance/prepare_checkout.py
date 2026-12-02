#!/usr/bin/env python3
"""Materialize exact tracked source bytes on a fresh CI checkout.

The Windows runner can check out text with CRLF even when a later checkout-index
is invoked with core.autocrlf=false. Do not weaken source correspondence or
accept arbitrary dirty files. Repair only newline-normalization differences.
"""
import hashlib, os, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def git(*args):
    return subprocess.check_output(["git","-C",str(ROOT),*args])
def blob_hash(data):
    return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
def main():
    if git("status","--porcelain","--untracked-files=no"):
        raise RuntimeError("refusing to normalize a dirty tracked checkout")
    git("config","--local","core.autocrlf","false")
    # Highest-priority attributes for this disposable qualification checkout.
    # Global/system attributes can still apply text conversion with autocrlf=false.
    git_dir=Path(os.fsdecode(git("rev-parse","--absolute-git-dir")).strip())
    attributes=git_dir/"info"/"attributes"
    attributes.parent.mkdir(parents=True,exist_ok=True)
    with attributes.open("ab") as stream:
        stream.write(b"\n* -text -eol -filter -ident -working-tree-encoding\n")
    if os.name=="nt":
        git("config","--local","core.filemode","false")
    if git("write-tree").strip()!=git("rev-parse","HEAD^{tree}").strip():
        raise RuntimeError("index does not match the committed source tree")
    count=0; total=0
    for entry in git("ls-tree","-r","-z","HEAD").split(b"\0"):
        if not entry: continue
        metadata,raw_name=entry.split(b"\t",1)
        mode,kind,expected=metadata.decode().split()
        name=raw_name.decode()
        if kind!="blob" or mode not in ("100644","100755"):
            raise RuntimeError("unexpected tracked file mode: "+name)
        path=ROOT/name
        data=path.read_bytes()
        total+=1
        if blob_hash(data)==expected: continue
        committed=git("cat-file","blob",expected)
        if data.replace(b"\r\n",b"\n")!=committed.replace(b"\r\n",b"\n"):
            raise RuntimeError("non-newline source mismatch: "+name)
        path.write_bytes(committed)
        if blob_hash(path.read_bytes())!=expected:
            raise RuntimeError("exact source rehydration failed: "+name)
        count+=1
    dirty=git("status","--porcelain","--untracked-files=no")
    if dirty:
        raise RuntimeError("tracked checkout dirty after exact-byte materialization: "+os.fsdecode(dirty))
    if git("write-tree").strip()!=git("rev-parse","HEAD^{tree}").strip():
        raise RuntimeError("index changed during byte materialization")
    print(f"EXACT_CHECKOUT_PASS {total} tracked blobs; {count} newline-only materializations")
if __name__=="__main__":main()
