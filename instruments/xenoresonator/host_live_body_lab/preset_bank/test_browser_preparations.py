"""Real Chromium changed-scope preparation qualification, no device claims."""
import json
import pathlib
import sys
from playwright.sync_api import sync_playwright
from parity_cases import parity_cases

html = pathlib.Path(sys.argv[1]).resolve()
bank = json.loads(pathlib.Path(__file__).with_name("bank.json").read_text(encoding="utf-8"))
with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(html.as_uri())
    page.locator("#start").click()
    page.wait_for_function("() => document.querySelector('#status').textContent.startsWith('Running')", timeout=15000)
    page.evaluate("() => { window.prepAnalyser = ctx.createAnalyser(); prepAnalyser.fftSize = 2048; node.connect(prepAnalyser); }")
    capture = page.get_by_role("button", name="Capture current", exact=True)
    restore = page.get_by_role("button", name="Restore pasted JSON", exact=True)
    area = page.get_by_role("textbox", name="Preparation JSON")
    def snapshot():
        capture.click()
        return json.loads(area.input_value())
    def sound():
        page.wait_for_function("""() => {
            const a = new Float32Array(prepAnalyser.fftSize);
            prepAnalyser.getFloatTimeDomainData(a);
            return a.some(x => Math.abs(x) > 0.0001);
        }""", timeout=5000)
    def idle():
        page.wait_for_function("() => [...document.querySelectorAll('#voices b')].every(x=>x.textContent.endsWith(' / idle'))", timeout=5000)
        page.wait_for_function("""() => {
            const a = new Float32Array(prepAnalyser.fftSize);
            prepAnalyser.getFloatTimeDomainData(a);
            return a.every(x => x === 0);
        }""", timeout=5000)
        assert page.locator("#pedal").inner_text() == "Pedal off"
    for q in bank:
        page.get_by_role("button", name=q["name"], exact=True).click()
        idle()
        actual = snapshot()
        assert actual["format"] == "vibeware.xeno.preparation" and actual["version"] == 1
        for field in ("bodies", "links", "gain", "velocity"):
            assert actual["preparation"][field] == q[field], (q["name"], field)
        page.locator("h1").click()
        page.keyboard.down("a")
        sound()
        page.keyboard.up("a")
        page.locator("#panic").click()
        idle()
    page.get_by_role("button", name=bank[1]["name"], exact=True).click()
    page.locator("#links input").first.focus()
    page.keyboard.press("Home")
    saved = snapshot()
    assert saved["preparation"]["links"][0] == 0
    assert saved["preparation"]["links"][1:] == bank[1]["links"][1:]
    page.get_by_role("button", name=bank[2]["name"], exact=True).click()
    page.locator("#pedal").click()
    page.locator("h1").click()
    page.keyboard.press("a")
    page.wait_for_function("() => [...document.querySelectorAll('#voices b')].some(x=>x.textContent.endsWith(' / pedal'))", timeout=5000)
    sound()
    area.fill(json.dumps(saved))
    restore.click()
    assert page.get_by_text("Preparation restored; active notes cleared.", exact=True).is_visible()
    idle()
    assert snapshot() == saved
    for invalid in ("{", json.dumps({**saved, "version": 2}), json.dumps({**saved, "preparation": {**saved["preparation"], "links": [128, 0, 0, 0, 0, 0]}})):
        area.fill(invalid)
        restore.click()
        assert page.get_by_text("Invalid or unsupported preparation; nothing changed.", exact=True).is_visible()
        assert snapshot() == saved
    for name, raw, accepted in parity_cases(saved):
        # Set full value explicitly: test the import guard rather than maxlength truncation.
        area.evaluate("(el, value) => { el.value = value; }", raw)
        assert area.input_value() == raw, name
        restore.click()
        expected = "Preparation restored; active notes cleared." if accepted else "Invalid or unsupported preparation; nothing changed."
        assert page.get_by_text(expected, exact=True).is_visible(), name
        assert snapshot() == saved, name
        idle()
    print("PASS actual Chromium: 16 shared JSON numeric/UTF-8 parity cases")
    page.locator("h1").click()
    page.keyboard.down("s")
    sound()
    page.keyboard.up("s")
    page.locator("#panic").click()
    idle()
    assert "rejected commands 0" in page.locator("#status").inner_text()
    assert not errors, errors
    print("PASS actual Chromium: four audible-output presets, exact UI capture/restore, pedal retirement, invalid nonmutation and panic silence")
    browser.close()
