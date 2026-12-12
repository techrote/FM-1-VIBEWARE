"""Real Chromium changed-scope morph qualification (host only)."""
import pathlib
import sys
from playwright.sync_api import sync_playwright

A = [110, 0, 0, 0, 0, 110]
B = [115, 85, 65, 0, 0, 0]
def lerp(t):
    return [(a*(127-t)+b*t+63)//127 for a,b in zip(A,B)]

with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page(viewport={"width":1280,"height":1000})
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.goto(pathlib.Path(sys.argv[1]).resolve().as_uri())
    page.locator("#start").click()
    page.wait_for_function("() => document.querySelector('#status').textContent.startsWith('Running')", timeout=15000)
    page.evaluate("""() => {
        window.morphAnalyser=ctx.createAnalyser(); morphAnalyser.fftSize=2048;
        node.connect(morphAnalyser);
        window.morphLog=[];
        const original=node.port.postMessage.bind(node.port);
        node.port.postMessage=(m,...args)=>{morphLog.push(structuredClone(m));return original(m,...args)};
    }""")
    def state(s):
        page.wait_for_function("s => document.querySelectorAll('#voices b').length===4 && [...document.querySelectorAll('#voices b')].every(x=>x.textContent.endsWith(' / '+s))", arg=s, timeout=5000)
    def audio(silence=False):
        page.wait_for_function("""silence => {
            const a=new Float32Array(morphAnalyser.fftSize);
            morphAnalyser.getFloatTimeDomainData(a);
            return silence?a.every(x=>x===0):a.some(x=>Math.abs(x)>0.0001)
        }""", arg=silence, timeout=5000)
    def click(name):
        page.get_by_role("button",name=name,exact=True).click()
    def ui_links():
        return [int(x) for x in page.locator("#links input").evaluate_all("els=>els.map(x=>x.value)")]
    click("Amber Suspension")
    click("Paired")
    click("Capture A")
    click("Star")
    click("Capture B")
    slider=page.get_by_role("slider",name="Resonance network morph A to B")
    slider.focus()
    page.keyboard.press("Home")
    click("Apply morph")
    assert ui_links()==A
    assert page.get_by_text("A: 110 / 0 / 0 / 0 / 0 / 110",exact=True).is_visible()
    assert page.get_by_text("B: 115 / 85 / 65 / 0 / 0 / 0",exact=True).is_visible()
    before=page.evaluate("()=>JSON.stringify({bodies,gain,velocity})")
    click("Pedal off")
    page.locator("h1").click()
    for k in "adgj":
        page.keyboard.down(k)
    state("held")
    audio()
    held=page.evaluate("()=>JSON.stringify([...held])")
    assert len(page.evaluate("()=>[...held]"))==4
    page.evaluate("()=>{morphLog.length=0}")
    slider.focus()
    page.keyboard.press("Home")
    assert page.evaluate("()=>morphLog.length")==0
    for t in range(1,128):
        page.keyboard.press("ArrowRight")
        assert ui_links()==lerp(t),t
        if t in (32,64,96,127):
            state("held")
            audio()
    page.keyboard.press("Home")
    assert ui_links()==A
    state("held")
    audio()
    assert page.evaluate("()=>JSON.stringify({bodies,gain,velocity})")==before
    assert page.evaluate("()=>JSON.stringify([...held])")==held
    assert page.locator("#pedal").inner_text()=="Pedal on"
    log=page.evaluate("()=>morphLog")
    assert log and all("reset" not in m and len(m["events"])==6 and all(r[0]==12 for r in m["events"]) for m in log)
    # New two-axis surface: a single bounded message per gesture, no reset or notes.
    field=page.locator('#graph-expression')
    page.locator('#slot').select_option('2')
    field.scroll_into_view_if_needed()
    box=field.bounding_box()
    before_bodies=page.evaluate('()=>bodies.map(b=>({...b}))')
    page.mouse.move(box['x']+box['width']/2,box['y']+box['height']/4)
    page.evaluate('()=>{morphLog.length=0}')
    page.mouse.down()
    page.mouse.up()
    t=page.evaluate('()=>+morphSlider.value')
    assert 62<=t<=65 and ui_links()==lerp(t)
    after_bodies=page.evaluate('()=>bodies.map(b=>({...b}))')
    assert 94<=after_bodies[2]['contactA']<=97
    assert all(after_bodies[i]==before_bodies[i] for i in (0,1,3))
    log=page.evaluate('()=>morphLog')
    assert len(log)==1 and len(log[0]['events'])<=7 and all(r[0] in (6,12) for r in log[0]['events'])
    state('held')
    assert page.evaluate('()=>JSON.stringify([...held])')==held
    assert page.locator('#pedal').inner_text()=='Pedal on'
    audio()
    # Strength axis changes only the topology weights, with no reset or new note.
    page.get_by_label('Graph expression vertical axis').select_option('strength')
    strength = page.get_by_role('slider', name='Network strength', exact=True)
    unchanged = page.evaluate('()=>JSON.stringify({bodies,gain,velocity,held:[...held]})')
    strength.focus()
    page.keyboard.press('Home')
    assert ui_links() == [0]*6
    page.keyboard.press('End')
    assert ui_links() == lerp(t)
    field.scroll_into_view_if_needed()
    box = field.bounding_box()
    page.evaluate('()=>{morphLog.length=0}')
    page.mouse.move(box['x']+box['width']/2,box['y']+box['height']/2)
    page.mouse.down()
    page.mouse.up()
    t = page.evaluate('()=>+morphSlider.value')
    c = page.evaluate('()=>+strengthSlider.value')
    assert 62<=t<=65 and 62<=c<=65
    assert ui_links()==[(v*c+63)//127 for v in lerp(t)]
    assert page.evaluate('()=>JSON.stringify({bodies,gain,velocity,held:[...held]})')==unchanged
    assert page.evaluate('()=>morphLog.length===1 && morphLog[0].events.length===6 && morphLog[0].events.every(r=>r[0]===12)')
    state('held')
    audio()
    # Damping is a separate optional axis, with bounded preparation and graph commands.
    page.get_by_label('Graph expression vertical axis').select_option('damping')
    before_bodies=page.evaluate('()=>bodies.map(b=>({...b}))')
    field.scroll_into_view_if_needed()
    box=field.bounding_box()
    page.evaluate('()=>{morphLog.length=0}')
    page.mouse.move(box['x']+box['width']/3,box['y']+box['height']/5)
    page.mouse.down()
    page.mouse.up()
    t=page.evaluate('()=>+morphSlider.value')
    assert 40<=t<=44 and ui_links()==lerp(t)
    after_bodies=page.evaluate('()=>bodies.map(b=>({...b}))')
    assert 100<=after_bodies[2]['damping']<=103
    assert all(after_bodies[i]==before_bodies[i] for i in (0,1,3))
    assert all(after_bodies[2][k]==before_bodies[2][k] for k in before_bodies[2] if k!='damping')
    assert page.evaluate('()=>morphLog.length===1 && morphLog[0].events.length<=7 && morphLog[0].events.every(r=>r[0]===7||r[0]===12)')
    state('held')
    assert page.evaluate('()=>JSON.stringify([...held])')==held
    assert page.locator('#pedal').inner_text()=='Pedal on'
    audio()
    for k in "adgj":
        page.keyboard.up(k)
    state("pedal")
    click("Pedal on")
    state("released")
    page.locator("#panic").click()
    state("idle")
    audio(True)
    assert "rejected commands 0" in page.locator("#status").inner_text()
    assert not errors,errors
    print("PASS: file-origin real WASM AudioWorklet; 128 positions and return, held audio, link-only batches, pedal release at slider focus, panic silence",len(log))
    browser.close()
