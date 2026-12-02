#!/usr/bin/env python3
"""Prove repeat-build identity for the exact owner firmware bytes."""
import argparse,json,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def main():
 p=argparse.ArgumentParser()
 p.add_argument("--deps",type=Path,required=True)
 p.add_argument("--build",type=Path,required=True)
 p.add_argument("--repeat",type=Path,required=True)
 a=p.parse_args()
 first=json.loads((a.build/"build-summary.json").read_text())
 names=[m["instrument"] for m in first["candidates"]]
 assert names and not first["failures"]
 subprocess.run([sys.executable,str(ROOT/"platform/assessment/renaissance_build.py"),
  "--deps",str(a.deps),"--output",str(a.repeat),"--candidates",*names],check=True)
 second=json.loads((a.repeat/"build-summary.json").read_text())
 assert first["source_commit"]==second["source_commit"]
 assert not first["failures"] and not second["failures"]
 checks=[]
 expected={m["instrument"]:m for m in first["candidates"]}
 actual={m["instrument"]:m for m in second["candidates"]}
 assert expected.keys()==actual.keys()
 for name,m in expected.items():
  n=actual[name]
  for field in ("package_sha256","app_sha256","elf_sha256"):
   assert m[field]==n[field],(name,field,m[field],n[field])
  checks.append({"instrument":name,"package_sha256":m["package_sha256"],"result":"IDENTICAL"})
 result={"source_commit":first["source_commit"],"status":"PASS","scope":"Two separate clean target builds; app, ELF and complete .fwsc byte identities","checks":checks}
 (a.build/"reproducibility.json").write_text(json.dumps(result,indent=2)+"\n")
 print(json.dumps(result,indent=2))
if __name__=="__main__": main()
