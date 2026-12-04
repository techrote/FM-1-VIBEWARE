"""Actual Chromium file-origin live Ecophon integration, host-only."""
import pathlib
import sys
from playwright.sync_api import sync_playwright

with sync_playwright() as p:
    browser = p.chromium.launch(headless=True)
    page = browser.new_page()
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.add_init_script("""(() => {
        const Original = window.AudioWorkletNode;
        window.ecoWitness = {nodes:[], outgoing:[], pending:[], frozen:false};
        window.AudioWorkletNode = class extends Original {
            constructor(c, name, o) {
                super(c,name,o);
                if(name !== 'eco-live') return;
                const w=ecoWitness; w.nodes.push(this);
                const port=this.port, send=port.postMessage.bind(port);
                port.postMessage=(m,...a)=>{w.outgoing.push(structuredClone(m));return send(m,...a)};
                this.analyser=c.createAnalyser();this.analyser.fftSize=2048;
                this.connect(this.analyser);
            }
        };
    })()""")
    page.goto(pathlib.Path(sys.argv[1]).resolve().as_uri())
    def click(name):
        page.get_by_role("button", name=name, exact=True).click()
    def metric(fragment):
        page.wait_for_function("s=>document.querySelector('#ecoMetrics').textContent.includes(s)",
                               arg=fragment, timeout=12000)
    def status(fragment):
        page.wait_for_function("s=>document.querySelector('#ecoStatus').textContent.includes(s)",
                               arg=fragment, timeout=15000)
    def audio(silent=False):
        page.wait_for_function("""silent=>{
            const n=ecoWitness.nodes.at(-1); if(!n)return false;
            const a=new Float32Array(n.analyser.fftSize);n.analyser.getFloatTimeDomainData(a);
            return silent?a.every(x=>x===0):a.some(x=>Math.abs(x)>0.0001)
        }""", arg=silent, timeout=10000)
    click("Shared garden")
    click("Start live")
    status("Live · actual engine")
    metric("Target 8")
    audio()
    # Intercept only inbound delivery to the UI, not audio rendering or engine messages.
    # Actual browser worklet remains connected and keeps its own bounded queues.
    page.evaluate("""()=>{
        const w=ecoWitness,n=w.nodes.at(-1),port=n.port,receive=port.onmessage;
        w.pending=[];w.outgoing=[];w.frozen=true;
        w.thaw=()=>{w.frozen=false;for(const e of w.pending.splice(0))receive.call(port,e)};
        port.onmessage=e=>{if(w.frozen)w.pending.push(e);else receive.call(port,e)};
        const inputs=document.querySelectorAll('#ecoControls input');
        const set=(i,v)=>{inputs[i].value=String(v);inputs[i].dispatchEvent(new Event('input'))};
        set(3,7);
        for(let i=0;i<2048;i++){set(0,i%256);set(3,i%9)}
        [...document.querySelectorAll('#ecoScenes button')].find(b=>b.textContent==='Sparse winter').click();
        document.querySelector('#ecoMute').click();
        w.freezeTime=n.context.currentTime;
    }""")
    page.wait_for_function("""()=>ecoWitness.pending.some(e=>e.data.kind==='ack') &&
        ecoWitness.pending.some(e=>e.data.kind==='metrics') &&
        ecoWitness.nodes.at(-1).context.currentTime-ecoWitness.freezeTime>=1""", timeout=10000)
    assert page.evaluate("()=>ecoWitness.pending.filter(e=>e.data.kind==='ack').length")==1
    assert page.evaluate("()=>ecoWitness.pending.filter(e=>e.data.kind==='metrics').length")==1
    assert page.evaluate("()=>ecoWitness.outgoing.filter(m=>m.kind==='controls').length")==1
    audio()
    page.evaluate("()=>ecoWitness.thaw()")
    status("Live · muted")
    metric("Target 2")
    metric("Feedback 100%")
    metric("Contraction 1")
    audio(True)
    outgoing=page.evaluate("()=>ecoWitness.outgoing.filter(m=>m.kind==='controls')")
    assert len(outgoing)==2, outgoing
    assert outgoing[-1]["values"]==[40,35,210,2,100,1,48,1], outgoing
    before=page.locator("#ecoMetrics").inner_text()
    page.wait_for_function("s=>document.querySelector('#ecoMetrics').textContent!==s",
                           arg=before, timeout=10000)
    audio(True)
    click("Stop / silence")
    status("Stopped.")
    metric("No live state.")
    page.wait_for_function("()=>ecoWitness.nodes[0].context.state==='closed'")
    click("Shared garden")
    page.locator("#ecoMute").uncheck()
    click("Start live")
    status("Live · actual engine")
    metric("Target 8")
    audio()
    assert page.evaluate("()=>ecoWitness.nodes.length")==2
    click("Stop / silence")
    status("Stopped.")
    page.wait_for_function("()=>ecoWitness.nodes[1].context.state==='closed'")
    assert not errors, errors
    print("PASS actual file-origin AudioWorklet; scene and metrics; 4096 edits while UI delivery stalled; one ACK and metric; latest snapshot, mute, ecology progression, stop and restart")
    browser.close()
