#!/usr/bin/env python3
"""Build the actual Renaissance vocal engines, test, and render matched PCM."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import wave

SOURCES = (
    "instruments/voxform/voxform.c",
    "instruments/voxform/mouth.c",
    "instruments/tts_population/population.c",
    "instruments/chimeravox/renaissance.c",
    "instruments/chimeravox/test_renaissance.c",
)
INPUTS = SOURCES + (
    "instruments/voxform/voxform.h", "instruments/voxform/mouth.h",
    "instruments/tts_population/population.h", "instruments/chimeravox/renaissance.h",
)
EXPECTED = (
    "voxform-donor.wav", "voxform-mouth.wav", "chimeravox-donor.wav",
    "chimeravox-DUET.wav", "chimeravox-ANTIPHON.wav",
    "chimeravox-MOLT.wav", "chimeravox-CHOIR.wav",
)


def analyze(path):
    with wave.open(str(path), "rb") as stream:
        assert (stream.getnchannels(), stream.getsampwidth(), stream.getframerate()) == (1, 2, 24000)
        raw = stream.readframes(stream.getnframes())
    values = struct.unpack("<%dh" % (len(raw) // 2), raw)
    assert len(values) == 192000
    peak = max(map(abs, values))
    rms = (sum(x * x for x in values) / len(values)) ** 0.5
    assert 500 < peak <= 18000 and rms > 500
    assert all(x == 0 for x in values[-24000:]), "panic tail"
    return {
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "frames": len(values),
        "peak": peak,
        "rms": rms,
        "mean": sum(values) / len(values),
        "max_delta": max(abs(a - b) for a, b in zip(values, values[1:])),
        "samples_at_16000": sum(abs(x) == 16000 for x in values),
        "samples_at_18000": sum(abs(x) == 18000 for x in values),
        "panic_silent_frames": 24000,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--sanitizer", choices=("undefined", "address,undefined"))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    executable = out / ("vocal-test.exe" if os.name == "nt" else "vocal-test")
    command = [args.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"]
    if args.sanitizer:
        command += ["-O1", "-g", "-fsanitize=" + args.sanitizer, "-fno-sanitize-recover=all"]
    command += [str(root / source) for source in SOURCES] + ["-o", str(executable)]
    compiled = subprocess.run(command, check=True, capture_output=True, text=True)
    (out / "compile.log").write_text(compiled.stdout + compiled.stderr)
    result = subprocess.run([str(executable), str(out)], check=True, capture_output=True, text=True)
    (out / "test.log").write_text(result.stdout + result.stderr)
    rows = {name: analyze(out / name) for name in EXPECTED}
    assert len({row["sha256"] for row in rows.values()}) == len(rows)
    receipt = {
        "status": "PASS",
        "scope": "native execution and generated PCM only; no physical, listening, intelligibility or timing claim",
        "source_sha256": {source: hashlib.sha256((root / source).read_bytes()).hexdigest() for source in INPUTS},
        "compiler": subprocess.run([args.cc, "--version"], check=True, capture_output=True, text=True).stdout,
        "command": command,
        "sanitizer": args.sanitizer,
        "asan_options": os.environ.get("ASAN_OPTIONS"),
        "files": rows,
    }
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(result.stdout, end="")
    print(json.dumps(rows, indent=2))


if __name__ == "__main__":
    main()
