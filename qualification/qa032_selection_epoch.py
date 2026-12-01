#!/usr/bin/env python3
"""QA-032: actual extracted Renaissance HTTP selection-epoch witness.
Run with the original package root as argument. No hardware or mock DSP.
Exit 1 if delayed previous-selection events can restart the selected engine.
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.error import HTTPError


def probe(bundle):
    bundle = Path(bundle).resolve()
    cmd = [sys.executable, str(bundle / "server.py"), "--no-build",
           "--repo-root", str(bundle / "source"), "--lib-dir", str(bundle / "lib"),
           "--port", "0"]
    with subprocess.Popen(cmd, cwd=bundle.parent, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, text=True) as proc:
        try:
            assert "Native preview only" in proc.stdout.readline()
            url = proc.stdout.readline().strip()
            base, token = url.split("/#token=", 1)

            def request(path, body=None):
                headers = {"X-Session-Token": token}
                data = None
                if body is not None:
                    headers["Content-Type"] = "application/json"
                    data = json.dumps(body).encode()
                try:
                    with urlopen(Request(base + path, data=data, headers=headers),
                                 timeout=10) as reply:
                        return reply.status, reply.read()
                except HTTPError as error:
                    return error.code, error.read()

            def select(k):
                code, state = request("/api/select", {"instrument": k})
                assert code == 200
                return json.loads(state)

            def audio(k):
                code, pcm = request(f"/api/audio?instrument={k}&frames=8192")
                assert code == 200 and len(pcm) == 32768
                return pcm

            rows = []
            for k in range(8):
                state = select(k)
                old = {"instrument": k, "event": "note", "a": 48, "b": 100}
                # Establish the exact serialized event was usable in epoch A.
                assert request("/api/event", old)[0] == 200
                assert any(audio(k))
                select((k + 1) % 8)
                assert request("/api/event", old)[0] == 409
                new_state = select(k)
                assert not any(audio(k)), (k, "reselection not silent")
                code, _ = request("/api/event", old)
                audible = any(audio(k))
                rows.append({"instrument": k, "delayed_event_status": code,
                             "pcm_nonzero_after_delayed_event": audible,
                             "state_keys_unchanged": sorted(state) == sorted(new_state)})
                assert request("/api/event", {"instrument": k, "event": "panic"})[0] == 200
                assert not any(audio(k)), (k, "panic not silent")
            print(json.dumps(rows, indent=2))
            return 1 if any(r["delayed_event_status"] == 200 and
                            r["pcm_nonzero_after_delayed_event"] for r in rows) else 0
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bundle")
    raise SystemExit(probe(parser.parse_args().bundle))
