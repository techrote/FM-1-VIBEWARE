"""Actual Chromium, standalone file, real AudioWorklet/WASM; no device claims."""
import pathlib
import sys
from playwright.sync_api import sync_playwright

html = pathlib.Path(sys.argv[1]).resolve()
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda exc: errors.append(str(exc)))
    page.goto(html.as_uri())
    page.locator("#start").click()
    page.wait_for_function("() => document.querySelector('#status').textContent.startsWith('Running')", timeout=15000)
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
