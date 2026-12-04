"""Actual Chromium, standalone file, real AudioWorklet/WASM; no device claims."""
from collections import deque
import json
import pathlib
import sys
from playwright.sync_api import sync_playwright

html = pathlib.Path(sys.argv[1]).resolve()
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda exc: errors.append(str(exc)))
    console = deque(maxlen=40)
    failures = deque(maxlen=20)
    page.on("console", lambda msg: console.append({"type": msg.type, "text": msg.text[:1000]}))
    page.on("requestfailed", lambda req: failures.append({"url": req.url[:300], "failure": req.failure}))
    try:
        page.goto(html.as_uri())
        page.locator("#start").click()
        page.wait_for_function("""() => {
            const status = document.querySelector('#status').textContent;
            return status.startsWith('Running') || status.startsWith('Audio start failed:') ||
                   status.startsWith('Audio processor error');
        }""", timeout=15000)
        assert page.locator("#status").inner_text().startswith("Running")
    except Exception:
        # Observe the existing runtime; do not alter autoplay, origin, audio
        # graph, or browser security settings to make this gate pass.
        try:
            snapshot = page.evaluate("""() => {
                const c = typeof ctx === 'undefined' ? null : ctx;
                const n = typeof node === 'undefined' ? null : node;
                return {
                    status: document.querySelector('#status')?.textContent,
                    startDisabled: document.querySelector('#start')?.disabled,
                    starting: typeof starting === 'undefined' ? null : starting,
                    secureContext: isSecureContext,
                    protocol: location.protocol,
                    visibility: document.visibilityState,
                    focused: document.hasFocus(),
                    activation: navigator.userActivation?.hasBeenActive,
                    audioContextType: typeof AudioContext,
                    audioWorkletNodeType: typeof AudioWorkletNode,
                    context: c ? {state: c.state, sampleRate: c.sampleRate,
                                  currentTime: c.currentTime,
                                  workletAvailable: !!c.audioWorklet} : null,
                    node: n ? {inputs: n.numberOfInputs, outputs: n.numberOfOutputs} : null
                };
            }""")
        except Exception as exc:
            snapshot = {"snapshot_error": str(exc)}
        print("BODY_LAB_STARTUP_FAILURE " + json.dumps({
            "browser": browser.version, "snapshot": snapshot,
            "page_errors": errors[-20:], "console": list(console),
            "request_failures": list(failures),
        }, ensure_ascii=True), flush=True)
        raise
    page.evaluate("""() => {
        window.bodyLabAnalyser = ctx.createAnalyser();
        bodyLabAnalyser.fftSize = 2048;
        node.connect(bodyLabAnalyser);
    }""")
    def voice_state(state):
        page.wait_for_function("(state) => [...document.querySelectorAll('#voices b')].some(x=>x.textContent.endsWith(' / '+state))", arg=state, timeout=5000)
    page.locator("h1").click()
    page.keyboard.down("Space")
    page.keyboard.down("a")
    voice_state("held")
    page.wait_for_function("""() => {
        const v = new Float32Array(bodyLabAnalyser.fftSize);
        bodyLabAnalyser.getFloatTimeDomainData(v);
        return v.some(x => Math.abs(x) > 0.0001);
    }""", timeout=5000)
    page.keyboard.up("a")
    voice_state("pedal")
    # Original defect: keyup delivered to a newly focused input.
    page.locator("#links input").first.focus()
    page.keyboard.up("Space")
    voice_state("released")
    assert page.locator("#pedal").inner_text() == "Pedal off"
    page.locator("#pedal").click()
    page.locator("h1").click()
    page.keyboard.down("Space")
    page.keyboard.press("a")
    voice_state("pedal")
    page.locator("#links input").first.focus()
    page.keyboard.up("Space")
    assert page.locator("#pedal").inner_text() == "Pedal on"
    page.locator("#pedal").click()
    voice_state("released")
    page.get_by_role("button", name="Star", exact=True).click()
    def weights():
        return page.locator("#links input").evaluate_all("(xs) => xs.map(x=>Number(x.value))")
    assert weights() == [115, 85, 65, 0, 0, 0]
    page.locator("#links input").first.focus()
    page.keyboard.press("Home")
    assert weights() == [0, 85, 65, 0, 0, 0]
    page.locator("#reset").click()
    page.locator("h1").click()
    page.keyboard.down("s")
    voice_state("held")
    page.keyboard.press("Escape")
    page.keyboard.up("s")
    page.wait_for_function("() => [...document.querySelectorAll('#voices b')].every(x=>x.textContent.endsWith(' / idle'))", timeout=5000)
    page.wait_for_function("""() => {
        const v = new Float32Array(bodyLabAnalyser.fftSize);
        bodyLabAnalyser.getFloatTimeDomainData(v);
        return v.every(x => x === 0);
    }""", timeout=5000)
    assert "rejected commands 0" in page.locator("#status").inner_text()
    assert not errors, errors
    print("PASS: real Chromium file UI, actual worklet audio, focus-crossing sustain, latch, graph controls, reset and panic")
    browser.close()
