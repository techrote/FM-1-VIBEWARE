"""Finite #118 native Choir/Feedback evaluator; actual host engines, no target ABI."""
import argparse
import array
import csv
import hashlib
import io
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import wave
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
PINS = {
    "ecophon.c": "3b51b4d5b54d207cba2ca1c757467db12aee7357",
    "ecophon.h": "99425a68f9184999e05b3a8cceafe94a636e5fbe",
    "environment_memory.h": "5d6016956c5aa423f6dd0f349471dcca5bb62b4c",
    "resource_route.h": "e67779f374482519737ff0f537800e2cd0e4e8cc",
    "habitat_score.c": "8c900c51f4fea21a98daebb40910826a132e2db8",
    "habitat_score_example.txt": "22c5fa2285e5582b81c2b3807b1ce8398e732b23",
    "poly_panel.c": "84c506e061319534019a204d8cecec7b401fb69d",
    "stereo_panel.c": "4a0566e1e48eebd5148d26c8380832833894b6ca",
    "xeno.c": "53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    "xeno.h": "50288565077f9f1ae2a3e4966b7e55338957008c",
    "sympathetic_interval.h": "d3e5523f95c8bf1942d6512fd387afabdf627f17",
    "prepared_performance.h": "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    "sustained_contact.h": "f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    "resonant_ensemble.h": "e4d10da14d85d4042c5f352128b9c376401d3ba0",
    "resonant_keys.h": "f7d2a0d382252dee1c32b66a1224a330f885a14b",
    "resonant_bridge.h": "2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb",
    "habitat_choir.c": "8dbfb63da70a6b6ee9f34918bbb8c67df2fd1fe8",
    "habitat_feedback.c": "b428803f35a1ca5bed71989af3028f4ad79cb168"
}
XENO = ["xeno.c","xeno.h","sympathetic_interval.h","prepared_performance.h","sustained_contact.h","resonant_ensemble.h","resonant_keys.h","resonant_bridge.h"]
DONOR = "049470e2108cb8db6fc923c18f806f68016d7208"
BASE = "4d75f68833944e96caa6828d81dc97b2ead14263"
FRAMES = 165 * 2400

def require(condition, message):
    if not condition:
        raise RuntimeError(message)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def git_blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data).hexdigest()

def tracks(data):
    require(len(data) == FRAMES * 6, "incorrect three-channel PCM length")
    a = array.array("h")
    a.frombytes(data)
    if sys.byteorder != "little":
        a.byteswap()
    return [a[i::3] for i in range(3)]

def wav(path, channels):
    samples = array.array("h")
    for frame in zip(*channels):
        samples.extend(frame)
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(path), "wb") as out:
        out.setparams((len(channels), 2, 24000, 0, "NONE", "not compressed"))
        out.writeframes(samples.tobytes())

def run(argv, cwd, ok=True):
    result = subprocess.run([str(a) for a in argv], cwd=cwd, capture_output=True)
    if ok:
        require(result.returncode == 0, f"failed: {argv}: {result.stderr[-2000:]!r}")
    else:
        require(result.returncode != 0, f"unexpected success: {argv}")
    return result

def csv_rows(data):
    return list(csv.DictReader(io.StringIO(data.decode("ascii"))))

def build(out, cc, sanitize):
    out.mkdir(parents=True, exist_ok=False)
    src = out / "source"
    src.mkdir()
    for name, pin in PINS.items():
        path = HERE / name
        if name in XENO and not path.exists():
            path = HERE.parent / "xenoresonator-performance" / name
        data = path.read_bytes()
        require(git_blob(data) == pin, "source pin mismatch " + name)
        (src / name).write_bytes(data)
    shutil.copyfile(__file__, src / pathlib.Path(__file__).name)
    shutil.copyfile(src / "habitat_score_example.txt", out / "score.txt")
    doc = HERE / "CHOIR-FEEDBACK.md"
    if doc.exists():
        shutil.copyfile(doc, out / doc.name)
        shutil.copyfile(doc, src / doc.name)
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror"]
    if sanitize:
        flags += ["-fsanitize=undefined", "-fno-sanitize-recover=all"]
    for name in ("habitat_choir", "habitat_feedback"):
        run([cc, *flags, "xeno.c", "ecophon.c", name + ".c",
             "-o", out / (name + ".exe")], src)

    cases = {
        "choir-fixed": ("habitat_choir", [0]),
        "choir-adaptive": ("habitat_choir", [1]),
        "feedback-off": ("habitat_feedback", [0, 12]),
        "feedback-off-up5": ("habitat_feedback", [0, 17]),
        "feedback-on": ("habitat_feedback", [127, 12]),
        "feedback-on-up5": ("habitat_feedback", [127, 17]),
    }
    with tempfile.TemporaryDirectory(prefix="habitat choir ") as temp:
        temp = pathlib.Path(temp)
        archive = temp / "candidate.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
            for p in sorted(out.rglob("*")):
                if p.is_file():
                    z.write(p, p.relative_to(out))
        extracted = temp / "extracted evaluator with spaces"
        with zipfile.ZipFile(archive) as z:
            z.extractall(extracted)
        # Zip does not restore POSIX execute bits.
        for p in extracted.glob("*.exe"):
            p.chmod(0o755)
        reference = {}
        receipts = {}
        for label, (exe, args) in cases.items():
            first = None
            for chunk in (37, 173, 256):
                raw = extracted / f"{label}-{chunk}.raw"
                result = run([extracted / (exe + ".exe"), extracted / "score.txt",
                              raw, *args, chunk], extracted)
                data = raw.read_bytes()
                if first is not None:
                    require(first == (data, result.stdout, result.stderr),
                            "PCM/trace partition mismatch " + label)
                    continue
                first = (data, result.stdout, result.stderr)
                pcm = tracks(data)
                require(all(any(t[:-7200]) for t in pcm), "silent performance stem " + label)
                require(all(not any(t[-7200:]) for t in pcm), "terminal panic tail " + label)
                spatial = csv_rows(result.stdout)
                require(len(spatial) == 162 * 4, "spatial row count")
                flows = []
                if exe == "habitat_feedback":
                    rows = csv_rows(result.stderr)
                    require(len(rows) == 165, "feedback row count")
                    for i, row in enumerate(rows):
                        moved = int(row["moved"])
                        require(int(row["block"]) == i and 0 <= moved <= 128, "flow bound")
                        require(all(0 <= int(row[f"resource{p}"]) <= 4096 for p in range(4)), "resource bound")
                        if i < 32 or i >= 162 or args[0] == 0:
                            require(moved == 0, "flow outside enabled interval")
                        flows.append(moved)
                reference[label] = (pcm, spatial, flows)
                wav(out / f"{label}-resonators.wav", pcm[:2])
                wav(out / f"{label}-ecology.wav", pcm[2:])
                mix = [array.array("h", ((2*x+e)//3 for x,e in zip(t,pcm[2]))) for t in pcm[:2]]
                wav(out / f"{label}-monitor.wav", mix)
                (out / f"{label}-spatial.csv").write_bytes(result.stdout)
                if flows:
                    (out / f"{label}-feedback.csv").write_bytes(result.stderr)
                receipts[label] = {"pcm_sha256": sha(data), "frames": FRAMES,
                                   "peak": max(max(abs(v) for v in t) for t in pcm),
                                   "feedback_moved_total": sum(flows)}
        fixed, adaptive = reference["choir-fixed"], reference["choir-adaptive"]
        require(fixed[0][2] == adaptive[0][2], "one-way adaptation changed ecology")
        require(fixed[0][:2] != adaptive[0][:2], "adaptation had no audible PCM effect")
        off, off_up = reference["feedback-off"], reference["feedback-off-up5"]
        on, on_up = reference["feedback-on"], reference["feedback-on-up5"]
        require(off[0][2] == off_up[0][2], "pitch changed ecology with feedback disabled")
        require(off[0][:2] != off_up[0][:2], "transpose had no resonator effect")
        require(sum(on[2]) > 0 and sum(on_up[2]) > 0, "no actual resource feedback")
        require(on[0][2] != off[0][2], "feedback did not affect ecology PCM")
        require(on[0][2] != on_up[0][2], "pitch did not affect closed-loop ecology PCM")
        for label, (exe, args) in cases.items():
            existing = extracted / f"{label}-37.raw"
            prior = sha(existing.read_bytes())
            run([extracted / (exe + ".exe"), extracted / "score.txt", existing, *args, 37], extracted, False)
            require(sha(existing.read_bytes()) == prior, "existing output modified")
        for exe, args, invalid in (("habitat_choir", [0], [2]),
                                   ("habitat_feedback", [127,12], [128,12])):
            bad = extracted / "bad-score.txt"
            bad.write_text("42 1 163\n", encoding="ascii")
            for score, params, chunk in ((bad,args,37),(extracted/"score.txt",invalid,37),
                                         (extracted/"score.txt",args,0),(extracted/"score.txt",args,257)):
                target = extracted / "bad.raw"
                run([extracted / (exe + ".exe"), score, target, *params, chunk], extracted, False)
                require(not target.exists(), "invalid input created output")
    receipt = {"base": BASE, "donor": DONOR, "source_git_blobs": PINS,
               "compiler": subprocess.check_output([cc,"--version"],text=True).splitlines()[0],
               "ubsan": sanitize, "performances": receipts,
               "manifest_sha256": {p.relative_to(out).as_posix():sha(p.read_bytes())
                                   for p in sorted(out.rglob("*")) if p.is_file()}}
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2)+"\n",encoding="utf-8")
    print("Habitat Choir/Feedback: extracted PCM, ablation, partition, resource and refusal checks PASS")

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("output", type=pathlib.Path)
    p.add_argument("--cc", default="gcc")
    p.add_argument("--sanitize", action="store_true")
    a = p.parse_args()
    build(a.output.resolve(), a.cc, a.sanitize)
