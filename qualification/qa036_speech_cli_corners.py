#!/usr/bin/env python3
"""QA-036: independently exercise actual speech audition executables."""
import argparse
import concurrent.futures
import hashlib
import itertools
import pathlib
import re
import struct
import subprocess
import tempfile
import wave


def qualify(executables):
    with tempfile.TemporaryDirectory(prefix="QA speech output ") as tmp:
        root = pathlib.Path(tmp)
        def invoke(exe, path, controls):
            return subprocess.run([str(exe), "phonemes", str(path),
                                   "AA1 SH IY2 UW1 HH", *map(str, controls)],
                                  cwd=root, capture_output=True, text=True, timeout=30)
        def verify(path, proc):
            assert proc.returncode == 0, proc.stderr
            data = path.read_bytes()
            with wave.open(str(path), "rb") as w:
                assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, 24000)
                frames = w.getnframes()
                pcm = w.readframes(frames)
            assert len(data) == 44 + 2 * frames
            assert struct.unpack_from("<I", data, 4)[0] == len(data) - 8
            assert struct.unpack_from("<I", data, 40)[0] == len(pcm)
            assert not any(pcm[-24000:])
            peak = max(abs(x[0]) for x in struct.iter_unpack("<h", pcm))
            assert 0 < peak <= 16000
            m = re.search(r"start=0 frames=(\d+) peak=(\d+)", proc.stdout)
            assert m and (int(m[1]) + 12000, int(m[2])) == (frames, peak)
            return hashlib.sha256(data).hexdigest(), frames, peak
        controls = list(itertools.product([36, 84], [50, 200], [0, 255],
                                          [0, 255], [0, 255], [255], [0, 255]))
        reference = None
        for j, exe in enumerate(executables):
            rows = []
            for i, values in enumerate(controls):
                path = root / f"corner {j} {i}.wav"
                rows.append(verify(path, invoke(exe, path, values)))
            if reference is None:
                reference = rows
            else:
                assert rows == reference, "compiler/OS PCM mismatch"
            # Race 8 invocations for an absent filename; exactly one owns it.
            race = root / f"contended {j}.wav"
            with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
                results = list(pool.map(lambda v: invoke(exe, race, v), controls[:8]))
            winners = [i for i, p in enumerate(results) if p.returncode == 0]
            assert len(winners) == 1
            assert all(p.returncode == 2 for i, p in enumerate(results) if i not in winners)
            assert verify(race, results[winners[0]]) == rows[winners[0]]
            print(f"{exe.name}: {len(rows)} corners, 8-way exclusive output PASS")
        print(f"peak range {min(r[2] for r in reference)}..{max(r[2] for r in reference)}")
        print(f"distinct WAVs {len(set(r[0] for r in reference))}/{len(reference)}")
        print(f"frames range {min(r[1] for r in reference)}..{max(r[1] for r in reference)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executables", nargs="+", type=pathlib.Path)
    qualify([p.resolve() for p in parser.parse_args().executables])
