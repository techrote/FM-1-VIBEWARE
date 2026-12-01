#!/usr/bin/env python3
"""Real Chromium smoke test of an extracted FM-1 Renaissance native bundle.

Requires playwright==1.57.0 and its Chromium. Uses actual native PCM and actual
UI controls, without synthesizer, network-response or Web Audio mocks.
Usage: browser_test.py --bundle EXTRACTED --out EVIDENCE
Cloud browser/native evidence only; no physical FM-1 or listening claim.
"""
from __future__ import annotations
import argparse
from datetime import datetime, timezone
import hashlib
from importlib.metadata import version
import json
from pathlib import Path
import platform
import queue
import re
import subprocess
import sys
import threading
import time
import traceback
from urllib.parse import parse_qs, urlsplit

PLAYWRIGHT_PIN = "1.57.0"
AUTHORED_UI_BLOB = "9803d8c74bd4bb8e405764662bd286ec6372e8f6"
NAMES = ("xenoresonator", "chronomorph", "ecophon", "grimoire",
         "ferrophase", "reservoir", "voxform", "chimeravox")
TIMEOUT = 15000
# Read actual UI globals and already-scheduled PCM; never replace either.
SNAPSHOT = r"""async () => {
 const s = await Promise.race([
   api("/api/state").then(r => r.json()),
   new Promise((_, reject) => setTimeout(() => reject(Error("Native state timeout")), 2000))
 ]);
 delete s.instruments;
 let peak = 0, valid = true, frames = 0;
 for (const node of sources) {
   const b = node.buffer;
   if (!b) { valid = false; continue; }
   valid = valid && b.numberOfChannels === 2 && b.length === 2205 && b.sampleRate === 44100;
   frames += b.length;
   for (let c = 0; c < b.numberOfChannels; c++) {
     const pcm = b.getChannelData(c);
     for (let i = 0; i < pcm.length; i++) peak = Math.max(peak, Math.abs(pcm[i]));
   }
 }
 return {native:s, browser:{
   selected, busy, running, context_state:context ? context.state : "absent",
   context_time:context ? context.currentTime : 0, context_rate:context ? context.sampleRate : null,
   scheduled_sources:sources.size, scheduled_frames:frames,
   scheduled_pcm_peak:Math.round(peak * 32768), pcm_format_valid:valid,
   error:$("status").classList.contains("error"), status:$("status").textContent.trim()
 }};
}"""
WAIT = r"""async expected => {
 if (!connected || busy || selected !== expected.instrument) return false;
 const o = await (""" + SNAPSHOT + r""")(), s = o.native, b = o.browser;
 if (b.error) throw Error(b.status);
 if (s.overflows || s.rejected) throw Error("Native event error: " + JSON.stringify(s));
 if (!b.pcm_format_valid || s.peak > 32767) throw Error("Native PCM format/bounds failure");
 if (s.instrument !== expected.instrument || s.queued || s.panic_pending) return false;
 for (const [k,v] of Object.entries(expected.fields || {})) if (s[k] !== v) return false;
 for (const [k,v] of Object.entries(expected.macros || {})) if (s.macros[Number(k)] !== v) return false;
 if (expected.processed !== undefined && s.processed < expected.processed) return false;
 if (expected.audible && !(s.active && s.peak > 0 && b.context_state === "running" &&
     b.scheduled_sources > 0 && b.scheduled_pcm_peak > 0)) return false;
 if (expected.silent && (s.active || s.peak || b.scheduled_pcm_peak)) return false;
 return o;
}"""

def require(ok, message):
    if not ok:
        raise AssertionError(message)

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def redact(text):
    return re.sub(r"([#?&]token=)[^\s&#\"<>]+", r"\1REDACTED", str(text))

def utc():
    return datetime.now(timezone.utc).isoformat()

class Server:
    def __init__(self, bundle, out):
        self.lines = []
        self.pending = queue.Queue()
        self.command = [sys.executable, "-u", str((bundle / "server.py").resolve()),
                        "--no-build", "--repo-root", str((bundle / "source").resolve()),
                        "--lib-dir", str((bundle / "lib").resolve()), "--port", "0"]
        self.process = subprocess.Popen(self.command, cwd=out, stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", bufsize=1)
        self.thread = threading.Thread(target=self.drain, daemon=True)
        self.thread.start()

    def drain(self):
        try:
            for line in self.process.stdout:
                if len(self.lines) < 10000:
                    self.lines.append(redact(line.rstrip())[:4096])
                self.pending.put(line)
        finally:
            self.pending.put(None)

    def url(self):
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            try:
                line = self.pending.get(timeout=min(0.25, max(0.001, deadline - time.monotonic())))
            except queue.Empty:
                if self.process.poll() is not None:
                    raise RuntimeError("Native server exited before printing its URL")
                continue
            if line is None:
                raise RuntimeError("Native server stdout closed before its URL")
            match = re.search(r'http://127\.0\.0\.1:\d+/[^\s"<>]*', line)
            if match:
                url = match.group(0)
                parts = urlsplit(url)
                require(parts.hostname == "127.0.0.1" and parts.port, "Non-loopback server URL")
                require(parse_qs(parts.fragment).get("token"), "Session URL lacks token")
                return url
        raise TimeoutError("Native server did not print its URL within 30 seconds")

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait(timeout=5)
        self.thread.join(timeout=2)
        self.process.stdout.close()

def wait(page, kind, **conditions):
    # Playwright 1.57's wait_for_function polls synchronous truthiness: an async
    # predicate's Promise is already truthy even when it later resolves False.
    # page.evaluate awaits that Promise; bound the asynchronous polling here.
    expected = {"instrument":kind, **conditions}
    deadline = time.monotonic() + TIMEOUT / 1000
    while time.monotonic() < deadline:
        observed = page.evaluate(WAIT, expected)
        if isinstance(observed, dict):
            return observed
        require(observed is False, "Unexpected native/UI polling result")
        page.wait_for_timeout(100)
    raise TimeoutError("Native/UI condition timed out: " + json.dumps(expected, sort_keys=True))

def event(page, kind, selector, **conditions):
    before = wait(page, kind)["native"]["processed"]
    page.locator(selector).click()
    return wait(page, kind, processed=before + 1, **conditions)

def picture(page, out, name):
    path = out / name
    page.screenshot(path=str(path), full_page=True, timeout=30000)
    require(path.stat().st_size > 1000, "Empty screenshot")
    return {"file":name, "bytes":path.stat().st_size, "sha256":sha(path)}

def exercise(page, out, receipt):
    page.wait_for_function(
        "() => connected && !busy && info.length === 8 && !$('instrument').disabled",
        timeout=TIMEOUT)
    options = page.locator("#instrument option").evaluate_all("(items) => items.map(x => x.value)")
    require(options == list(map(str, range(8))), "Selector does not expose eight actual cores")
    for kind, name in enumerate(NAMES):
        row = {"instrument":kind, "name":name, "status":"RUNNING"}
        receipt["instruments"].append(row)
        page.locator("#instrument").select_option(str(kind))
        initial = wait(page, kind, silent=True)
        require(initial["native"]["sample_rate"] == 44100, "Wrong native sample rate")
        require(initial["native"]["scene"] == 0, "Selection did not restore the initial scene")
        row["initial"] = initial
        page.locator("#play").click()
        row["first_sound"] = wait(page, kind, audible=True)
        row["keyboard_macros"] = []
        for index in range(3):
            slider = page.locator(f"#macro{index}")
            for key, value in (("End",127), ("Home",0)):
                slider.press(key)
                observed = wait(page, kind, macros={str(index):value})
                require(slider.input_value() == str(value), f"Macro {index} {key} DOM value")
                require(page.locator(f"#value{index}").text_content() == str(value),
                        f"Macro {index} {key} displayed value")
                row["keyboard_macros"].append({"macro":index, "key":key, "value":value,
                                              "processed":observed["native"]["processed"]})
        # Recover from the extreme settings through the actual restore button.
        page.locator("#restore").click()
        row["restore"] = wait(page, kind, silent=True, fields={"scene":0},
            macros={str(i):v for i,v in enumerate(initial["native"]["macros"])})
        page.locator("#play").click()
        wait(page, kind, audible=True)
        scene = 2 if kind == 0 else 1
        before = wait(page, kind)["native"]["processed"]
        page.locator("#scene").select_option(str(scene))
        row["scene"] = wait(page, kind, fields={"scene":scene}, processed=before + 1)
        if kind == 0:
            require(row["scene"]["native"]["mode"] == 1, "Bowed scene/GLO disagreement")
        page.locator("#note").fill("55")
        page.locator("#velocity").fill("90")
        row["retrigger"] = event(page, kind, "#play", fields={"note":55,"velocity":90}, audible=True)
        mode = row["retrigger"]["native"]["mode"]
        row["mode_toggles"] = []
        for wanted in (1-mode, mode):
            row["mode_toggles"].append(event(page, kind, "#mode", fields={"mode":wanted}))
            page.wait_for_function("v => $('mode').getAttribute('aria-pressed') === String(Boolean(v))",
                                   arg=wanted, timeout=TIMEOUT)
        row["perturb"] = event(page, kind, "#perturb")
        if kind == 3:
            require(row["perturb"]["native"]["mode"] == 0, "Grimoire must record while unfrozen")
            row["record"] = event(page, kind, "#record")
            start = page.evaluate("() => context.currentTime")
            page.wait_for_function(
                "t => context.state === 'running' && context.currentTime - t >= 1.6",
                arg=start, timeout=TIMEOUT)
            row["record_seconds"] = page.evaluate("t => context.currentTime - t", start)
            row["recall"] = event(page, kind, "#recall", fields={"recall":1})
            page.wait_for_function("() => $('recall').getAttribute('aria-pressed') === 'true'",
                                   timeout=TIMEOUT)
        # A fresh performance makes the screenshot useful even for short phrases.
        page.locator("#play").click()
        row["screenshot_sound"] = wait(page, kind, audible=True)
        row["screenshot"] = picture(page, out, f"{kind:02d}-{name}.png")
        page.locator("#panic").click()
        row["panic_button"] = wait(page, kind, silent=True)
        page.locator("#play").click()
        row["restart"] = wait(page, kind, audible=True)
        page.keyboard.press("Escape")
        row["panic_escape"] = wait(page, kind, silent=True)
        require(not receipt["page_errors"], "Uncaught page error")
        row["status"] = "PASS"
        print(f"Browser {kind} {name}: PASS", flush=True)
    page.set_viewport_size({"width":390,"height":844})
    page.locator("#instrument").select_option("2")
    wait(page, 2, silent=True)
    page.locator("#play").click()
    sound = wait(page, 2, audible=True)
    geometry = page.evaluate("""() => ({viewport:innerWidth,
        document_scroll:document.documentElement.scrollWidth, body_scroll:document.body.scrollWidth})""")
    shot = picture(page, out, "mobile-390.png")
    require(geometry["viewport"] == 390 and geometry["document_scroll"] <= 390
            and geometry["body_scroll"] <= 390, "Horizontal overflow at 390 px")
    page.keyboard.press("Escape")
    receipt["mobile"] = {"geometry":geometry,"sound":sound,
                         "panic":wait(page,2,silent=True),"screenshot":shot}
    require(not receipt["page_errors"], "Uncaught page error")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bundle", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    bundle, out = args.bundle.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    receipt = {"schema":"fm1-renaissance-browser-v1", "status":"FAIL", "started_utc":utc(),
        "python":sys.version, "platform":platform.platform(), "required_playwright":PLAYWRIGHT_PIN,
        "authored_ui_blob":AUTHORED_UI_BLOB, "test_sha256":sha(__file__),
        "scope":"Cloud Chromium UI and actual prebuilt C PCM; no mocks, physical FM-1, listening or hardware-timing evidence",
        "instruments":[], "page_errors":[], "console_errors":[], "audio_http":{}}
    server = None
    try:
        receipt["playwright"] = version("playwright")
        require(receipt["playwright"] == PLAYWRIGHT_PIN,
            f"Install playwright=={PLAYWRIGHT_PIN}, then python -m playwright install chromium")
        for name in ("server.py","index.html","lib/manifest.json"):
            require((bundle/name).is_file(), f"Missing extracted bundle member: {name}")
        require((bundle/"source").is_dir(), "Missing packaged source closure")
        manifest = json.loads((bundle/"lib/manifest.json").read_text(encoding="utf-8"))
        require(manifest["abi"] == 1 and len(manifest["libraries"]) == 8, "Unexpected native manifest")
        receipt["bundle"] = {"server_sha256":sha(bundle/"server.py"),
            "index_sha256":sha(bundle/"index.html"), "manifest_sha256":sha(bundle/"lib/manifest.json"),
            "manifest":manifest}
        for name in ("REVISION.json","FILE_SHA256.json"):
            if (bundle/name).is_file():
                receipt["bundle"][name] = {"sha256":sha(bundle/name)}
        server = Server(bundle, out)
        url = server.url()
        receipt["server"] = {"command":server.command,"address":redact(url)}
        from playwright.sync_api import sync_playwright
        with sync_playwright() as automation:
            browser = automation.chromium.launch(headless=True,
                args=["--autoplay-policy=user-gesture-required"])
            receipt["chromium_version"] = browser.version
            session = browser.new_context(viewport={"width":1280,"height":1000},device_scale_factor=1)
            page = session.new_page()
            page.set_default_timeout(TIMEOUT)
            page.set_default_navigation_timeout(TIMEOUT)
            page.on("pageerror", lambda e: receipt["page_errors"].append(redact(e)))
            page.on("console", lambda m: receipt["console_errors"].append(redact(m.text))
                    if m.type == "error" else None)
            def response_seen(response):
                parts = urlsplit(response.url)
                if parts.path != "/api/audio":
                    return
                kind = parse_qs(parts.query).get("instrument",["unknown"])[0]
                row = receipt["audio_http"].setdefault(kind,
                    {"responses":0,"bytes":0,"bad_sizes":0,"statuses":{}})
                status = str(response.status)
                row["statuses"][status] = row["statuses"].get(status,0)+1
                if response.status == 200:
                    count = int(response.headers.get("content-length","0"))
                    row["responses"] += 1
                    row["bytes"] += count
                    row["bad_sizes"] += count != 2205*4
            page.on("response",response_seen)
            try:
                page.goto(url,wait_until="domcontentloaded")
                exercise(page,out,receipt)
                for kind in range(8):
                    traffic = receipt["audio_http"].get(str(kind),{})
                    require(traffic.get("responses",0)>0 and not traffic.get("bad_sizes",1),
                            f"Missing or malformed native PCM responses for {kind}")
            except Exception:
                try:
                    receipt["failure_observation"] = page.evaluate(SNAPSHOT)
                    receipt["failure_screenshot"] = picture(page,out,"failure.png")
                except Exception as error:
                    receipt["failure_capture_error"] = redact(error)
                raise
            finally:
                session.close()
                browser.close()
            require(not receipt["page_errors"], "Uncaught page error")
        receipt["status"] = "PASS"
    except Exception as error:
        receipt["status"] = "FAIL"
        receipt["error"] = redact(error)
        receipt["traceback"] = redact(traceback.format_exc())
    finally:
        if server is not None:
            try:
                server.close()
            except Exception as error:
                receipt["status"] = "FAIL"
                receipt["cleanup_error"] = redact(error)
            (out/"server.log").write_text("\n".join(server.lines)+"\n",encoding="utf-8")
        receipt["finished_utc"] = utc()
        receipt["elapsed_seconds"] = round(time.monotonic()-started,3)
        (out/"browser-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
    if receipt["status"] == "PASS":
        print("RENAISSANCE_BROWSER_PASS: eight cores, nine screenshots, keyboard macros, scenes, modes, recall and panic")
        return 0
    print("RENAISSANCE_BROWSER_FAIL: "+receipt.get("error",receipt.get("cleanup_error","unknown")),file=sys.stderr)
    return 1

if __name__ == "__main__":
    raise SystemExit(main())
