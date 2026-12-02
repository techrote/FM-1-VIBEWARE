#!/usr/bin/env python3
"""Materialize exact tracked source bytes on a fresh CI checkout.

The Windows runner can check out text with CRLF even when a later checkout-index
is invoked with core.autocrlf=false. Do not weaken source correspondence or
accept arbitrary dirty files. Repair only newline-normalization differences.
"""
import hashlib, subprocess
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
    if git("status","--porcelain","--untracked-files=no"):
        raise RuntimeError("tracked checkout dirty after exact-byte materialization")
    print(f"EXACT_CHECKOUT_PASS {total} tracked blobs; {count} newline-only materializations")
if __name__=="__main__":main()
