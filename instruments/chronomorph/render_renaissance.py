#!/usr/bin/env python3
"""Build actual cores and render 18 matched before/after pairs. Cloud evidence only."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import wave

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    sources = ["instruments/chronomorph/audition_renaissance.c"]
    for folder, old, new in (("xenoresonator", "xeno", "xeno_m2"),
                             ("chronomorph", "chrono", "chrono_m2"),
                             ("ecophon", "ecophon", "eco_m2")):
        sources += [f"instruments/{folder}/{old}.c", f"instruments/{folder}/{new}.c"]
    compiler = shlex.split(args.cc)
    exe = out / ("audition_renaissance.exe" if os.name == "nt" else "audition_renaissance")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                   "-pedantic"] + [str(root / p) for p in sources] +
                   ["-lm", "-o", str(exe)], check=True)
    rows = []
    for instrument in ("xeno", "chrono", "eco"):
        for scene in range(6):
            pair = []
            for arm in ("before", "after"):
                wav = out / f"{instrument}-{scene}-{arm}.wav"
                run = subprocess.run([str(exe), instrument, str(scene), arm, str(wav)],
                                     capture_output=True, text=True, check=True)
                row = json.loads(run.stdout)
                row["file"] = wav.name
                row["sha256"] = hashlib.sha256(wav.read_bytes()).hexdigest()
                with wave.open(str(wav), "rb") as stream:
                    actual = (stream.getnchannels(), stream.getsampwidth(),
                              stream.getframerate(), stream.getnframes())
                    if actual != (1, 2, 24000, 288000):
                        raise RuntimeError(f"Unexpected WAV format: {wav}: {actual}")
                    pair.append(stream.readframes(288000))
                if row["panic_nonzero"] or row["nonzero"] == 0 or row["peak"] >= 32767:
                    raise RuntimeError(f"Audio bounds or panic failed: {row}")
                rows.append(row)
            if pair[0] == pair[1]:
                raise RuntimeError(f"Missing actual A/B contrast: {instrument} {scene}")
        for arm in ("before", "after"):
            hashes = {r["sha256"] for r in rows if r["instrument"] == instrument and r["arm"] == arm}
            if len(hashes) != 6:
                raise RuntimeError(f"Scenes are not distinct: {instrument} {arm}")
    inputs = list(sources)
    inputs += [p[:-2] + ".h" for p in sources if not p.endswith("audition_renaissance.c")]
    receipt = {
        "evidence": "Author cloud actual-core PCM; no physical or subjective acceptance",
        "baseline_commit": "c886d776a18b16aa794ceb61c4a30afd40a0450a",
        "toolchain": subprocess.check_output(compiler + ["--version"], text=True).splitlines()[0],
        "input_sha256": {p: hashlib.sha256((root / p).read_bytes()).hexdigest() for p in inputs},
        "renders": rows,
    }
    (out / "receipts.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print("PASS: 36 WAVs, 18 distinct A/B pairs, all panic tails zero; 10,368,000 frames")
if __name__ == "__main__":
    main()
