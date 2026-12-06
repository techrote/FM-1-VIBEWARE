"""Focused Chromium successor witness, not a baseline gate."""
import json
import pathlib
import sys
from playwright.sync_api import sync_playwright


def run(page, html):
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.goto(html.resolve().as_uri())
    page.locator('#start').click()
    page.wait_for_function("() => document.querySelector('#status').textContent.startsWith('Running')")
    page.evaluate("""() => {
      window.setupLog=[]; window.setupAnalyser=ctx.createAnalyser();
      setupAnalyser.fftSize=2048; node.connect(setupAnalyser);
      const post=node.port.postMessage.bind(node.port);
      node.port.postMessage=(m,...a)=>{setupLog.push(structuredClone(m));return post(m,...a)};
    }""")
    button = lambda name: page.get_by_role('button', name=name, exact=True)
    field = page.get_by_role('textbox', name='Preparation JSON')
    slider = page.get_by_role('slider', name='Resonance network morph A to B')
    root = page.get_by_role('combobox', name='Root', exact=True)
    inversion = page.get_by_role('combobox', name='Inversion', exact=True)
    button('Amber Suspension').click()
    button('Paired').click(); button('Capture A').click()
    button('Star').click(); button('Capture B').click()
    slider.fill('46'); button('Chain').click()
    root.select_option('7'); inversion.select_option('2')
    page.locator('#octave').select_option('48')
    button('Capture full performance setup').click()
    raw = field.input_value(); saved = json.loads(raw)
    assert saved['preparation']['links'] == [100, 0, 0, 85, 0, 100]
    assert saved['ends'] == [[110, 0, 0, 0, 0, 110], [115, 85, 65, 0, 0, 0]]
    assert [saved[k] for k in ('morph', 'root', 'inversion', 'octave')] == [46, 7, 2, 48]
    button('Isolated').click(); button('Capture A').click(); slider.fill('0')
    root.select_option('0'); inversion.select_option('0'); page.locator('#octave').select_option('60')
    field.fill(raw); button('Restore full setup').click()
    assert page.evaluate('()=>capturePerformanceSetup()') == saved
    assert page.evaluate('()=>morphReadout.textContent') == 'Staged: 46/127 (apply to morph)'
    assert slider.input_value() == '46' and root.input_value() == '7' and inversion.input_value() == '2'
    assert page.locator('#octave').input_value() == '48'
    # Test invalid UI import with a held pad without introducing focus-transfer release.
    pad = button('Major 7'); pad.focus(); page.keyboard.down('Enter')
    page.wait_for_function("()=>held.size===4 && [...document.querySelectorAll('#voices b')].length===4 && [...document.querySelectorAll('#voices b')].every(e=>e.textContent.endsWith(' / held'))")
    before = page.evaluate('()=>[capturePerformanceSetup(),held.size,setupLog.length]')
    page.evaluate('raw=>{userText.value=raw;setupRestore.click()}', json.dumps(dict(saved, version=2)))
    assert page.evaluate('()=>[capturePerformanceSetup(),held.size,setupLog.length]') == before
    assert 'nothing changed' in page.evaluate('()=>userStatus.textContent')
    # Successful restore retires note owners and real worklet voices.
    page.evaluate('raw=>{userText.value=raw;setupRestore.click()}', raw)
    assert page.evaluate('()=>held.size') == 0
    page.keyboard.up('Enter')
    page.wait_for_function("()=>[...document.querySelectorAll('#voices b')].length===4 && [...document.querySelectorAll('#voices b')].every(e=>e.textContent.endsWith(' / idle'))")
    button('Apply morph').click()
    expected = [(a * 81 + b * 46 + 63) // 127 for a, b in zip(*saved['ends'])]
    assert page.evaluate('()=>links.slice()') == expected
    pad.focus(); page.keyboard.down('Enter')
    page.wait_for_function("()=>{const a=new Float32Array(setupAnalyser.fftSize);setupAnalyser.getFloatTimeDomainData(a);return a.some(v=>Math.abs(v)>0.0001)}")
    page.keyboard.up('Enter'); page.locator('#panic').click()
    page.wait_for_function("()=>{const a=new Float32Array(setupAnalyser.fftSize);setupAnalyser.getFloatTimeDomainData(a);return a.every(v=>v===0)}")
    # Factory recall uses the existing full-setup contract and retires active voices.
    for i, name in enumerate(('Amber Estuary', 'Obsidian Bell Arcade', 'Silver Tidal Loom', 'Basalt Nocturne', 'Porcelain Current')):
        pad.focus(); page.keyboard.down('Enter')
        page.wait_for_function('()=>held.size===4')
        page.evaluate('i=>factoryButtons[i].click()', i)
        page.keyboard.up('Enter')
        assert page.evaluate('()=>held.size===0 && !pedal')
        raw_factory = json.loads(field.input_value())
        assert raw_factory['preparation']['name'] == name
        actual = page.evaluate('()=>capturePerformanceSetup()')
        actual['preparation']['name'] = name
        assert actual == raw_factory
        page.wait_for_function("()=>[...document.querySelectorAll('#voices b')].length===4 && [...document.querySelectorAll('#voices b')].every(e=>e.textContent.endsWith(' / idle'))")
    button('Amber Estuary').click()
    pad.focus(); page.keyboard.down('Enter')
    page.evaluate('()=>{slot=-1;graphExpressionAt(127,90)}')
    page.wait_for_function("()=>{const a=new Float32Array(setupAnalyser.fftSize);setupAnalyser.getFloatTimeDomainData(a);return a.some(v=>Math.abs(v)>0.0001)}")
    page.keyboard.up('Enter'); page.locator('#panic').click()
    page.wait_for_function("()=>{const a=new Float32Array(setupAnalyser.fftSize);setupAnalyser.getFloatTimeDomainData(a);return a.every(v=>v===0)}")
    assert not errors, errors
    assert 'rejected commands 0' in page.locator('#status').inner_text()


if __name__ == '__main__':
    with sync_playwright() as p:
        browser = p.chromium.launch(headless=True)
        try:
            run(browser.new_page(viewport={'width': 1280, 'height': 1000}), pathlib.Path(sys.argv[1]))
        finally:
            browser.close()
    print('PASS: setup capture, staged graph restoration, invalid nonmutation, real voice retirement, morph and audio')
