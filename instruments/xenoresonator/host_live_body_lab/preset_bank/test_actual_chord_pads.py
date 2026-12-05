"""Focused real-browser regression for SYNTH124 successor; host only.
Run with Playwright 1.57 and the clean built Body Lab User Preparations.html.
Do not use on an already accepted baseline as an admission requirement.
"""
import pathlib
import sys
from playwright.sync_api import sync_playwright

NOTES = [48, 52, 55, 59]


def require(ok, message):
    if not ok:
        raise AssertionError(message)


def run(page, html):
    errors = []
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.goto(html.resolve().as_uri())
    page.locator('#start').click()
    page.wait_for_function("() => document.querySelector('#status').textContent.startsWith('Running')", timeout=15000)
    page.evaluate("""() => {
        window.padLog=[];
        window.padAnalyser=ctx.createAnalyser(); padAnalyser.fftSize=2048;
        node.connect(padAnalyser);
        const post=node.port.postMessage.bind(node.port);
        node.port.postMessage=(m,...args)=>{padLog.push(structuredClone(m));return post(m,...args)};
    }""")
    pad = page.get_by_role('button', name='Major 7', exact=True)
    root = page.get_by_role('combobox', name='Root', exact=True)
    page.locator('#octave').select_option('48')
    root.select_option('0')
    page.get_by_role('combobox', name='Inversion', exact=True).select_option('0')

    def clear():
        page.evaluate('()=>{padLog.length=0}')

    def events(op):
        return page.evaluate('(op)=>padLog.flatMap(m=>m.events||[]).filter(e=>e[0]===op).map(e=>e[2])', op)

    def owners(expected):
        actual = page.evaluate('()=>[...held.values()].sort((a,b)=>a-b)')
        require(actual == sorted(expected), f'ownership: {actual} != {expected}')

    def state(expected):
        page.wait_for_function("s=>document.querySelectorAll('#voices b').length===4 && [...document.querySelectorAll('#voices b')].every(x=>x.textContent.endsWith(' / '+s))", arg=expected, timeout=5000)

    def audio(silent=False):
        page.wait_for_function('''silent=>{const a=new Float32Array(padAnalyser.fftSize);padAnalyser.getFloatTimeDomainData(a);return silent?a.every(x=>x===0):a.some(x=>Math.abs(x)>0.0001)}''', arg=silent, timeout=5000)

    def panic():
        page.locator('#panic').click()
        owners([])
        state('idle')
        audio(True)

    for first, second in [('Enter', 'Space'), ('Space', 'Enter')]:
        panic()
        pad.focus()
        clear()
        page.keyboard.down(first)
        page.keyboard.down(second)
        # Check the audible contract first: no duplicate NOTE_ON, no first-release NOTE_OFF.
        require(sorted(events(0)) == NOTES, f'{first}: duplicate or missing NOTE_ON')
        state('held')
        audio()
        page.keyboard.up(first)
        require(events(1) == [], f'{first}: premature NOTE_OFF with {second} held')
        owners(NOTES)
        state('held')
        audio()
        page.keyboard.up(second)
        owners([])
        require(sorted(events(1)) == NOTES, f'{second}: wrong final NOTE_OFF')

    panic()
    pad.focus()
    clear()
    page.keyboard.down('Enter')
    page.keyboard.down('Space')
    root.focus()
    owners([])
    require(sorted(events(1)) == NOTES, 'blur did not release both keyboard owners exactly once')
    page.keyboard.up('Enter')
    page.keyboard.up('Space')
    require(sorted(events(1)) == NOTES, 'post-blur keyup repeated NOTE_OFF')

    panic()
    pad.scroll_into_view_if_needed()
    bounds = pad.bounding_box()
    require(bounds is not None, 'pad not visible')
    page.mouse.move(bounds['x'] + bounds['width']/2, bounds['y'] + bounds['height']/2)
    clear()
    page.mouse.down()
    owners(NOTES)
    state('held')
    audio()
    page.mouse.move(0, 0)
    page.mouse.up()
    owners([])
    require(sorted(events(1)) == NOTES, 'captured pointer release outside pad failed')

    panic()
    # A pedal owned before focus enters the pad must be released at the window handler.
    page.locator('h1').click()
    page.keyboard.down('Space')
    require(page.locator('#pedal').inner_text() == 'Pedal on', 'global pedal not acquired')
    pad.focus()
    clear()
    page.keyboard.down('Enter')
    state('held')
    page.keyboard.up('Enter')
    owners([])
    state('pedal')
    page.keyboard.up('Space')
    require(page.locator('#pedal').inner_text() == 'Pedal off', 'pedal release swallowed at pad focus')
    state('released')
    require(sorted(events(0)) == NOTES and sorted(events(1)) == NOTES, 'pedal path emitted unexpected notes')
    panic()
    # Number row allows the other hand to drag graph/contact with the chord held.
    page.locator('h1').click()
    clear()
    page.keyboard.down('1')
    page.keyboard.down('1')  # repeat must not duplicate note ownership
    owners(NOTES)
    require(sorted(events(0)) == NOTES, 'number chord repeat emitted duplicate notes')
    state('held')
    audio()
    field = page.locator('#graph-expression')
    field.scroll_into_view_if_needed()
    bounds = field.bounding_box()
    require(bounds is not None, 'expression field not visible')
    page.mouse.move(bounds['x'] + bounds['width'] * .2, bounds['y'] + bounds['height'] * .8)
    page.mouse.down()
    page.mouse.move(bounds['x'] + bounds['width'] * .8, bounds['y'] + bounds['height'] * .2)
    page.mouse.up()
    owners(NOTES)
    state('held')
    require(events(1) == [], 'expression released shortcut notes')
    root.focus()
    page.keyboard.up('1')
    owners([])
    require(sorted(events(1)) == NOTES, 'shortcut release lost after focus change')
    panic()
    text = page.get_by_role('textbox', name='Preparation JSON')
    text.focus()
    clear()
    page.keyboard.press('1')
    owners([])
    require(events(0) == [], 'typing in preparation JSON triggered a chord')
    panic()
    # Real keyboard shortcuts should not create notes or seize the sustain pedal.
    page.locator('h1').click()
    clear()
    for keys in ['Control+a', 'Alt+a', 'Shift+a', 'Shift+Space']:
        page.keyboard.press(keys)
        owners([])
        require(page.locator('#pedal').inner_text() == 'Pedal off', f'{keys}: acquired pedal')
    require(events(0) == [], 'modified ordinary key triggered a note')
    page.evaluate("""() => {const e=document.createElement('div');e.id='test-editor';e.contentEditable='true';e.textContent='edit';document.body.append(e);e.focus();}""")
    page.locator('#test-editor').focus()
    page.keyboard.press('a')
    page.keyboard.press('Space')
    owners([])
    require(events(0) == [], 'contenteditable typing triggered note')
    require(page.locator('#pedal').inner_text() == 'Pedal off', 'contenteditable acquired pedal')
    page.locator('h1').click()
    clear()
    page.keyboard.down('a')
    owners([48])
    page.keyboard.down('Space')
    page.locator('#test-editor').focus()
    page.keyboard.up('a')
    owners([])
    page.keyboard.up('Space')
    require(page.locator('#pedal').inner_text() == 'Pedal off', 'owned pedal release lost in editor')
    require(events(0) == [48] and events(1) == [48], 'owned note release lost in editor')
    panic()
    require('rejected commands 0' in page.locator('#status').inner_text(), 'engine rejected commands')
    require(not errors, f'page errors: {errors}')


if __name__ == '__main__':
    with sync_playwright() as p:
        browser = p.chromium.launch(headless=True)
        try:
            run(browser.new_page(viewport={'width': 1280, 'height': 1000}), pathlib.Path(sys.argv[1]))
        finally:
            browser.close()
    print('PASS: mixed-key ownership both orders, focus retirement, pointer capture, pedal routing, actual audio and panic')
