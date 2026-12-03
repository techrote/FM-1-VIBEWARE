"""Build isolated Habitat native evaluator and execute extracted package."""
import argparse
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
from render_score import split_pcm, wav

HERE = pathlib.Path(__file__).resolve().parent
XENO = HERE.parent / "xenoresonator-performance"
PINS = {
    "ecophon.c": "3b51b4d5b54d207cba2ca1c757467db12aee7357",
    "ecophon.h": "99425a68f9184999e05b3a8cceafe94a636e5fbe",
    "environment_memory.h": "5d6016956c5aa423f6dd0f349471dcca5bb62b4c",
    "resource_route.h": "e67779f374482519737ff0f537800e2cd0e4e8cc",
    "habitat_score.c": "8c900c51f4fea21a98daebb40910826a132e2db8",
    "habitat_score_example.txt": "22c5fa2285e5582b81c2b3807b1ce8398e732b23",
    "poly_panel.c": "84c506e061319534019a204d8cecec7b401fb69d",
    "stereo_panel.c": "4a0566e1e48eebd5148d26c8380832833894b6ca",
    "habitat_live.c": "822fb2d58b7bdad4eb2dab068549af0ab21a2420",
    "habitat_orchestra.c": "673a28138cffc934232793b7e36f5093ef982564",
    "habitat_takes.c": "54e85760ecb9de548c2ec85830b86d53a535cf5c",
    "habitat_performance.c": "64a60eb9e7a30f058500c3587b4e0e9e680953c8",
    "custody_probe.c": "dabd329ed9338f7c5f7b9d53502f6dc7ef7756c2",
    "xeno.c": "53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    "xeno.h": "50288565077f9f1ae2a3e4966b7e55338957008c",
    "sympathetic_interval.h": "d3e5523f95c8bf1942d6512fd387afabdf627f17",
    "prepared_performance.h": "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    "sustained_contact.h": "f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    "resonant_ensemble.h": "e4d10da14d85d4042c5f352128b9c376401d3ba0",
    "resonant_keys.h": "f7d2a0d382252dee1c32b66a1224a330f885a14b",
    "resonant_bridge.h": "2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb"
}
XENO_NAMES = ["xeno.c","xeno.h","sympathetic_interval.h","prepared_performance.h","sustained_contact.h","resonant_ensemble.h","resonant_keys.h","resonant_bridge.h"]
CUSTODY = "a62bdcab552f682c77d7468801b3b5389bf4defa"
PREDECESSOR = "18b7317f82d9d78050796ccbea089c19f25b3cec"

def require(ok, msg):
    if not ok:
        raise RuntimeError(msg)

def digest(b):
    return hashlib.sha256(b).hexdigest()

def git_blob(b):
    return hashlib.sha1(b"blob " + str(len(b)).encode("ascii") + b"\0" + b).hexdigest()

def run(args, cwd):
    return subprocess.run([str(x) for x in args], cwd=cwd, check=True, capture_output=True)

def build(out, cc, sanitize):
    require(not out.exists(), "destination exists")
    out.mkdir(parents=True)
    source = out / "source"
    source.mkdir()
    for n, pin in PINS.items():
        path = (XENO if n in XENO_NAMES else HERE) / n
        data = path.read_bytes()
        require(git_blob(data) == pin, "pin mismatch " + n)
        (source / n).write_bytes(data)
    for n in ("README.md", "render_score.py", "music_example.txt", "habitat_score_example.txt"):
        shutil.copyfile(HERE / n, out / n)
    shutil.copyfile(HERE / "build_evaluator.py", source / "build_evaluator.py")
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"]
    if sanitize:
        flags += ["-fsanitize=undefined", "-fno-sanitize-recover=all"]
    for exe, files in (("habitat_performance", ["habitat_performance.c"]),
                       ("custody_probe", ["habitat_takes.c", "custody_probe.c"])):
        run([cc, *flags, "xeno.c", "ecophon.c", *files, "-o", out / (exe + ".exe")], source)
    with tempfile.TemporaryDirectory(prefix="habitat extracted ") as temp:
        extracted = pathlib.Path(temp) / "package with spaces"
        shutil.copytree(out, extracted)
        receipts = {}
        changed = False
        for preset in range(3):
            gains = []
            for gain in (0, 100):
                reference = None
                trace = None
                for chunk in (37, 256):
                    raw = extracted / f"p{preset}-g{gain}-{chunk}.raw"
                    result = run([extracted / "custody_probe.exe", preset, gain, chunk, raw], extracted)
                    data = raw.read_bytes()
                    tracks = split_pcm(data, 5)
                    require(len(tracks[0]) == 192256, "frame count")
                    require(all(not any(t[-256:]) for t in tracks), "panic tail")
                    require(any(tracks[0][:-256]) and any(tracks[2][:-256]), "silent stems")
                    if reference is None:
                        reference, trace = data, result.stdout
                        label = f"preset{preset}-feedback{gain}"
                        wav(out / (label + "-monitor.wav"), tracks[3:5])
                        wav(out / (label + "-resonators.wav"), tracks[:2])
                        wav(out / (label + "-ecology.wav"), tracks[2:3])
                        (out / (label + ".csv")).write_bytes(trace)
                        receipts[label] = {"frames": len(tracks[0]), "pcm_sha256": digest(data)}
                        gains.append((tracks[2], trace))
                    else:
                        require(data == reference and result.stdout == trace, "partition mismatch")
            changed |= gains[0][0] != gains[1][0] and gains[0][1] != gains[1][1]
        require(changed, "no measured ecology feedback divergence")
        # Actual independently editable environmental and music score.
        for chunk in (37, 256):
            run([sys.executable, extracted / "render_score.py", extracted / "habitat_score_example.txt",
                 extracted / "music_example.txt", extracted / f"score-{chunk}", "--chunk", chunk], extracted)
        for n in ("monitor.wav", "resonators.wav", "ecology.wav", "ecology.csv", "spatial.csv"):
            a = (extracted / "score-37" / n).read_bytes()
            require(a == (extracted / "score-256" / n).read_bytes(), "score mismatch " + n)
        shutil.copytree(extracted / "score-37", out / "editable-demo")
        before = (extracted / "score-37" / "monitor.wav").read_bytes()
        fail = subprocess.run([sys.executable, str(extracted / "render_score.py"),
            str(extracted / "habitat_score_example.txt"), str(extracted / "music_example.txt"),
            str(extracted / "score-37")], cwd=extracted, capture_output=True)
        require(fail.returncode != 0 and before == (extracted / "score-37" / "monitor.wav").read_bytes(),
                "existing output overwritten")
        bad = extracted / "invalid-music.txt"
        bad.write_text("0 0 99 127 0\n", encoding="utf-8")
        fail = subprocess.run([sys.executable, str(extracted / "render_score.py"),
            str(extracted / "habitat_score_example.txt"), str(bad),
            str(extracted / "invalid-output")], cwd=extracted, capture_output=True)
        require(fail.returncode != 0 and not (extracted / "invalid-output").exists(), "invalid score accepted")
    (out / "receipt.json").write_text(json.dumps({
        "custody": CUSTODY, "xeno_predecessor": PREDECESSOR, "source_git_blobs": PINS,
        "compiler": subprocess.check_output([cc, "--version"], text=True).splitlines()[0],
        "ubsan": sanitize, "performances": receipts,
        "manifest_sha256": {str(p.relative_to(out).as_posix()): digest(p.read_bytes())
                            for p in sorted(out.rglob("*")) if p.is_file()}
    }, indent=2) + "\n", encoding="utf-8")
    print("Habitat native extracted evaluator: six matched performances, editable score and guards PASS")

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("output", type=pathlib.Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--sanitize", action="store_true")
    args = p.parse_args()
    build(args.output.resolve(), args.cc, args.sanitize)
