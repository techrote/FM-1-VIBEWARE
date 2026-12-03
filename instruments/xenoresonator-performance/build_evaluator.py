"""Build and exercise the isolated host-only performance evaluator."""
import argparse
import hashlib
import json
import pathlib
import shutil
import struct
import subprocess
import tempfile
import wave

HERE = pathlib.Path(__file__).resolve().parent
PINS = {
    "xeno.c": "53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    "xeno.h": "50288565077f9f1ae2a3e4966b7e55338957008c",
    "sympathetic_interval.h": "d3e5523f95c8bf1942d6512fd387afabdf627f17",
    "prepared_performance.h": "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    "sustained_contact.h": "f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    "resonant_ensemble.h": "e4d10da14d85d4042c5f352128b9c376401d3ba0",
    "resonant_keys.h": "f7d2a0d382252dee1c32b66a1224a330f885a14b",
    "resonant_bridge.h": "2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb",
    "contact_test.c": "3e6aa7e5689d9f175c6cfe3c5306c012e3fbda6d",
    "ensemble_test.c": "d158dfd54ff250b2ce7ac48a1a61f2c6df3bdb9e",
    "keys_test.c": "d97184046b167a03d1aebf8871fe00524ad71680",
    "bridge_test.c": "5fff61e00de5d020462d58bc34a74fcadf32fdba",
    "ensemble_score.c": "a1f2fda36690b65ef5635bc21deb382cd3872a87",
    "ensemble_score_example.txt": "ce7533ca0f39cb8a0a2395b8e54ae39792bf8b33",
    "keys_score.c": "36827a2c3a7b1a190a1f86f80b22e7235dd88086",
    "keys_score_example.txt": "6e1792a601e21a55258ff18c72202672e717a723",
    "bridge_score.c": "32f05fcf428e8a4017fe28951036cf40003d32df",
    "bridge_score_example.txt": "b3912cf4c7b06c36bd8333f1058a97d79ed64a75",
    "spatial_choir.c": "72c7b60aea00e86d895dbd66c04f8edfe2b962f8"
}
CUSTODY = "a62bdcab552f682c77d7468801b3b5389bf4defa"
TARGET_BASE = "728ac14247e3cf03affe143a1e3ad6c2dc99cb80"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def git_blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data).hexdigest()


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def run(*args, cwd):
    subprocess.run([str(x) for x in args], cwd=cwd, check=True)


def pcm(path):
    with wave.open(str(path), "rb") as w:
        channels = w.getnchannels()
        require(w.getframerate() == 24000 and w.getsampwidth() == 2, str(path))
        frames = w.getnframes()
        data = w.readframes(frames)
    require(len(data) == frames * channels * 2 and frames > 7200, str(path))
    require(any(data[:-7200*channels*2]), "silent performance " + str(path))
    require(not any(data[-7200*channels*2:]), "nonzero panic tail " + str(path))
    return channels, frames, data


def build(out, cc, sanitize):
    require(not out.exists(), "refusing to overwrite output directory")
    out.mkdir(parents=True)
    for name, sha in PINS.items():
        data = (HERE / name).read_bytes()
        require(git_blob(data) == sha, "source pin mismatch " + name)
        (out / name).write_bytes(data)
    for name in ("README.md", "build_evaluator.py"):
        shutil.copyfile(HERE / name, out / name)
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"]
    if sanitize:
        flags += ["-fsanitize=undefined", "-fno-sanitize-recover=all"]
    programs = ("contact_test", "ensemble_test", "keys_test", "bridge_test",
                "ensemble_score", "keys_score", "bridge_score", "spatial_choir")
    for name in programs:
        run(cc, *flags, "xeno.c", name + ".c", "-o", name + ".exe", cwd=out)
    with tempfile.TemporaryDirectory(prefix="vibeware host ") as tmp:
        extracted = pathlib.Path(tmp) / "extracted evaluator"
        shutil.copytree(out, extracted)
        for name in programs[:4]:
            run(extracted / (name + ".exe"), cwd=extracted)
        receipts = {}
        for name in programs[4:7]:
            score = name + "_example.txt"
            extra = ("1", "64") if name == "bridge_score" else ()
            first = None
            for chunk in ("37", "256"):
                wav = name + "-" + chunk + ".wav"
                run(extracted / (name + ".exe"), score, wav, chunk, *extra, cwd=extracted)
                channels, frames, data = pcm(extracted / wav)
                require(channels == 1, wav)
                if first is None:
                    first = data
                    shutil.copyfile(extracted / wav, out / (name + ".wav"))
                    receipts[name] = {"frames": frames, "channels": channels, "pcm_sha256": digest(data)}
                else:
                    require(first == data, "partition mismatch " + name)
        reference = None
        stereo = set()
        for mode in ("center", "spread", "orbit"):
            wav = "spatial-" + mode + ".wav"
            run(extracted / "spatial_choir.exe", wav, mode, cwd=extracted)
            channels, frames, data = pcm(extracted / wav)
            require(channels == 2, wav)
            fold = tuple(l+r for l,r in struct.iter_unpack("<hh", data))
            if reference is None:
                reference = fold
            else:
                require(reference == fold, "spatial mono fold changed")
            stereo.add(digest(data))
            shutil.copyfile(extracted / wav, out / wav)
            receipts[mode] = {"frames": frames, "channels": channels, "pcm_sha256": digest(data)}
        require(len(stereo) == 3, "spatial modes not distinct")
        # Exclusive output creation must protect an existing performance.
        path = extracted / "ensemble_score-37.wav"
        before = path.read_bytes()
        fail = subprocess.run([str(extracted / "ensemble_score.exe"), "ensemble_score_example.txt", path.name], cwd=extracted)
        require(fail.returncode != 0 and path.read_bytes() == before, "overwrite guard")
        (extracted / "bad-score.txt").write_text("invalid\n", encoding="utf-8")
        fail = subprocess.run([str(extracted / "keys_score.exe"), "bad-score.txt", "invalid.wav"], cwd=extracted)
        require(fail.returncode != 0 and not (extracted / "invalid.wav").exists(), "invalid score guard")
    (out / "receipt.json").write_text(json.dumps({
        "custody": CUSTODY, "isolated_from_target_base": TARGET_BASE,
        "compiler": subprocess.check_output([cc, "--version"], text=True).splitlines()[0],
        "ubsan": sanitize, "source_git_blobs": PINS, "performances": receipts,
        "manifest_sha256": {p.name: digest(p.read_bytes()) for p in sorted(out.iterdir()) if p.is_file()}
    }, indent=2) + "\n", encoding="utf-8")
    print("Isolated native evaluator: four fixtures and six performances passed")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("output", type=pathlib.Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--sanitize", action="store_true")
    args = p.parse_args()
    build(args.output.resolve(), args.cc, args.sanitize)
