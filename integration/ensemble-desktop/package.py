"""Private host-only ensemble add-on; no change to existing engine or target."""
import hashlib, json, shutil, subprocess, sys, tempfile, wave, zipfile
from pathlib import Path

BASE = "726fa0d0e04cdccf85419b1d677600e6f9030419"
BASE_ZIP = "2dbd9bf6bd8a897ea9f0b7197acad3980d7f4b08ad3633743d7aebda762f5d99"
PIN = "c7bc1724c90eb8f6eecf464776a6101167cbe716"
BLOBS = {
    "xeno.c": "53083864e01d585205e0d1fb11e16e8d2c6f6b58",
    "xeno.h": "50288565077f9f1ae2a3e4966b7e55338957008c",
    "sympathetic_interval.h": "d3e5523f95c8bf1942d6512fd387afabdf627f17",
    "prepared_performance.h": "5b0061bf22da42d7d9d6c8a1921e6ba2573c6180",
    "sustained_contact.h": "f257c5c2c5786871491a6ecfe796bd48ef7b52f4",
    "resonant_ensemble.h": "e4d10da14d85d4042c5f352128b9c376401d3ba0",
    "ensemble_score.c": "a1f2fda36690b65ef5635bc21deb382cd3872a87",
    "ensemble_score_example.txt": "ce7533ca0f39cb8a0a2395b8e54ae39792bf8b33",
}
EXE = "ensemble-score.exe"

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def blob(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()

def run(args, cwd, ok=True):
    result = subprocess.run([str(x) for x in args], cwd=cwd, timeout=120,
                            capture_output=True, text=True)
    require((result.returncode == 0) == ok,
            "Unexpected result: " + str(args) + "\n" + result.stdout + result.stderr)
    return result.stdout

def inventory(root):
    return {p.relative_to(root).as_posix(): sha(p.read_bytes())
            for p in sorted(root.rglob("*")) if p.is_file()
            and p != root/"manifest.json" and "__pycache__" not in p.parts}

def check_wav(path):
    with wave.open(str(path), "rb") as w:
        require((w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes())
                == (1, 2, 24000, 391200), "Unexpected ensemble WAV format")
        pcm = w.readframes(w.getnframes())
    require(any(pcm[:-14400]) and not any(pcm[-14400:]), "Audio or panic tail mismatch")

def extract(archive, root):
    with zipfile.ZipFile(archive) as z:
        require(z.testzip() is None, "ZIP CRC failure")
        z.extractall(root)

def build(archive, output, repo):
    require(not output.exists() and sha(archive.read_bytes()) == BASE_ZIP,
            "Wrong immutable base or existing output")
    with tempfile.TemporaryDirectory(prefix="VIBEWARE ensemble build ") as temp:
        root = Path(temp)/"collection"
        extract(archive, root)
        manifest = json.loads((root/"manifest.json").read_text())
        before = inventory(root)
        require(before == manifest["files"], "Base inventory mismatch")
        workshop = root/"ensemble"
        workshop.mkdir()
        for name, expected in BLOBS.items():
            data = subprocess.check_output(["git","-C",str(repo),"show",
                       PIN+":instruments/xenoresonator/"+name])
            require(blob(data) == expected, "Wrong source blob: "+name)
            (workshop/name).write_bytes(data)
        run(["gcc","-std=c11","-O2","-Wall","-Wextra","-Werror","-pedantic",
             "xeno.c","ensemble_score.c","-o",EXE], workshop)
        run([workshop/EXE, workshop/"ensemble_score_example.txt",
             workshop/"obsidian-choir.wav",256], workshop)
        check_wav(workshop/"obsidian-choir.wav")
        (workshop/"SOURCE-REVISION.txt").write_text(PIN+"\n",encoding="utf-8")
        (workshop/"START-HERE.txt").write_text(
            "Xenoresonator Resonant Ensemble — optional host-only score workshop\n"
            "Listen to obsidian-choir.wav (16.3 seconds). The original interactive\n"
            "Xenoresonator is unchanged. Four independent explicitly addressed\n"
            "voices; no live keyboard, MIDI allocation, FM-1 or CYDaux binding.\n\n"
            "From the collection root in PowerShell:\n"
            "New-Item -ItemType Directory '../My Ensemble'\n"
            "Copy-Item ensemble/ensemble_score_example.txt '../My Ensemble/edited.txt'\n"
            "notepad '../My Ensemble/edited.txt'\n"
            "& ./ensemble/ensemble-score.exe '../My Ensemble/edited.txt' '../My Ensemble/fresh.wav' 256\n"
            "python launch.py verify\n"
            "Keep edits and generated output outside the immutable collection.\n"
            "Renderer refuses existing output paths. Choose a new name for each render.\n\n"
            "Header: seed initial_material duration_ms voice_count (1..4).\n"
            "Events: ms slot op a b c. Times nondecreasing, before duration.\n"
            "Slot -1 broadcasts except strikes; other slots 0..voice_count-1.\n"
            "0 controls (excitation damping coupling 0..127); 1 strike (note 36..84, velocity 1..127, 0);\n"
            "2 release (0 0 0); 3 material (0..3 0 0); 4 interval (-12..12 0 0);\n"
            "5 touch (body 0..1, retained Q15 0..32768, 0); 6 panic (0 0 0);\n"
            "7 sustained contact (body 0..1, strength 0..127, 0).\n"
            "Rebuild in a separate copy: gcc -std=c11 -O2 xeno.c ensemble_score.c -o ensemble-score.exe\n"
            "Source pin "+PIN+"\n",encoding="utf-8")
        guide = root/"START-HERE.md"
        guide.write_text("# Optional Resonant Ensemble\n\n"
                         "Listen to ensemble/obsidian-choir.wav and follow ensemble/START-HERE.txt. "
                         "Edit scores outside the collection, including Habitat Score. "
                         "The eight existing instruments and their native engines remain unchanged.\n\n"
                         +guide.read_text(encoding="utf-8"),encoding="utf-8")
        after = inventory(root)
        require(set(before) <= set(after) and
                {n for n in before if before[n] != after[n]} == {"START-HERE.md"},
                "Unexpected original package change")
        require(set(after)-set(before) == {"ensemble/"+p.name for p in workshop.iterdir()},
                "Unexpected new path")
        manifest.update(ensemble={"source":PIN,"blobs":BLOBS,"base":BASE,
                                  "baseline_zip_sha256":BASE_ZIP,"scope":"host-only explicit-slot score"},
                        files=after)
        (root/"manifest.json").write_text(json.dumps(manifest,sort_keys=True,indent=2)+"\n",
                                          encoding="utf-8")
        with zipfile.ZipFile(output,"x",compression=zipfile.ZIP_DEFLATED) as z:
            for p in sorted(root.rglob("*")):
                if p.is_file():
                    z.write(p,p.relative_to(root).as_posix())
        print("ASSEMBLY_PASS preserved",len(before)-1,"original manifest entries; archive",sha(output.read_bytes()))

def probe(archive):
    with tempfile.TemporaryDirectory(prefix="VIBEWARE ensemble owner path ") as temp:
        root = Path(temp)/"extracted collection"
        extract(archive,root)
        run([sys.executable,root/"launch.py","verify"],Path(temp))
        w = root/"ensemble"
        for name, expected in BLOBS.items():
            require(blob((w/name).read_bytes()) == expected,"Extracted source mismatch")
        projects = Path(temp)/"My Ensemble"
        projects.mkdir()
        reference = (w/"obsidian-choir.wav").read_bytes()
        for chunk in (1,37,256):
            out = projects/f"fresh {chunk}.wav"
            run([w/EXE,w/"ensemble_score_example.txt",out,chunk],projects)
            require(out.read_bytes()==reference,"Extracted replay mismatch")
        # New owner composition in external workspace; never mutate collection.
        score = (w/"ensemble_score_example.txt").read_text()
        require(score.count("42 2 16000 4")==1,"Unexpected reference header")
        edited = projects/"edited score.txt"
        edited.write_text(score.replace("42 2 16000 4","43 2 16000 4"),encoding="utf-8")
        out = projects/"edited score.wav"
        run([w/EXE,edited,out,256],projects)
        check_wav(out)
        fresh = out.read_bytes()
        require(fresh != reference,"Edited score has identical PCM")
        run([w/EXE,edited,out,256],projects,ok=False)
        require(out.read_bytes()==fresh,"Existing render modified")
        run([sys.executable,root/"launch.py","verify"],projects)
        print("ENSEMBLE_EXTRACTED_PASS 391200 frames, three exact partitions, external edited score, overwrite refusal")
        print("reference_sha256",sha(reference),"edited_sha256",sha(fresh))

if __name__=="__main__":
    if len(sys.argv)==5 and sys.argv[1]=="build":
        build(*(Path(x).resolve() for x in sys.argv[2:]))
    elif len(sys.argv)==3 and sys.argv[1]=="probe":
        probe(Path(sys.argv[2]).resolve())
    else:
        raise SystemExit("build BASE.zip OUTPUT.zip REPO | probe OUTPUT.zip")
