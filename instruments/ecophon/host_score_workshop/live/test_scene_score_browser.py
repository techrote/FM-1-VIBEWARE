"""Actual Chromium scene capture and offline worker PCM witness."""
import pathlib, sys, tempfile, wave
from playwright.sync_api import sync_playwright
html, native = map(pathlib.Path, sys.argv[1:])
score = '42 1 20\n0 210 235 40 8 100 0 256\n5 130 130 100 5 0 0 128\n12 160 75 155 4 65 0 220\n'
def pcm(path):
    with wave.open(str(path), 'rb') as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()) == (2, 2, 24000, 50400)
        return f.readframes(f.getnframes())
with sync_playwright() as pw, tempfile.TemporaryDirectory(prefix='Ecophon scene witness ') as td:
    browser = pw.chromium.launch(headless=True)
    page = browser.new_page(accept_downloads=True)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.add_init_script("""(() => {
      const Original = window.AudioWorkletNode;
      window.sceneWitness = {nodes: [], sent: [], ack: 0};
      window.AudioWorkletNode = class extends Original {
        constructor(c, name, opts) {
          super(c, name, opts);
          if (name !== 'eco-live') return;
          const w = sceneWitness; w.nodes.push(this);
          const port = this.port, send = port.postMessage.bind(port);
          port.postMessage = (m, ...rest) => { if (m.kind === 'controls') w.sent.push(structuredClone(m)); return send(m, ...rest); };
          port.addEventListener('message', e => { if (e.data.kind === 'ack') w.ack = e.data.seq; });
          port.start();
        }
      };
    })()""")
    page.goto(html.resolve().as_uri())
    def click(name):
        page.get_by_role('button', name=name, exact=True).click()
    def metric(s):
        page.wait_for_function("s => document.querySelector('#ecoMetrics').textContent.includes(s)", arg=s, timeout=15000)
    def idle():
        page.wait_for_function("() => { const w=sceneWitness; return w.sent.length===0 || w.ack===w.sent.at(-1).seq; }", timeout=15000)
    def snapshot():
        return page.evaluate("() => { const w=sceneWitness; return [w.nodes.length,w.sent.length,w.nodes.at(-1).context.state]; }")
    def capture(block):
        page.get_by_label('Scene position (100 ms blocks)', exact=True).fill(str(block))
        before = snapshot()
        click('Capture scene at position')
        assert snapshot() == before
    page.locator('#ecoSeed').fill('42')
    page.locator('#ecoRegime').select_option('1')
    click('Shared garden'); click('Start live'); metric('Target 8'); idle()
    before = snapshot()
    assert before[0] == 1 and before[2] == 'running'
    click('Start new sketch')
    assert snapshot() == before
    click('Sparse winter'); metric('Target 2'); idle(); capture(12)
    click('Open habitat'); metric('Target 5'); idle(); capture(5)
    click('Competitive reef'); metric('Target 4'); idle()
    page.locator('#ecoMute').check()
    page.wait_for_function("() => document.querySelector('#ecoStatus').textContent.includes('muted')")
    idle(); capture(12)
    editor = page.locator('#score')
    original = editor.input_value()
    duration = page.get_by_label('Duration (100 ms blocks)', exact=True)
    duration.fill('12'); before = snapshot()
    click('Send sketch to offline editor')
    assert editor.input_value() == original and snapshot() == before
    duration.fill('20'); click('Send sketch to offline editor')
    assert editor.input_value() == score and snapshot() == before
    click('Render WAV')
    page.wait_for_function("() => !document.querySelector('#download').hidden && document.querySelector('#status').textContent.startsWith('Rendered ')", timeout=30000)
    with page.expect_download() as dl:
        page.locator('#download').click()
    rendered = pathlib.Path(td) / 'browser.wav'
    dl.value.save_as(rendered)
    actual = pcm(rendered)
    assert any(actual[:-9600]) and actual[-9600:] == bytes(9600)
    assert actual == pcm(native), 'Browser offline worker PCM differs from native oracle'
    assert snapshot() == before
    page.locator('#ecoMute').uncheck()
    page.wait_for_function("() => document.querySelector('#ecoStatus').textContent.includes('actual engine')")
    idle(); click('Stop / silence')
    page.wait_for_function("() => sceneWitness.nodes[0].context.state==='closed'")
    assert not errors, errors
    print('PASS actual scene capture, replacement, invalid transfer nonmutation, no live command/restart, native PCM equality, mute exclusion and stop')
    browser.close()
