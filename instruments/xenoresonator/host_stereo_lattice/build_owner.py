"""Build a portable, host-only Stereo Lattice owner ZIP from exact admitted inputs."""
import hashlib
import pathlib
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
INSTRUMENTS = HERE.parent.parent
PINS = {
    # Derived builder: donor 1d0658097eb1fdf2e14b848b44b905d6ad8ce122 plus file-origin loader correction.
    "stereo_studio.py": (HERE / "stereo_studio.py", "801d1b9f51b9d87e5508316a7aa67e820de3dda3"),
    "stereo_studio_test.mjs": (HERE / "stereo_studio_test.mjs", "e164d66782b8abdb44cfc1011c688b3f71357a44"),
    "studio_live.html": (HERE / "studio_live.html", "725b71bde1ea369db02593cfdf37731605e31144"),
    "poly_worklet.js": (HERE / "poly_worklet.js", "06d29184954b2be5dd2c56d266e5d1a139fe529f"),
    "studio_gestures.js": (HERE / "studio_gestures.js", "6a47fd77a32a93be624dd6cb0b702a0c1cecfd78"),
    "xeno.c": (INSTRUMENTS / "xenoresonator-performance/xeno.c", "53083864e01d585205e0d1fb11e16e8d2c6f6b58"),
    "xeno.h": (INSTRUMENTS / "xenoresonator-performance/xeno.h", "50288565077f9f1ae2a3e4966b7e55338957008c"),
    "resonant_bridge.h": (INSTRUMENTS / "xenoresonator-performance/resonant_bridge.h", "2d8095ed6e89f9c6dcc96449fbc93b6e65e846bb"),
    "resonant_keys.h": (INSTRUMENTS / "xenoresonator-performance/resonant_keys.h", "f7d2a0d382252dee1c32b66a1224a330f885a14b"),
    "resonant_ensemble.h": (INSTRUMENTS / "xenoresonator-performance/resonant_ensemble.h", "e4d10da14d85d4042c5f352128b9c376401d3ba0"),
    "sustained_contact.h": (INSTRUMENTS / "xenoresonator-performance/sustained_contact.h", "f257c5c2c5786871491a6ecfe796bd48ef7b52f4"),
    "prepared_performance.h": (INSTRUMENTS / "xenoresonator-performance/prepared_performance.h", "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180"),
    "sympathetic_interval.h": (INSTRUMENTS / "xenoresonator-performance/sympathetic_interval.h", "d3e5523f95c8bf1942d6512fd387afabdf627f17"),
    "poly_panel.c": (INSTRUMENTS / "habitat-performance/poly_panel.c", "84c506e061319534019a204d8cecec7b401fb69d"),
    "stereo_panel.c": (INSTRUMENTS / "habitat-performance/stereo_panel.c", "4a0566e1e48eebd5148d26c8380832833894b6ca"),
}

def blob_id(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode("ascii") + b"\0" + data).hexdigest()

def main():
    archive = pathlib.Path(sys.argv[1]).resolve()
    if archive.exists():
        raise FileExistsError(archive)
    archive.parent.mkdir(parents=True, exist_ok=True)
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=HERE, text=True).strip()
    with tempfile.TemporaryDirectory(prefix="Stereo Lattice build ") as tmp:
        root = pathlib.Path(tmp) / "owner package"
        src = root / "source"
        src.mkdir(parents=True)
        for name, (path, sha) in PINS.items():
            # Read the exact committed bytes, not a potentially CRLF-transformed checkout.
            data = subprocess.check_output(["git", "show", revision + ":" + path.relative_to(INSTRUMENTS.parent).as_posix()], cwd=HERE)
            if blob_id(data) != sha:
                raise ValueError("Input blob mismatch: " + name)
            (src / name).write_bytes(data)
        shutil.copyfile(HERE / "test_actual_stereo_browser.py", src / "test_actual_stereo_browser.py")
        (root / "SOURCE-REVISION.txt").write_text(revision + "\n", encoding="utf-8")
        (root / "SOURCE-BLOBS.txt").write_text("".join(sha + "  source/" + name + "\n" for name, (_, sha) in sorted(PINS.items())), encoding="utf-8")
        (root / "START.txt").write_text(
            "Extract this archive; open Stereo Lattice.html in a browser with 24 kHz AudioWorklet support.\n"
            "Start audio, play with Z S X D C V G B H N J M , or pointer; Space toggles pedal outside form fields.\n"
            "Stereo width atomically resets the pan spread; spatial layouts and per-slot sliders adjust requested positions. Contact and bridge alter the resonant sound. Focus loss or Panic / stop closes the graph.\n"
            "Two native stereo reference recordings are in gallery/. No normalization. Host-only Draft/HOLD; not firmware.\n"
            "Linux source rebuild: python source/stereo_studio.py rebuilt gcc; node source/stereo_studio_test.mjs rebuilt.\n"
            "Source rebuild requires GCC, Clang with wasm32/lld, Python and Node. Windows browser use does not require those compilers.\n"
            "Provenance: selective custody a62bdcab552f682c77d7468801b3b5389bf4defa; ten engine blobs already admitted. No public distribution or physical approval.\n",
            encoding="utf-8")
        subprocess.run([sys.executable, str(src / "stereo_studio.py"), str(root), "gcc"], check=True)
        files = sorted(p for p in root.rglob("*") if p.is_file())
        (root / "SHA256SUMS.txt").write_text("".join(hashlib.sha256(p.read_bytes()).hexdigest() + "  " + p.relative_to(root).as_posix() + "\n" for p in files), encoding="utf-8")
        with zipfile.ZipFile(archive, "x", zipfile.ZIP_DEFLATED) as z:
            for p in sorted(root.rglob("*")):
                if p.is_file():
                    z.write(p, p.relative_to(root).as_posix())
        # Execute the actual shipped Node/WASM callback and compare against both native WAVs.
        extracted = pathlib.Path(tmp) / "clean extracted owner"
        with zipfile.ZipFile(archive) as z:
            assert z.testzip() is None
            z.extractall(extracted)
        subprocess.run(["node", str(extracted / "source/stereo_studio_test.mjs"), str(extracted)], check=True)
        print("Owner ZIP SHA256", hashlib.sha256(archive.read_bytes()).hexdigest())

if __name__ == "__main__":
    main()
