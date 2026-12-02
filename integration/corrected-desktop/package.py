"""Private corrected desktop overlay; immutable inputs, no hardware access."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

BASE = "bac565238e821859be4b4a85c05662a3264321d8"
ASSESSMENT = "9e90408c5293991a1698c6bfc291d1f5cf12eb39"
SOURCE = "c886d776a18b16aa794ceb61c4a30afd40a0450a"
BASE_ZIP = "5fb2173efb1010fbf8b1f290759761e4934824befd16e40a2a325547e92977cf"
HABITAT_MANIFEST = "e29bb363f19bf50a4787503d8c3fbb278620a2da0cf5bb4677ea7e44e0f82be1"
BLOBS = {
    "instruments/ecophon/ecophon.c": "3b51b4d5b54d207cba2ca1c757467db12aee7357",
    "instruments/grimoire/orbit.c": "dbd38c99b0bf4e006d6a9de03625fea9f3454eb9",
}

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def blob(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()

def run(args, cwd=None):
    subprocess.run([str(x) for x in args], cwd=cwd, check=True, timeout=180)

def inventory(root):
    return {p.relative_to(root).as_posix(): sha(p.read_bytes())
            for p in sorted(root.rglob("*")) if p.is_file()
            and p != root / "manifest.json" and "__pycache__" not in p.parts}

def habitat_verify(habitat):
    require(sha((habitat / "SHA256SUMS").read_bytes()) == HABITAT_MANIFEST,
            "Habitat manifest not pinned Windows artifact")
    expected = {}
    for line in (habitat / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        require(Path(name).name == name and name not in expected, "Invalid Habitat entry")
        expected[name] = digest
    actual = {p.name: sha(p.read_bytes()) for p in habitat.iterdir()
              if p.is_file() and p.name != "SHA256SUMS"}
    require(actual == expected and len(expected) == 13, "Habitat inventory mismatch")
    require((habitat / "source-revision.txt").read_text().strip() == ASSESSMENT,
            "Habitat revision mismatch")

def build(archive, habitat, output, repo):
    require(not output.exists(), "Output already exists")
    require(sha(archive.read_bytes()) == BASE_ZIP, "Wrong immutable desktop archive")
    habitat_verify(habitat)
    # Both sources must be exact Git blobs; the Habitat artifact uses Windows newlines.
    sources = {}
    for path, expected in BLOBS.items():
        data = subprocess.check_output(["git", "-C", str(repo), "show", ASSESSMENT + ":" + path])
        require(blob(data) == expected, "Corrected source mismatch: " + path)
        sources[path] = data
    require((habitat / "ecophon.c").read_bytes().replace(b"\r\n", b"\n") ==
            sources["instruments/ecophon/ecophon.c"], "Habitat core differs from desktop correction")
    with tempfile.TemporaryDirectory(prefix="VIBEWARE corrected ") as tmp:
        root = Path(tmp) / "native"
        with zipfile.ZipFile(archive) as z:
            require(z.testzip() is None, "Base ZIP CRC failure")
            z.extractall(root)  # exact immutable archive verified above
        old = json.loads((root / "manifest.json").read_text())
        before = inventory(root)
        require(before == old["files"] and old["source"] == SOURCE and
                (root / "tooling-revision.txt").read_text().strip() == BASE, "Baseline identity mismatch")
        for name in ("ecophon.h", "environment_memory.h"):
            require((root / "instruments/ecophon" / name).read_bytes().replace(b"\r\n", b"\n") ==
                    (habitat / name).read_bytes().replace(b"\r\n", b"\n"), "Incompatible header: " + name)
        for path, data in sources.items():
            (root / path).write_bytes(data)
        run(["gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared",
             "instruments/ecophon/ecophon.c", "instruments/ecophon/fixture.c",
             "-o", "instruments/ecophon/ecof.dll"], root)
        run(["gcc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared",
             "instruments/grimoire/orbit.c", "companion/grimoire/session.c",
             "-o", "companion/grimoire/orbit.dll"], root)
        shutil.copytree(habitat, root / "habitat")
        # Keep the original source/tree as baseline identity, add explicit correction provenance.
        launcher = root / "launch.py"
        code = launcher.read_text()
        needle = '    manifest = json.loads((ROOT / "manifest.json").read_text(encoding="utf-8"))'
        require(code.count(needle) == 1, "Unexpected baseline launcher")
        code = code.replace(needle, needle + '\n    if manifest.get("assessment") != ' +
                            repr(ASSESSMENT) + ':\n        raise ValueError("Assessment pin mismatch")')
        launcher.write_text(code, encoding="utf-8")
        guide = root / "START-HERE.md"
        guide.write_text("# VIBEWARE corrected private desktop collection\n\n"
                         "Baseline desktop source: " + SOURCE + ". Packaging input: " + BASE +
                         ". Ecophon and Grimoire corrected engine source and Habitat Score: " +
                         ASSESSMENT + ". Other six engines and speech gallery are unchanged.\n\n"
                         "Python 3.12; extract to a new folder. Run python launch.py list, "
                         "python launch.py probe, or python launch.py ecophon / grimoire. "
                         "See habitat/START-HERE.txt for editable compositions; play "
                         "habitat/migratory-seasons.wav. The original speech composition workshop "
                         "is a separate immutable package. No firmware, hardware or redistribution.\n\n"
                         + guide.read_text(), encoding="utf-8")
        (root / "assessment-revision.txt").write_text(ASSESSMENT + "\n", encoding="utf-8")
        after = inventory(root)
        allowed = set(BLOBS) | {"instruments/ecophon/ecof.dll", "companion/grimoire/orbit.dll",
                                "launch.py", "START-HERE.md"}
        require(set(before) <= set(after) and
                {p for p in before if before[p] != after[p]} == allowed,
                "Unexpected original package change")
        require(set(after) - set(before) ==
                {"assessment-revision.txt"} | {"habitat/" + p.name for p in habitat.iterdir()},
                "Unexpected new package paths")
        old.update(assessment=ASSESSMENT, corrected_blobs=BLOBS, files=after)
        (root / "manifest.json").write_text(json.dumps(old, sort_keys=True, indent=2) + "\n")
        with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED) as z:
            for p in sorted(root.rglob("*")):
                if p.is_file():
                    z.write(p, p.relative_to(root).as_posix())
        print("Corrected desktop archive", sha(output.read_bytes()), "entries", len(after))

def probe(archive):
    with tempfile.TemporaryDirectory(prefix="VIBEWARE owner path with spaces ") as tmp:
        root = Path(tmp) / "extracted"
        with zipfile.ZipFile(archive) as z:
            require(z.testzip() is None, "Corrected ZIP CRC failure")
            z.extractall(root)
        run([sys.executable, root / "launch.py", "probe"], tmp)
        habitat = root / "habitat"
        habitat_verify(habitat)
        run([habitat / "resource-route-demo.exe"], tmp)
        out = Path(tmp) / "fresh score.wav"
        result = subprocess.check_output([str(habitat / "habitat-score.exe"),
                                          str(habitat / "habitat_score_example.txt"), str(out)],
                                         cwd=tmp, timeout=60)
        require(out.read_bytes() == (habitat / "migratory-seasons.wav").read_bytes(),
                "Extracted Habitat audio mismatch")
        require(result.replace(b"\r\n", b"\n") ==
                (habitat / "migratory-seasons.csv").read_bytes().replace(b"\r\n", b"\n"),
                "Extracted Habitat model mismatch")
        run([sys.executable, root / "launch.py", "verify"], tmp)
        print("CORRECTED_DESKTOP_EXTRACTED_PASS")

if __name__ == "__main__":
    if len(sys.argv) == 6 and sys.argv[1] == "build":
        build(*(Path(x).resolve() for x in sys.argv[2:]))
    elif len(sys.argv) == 3 and sys.argv[1] == "probe":
        probe(Path(sys.argv[2]).resolve())
    else:
        raise SystemExit("build BASE.zip HABITAT_DIR OUTPUT.zip REPO | probe OUTPUT.zip")
