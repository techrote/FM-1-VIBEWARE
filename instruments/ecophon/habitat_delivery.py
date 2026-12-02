"""Build a private native Ecophon Habitat Score evaluator and exercise its extracted contents."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import wave
import zipfile

SOURCE = Path(__file__).resolve().parent
FILES = ["ecophon.c","ecophon.h","environment_memory.h","resource_route.h","resource_route_demo.c","habitat_score.c","habitat_score_example.txt"]
EXPECTED_PCM = "0ba3f1a175e514f7275f77912e5bf4373cafc95fb878e9e18b5f1c555b8be0c2"
SUFFIX = ".exe" if os.name == "nt" else ""
FLAGS = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-pedantic"]
def digest(data):
    return hashlib.sha256(data).hexdigest()
def require(condition, message):
    if not condition:
        raise RuntimeError(message)
def build(directory, source, name):
    executable = directory / (name + SUFFIX)
    subprocess.run(["gcc", *FLAGS, "ecophon.c", source, "-o", executable.name],
                   cwd=directory, check=True)
    return executable
def render(executable, score, output):
    return subprocess.run([str(executable), str(score), str(output)],
                          cwd=executable.parent, capture_output=True)
def validate_wav(path):
    with wave.open(str(path), "rb") as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes())
                == (1, 2, 24000, 396000), "Unexpected PCM format or duration")
        raw = w.readframes(w.getnframes())
    require(len(raw) == 792000 and digest(raw) == EXPECTED_PCM, "Authored PCM mismatch")
    require(raw[-14400:] == bytes(14400), "Terminal panic silence mismatch")
    return digest(raw)
def main():
    package = SOURCE / "habitat-score-delivery"
    package.mkdir()
    for name in FILES:
        shutil.copyfile(SOURCE / name, package / name)
    score = package / "habitat_score_example.txt"
    player = build(package, "habitat_score.c", "habitat-score")
    demo = build(package, "resource_route_demo.c", "resource-route-demo")
    subprocess.run([str(demo)], cwd=package, check=True)
    wav = package / "migratory-seasons.wav"
    result = render(player, score, wav)
    require(result.returncode == 0, result.stderr.decode(errors="replace"))
    pcm = validate_wav(wav)
    (package / "migratory-seasons.csv").write_bytes(result.stdout)
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=SOURCE, text=True).strip()
    (package / "source-revision.txt").write_text(revision + "\n", encoding="utf-8")
    (package / "START-HERE.txt").write_text(
        "ECOPHON — Habitat Score / Migratory Seasons\n"
        "Private native evaluation; no FM-1 hardware, transport or flashing.\n"
        "Listen to migratory-seasons.wav and inspect its model CSV.\n"
        "Copy habitat_score_example.txt and edit the copy.\n"
        "Windows: .\\habitat-score.exe edited.txt fresh.wav > fresh.csv\n"
        "Linux: ./habitat-score edited.txt fresh.wav > fresh.csv\n"
        "The output WAV must not already exist.\n"
        "Header: seed preset blocks (100 ms each, 1..1200).\n"
        "Rows: block op a b c; chronological, up to 128 events.\n"
        "0 sets fertility/sharing/pressure (0..255); 1 captures slot 0/1;\n"
        "2 recalls slot 0/1; 3 routes resources to patch 0..3 with amount\n"
        "0..4096 (0 disables); 4 panic, terminal; unused operands zero.\n"
        "resource-route-demo with no arguments runs native invariants;\n"
        "an existing empty directory argument renders the 27-case gallery.\n"
        "Source: VIBEWARE " + revision + "\n", encoding="utf-8")
    manifest = {f.name: digest(f.read_bytes()) for f in sorted(package.iterdir())}
    (package / "SHA256SUMS").write_text(
        "".join(f"{value}  {name}\n" for name, value in manifest.items()), encoding="ascii")
    with tempfile.TemporaryDirectory(prefix="habitat extraction ") as tmp:
        tmp = Path(tmp)
        archive = tmp / "package.zip"
        with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
            for f in package.iterdir():
                z.write(f, f.name)
        extracted = tmp / "extracted package"
        with zipfile.ZipFile(archive) as z:
            z.extractall(extracted)
        require({f.name for f in extracted.iterdir()} == set(manifest) | {"SHA256SUMS"}, "Package entry mismatch")
        for name, expected in manifest.items():
            require(digest((extracted / name).read_bytes()) == expected, "Package hash mismatch: " + name)
        packaged = extracted / player.name
        packaged.chmod(0o755)
        rebuilt = build(extracted, "habitat_score.c", "rebuilt-score")
        for exe in (packaged, rebuilt):
            output = extracted / (exe.stem + "-fresh.wav")
            result = render(exe, extracted / score.name, output)
            require(result.returncode == 0, result.stderr.decode(errors="replace"))
            require(output.read_bytes() == wav.read_bytes(), "Extracted WAV differs")
            require(result.stdout == (package / "migratory-seasons.csv").read_bytes(), "Extracted CSV differs")
            before = output.read_bytes()
            require(render(exe, extracted / score.name, output).returncode == 2
                    and output.read_bytes() == before, "Existing output not preserved")
            bad = extracted / "invalid.txt"
            bad.write_text("42 1 164\n0 2 0 0 0\n", encoding="ascii")
            refused = extracted / "must-not-exist.wav"
            require(render(exe, bad, refused).returncode == 2 and not refused.exists(), "Invalid recall not refused")
    print("PASS: native resource invariants; exact authored PCM", pcm,
          "; clean extracted packaged/rebuilt execution, invalid recall and existing output refusal")
if __name__ == "__main__":
    main()
