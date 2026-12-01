#!/usr/bin/env python3
"""Compare actual native gallery bytes across the three compiler/OS jobs."""
import hashlib,json,sys
from pathlib import Path
rows=[]
for path in sorted(Path(sys.argv[1]).rglob("receipt.json")):
    row=json.loads(path.read_text());assert row["status"]=="PASS"
    for name,entry in row["audio"].items():
        assert hashlib.sha256((path.parent/name).read_bytes()).hexdigest()==entry["sha256"]
    rows.append((path,row))
assert len(rows)==3,f"expected three native receipts; found {len(rows)}"
base=rows[0][1]
runtime={name:value["output"] for name,value in base["tests"].items() if name.endswith("-runtime")}
assert len(runtime)==8
for path,row in rows[1:]:
    assert row["source_revision"]==base["source_revision"]
    assert row["source_sha256"]==base["source_sha256"],f"source inputs differ: {path}"
    assert {k:v["sha256"] for k,v in row["audio"].items()}=={k:v["sha256"] for k,v in base["audio"].items()},f"native PCM differs: {path}"
    assert {name:value["output"] for name,value in row["tests"].items() if name.endswith("-runtime")}==runtime,f"runtime traces differ: {path}"
print(f"NATIVE_PARITY_PASS {len(base['audio'])} exact WAVs and eight runtime traces across Linux GCC, Linux Clang, Windows GCC")
