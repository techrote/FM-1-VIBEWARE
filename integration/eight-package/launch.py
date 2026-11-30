"""Private Windows native package for frozen #56. No target or hardware access."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
SOURCE = "c886d776a18b16aa794ceb61c4a30afd40a0450a"
TREE = "743f4423f658db163a717e1af75903b75355d9a3"
LIVE = {
    "xenoresonator": ("instruments/xenoresonator", "live.py", "live.dll", False, "Xenoresonator", "test_live.py"),
    "ecophon": ("instruments/ecophon", "live.py", "ecof.dll", True, "Ecophon", "test_arc_http.py"),
    "chronomorph": ("instruments/chronomorph", "live.py", "chronomorph-live.dll", False, "Chronomorph", "live_test.py"),
    "grimoire": ("companion/grimoire", "host.py", "orbit.dll", False, "Orbit Gate", "smoke.py"),
}
SPEECH = {"voxform": "voxform-intelligible.wav", "glossolalia": "glossolalia-generated.wav",
          "chimeravox": "chimera-2.wav", "semantic-herald": "herald-0.wav"}

def run(args, cwd=ROOT):
    subprocess.run([str(a) for a in args], cwd=cwd, check=True, timeout=120)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def inventory():
    return {p.relative_to(ROOT).as_posix(): sha(p) for p in sorted(ROOT.rglob("*"))
            if p.is_file() and p != ROOT/"manifest.json" and "__pycache__" not in p.parts}

def verify():
    manifest = json.loads((ROOT / "manifest.json").read_text(encoding="utf-8"))
    if manifest.get("source") != SOURCE or manifest.get("tree") != TREE or manifest.get("files") != inventory():
        raise ValueError("Package source or file manifest mismatch")
    print("PACKAGE_INTEGRITY_PASS", len(manifest["files"]), SOURCE)

def render(out):
    out.mkdir(parents=True, exist_ok=True)
    speech = ROOT / "speech"
    run([speech/"voxform.exe", "--text", out/"voxform-intelligible.wav", "hello machine voice", 57, 100, 0, 128, 150, 190])
    run([speech/"glossolalia.exe", "--generate", out/"glossolalia-generated.wav", 12345, 16, 128, 52, 80, 180, 35, 165])
    run([speech/"population.exe", out])

def serve(name, probe_only=False):
    sys.path.insert(0, str(ROOT/"catalogue"))
    from selector import launch
    folder, entry, library, flag, page, _ = LIVE[name]
    # The retained selector writes its server log beside the executable.
    # Use a disposable directory so repeated owner launches retain exact package identity.
    with tempfile.TemporaryDirectory(prefix="VIBEWARE interactive ") as td:
        runtime = Path(td)/"runtime"
        shutil.copytree(ROOT/folder, runtime)
        launch(runtime, dict(entry=entry, library=library, library_flag=flag, page=page, name=name), probe_only)

def probe():
    for name, (folder, entry, library, flag, page, test) in LIVE.items():
        path = ROOT/folder
        run([sys.executable, path/test, path/library], cwd=path)
        serve(name, True)
    for name in ("voxform", "glossolalia"):
        run([ROOT/"speech"/(name+".exe"), "--test"])
    with tempfile.TemporaryDirectory(prefix="VIBEWARE speech replay ") as td:
        out = Path(td)
        render(out)
        expected = {p.name: sha(p) for p in (ROOT/"speech"/"gallery").glob("*.wav")}
        actual = {p.name: sha(p) for p in out.glob("*.wav")}
        if len(expected) != 11 or actual != expected:
            raise ValueError("Extracted speech replay mismatch")
    print("PACKAGE_PROBE_PASS four native HTTP/lifecycle arms and eleven exact speech WAVs")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("command", choices=["list", "verify", "probe", "render", *LIVE, *SPEECH])
    a = p.parse_args()
    if a.command == "render":
        render(ROOT/"speech"/"gallery")
        return
    verify()
    if a.command == "list":
        print("Interactive instruments:", ", ".join(LIVE))
        print("Speech specimen audition:", ", ".join(SPEECH))
    elif a.command == "probe":
        probe()
    elif a.command in LIVE:
        serve(a.command)
    elif a.command in SPEECH:
        if os.name != "nt":
            raise RuntimeError("Windows audition package")
        os.startfile(str(ROOT/"speech"/"gallery"/SPEECH[a.command]))

if __name__ == "__main__":
    main()
