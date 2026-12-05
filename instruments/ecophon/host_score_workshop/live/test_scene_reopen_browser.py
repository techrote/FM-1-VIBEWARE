"""Actual Chromium reopen, revise and native PCM comparison."""
import pathlib, sys, tempfile, wave
from playwright.sync_api import sync_playwright

html, original_path, edited_path, native = map(pathlib.Path, sys.argv[1:])
original = original_path.read_text(encoding='utf-8')
edited = edited_path.read_text(encoding='utf-8')
def pcm(path):
    with wave.open(str(path), 'rb') as f:
        assert (f.getnchannels(), f.getsampwidth(), f.getframerate(), f.getnframes()) == (2, 2, 24000, 50400)
        return f.readframes(f.getnframes())

with sync_playwright() as pw, tempfile.TemporaryDirectory(prefix='Ecophon reopen ') as td:
    browser = pw.chromium.launch(headless=True)
    page = browser.new_page(accept_downloads=True)
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.add_init_script("""(() => {
      const Original = window.AudioWorkletNode;
      window.reopenWitness = {nodes: [], sent: [], ack: 0};
      window.AudioWorkletNode = class extends Original {
        constructor(c, name, opts) {
          super(c, name, opts);
          if (name !== 'eco-live') return;
          const w = reopenWitness; w.nodes.push(this);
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
        page.wait_for_function("() => { const w=reopenWitness; return !w.sent.length || w.ack===w.sent.at(-1).seq; }", timeout=15000)
    def snapshot():
        return page.evaluate("() => { const w=reopenWitness; return [w.nodes.length,w.sent.length,w.nodes.at(-1).context.state,document.querySelector('#ecoSeed').value,document.querySelector('#ecoRegime').value,document.querySelector('#ecoMute').checked]; }")
    editor = page.locator('#score')
    position = page.get_by_label('Scene position (100 ms blocks)', exact=True)
    duration = page.get_by_label('Duration (100 ms blocks)', exact=True)
    page.locator('#ecoSeed').fill('991')
    page.locator('#ecoRegime').select_option('2')
    click('Shared garden'); click('Start live'); metric('Target 8'); idle()
    before = snapshot()
    assert before == [1, 0, 'running', '991', '2', False]
    editor.fill(original); click('Load score from offline editor')
    assert position.input_value() == '0' and duration.input_value() == '20'
    assert snapshot() == before
    click('Send sketch to offline editor')
    assert editor.input_value() == original and snapshot() == before
    for bad in (original.rstrip('\n'), original.replace('42 1 20', '4294967296 1 20'), original + '0 0 0 0 0 0 0 0\n'):
        editor.fill(bad); click('Load score from offline editor')
        assert page.get_by_text('Score not loaded:', exact=False).is_visible()
        assert editor.input_value() == bad and snapshot() == before
        click('Send sketch to offline editor')
        assert editor.input_value() == original and snapshot() == before
    position.fill('5'); click('Apply scene at position to live controls')
    metric('Target 5'); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [130,130,100,5,0,0,128,0]
    assert snapshot() == [1, 1, 'running', '991', '2', False]
    page.locator('#ecoMute').check(); idle()
    position.fill('12'); click('Apply scene at position to live controls'); metric('Target 4'); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [160,75,155,4,65,0,220,1]
    before = snapshot()
    assert before[0] == 1 and before[2:] == ['running', '991', '2', True]
    position.fill('0'); click('Delete scene at position')
    assert page.get_by_text('Select an existing noninitial scene to delete.', exact=True).is_visible()
    position.fill('5'); click('Delete scene at position'); click('Delete scene at position')
    assert editor.input_value() == original and snapshot() == before
    click('Send sketch to offline editor')
    assert editor.input_value() == edited and snapshot() == before
    click('Render WAV')
    page.wait_for_function("() => !document.querySelector('#download').hidden && document.querySelector('#status').textContent.startsWith('Rendered ')", timeout=30000)
    with page.expect_download() as dl:
        page.locator('#download').click()
    rendered = pathlib.Path(td) / 'browser.wav'
    dl.value.save_as(rendered)
    actual = pcm(rendered)
    assert any(actual[:-9600]) and actual[-9600:] == bytes(9600)
    assert actual == pcm(native), 'Edited browser PCM differs from native'
    assert snapshot() == before
    # Captures do not send commands; blending keeps the same audio session and mute.
    click('Shared garden'); idle(); click('Capture habitat A')
    click('Sparse winter'); idle(); click('Capture habitat B')
    before_blend = snapshot()
    page.get_by_label('Habitat blend percent', exact=True).fill('50'); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [125,135,125,5,100,1,152,1]
    metric('Target 5')
    assert snapshot()[0] == before_blend[0] and snapshot()[2:] == before_blend[2:]
    page.locator('#ecoMute').uncheck(); idle(); metric('Target 5')
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [125,135,125,5,100,1,152,0]
    # Live factory recall keeps identity, mute and the existing AudioWorkletNode.
    click('Reef Lanterns'); idle(); metric('Target 4')
    assert snapshot()[0] == 1 and snapshot()[3:] == ['991', '2', False]
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [160,75,155,4,65,0,220,0]
    click('Winter Migration'); idle(); metric('Target 2')
    page.get_by_label('Habitat blend percent', exact=True).fill('100'); idle(); metric('Target 8')
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [210,235,40,8,100,0,256,0]
    click('Stop / silence')
    page.wait_for_function("() => reopenWitness.nodes[0].context.state==='closed'")
    click('Quiet Mycelium')
    assert page.locator('#ecoSeed').input_value() == '5541'
    assert page.locator('#ecoRegime').input_value() == '0'
    assert page.get_by_label('Habitat blend percent', exact=True).input_value() == '0'
    # Portable setup: exact JSON roundtrip, validation before mutation, live continuity.
    import json
    setup = page.get_by_label('User habitat setup JSON', exact=True)
    blend_percent = page.get_by_label('Habitat blend percent', exact=True)
    blend_percent.fill('37')
    click('Export habitat setup')
    saved = setup.input_value()
    exported = json.loads(saved)
    assert (exported['version'], exported['seed'], exported['regime'], exported['blend']) == (1, 5541, 0, 37)
    click('Winter Migration')
    click('Import habitat setup')
    assert page.locator('#ecoSeed').input_value() == '5541'
    assert page.locator('#ecoRegime').input_value() == '0'
    assert blend_percent.input_value() == '37'
    click('Export habitat setup')
    assert setup.input_value() == saved
    for bad in ('null', '[]', '{}', 'x' * 2049, json.dumps({**exported, 'blend': 101}), json.dumps({**exported, 'version': 2})):
        setup.fill(bad)
        click('Import habitat setup')
        assert page.get_by_text('Invalid setup; nothing changed.', exact=True).is_visible()
        click('Export habitat setup')
        assert setup.input_value() == saved
    click('Reef Lanterns')
    page.locator('#ecoMute').check()
    click('Start live')
    metric('Target 4')
    idle()
    live_before = snapshot()
    setup.fill(saved)
    click('Import habitat setup')
    idle()
    assert snapshot()[0] == live_before[0] and snapshot()[2:] == live_before[2:]
    assert snapshot()[3:] == ['2817', '1', True]
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [162,187,76,6,37,0,149,1]
    click('Stop / silence')
    page.wait_for_function("() => reopenWitness.nodes.at(-1).context.state==='closed'")
    # Actual mouse gestures: winter A/B, relative feedback, pointer retirement.
    click('Winter Migration')
    page.locator('#ecoMute').uncheck()
    page.evaluate('() => { reopenWitness.sent.length=0; reopenWitness.ack=0; }')
    click('Start live'); metric('Target 2'); idle()
    expression_before = snapshot()
    assert expression_before[3:] == ['1729', '2', False]
    field = page.locator('#eco-habitat-expression')
    field.scroll_into_view_if_needed()
    bounds = field.bounding_box()
    assert bounds and bounds['width'] > 0 and bounds['height'] > 0
    def xy(blend, trim):
        return (bounds['x'] + bounds['width'] * blend / 100,
                bounds['y'] + bounds['height'] * (100 - trim) / 100)
    page.mouse.move(*xy(25, 40)); page.mouse.down(); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [83,85,168,4,40,1,100,0]
    page.mouse.move(*xy(75, 60), steps=12); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [168,185,83,7,60,0,204,0]
    metric('Feedback 60%')
    page.mouse.up(); sent_after_release = snapshot()[1]
    page.mouse.move(*xy(10, 10)); idle()
    assert blend_percent.input_value() == '75' and snapshot()[1] == sent_after_release
    blend_percent.fill('100'); idle(); metric('Feedback 100%')
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [210,235,40,8,100,0,256,0]
    assert snapshot()[0] == expression_before[0] and snapshot()[2:] == expression_before[2:]
    page.locator('#ecoMute').check(); idle()
    # Checking mute can scroll the field; refresh the actual layout bounds.
    field.scroll_into_view_if_needed(); bounds = field.bounding_box()
    assert bounds and bounds['width'] > 0 and bounds['height'] > 0
    page.mouse.click(*xy(25, 40)); idle()
    assert page.evaluate('()=>reopenWitness.sent.at(-1).values') == [83,85,168,4,40,1,100,1]
    assert snapshot()[0] == expression_before[0] and snapshot()[3:] == ['1729', '2', True]
    click('Stop / silence')
    page.wait_for_function("() => reopenWitness.nodes.at(-1).context.state==='closed'")
    assert not errors, errors
    browser.close()
print('PASS actual score reopen, invalid nonmutation, applied controls, mute/seed/regime continuity, deletion, edited native PCM equality, habitat XY and pointer retirement')
