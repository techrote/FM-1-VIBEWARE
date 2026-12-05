#!/usr/bin/env python3
"""QA-044: native controller codec -> C decoder/planner -> actual PCM.

Exact candidate inputs (read-only): PLATFORM #58 e4ff7684d36edf996bb09b4f19a96f14286e7e60;
CYDaux #24 d2158207cdfccc0baddd281c911f02dd76600d23. Verify six Git blobs
before compilation; identical blobs at other refs do not establish whole-ref acceptance.
Usage: python run.py /path/to/platform-checkout /path/to/cydaux-checkout
Not a TCP/USB, actual adapter lease, ISR, physical, or registered wire witness.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
PLATFORM = {
    "platform/companion/population_endpoint.h": "d88e661cc2c8e61933afa075cee722419f68437e",
    "instruments/tts_population/population.c": "648d23fd5ecfc6a2441a9db54129ced05bd4df55",
    "instruments/tts_population/population.h": "233dffb5bb70c203133a389ddfb23a9c358801df",
    "instruments/voxform/voxform.c": "5733f00a82d889d63d409c43763485bfacb32fd1",
    "instruments/voxform/voxform.h": "f63cbd1df532a452e71e741f7ce8b20ba75a1d69",
}
CYDAUX = {"include/fm1/population_payload.hpp": "af1365cd475d7b0d51cc0824a26f64507b8e10f8"}
FLAGS = ["-O2", "-Wall", "-Wextra", "-Werror", "-pedantic", "-fsanitize=undefined", "-fno-sanitize-recover=all"]


def blob(path):
    data = path.read_bytes()
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", type=Path)
    parser.add_argument("cydaux", type=Path)
    args = parser.parse_args()
    platform, cydaux = args.platform.resolve(), args.cydaux.resolve()
    for root, pins in ((platform, PLATFORM), (cydaux, CYDAUX)):
        for path, expected in pins.items():
            if blob(root / path) != expected:
                raise SystemExit(f"changed source: {path}")
    includes = ["-I", str(platform), "-I", str(cydaux)]
    receipts = []
    with tempfile.TemporaryDirectory(prefix="QA payload core ") as directory:
        for cc, cxx in (("gcc", "g++"), ("clang", "clang++")):
            work = Path(directory) / cc
            work.mkdir()
            objects = []
            for source in (platform / "instruments/voxform/voxform.c", platform / "instruments/tts_population/population.c", HERE / "qa_payload_core.c"):
                obj = work / (source.stem + ".o")
                subprocess.run([cc, "-std=c11", *FLAGS, *includes, "-c", str(source), "-o", str(obj)], check=True, cwd=work)
                objects.append(str(obj))
            exe = work / "qa"
            subprocess.run([cxx, "-std=c++17", *FLAGS, *includes, str(HERE / "qa_payload_core.cpp"), *objects, "-o", str(exe)], check=True, cwd=work)
            result = subprocess.check_output([str(exe)], cwd=work, timeout=180)
            print(cc, result.decode().strip())
            receipts.append(result)
    if receipts[0] != receipts[1]:
        raise SystemExit("cross-compiler PCM receipt mismatch")
    print("PASS: exact source blobs, real PCM parity; scoped native witness only")


if __name__ == "__main__":
    main()
