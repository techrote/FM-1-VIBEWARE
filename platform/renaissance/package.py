#!/usr/bin/env python3
"""Build and verify a native audition bundle; no target install images."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import platform
import re
import subprocess
import sys
import zipfile
ROOT = Path(__file__).resolve().parents[2]
AUDITION = ROOT / "platform/renaissance/audition"
REPOSITORY = "https://github.com/techrote/FM-1-VIBEWARE"
INSTRUMENTS = ["xenoresonator", "chronomorph", "ecophon", "grimoire",
               "ferrophase", "reservoir", "voxform", "chimeravox"]
VERIFY_SOURCE = "#!/usr/bin/env python3\n\"\"\"Verify packaged bytes, then exercise the extracted native PCM service.\"\"\"\nimport hashlib\nimport json\nimport os\nfrom pathlib import Path\nimport subprocess\nimport sys\nHERE = Path(__file__).resolve().parent\ndef digest(path):\n    return hashlib.sha256(path.read_bytes()).hexdigest()\ndef runtime_environment():\n    environment = os.environ.copy()\n    if os.name == \"nt\":\n        windows = Path(environment.get(\"SystemRoot\", r\"C:\\Windows\"))\n        environment[\"PATH\"] = os.pathsep.join([str(Path(sys.executable).resolve().parent),\n                                               str(windows / \"System32\")])\n    return environment\ndef main():\n    if sys.version_info < (3, 12):\n        raise RuntimeError(\"Python 3.12 or newer is required.\")\n    manifest = json.loads((HERE / \"FILE_SHA256.json\").read_text(encoding=\"utf-8\"))\n    if manifest.get(\"schema\") != 1 or not isinstance(manifest.get(\"files\"), dict):\n        raise RuntimeError(\"Unsupported file manifest.\")\n    expected = manifest[\"files\"]\n    actual = set()\n    for path in HERE.rglob(\"*\"):\n        if path.is_symlink():\n            raise RuntimeError(f\"Unexpected symbolic link: {path}\")\n        if path.is_file():\n            relative = path.relative_to(HERE).as_posix()\n            if relative != \"FILE_SHA256.json\":\n                actual.add(relative)\n    if actual != set(expected):\n        raise RuntimeError(f\"Package file set differs: missing={sorted(set(expected)-actual)}, extra={sorted(actual-set(expected))}\")\n    for name in sorted(actual):\n        if digest(HERE / name) != expected[name]:\n            raise RuntimeError(f\"File hash mismatch: {name}\")\n    revision = json.loads((HERE / \"REVISION.json\").read_text(encoding=\"utf-8\"))\n    if revision[\"revision\"] != manifest[\"revision\"]:\n        raise RuntimeError(\"Revision manifest mismatch.\")\n    for name, sha256 in revision[\"source_sha256\"].items():\n        if digest(HERE / \"source\" / name) != sha256:\n            raise RuntimeError(f\"Source closure mismatch: {name}\")\n    print(f\"File set and SHA256 PASS: {len(actual)} files; revision {revision['revision']}\", flush=True)\n    if os.name == \"nt\":\n        print(\"Windows runtime check: PATH contains only Python and System32; no compiler directories.\", flush=True)\n    command = [sys.executable, str(HERE / \"server.py\"), \"--no-build\",\n               \"--repo-root\", str(HERE / \"source\"), \"--lib-dir\", str(HERE / \"lib\"), \"--self-test\"]\n    subprocess.run(command, cwd=HERE, env=runtime_environment(), check=True)\n    print(\"Extracted native audition PASS. No FM-1 hardware or physical evidence.\", flush=True)\n    return 0\nif __name__ == \"__main__\":\n    try:\n        raise SystemExit(main())\n    except (OSError, ValueError, KeyError, RuntimeError, subprocess.SubprocessError) as error:\n        print(f\"Verification failed: {error}\", file=sys.stderr)\n        raise SystemExit(1)\n"
def sha_bytes(data):
    return hashlib.sha256(data).hexdigest()
def sha(path):
    return sha_bytes(path.read_bytes())
def run(command, log, cwd=ROOT, env=None):
    result = subprocess.run(list(map(str, command)), cwd=cwd, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    log.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"Command failed ({result.returncode}): {command}\n{result.stdout}")
    return result.stdout
def safe_relative(name):
    path = PurePosixPath(name)
    if not name or path.is_absolute() or ".." in path.parts or "\\" in name or ":" in name:
        raise RuntimeError(f"Unsafe source path: {name}")
    return path.as_posix()
def committed_bytes(revision, name):
    name = safe_relative(name)
    result = subprocess.run(["git", "show", f"{revision}:{name}"], cwd=ROOT,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode:
        raise RuntimeError(f"Source absent from revision {revision}: {name}")
    data = (ROOT / name).read_bytes()
    if data != result.stdout:
        raise RuntimeError(f"Source differs from revision {revision}: {name}")
    return data
def note_files():
    notes = set()
    for name in INSTRUMENTS:
        directory = ROOT / "instruments" / name
        notes.update(directory.glob("*.md"))
        notes.update(directory.glob("*profile*.json"))
    for directory in [ROOT / "docs", ROOT / "qualification", ROOT / "platform/renaissance"]:
        if directory.is_dir():
            for path in directory.rglob("*.md"):
                if "renaissance" in path.relative_to(ROOT).as_posix().lower():
                    notes.add(path)
    for path in ROOT.iterdir():
        if path.is_file() and path.name.upper().startswith(("LICENSE", "NOTICE", "COPYING")):
            notes.add(path)
    return {path.relative_to(ROOT).as_posix() for path in notes}
def runtime_environment():
    environment = os.environ.copy()
    if os.name == "nt":
        windows = Path(environment.get("SystemRoot", r"C:\Windows"))
        environment["PATH"] = os.pathsep.join([str(Path(sys.executable).resolve().parent),
                                               str(windows / "System32")])
    return environment

def check_pe_imports(bundle, native, cc, logs):
    if os.name != "nt":
        return {}
    result = subprocess.run([cc, "-print-prog-name=objdump"], cwd=ROOT,
                            capture_output=True, text=True, check=True)
    objdump = result.stdout.strip()
    if not objdump:
        raise RuntimeError("Compiler did not identify its PE inspection tool.")
    inspected = {}
    for kind, item in native["libraries"].items():
        output = run([objdump, "-p", bundle / "lib" / item["file"]],
                     logs / f"imports-{kind}.log")
        imports = sorted(set(re.findall(r"(?im)^\s*DLL Name:\s*(\S+)", output)))
        if not imports:
            raise RuntimeError(f"No PE import table was identified for library {kind}.")
        forbidden = [name for name in imports if any(term in name.lower() for term in
                     ["libgcc", "libstdc++", "winpthread", "msys-", "cygwin"])]
        if forbidden:
            raise RuntimeError(f"Unbundled compiler runtime dependency in library {kind}: {forbidden}")
        inspected[kind] = imports
    return inspected

def package(out, cc):
    if out.exists() and any(out.iterdir()):
        raise RuntimeError("--out must be absent or empty.")
    out.mkdir(parents=True, exist_ok=True)
    revision = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                              capture_output=True, text=True, check=True).stdout.strip()
    if not re.fullmatch(r"[0-9a-f]{40}", revision):
        raise RuntimeError("Exact Git revision unavailable.")
    bundle = out / "bundle"
    bundle.mkdir()
    logs = out / "logs"
    logs.mkdir()
    run([sys.executable, AUDITION / "server.py", "--build-only", "--cc", cc,
         "--repo-root", ROOT, "--lib-dir", bundle / "lib"], logs / "build.log")
    native = json.loads((bundle / "lib/manifest.json").read_text(encoding="utf-8"))
    if set(native["libraries"]) != {str(i) for i in range(8)}:
        raise RuntimeError("Expected exactly eight native libraries.")
    pe_imports = check_pe_imports(bundle, native, cc, logs)
    closure = set(native["sources"]) | note_files() | {
        "platform/renaissance/audition/server.py", "platform/renaissance/audition/index.html",
        "platform/renaissance/audition/native.c", "platform/renaissance/package.py"}
    hashes = {}
    for name in sorted(closure):
        data = committed_bytes(revision, name)
        digest = sha_bytes(data)
        if name in native["sources"] and digest != native["sources"][name]:
            raise RuntimeError(f"Build source hash differs: {name}")
        destination = bundle / "source" / safe_relative(name)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(data)
        hashes[name] = digest
    for name in ["server.py", "index.html"]:
        (bundle / name).write_bytes((bundle / "source/platform/renaissance/audition" / name).read_bytes())
    (bundle / "verify.py").write_text(VERIFY_SOURCE, encoding="utf-8")
    revision_data = dict(repository=REPOSITORY, revision=revision, platform=sys.platform,
                         python=platform.python_version(), machine=platform.machine(),
                         native_compiler=native["compiler"], source_sha256=hashes,
                         disposition="Draft/HOLD; native audition only",
                         physical_evidence=False)
    (bundle / "REVISION.json").write_text(json.dumps(revision_data, indent=2) + "\n", encoding="utf-8")
    cards = "\n".join(f"- [{name}](source/{name})" for name in sorted(closure) if name.endswith(".md"))
    readme = f"""# FM-1 Renaissance native audition

Draft/HOLD. Native preview only; no physical FM-1 is connected or required.
Source revision: {revision} in {REPOSITORY}.
This package contains eight host libraries. It contains no target firmware or installation image.

## Start

Install Python 3.12 or newer for this operating system and architecture.
No compiler, pip packages, internet connection or companion is needed to run this package.

On Windows, open START.cmd. On Linux, run sh START.sh.
Alternatively run: python server.py --no-build --repo-root source --open
If the browser does not open, copy the complete printed 127.0.0.1 URL, including its token.
Use one active browser tab. Port 8765 is the default; --port 0 selects a free port.

Choose an instrument and press PLAY. Preview gain starts at 15%.
The browser plays actual C-core PCM; the panel does not synthesize replacement audio.
PANIC or Escape clears scheduled browser audio and stops the native engine.
Use Factory restore to return to deterministic initial state.
Stopping the server with Ctrl+C closes the session.

## Verify this extraction

Run: python verify.py

This checks the exact file set and SHA256 hashes, source provenance, all eight native
libraries, deterministic PCM, malformed input bounds, panic silence and the actual
localhost HTTP service. Windows runtime verification removes compiler directories
from PATH. FILE_SHA256.json excludes its own bytes; the build receipt records the
SHA256 of the complete test ZIP. These are integrity checks, not a digital signature.

## Evidence boundary

The C cores, queue and rate adapter are shared with the target candidate.
Browser buffers and this computer's audio system affect the preview.
This cannot establish physical FM-1 sound, controls, analogue behaviour, timing,
USB behaviour, flashing, recovery, stability or owner acceptance.
The Grimoire physical-delivery branch is independent.

## Source and audition notes

The exact compiled source closure and related notes are retained under source/.
lib/manifest.json records compiler identity, source hashes and library hashes.
To rebuild with GCC, run:
python source/platform/renaissance/audition/server.py --build-only --lib-dir rebuilt-lib

{cards}
"""
    (bundle / "README.md").write_text(readme, encoding="utf-8")
    launcher = """@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  python server.py --no-build --repo-root source --open
) else (
  py -3 server.py --no-build --repo-root source --open
)
if errorlevel 1 pause
"""
    (bundle / "START.cmd").write_bytes(launcher.replace("\n", "\r\n").encode("utf-8"))
    shell = '#!/bin/sh\ncd "$(dirname "$0")" || exit 1\nexec "${PYTHON:-python3}" server.py --no-build --repo-root source --open\n'
    (bundle / "START.sh").write_text(shell, encoding="utf-8")
    (bundle / "START.sh").chmod(0o755)
    files = {}
    for path in sorted(bundle.rglob("*")):
        if path.is_file():
            if path.suffix.lower() in {".elf", ".xip", ".bin", ".hex", ".uf2", ".fup"}:
                raise RuntimeError(f"Unexpected target/install image in native package: {path}")
            files[path.relative_to(bundle).as_posix()] = sha(path)
    file_manifest = dict(schema=1, revision=revision, files=files)
    (bundle / "FILE_SHA256.json").write_text(json.dumps(file_manifest, indent=2) + "\n", encoding="utf-8")
    archive = out / "native-audition-test.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zipped:
        for path in sorted(bundle.rglob("*")):
            if path.is_file():
                zipped.write(path, path.relative_to(bundle).as_posix())
    extracted = out / "fresh extraction with spaces" / "FM-1 native audition"
    extracted.mkdir(parents=True)
    with zipfile.ZipFile(archive) as zipped:
        zipped.extractall(extracted)
    run([sys.executable, extracted / "verify.py"], logs / "extracted-verification.log",
        cwd=extracted, env=runtime_environment())
    receipt = dict(status="PASS", revision=revision, repository=REPOSITORY,
                   platform=sys.platform, machine=platform.machine(),
                   python=platform.python_version(), file_count=len(files)+1,
                   source_file_count=len(hashes), native_library_count=8,
                   bundle=str(bundle), extracted_path=str(extracted),
                   extraction_path_contains_spaces=True,
                   windows_compiler_path_removed=os.name == "nt",
                   windows_pe_imports=pe_imports,
                   test_zip_sha256=sha(archive),
                   logs={path.name: sha(path) for path in sorted(logs.glob("*.log"))},
                   library_sha256={key: item["sha256"] for key, item in native["libraries"].items()},
                   scope="Native PCM, local HTTP and extracted runtime only",
                   physical_evidence=False)
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(f"Native audition package PASS: {bundle}\nReceipt: {out / 'receipt.json'}")
    return receipt

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="Absent or empty output directory")
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    args = parser.parse_args()
    if sys.version_info < (3, 12):
        parser.error("Python 3.12 or newer is required.")
    out = args.out.resolve()
    owned = False
    try:
        if out.exists() and (not out.is_dir() or any(out.iterdir())):
            raise RuntimeError("--out must be absent or empty.")
        out.mkdir(parents=True, exist_ok=True)
        owned = True
        package(out, args.cc)
        return 0
    except (OSError, ValueError, KeyError, RuntimeError, subprocess.SubprocessError) as error:
        if owned:
            (out / "receipt.json").write_text(json.dumps(dict(status="FAIL", error=str(error),
                physical_evidence=False), indent=2) + "\n", encoding="utf-8")
        print(f"Native package failed: {error}", file=sys.stderr)
        return 1
if __name__ == "__main__":
    raise SystemExit(main())
