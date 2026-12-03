"""Build and qualify the finite SYNTH107 host score adapter, no target changes."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
import zipfile

HERE = Path(__file__).resolve().parent
ENGINE = HERE.parent.parent / "xenoresonator-performance"
ENGINE_PINS = {
    "xeno.c": "53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    "xeno.h": "50288565077f9f1ae2a3e4966b7e55338957008c",
    "sympathetic_interval.h": "d3e5523f95c8bf1942d6512fd387afabdf627f17",
    "prepared_performance.h": "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    "sustained_contact.h": "f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    "resonant_ensemble.h": "e4d10da14d85d4042c5f352128b9c376401d3ba0",
    "resonant_keys.h": "f7d2a0d382252dee1c32b66a1224a330f885a14b",
    "resonant_bridge.h": "2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb"
}
ADAPTER_PINS = {
    "performance_score.c": "30f15929f9225360b418757d175ed0d399b60e79",
    "make_scores.py": "73265b52bf33490ca754bcd4ac18717f381a3019"
}
DONOR = "92d0dda80ff19d0ddf8e6b39583cc007640119cf"

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data).hexdigest()

def run(args, cwd):
    subprocess.run([str(a) for a in args], cwd=cwd, check=True)

def pcm(path, ms):
    with wave.open(str(path), "rb") as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate()) == (2, 2, 24000), "WAV format")
        require(w.getnframes() == (ms + 300) * 24, "duration")
        data = w.readframes(w.getnframes())
    require(len(data) == (ms + 300) * 96, "truncated WAV")
    require(any(data[:-28800]) and not any(data[-28800:]), "audible body / silent panic tail")
    return data

def build(out, cc, sanitize):
    require(not out.exists(), "refusing existing output directory")
    out.mkdir(parents=True)
    # Also support rebuilding from the extracted package (flat pinned source).
    engine = ENGINE if ENGINE.is_dir() else HERE
    for root, pins in ((engine, ENGINE_PINS), (HERE, ADAPTER_PINS)):
        for name, expected in pins.items():
            data = (root / name).read_bytes()
            require(blob(data) == expected, "source mismatch: " + name)
            (out / name).write_bytes(data)
    for name in ("build_score_package.py", "README.md"):
        shutil.copyfile(HERE / name, out / name)
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"]
    if sanitize:
        flags += ["-fsanitize=undefined", "-fno-sanitize-recover=all"]
    run([cc, *flags, "xeno.c", "performance_score.c", "-o", "performance_score.exe"], out)
    run([sys.executable, "make_scores.py", "scores"], out)
    receipts = {}
    with tempfile.TemporaryDirectory(prefix="VIBEWARE score ") as tmp:
        tmp = Path(tmp)
        archive = tmp / "source and executable.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for p in sorted(out.rglob("*")):
                if p.is_file():
                    z.write(p, p.relative_to(out))
        extracted = tmp / "extracted performance"
        with zipfile.ZipFile(archive) as z:
            require(z.testzip() is None, "ZIP CRC")
            z.extractall(extracted)
        exe = extracted / "performance_score.exe"
        if os.name != "nt":
            exe.chmod(0o755)
        def render(score, name, scale):
            run([exe, score, name, scale], extracted)
            return extracted / name
        for stem, ms, first in (("glass-estuary", 24000, 4000), ("iron-canopy", 22800, 3800)):
            score = extracted / "scores" / (stem + ".txt")
            original = score.read_bytes()
            full = render(score, stem + "-bridge.wav", 100)
            zero = render(score, stem + "-zero.wav", 0)
            a, b = pcm(full, ms), pcm(zero, ms)
            require(a[:first*96] == b[:first*96] and a[first*96:] != b[first*96:], "bridge ablation")
            repeat = render(score, "repeat.wav", 100)
            require(repeat.read_bytes() == full.read_bytes(), "repeat PCM")
            repeat.unlink()
            # Pan alone must preserve the sum of the stereo channels.
            center = extracted / "center.txt"
            lines = original.decode("ascii").splitlines()
            for i, line in enumerate(lines):
                parts = line.split()
                if len(parts) == 6 and parts[1] == "10" and not line.startswith("#"):
                    parts[3] = "128"
                    lines[i] = " ".join(parts)
            center.write_text("\n".join(lines) + "\n", encoding="ascii")
            c = pcm(render(center, "center.wav", 100), ms)
            require(c != a and all(l+r == u+v for (l,r),(u,v) in zip(struct.iter_unpack("<hh", a), struct.iter_unpack("<hh", c))), "pan mono fold")
            (extracted / "center.wav").unlink()
            require(score.read_bytes() == original, "source score modified")
            for p, data in ((full, a), (zero, b)):
                shutil.copyfile(p, out / p.name)
                receipts[p.name] = {"frames": len(data)//4, "pcm_sha256": sha(data), "wav_sha256": sha(p.read_bytes())}
            before = full.read_bytes()
            result = subprocess.run([str(exe), str(score), full.name, "100"], cwd=extracted)
            require(result.returncode != 0 and full.read_bytes() == before, "overwrite guard")
        bad = (
            "", "bad\n", "1 4 100 4\n0 3 -1 0 0 0\n",
            "1 2 0 4\n0 3 -1 0 0 0\n",
            "1 2 100 5\n0 3 -1 0 0 0\n",
            "1 2 100 4\n100 3 -1 0 0 0\n",
            "1 2 100 4\n0 11 -1 0 0 0\n",
            "1 2 100 4\n0 10 4 128 0 0\n",
            "1 2 100 4\n0 10 0 257 0 0\n",
            "1 2 100 4\n2 3 -1 0 0 0\n1 3 -1 0 0 0\n",
            "1 2 100 4\n0 3 -1 0 0 0 extra\n",
            "1 2 100 4\n" + "0 3 -1 0 0 0\n"*1025,
        )
        for i, data in enumerate(bad):
            p = extracted / ("bad-%d.txt" % i)
            p.write_bytes(data.encode("ascii"))
            result = subprocess.run([str(exe), p.name, "invalid.wav", "100"], cwd=extracted)
            require(result.returncode != 0 and not (extracted / "invalid.wav").exists(), "invalid score accepted: " + str(i))
        for scale in ("-1", "101", "bad"):
            result = subprocess.run([str(exe), "scores/glass-estuary.txt", "invalid.wav", scale], cwd=extracted)
            require(result.returncode != 0 and not (extracted / "invalid.wav").exists(), "invalid bridge scale")
    (out / "receipt.json").write_text(json.dumps({
        "donor": DONOR, "engine_git_blobs": ENGINE_PINS, "adapter_git_blobs": ADAPTER_PINS,
        "compiler": subprocess.check_output([cc, "--version"], text=True).splitlines()[0],
        "ubsan": sanitize, "performances": receipts, "negative_scores": len(bad),
        "manifest_sha256": {p.relative_to(out).as_posix(): sha(p.read_bytes()) for p in sorted(out.rglob("*")) if p.is_file()}
    }, indent=2) + "\n", encoding="utf-8")
    print("Extracted host score adapter: four performances, repeat, bridge ablation, mono fold, silence and negative guards PASS")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("output", type=Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--sanitize", action="store_true")
    args = p.parse_args()
    build(args.output.resolve(), args.cc, args.sanitize)
