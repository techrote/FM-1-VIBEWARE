"""CYBER200: actual packaged Chromium pointer/AudioWorklet witness.
Usage: python test_expression_browser.py /path/to/ScoreWorkshop.html
Run only on a permitted host. No browser-policy workarounds or simulated audio.
"""
import json
import pathlib
import sys
from playwright.sync_api import sync_playwright

html = pathlib.Path(sys.argv[1]).resolve(strict=True)
with sync_playwright() as pw:
    browser = pw.chromium.launch(headless=True)
    page = browser.new_page(viewport={'width': 1280, 'height': 900})
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.add_init_script("""(() => {
      const Original = window.AudioWorkletNode;
      const w = window.expressionWitness = {sessions: [], pointer: null, moves: 0};
      document.addEventListener('pointerdown', e => {
        if (e.target.closest('#eco-habitat-expression')) w.pointer=e.pointerId;
      }, true);
      document.addEventListener('pointermove', e => {
        if (e.target.closest('#eco-habitat-expression') && e.buttons===1) w.moves++;
      }, true);
      window.AudioWorkletNode = class extends Original {
        constructor(c, name, opts) {
          super(c, name, opts);
          if (name !== 'eco-live') return;
          const s={node:this, sent:[], ack:0, initial:structuredClone(opts.processorOptions.controls)};
          w.sessions.push(s);
          const port=this.port, send=port.postMessage.bind(port);
          port.postMessage=(m,...rest)=>{if(m.kind==='controls')s.sent.push(structuredClone(m));return send(m,...rest);};
          port.addEventListener('message',e=>{if(e.data.kind==='ack')s.ack=e.data.seq;});
          port.start();
        }
      };
    })()""")
    page.goto(html.as_uri())
    field = page.locator('#eco-habitat-expression')
    setup = page.get_by_label('User habitat setup JSON', exact=True)
    blend = page.get_by_label('Habitat blend percent', exact=True)
    def key(name):
        page.get_by_role('button', name=name, exact=True).press('Enter')
    def idle():
        page.wait_for_function("() => {const s=expressionWitness.sessions.at(-1);return s && (!s.sent.length || s.ack===s.sent.at(-1).seq);}", timeout=15000)
    def live():
        page.wait_for_function("() => document.querySelector('#ecoMetrics').textContent.includes('Tick')", timeout=15000)
        idle()
    def snap():
        return page.evaluate("""() => {const w=expressionWitness,s=w.sessions.at(-1);return {
          controls:[...document.querySelectorAll('#ecoControls input')].map(x=>Number(x.value)),
          seed:document.querySelector('#ecoSeed').value, regime:document.querySelector('#ecoRegime').value,
          mute:document.querySelector('#ecoMute').checked, sessions:w.sessions.length,
          sent:s.sent, state:s.node.context.state, captured:document.querySelector('#eco-habitat-expression').hasPointerCapture(w.pointer), moves:w.moves
        };}""")
    def xy(x, y):
        field.scroll_into_view_if_needed()
        b=field.bounding_box()
        assert b and b['width']>0 and b['height']>0
        return b['x']+b['width']*x/100, b['y']+b['height']*y/100
    def begin():
        page.mouse.move(*xy(25,60)); page.mouse.down(); idle()
        assert snap()['captured'], 'actual pointer was not captured'
    def move():
        page.mouse.move(*xy(82,25),steps=8); idle()
    def unchanged(name, action):
        begin()
        action(); idle()
        before=snap(); move(); after=snap(); page.mouse.up(); idle()
        assert after['moves']>before['moves'], (name,'no actual held-pointer move reached field')
        assert not before['captured'] and not after['captured'], (name,'capture survived authoritative transition')
        assert before['controls']==after['controls'] and before['sent']==after['sent'], (name,'stale pointer changed controls or command journal')
        assert (after['seed'],after['regime'],after['mute'],after['sessions'],after['state'])==('991','2',True,1,'running'), (name,'session identity changed')
        print(name, 'PASS', json.dumps({'controls':after['controls'],'commands':len(after['sent'])}))
    page.locator('#ecoSeed').fill('991'); page.locator('#ecoRegime').select_option('2')
    key('Winter Migration')
    page.locator('#ecoSeed').fill('991'); page.locator('#ecoRegime').select_option('2')
    key('Export habitat setup'); saved=setup.input_value()
    page.locator('#ecoMute').check()
    page.get_by_role('button',name='Start live',exact=True).click(); live()
    unchanged('factory recall',lambda:key('Reef Lanterns'))
    setup.fill(saved)
    unchanged('valid setup recall',lambda:key('Import habitat setup'))
    setup.fill('{}'); begin(); key('Import habitat setup'); idle()
    before=snap(); move(); after=snap(); page.mouse.up(); idle()
    assert before['captured'] and after['captured'] and after['moves']>before['moves']
    assert before['controls']!=after['controls'] and len(after['sent'])>len(before['sent']), 'invalid import retired live gesture'
    assert page.get_by_text('Invalid setup; nothing changed.',exact=True).is_visible()
    print('invalid setup preservation PASS')
    unchanged('manual blend',lambda:blend.press('End'))
    unchanged('direct slider',lambda:page.get_by_label('Fertility',exact=True).press('End'))
    unchanged('endpoint capture',lambda:key('Capture habitat A'))
    unchanged('direct scene',lambda:key('Shared garden'))
    key('Start new sketch'); page.get_by_label('Scene position (100 ms blocks)',exact=True).fill('0')
    unchanged('score scene',lambda:key('Apply scene at position to live controls'))
    begin(); key('Stop / silence')
    page.wait_for_function("() => expressionWitness.sessions[0].node.context.state==='closed'")
    stopped=snap(); key('Start live'); live(); before=snap(); move(); after=snap(); page.mouse.up()
    assert after['moves']>before['moves'] and not stopped['captured'] and not after['captured']
    assert stopped['controls']==before['controls']==after['controls'] and before['sent']==after['sent']
    assert after['sessions']==2 and after['state']=='running' and after['mute']
    print('stop/restart retirement PASS')
    key('Stop / silence'); page.wait_for_function("() => expressionWitness.sessions.at(-1).node.context.state==='closed'")
    assert not errors, errors
    browser.close()
print('PASS actual packaged browser stale-gesture/command-journal witness')
