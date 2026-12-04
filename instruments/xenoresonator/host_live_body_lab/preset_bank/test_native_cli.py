"""Execute the actual native audition CLI against the frozen SYNTH115 PCM witness."""
import hashlib
import json
import pathlib
import subprocess
import sys
import wave
import tempfile
from audition_preparation import read_preparation, score
from parity_cases import parity_cases

here = pathlib.Path(__file__).resolve().parent
out = pathlib.Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
q = json.loads((here / "bank.json").read_text(encoding="utf-8"))[1]
q = {k: q[k] for k in ("bodies", "links", "gain", "velocity")}
q["name"] = "User preparation"
q["bodies"][2][0] = 3
q["bodies"][2][1] = -11
q["bodies"][2][5] = 17
q["bodies"][2][7] = 231
q["links"] = [1, 127, 29, 62, 0, 93]
q["gain"] = 1400
q["velocity"] = 87
prep = {"format": "vibeware.xeno.preparation", "version": 1, "preparation": q}
saved = out / "Custom preparation.json"
saved.write_text(json.dumps(prep, indent=2), encoding="utf-8")
wav = out / "Custom preparation.wav"
cmd = [sys.executable, str(here / "audition_preparation.py"), str(saved), str(wav)]
subprocess.run(cmd, check=True, timeout=180)
with wave.open(str(wav), "rb") as f:
    assert (f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()) == (2, 2, 24000, 28800)
    pcm = f.readframes(f.getnframes())
assert any(pcm) and not any(pcm[-300*24*4:])
digest = hashlib.sha256(pcm).hexdigest()
assert digest == "d362e3ecdface935d00d3d3524ad0852d918b5232420c89486baaa3d5afabd57", digest
original = wav.read_bytes()
assert subprocess.run(cmd, timeout=30).returncode != 0
assert wav.read_bytes() == original
invalid = out / "invalid.json"
invalid.write_text(json.dumps({**prep, "version": 2}), encoding="utf-8")
rejected = out / "invalid.wav"
assert subprocess.run([sys.executable, str(here / "audition_preparation.py"), str(invalid), str(rejected)], timeout=30).returncode != 0
assert not rejected.exists()
invalid.unlink()
with tempfile.TemporaryDirectory(prefix="prep-parity-") as temp:
    root = pathlib.Path(temp)
    baseline_score = score(q, [60,64,67,72], 500, 400)
    for name, raw, accepted in parity_cases(prep):
        source = root / (name + ".json")
        source.write_bytes(raw.encode("utf-8"))
        try:
            parsed = read_preparation(source)
        except ValueError:
            assert not accepted, name
        else:
            assert accepted, name
            assert score(parsed, [60,64,67,72], 500, 400) == baseline_score, name
            assert all(type(v) is int for b in parsed["bodies"] for v in b), name
            assert all(type(v) is int for v in parsed["links"]), name
            assert type(parsed["gain"]) is int and type(parsed["velocity"]) is int, name
    alternate = root / "alternate.wav"
    subprocess.run([sys.executable, str(here / "audition_preparation.py"), str(root / "all-decimal-controls.json"), str(alternate)], check=True, timeout=180)
    with wave.open(str(alternate), "rb") as f:
        assert f.readframes(f.getnframes()) == pcm
print("PASS native: 16 shared JSON numeric/UTF-8 parity cases, alternate-number CLI PCM exact")
print("PASS native CLI: exact 28800-frame PCM", digest, "terminal silence, invalid input and overwrite refusal")
