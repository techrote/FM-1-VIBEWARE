#!/usr/bin/env python3
"""FM-1 Renaissance native audition. Python 3.12+, standard library only.

Source checkout: python platform/renaissance/audition/server.py --open
Build package libraries: python .../server.py --build-only --lib-dir OUTPUT/lib
Prebuilt package: place server.py and index.html beside lib/, then:
  python server.py --no-build --open

Eight independent C libraries use the exact target RenRuntime. The browser
receives signed 16-bit stereo PCM at 44.1 kHz; it contains no substitute synth.
The local service is single-session, bound only to 127.0.0.1. No hardware access.
"""
from __future__ import annotations

import argparse
import ctypes
import hashlib
import hmac
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlsplit
import webbrowser

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2] if len(HERE.parents) > 2 else HERE
RATE = 44100
MAX_FRAMES = 8192
ABI = 1
SUFFIX = ".dll" if os.name == "nt" else ".dylib" if sys.platform == "darwin" else ".so"
SOURCES = [
    ["xenoresonator/xeno_m2.c"], ["chronomorph/chrono_m2.c"],
    ["ecophon/eco_m2.c"], ["grimoire/orbit_m2.c"],
    ["ferrophase/ferrophase.c"], ["reservoir/reservoir.c"],
    ["voxform/voxform.c", "voxform/mouth.c"],
    ["voxform/voxform.c", "voxform/mouth.c", "chimeravox/renaissance.c"],
]
INFO = [
    dict(name="Xeno Matter", macros=["Energy", "Decay", "Bond"], mode="Bow",
         action="Strike", scenes=["Singing Glass", "Alien Vessel", "Bowed Grain",
         "Prepared Wood", "Sympathetic Memory", "Molten Alloy"],
         idea="Strike, rub and prepare a coupled resonant object."),
    dict(name="Chrono Gravity", macros=["Tempo", "Gravity", "Migration"], mode="Freeze",
         action="Perturb", scenes=["Tidal Attraction", "Capture", "Repulsive Flock",
         "Time Glass", "Collision Orchard", "Migrating Memory"],
         idea="Attract and repel three clocks; shift the events between them."),
    dict(name="Ecophon Habitat", macros=["Fertility", "Sharing", "Pressure"], mode="Pause",
         action="Intervene", scenes=["Symbiotic Basin", "Predator Edge", "Tidal Niches",
         "Drought Bank", "Seasonal Choir", "Selection Garden"],
         idea="Feed an ecosystem whose populations and interactions shape its sound."),
    dict(name="Grimoire Orbit 2", macros=["Gravity", "Eccentricity", "Memory"], mode="Freeze",
         action="Perturb", scenes=["Resonant Constellation", "Capture Choir", "Counterrotating Dust",
         "Fast Comet", "Palimpsest", "Unbound Glass"],
         idea="Couple four orbits, capture encounters and record a returning path."),
    dict(name="FERROPHASE", macros=["Field", "Memory", "Disorder"], mode="Freeze",
         action="Perturb", scenes=["Iron Choir", "Remanence", "Ferrite Bells",
         "Frustrated Glass", "Domain Storm", "Compass Pulse"],
         idea="Push magnetic domains through alignment, remanence and disagreement."),
    dict(name="RESERVOIR", macros=["Pressure", "Valves", "Memory"], mode="Freeze",
         action="Inject", scenes=["Cascade", "Tide Pool", "Siphon Bells",
         "Countercurrent", "Lock Chamber", "Pressure Choir"],
         idea="Fill four compartments and let pressure, check valves and siphons speak."),
    dict(name="VOXFORM Mouth", macros=["Mouth", "Breath", "Legato"], mode="Repeat",
         action="Rephrase", scenes=["Moving Mouth", "Long Vowels", "Air and Friction", "Vowel Path"],
         idea="Perform live mouth shape, breath and coarticulation inside a planned phrase."),
    dict(name="CHIMERAVOX R", macros=["Identity", "Mouth", "Coupling"], mode="Freeze",
         action="Exchange", scenes=["Duet", "Antiphon", "Molt", "Choir"],
         idea="Two mouths exchange identity and retain a leaky memory of performed vowels."),
]
EVENTS = dict(note=1, release=2, panic=3, scene=4, parameter=5, delta=6,
              play=7, next_scene=8, freeze=9, perturb=10, record=11, recall=12, reset=13)
STATE_KEYS = ["abi", "instrument", "scenes", "scene", "macro0", "macro1", "macro2",
              "note", "velocity", "gate", "mode", "recall", "active", "queued",
              "overflows", "rejected", "processed", "peak", "runtime_bytes",
              "sample_rate", "panic_pending"]


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def library_path(directory: Path, kind: int) -> Path:
    return directory / f"renaissance-{kind}{SUFFIX}"


def verified(directory: Path, root: Path) -> bool:
    try:
        manifest = json.loads((directory / "manifest.json").read_text(encoding="utf-8"))
        if manifest["abi"] != ABI or len(manifest["libraries"]) != 8:
            return False
        for i in range(8):
            if sha(library_path(directory, i)) != manifest["libraries"][str(i)]["sha256"]:
                return False
        # Source packages must match their binaries. A binary-only package keeps
        # the recorded provenance but cannot repeat this source-side comparison.
        for name, digest in manifest["sources"].items():
            path = root / name
            if path.is_file() and sha(path) != digest:
                return False
        return True
    except (OSError, ValueError, KeyError, TypeError):
        return False


def build(directory: Path, root: Path, cc: str) -> None:
    wrapper = root / "platform/renaissance/audition/native.c"
    if not wrapper.is_file():
        raise RuntimeError("C sources are absent. Use a matching prebuilt lib/ package, or run from the source checkout.")
    directory.mkdir(parents=True, exist_ok=True)
    flags = [cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared"]
    if os.name == "nt":
        flags.append("-static-libgcc")
    else:
        flags.append("-fPIC")
    inputs = {wrapper, root / "platform/renaissance/engine.h",
              root / "platform/renaissance/runtime.h", root / "platform/emulator/rate.h"}
    libraries = {}
    for kind, names in enumerate(SOURCES):
        paths = [root / "instruments" / name for name in names]
        inputs.update(paths)
        for path in paths:
            inputs.update(path.parent.glob("*.h"))
        output = library_path(directory, kind)
        command = flags + [f"-DREN_KIND={kind}", str(wrapper)] + list(map(str, paths)) + ["-o", str(output)]
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError(f"Native build {kind} failed:\n{result.stdout}{result.stderr}")
        libraries[str(kind)] = {"name": INFO[kind]["name"], "file": output.name, "sha256": sha(output)}
        print(f"Built {kind}: {INFO[kind]['name']}", flush=True)
    compiler = subprocess.run([cc, "--version"], capture_output=True, text=True, check=True).stdout.splitlines()[0]
    manifest = dict(abi=ABI, platform=sys.platform, compiler=compiler, sample_rate=RATE,
                    channels=2, pcm="signed 16-bit little endian",
                    libraries=libraries,
                    sources={str(p.relative_to(root)).replace(os.sep, "/"): sha(p) for p in sorted(inputs)})
    (directory / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


class Native:
    def __init__(self, path: Path, kind: int):
        self.dll = ctypes.CDLL(str(path.resolve()))
        self.dll.ren_host_abi.argtypes = []
        self.dll.ren_host_abi.restype = ctypes.c_uint
        self.dll.ren_host_kind.argtypes = []
        self.dll.ren_host_kind.restype = ctypes.c_uint
        self.dll.ren_host_reset.argtypes = []
        self.dll.ren_host_reset.restype = None
        self.dll.ren_host_event.argtypes = [ctypes.c_int] * 5
        self.dll.ren_host_event.restype = ctypes.c_int
        self.dll.ren_host_render.argtypes = [ctypes.POINTER(ctypes.c_int16), ctypes.c_uint]
        self.dll.ren_host_render.restype = ctypes.c_int
        self.dll.ren_host_state.argtypes = [ctypes.POINTER(ctypes.c_uint32), ctypes.c_uint]
        self.dll.ren_host_state.restype = ctypes.c_uint
        if self.dll.ren_host_abi() != ABI or self.dll.ren_host_kind() != kind:
            raise RuntimeError(f"Library ABI/kind mismatch: {path}")
        self.reset()
        if self.state()["scenes"] != len(INFO[kind]["scenes"]):
            raise RuntimeError(f"Scene manifest mismatch: {path}")

    def reset(self):
        self.dll.ren_host_reset()

    def event(self, kind: int, a=0, b=0, origin=0, delta=0) -> bool:
        return bool(self.dll.ren_host_event(kind, a, b, origin, delta))

    def render(self, frames: int) -> bytes:
        if not 0 <= frames <= MAX_FRAMES:
            raise ValueError("frame count outside native bound")
        pcm = (ctypes.c_int16 * (frames * 2))()
        if self.dll.ren_host_render(pcm, frames) != frames:
            raise RuntimeError("Native render rejected its buffer")
        raw = bytes(pcm)
        if sys.byteorder != "little":
            import array
            samples = array.array("h", raw)
            samples.byteswap()
            raw = samples.tobytes()
        return raw

    def state(self) -> dict:
        words = (ctypes.c_uint32 * len(STATE_KEYS))()
        if self.dll.ren_host_state(words, len(words)) != len(words):
            raise RuntimeError("Native state ABI mismatch")
        result = dict(zip(STATE_KEYS, map(int, words)))
        result["macros"] = [result.pop(f"macro{i}") for i in range(3)]
        return result


def self_test(engines: list[Native]) -> None:
    for i, engine in enumerate(engines):
        renders = []
        for repeat in range(2):
            engine.reset()
            assert engine.event(EVENTS["note"], 48, 100)
            raw = b"".join(engine.render(2205) for _ in range(12))
            assert any(raw), (i, "silent note")
            renders.append(hashlib.sha256(raw).hexdigest())
        assert renders[0] == renders[1], (i, "nondeterministic")
        assert not engine.event(EVENTS["parameter"], 256, 100), (i, "foreign input wrapped")
        assert not engine.event(EVENTS["parameter"], 0, -1), (i, "negative input wrapped")
        assert engine.event(EVENTS["panic"])
        assert engine.event(EVENTS["note"], 50, 90)
        assert engine.render(0) == b""
        assert not any(engine.render(256)), (i, "panic barrier")
        assert any(b"".join(engine.render(2205) for _ in range(12))), (i, "fresh performance blocked")
        assert engine.event(EVENTS["panic"])
        assert not any(engine.render(8192)), (i, "panic tail")
        engine.reset()
        print(f"Self-test {i} PASS {renders[0]}", flush=True)


class AuditionServer(HTTPServer):
    def __init__(self, address, engines: list[Native], html: bytes):
        self.engines = engines
        self.selected = 0
        self.generation = 0  # server-owned, never reused within a session
        self.token = secrets.token_urlsafe(24)
        self.html = html
        super().__init__(address, Handler)

    def state(self):
        state = self.engines[self.selected].state()
        state["generation"] = self.generation
        state["instruments"] = INFO
        return state

    def close_audio(self):
        for engine in self.engines:
            engine.event(EVENTS["panic"])
            engine.render(256)


class Handler(BaseHTTPRequestHandler):
    server: AuditionServer

    def log_message(self, fmt, *args):
        # Continuous PCM requests are deliberately quiet.
        if args and isinstance(args[1] if len(args) > 1 else "", str) and args[1].startswith(("4", "5")):
            super().log_message(fmt, *args)

    def reply(self, status: int, data: bytes, content_type="application/json"):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; connect-src 'self'; media-src 'self' blob:")
        self.end_headers()
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            pass

    def json(self, status: int, value):
        self.reply(status, json.dumps(value).encode("utf-8"))

    def authorized(self, api: bool) -> bool:
        expected = f"127.0.0.1:{self.server.server_port}"
        origin = self.headers.get("Origin")
        if self.headers.get("Host") != expected or (origin and origin != f"http://{expected}"):
            self.json(403, {"error": "Use the printed 127.0.0.1 session URL."})
            return False
        if api and not hmac.compare_digest(self.headers.get("X-Session-Token", "").encode("utf-8"), self.server.token.encode("ascii")):
            self.json(403, {"error": "Session token missing or expired; reopen the printed URL."})
            return False
        return True

    def do_GET(self):
        route = urlsplit(self.path)
        if not self.authorized(route.path.startswith("/api/")):
            return
        if route.path == "/":
            self.reply(200, self.server.html, "text/html; charset=utf-8")
        elif route.path == "/api/state":
            self.json(200, self.server.state())
        elif route.path == "/api/audio":
            try:
                query = parse_qs(route.query, strict_parsing=True)
                kind = int(query["instrument"][0])
                generation = int(query["generation"][0])
                if len(query["generation"]) != 1 or len(query["instrument"]) != 1:
                    raise ValueError
                frames = int(query.get("frames", ["2205"])[0])
                if not 1 <= frames <= MAX_FRAMES:
                    raise ValueError
            except (KeyError, ValueError):
                self.json(400, {"error": "Audio requires instrument, generation and 1..8192 frames."})
                return
            if kind != self.server.selected or generation != self.server.generation:
                self.json(409, {"error": "Selection generation changed; discard stale audio request."})
                return
            self.reply(200, self.server.engines[kind].render(frames), "application/octet-stream")
        else:
            self.json(404, {"error": "Unknown route."})

    def do_POST(self):
        route = urlsplit(self.path).path
        if not self.authorized(True):
            return
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 2048 or self.headers.get_content_type() != "application/json":
                raise ValueError
            body = json.loads(self.rfile.read(size))
            if not isinstance(body, dict):
                raise ValueError
            kind = body.get("instrument")
            if type(kind) is not int or not 0 <= kind < len(self.server.engines):
                raise ValueError
        except (ValueError, json.JSONDecodeError):
            self.json(400, {"error": "Expected bounded JSON with an instrument index."})
            return
        if route not in ("/api/select", "/api/event"):
            self.json(404, {"error": "Unknown route."})
            return
        generation = body.get("generation")
        if type(generation) is not int or generation < 0:
            self.json(400, {"error": "Expected current server generation."})
            return
        if generation != self.server.generation:
            self.json(409, {"error": "Selection generation changed; discard stale request."})
            return
        if route == "/api/select":
            self.server.close_audio()
            self.server.generation += 1
            self.server.selected = kind
            self.server.engines[kind].reset()
            self.json(200, self.server.state())
            return
        if route != "/api/event":
            self.json(404, {"error": "Unknown route."})
            return
        if kind != self.server.selected:
            self.json(409, {"error": "Instrument changed; discard stale control request."})
            return
        event = body.get("event")
        values = [body.get(key, 0) for key in ("a", "b", "origin", "delta")]
        if not isinstance(event, str) or event not in EVENTS or any(type(v) is not int or not -32768 <= v <= 32767 for v in values):
            self.json(400, {"error": "Unknown event or invalid integer payload."})
            return
        engine = self.server.engines[kind]
        accepted = engine.event(EVENTS[event], *values)
        # Panic and restore are also ownership barriers: delayed commands and
        # render requests from before either operation must not restart audio.
        if accepted and event in ("panic", "reset"):
            self.server.generation += 1
        state = engine.state()
        state["generation"] = self.server.generation
        self.json(200 if accepted else 422, dict(accepted=accepted, state=state,
                  error=None if accepted else "Event refused; queue overflow requests panic."))


def http_self_test(engines: list[Native]) -> None:
    """Exercise the actual loopback protocol with real C PCM, not a mock."""
    import threading
    from urllib.error import HTTPError
    from urllib.request import Request, urlopen

    server = AuditionServer(("127.0.0.1", 0), engines, (HERE / "index.html").read_bytes())
    thread = threading.Thread(target=server.serve_forever, kwargs={"poll_interval": 0.05}, daemon=True)
    thread.start()
    address = f"http://127.0.0.1:{server.server_port}"

    def request(path, body=None, auth=True):
        headers = {"X-Session-Token": server.token} if auth else {}
        data = None
        if body is not None:
            headers["Content-Type"] = "application/json"
            data = json.dumps(body).encode("utf-8")
        req = Request(address + path, data=data, headers=headers)
        try:
            with urlopen(req, timeout=5) as response:
                return response.status, response.read()
        except HTTPError as error:
            return error.code, error.read()

    try:
        code, html = request("/", auth=False)
        assert code == 200 and b"Native preview" in html
        assert request("/api/state", auth=False)[0] == 403
        assert request("/api/select", {"instrument": 8, "generation": 0})[0] == 400
        generation = json.loads(request("/api/state")[1])["generation"]

        def select(kind):
            nonlocal generation
            code, raw = request("/api/select", {"instrument": kind, "generation": generation})
            state = json.loads(raw)
            assert code == 200 and state["instrument"] == kind
            assert state["generation"] == generation + 1
            assert len(state["instruments"]) == 8
            generation = state["generation"]

        def event(kind, name, **values):
            nonlocal generation
            code, raw = request("/api/event", dict(instrument=kind, event=name,
                                                  generation=generation, **values))
            if code == 200:
                generation = json.loads(raw)["state"]["generation"]
            return code

        def audio(kind, frames=8192, gen=None):
            return request(f"/api/audio?instrument={kind}&frames={frames}&generation={generation if gen is None else gen}")

        for kind in range(8):
            select(kind)
            old_gen = generation
            old = dict(instrument=kind, event="note", a=48, b=100, generation=old_gen)
            assert request("/api/event", old)[0] == 200
            capture = bytearray()
            for _ in range(12):
                code, pcm = audio(kind, 2205)
                assert code == 200 and len(pcm) == 8820
                capture.extend(pcm)
            assert any(capture), (kind, "HTTP silent capture")
            select((kind + 1) % 8)
            assert request("/api/event", old)[0] == 409
            select(kind)
            assert request("/api/event", old)[0] == 409
            assert audio(kind, gen=old_gen)[0] == 409
            assert request("/api/select", {"instrument": kind, "generation": old_gen})[0] == 409
            assert request("/api/event", {"instrument": kind, "event": "note"})[0] == 400
            code, pcm = audio(kind)
            assert code == 200 and not any(pcm), (kind, "stale A-B-A event sounded")
            # Re-selecting the same instrument is another distinct generation.
            select(kind)
            assert event(kind, "note", a=48, b=100) == 200
            assert any(audio(kind)[1]), (kind, "fresh note silent")
            before_panic = generation
            assert event(kind, "panic") == 200
            assert generation == before_panic + 1
            assert request("/api/event", dict(old, generation=before_panic))[0] == 409
            code, pcm = audio(kind)
            assert code == 200 and not any(pcm), (kind, "panic tail")
            before_reset = generation
            assert event(kind, "reset") == 200
            assert generation == before_reset + 1
            assert request("/api/event", dict(old, generation=before_reset))[0] == 409
            code, pcm = audio(kind)
            assert code == 200 and not any(pcm), (kind, "restore tail")
            assert event(kind, "note", a=48, b=100) == 200
            assert any(audio(kind)[1]), (kind, "recovery silent")
            assert event(kind, "panic") == 200
            assert not any(audio(kind)[1])
            print(f"Selection generation PASS {kind}: stale event/audio/select refused; fresh PCM and recovery sound", flush=True)
        assert audio(0, 256)[0] == 409
        assert audio(7, 8193)[0] == 400
        assert audio(7, 0)[0] == 400
        assert event(7, []) == 400
        assert event(7, "parameter", a=256, b=1) == 422
        assert event(7, "note", a=True, b=100) == 400
        print("Loopback HTTP PASS: eight actual PCM generation barriers, token, bounds and recovery", flush=True)
    finally:
        server.shutdown()
        thread.join(timeout=2)
        server.close_audio()
        server.server_close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"), help="GCC/Clang executable")
    parser.add_argument("--repo-root", type=Path, default=ROOT)
    parser.add_argument("--lib-dir", type=Path, default=HERE / "lib")
    parser.add_argument("--build-only", action="store_true")
    parser.add_argument("--no-build", action="store_true", help="Require verified prebuilt native libraries")
    parser.add_argument("--self-test", action="store_true", help="Exercise actual PCM, determinism, bounds and panic, then exit")
    parser.add_argument("--port", type=int, default=8765, help="127.0.0.1 port; zero selects a free port")
    parser.add_argument("--open", action="store_true", help="Open the local session in a browser")
    args = parser.parse_args()
    if sys.version_info < (3, 12):
        parser.error("Python 3.12 or newer is required.")
    if not 0 <= args.port <= 65535 or (args.build_only and args.no_build):
        parser.error("Invalid port or conflicting build options.")
    root, directory = args.repo_root.resolve(), args.lib_dir.resolve()
    try:
        good = verified(directory, root)
        if args.no_build and not good:
            raise RuntimeError("Prebuilt libraries or provenance do not match. Rebuild from the matching source checkout.")
        if args.build_only or not good:
            build(directory, root, args.cc)
        if args.build_only:
            print(f"Native libraries and manifest: {directory}")
            return 0
        engines = [Native(library_path(directory, i), i) for i in range(8)]
        if args.self_test:
            self_test(engines)
            http_self_test(engines)
            return 0
        server = AuditionServer(("127.0.0.1", args.port), engines, (HERE / "index.html").read_bytes())
        url = f"http://127.0.0.1:{server.server_port}/#token={server.token}"
        print("Native preview only: no FM-1 connection or physical evidence. Ctrl+C stops the server.", flush=True)
        print(url, flush=True)
        if args.open:
            webbrowser.open(url)
        try:
            server.serve_forever(poll_interval=0.2)
        except KeyboardInterrupt:
            pass
        finally:
            server.close_audio()
            server.server_close()
        return 0
    except (OSError, RuntimeError, subprocess.SubprocessError, AssertionError) as error:
        print(f"Audition stopped: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
