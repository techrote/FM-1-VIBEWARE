"""Actual Chromium file-origin stereo AudioWorklet and extracted ZIP witness."""
import hashlib
import json
import pathlib
import sys
import tempfile
import zipfile
from playwright.sync_api import sync_playwright

PROBE = """
class StereoProbe extends AudioWorkletProcessor {
  constructor(){super();this.frames=0;this.peak=0;this.diff=0;this.blocks=0;}
  process(inputs, outputs) {
    const [l,r]=inputs[0]||[];
    for(const c of outputs[0]||[]) c.fill(0);
    if(l&&r){for(let i=0;i<l.length;i++){
      this.peak=Math.max(this.peak,Math.abs(l[i]),Math.abs(r[i]));
      this.diff=Math.max(this.diff,Math.abs(l[i]-r[i]));
    }this.frames+=l.length;}
    if(++this.blocks%8===0)this.port.postMessage({frames:this.frames,peak:this.peak,diff:this.diff});
    return true;
  }
}
registerProcessor('stereo-qualification-probe', StereoProbe);
"""


# Observe the actual browser without changing focus, startup deadlines, or commands.
DIAGNOSTIC = """
(() => {
  const events = [];
  const record = (kind, value) => {
    if(events.length === 256) events.shift();
    events.push({ms: Math.round(performance.now()), kind, value});
  };
  window.stereoDiagnostic = events;
  for(const type of ['focus','blur','pagehide']) window.addEventListener(type, e =>
    record(type, {target: e.target===window ? 'window' : e.target.id || e.target.nodeName,
      focused: document.hasFocus(), hidden: document.hidden}));
  document.addEventListener('visibilitychange', () => record('visibility',document.visibilityState));
  window.addEventListener('error', e => record('error',String(e.message)));
  window.addEventListener('unhandledrejection', e => record('rejection',String(e.reason)));
  document.addEventListener('DOMContentLoaded', () => {
    const status = document.getElementById('status');
    if(status) new MutationObserver(() => record('status',status.textContent))
      .observe(status,{childList:true,characterData:true,subtree:true});
  });
  const NativeContext = window.AudioContext;
  if(NativeContext) window.AudioContext = class extends NativeContext {
    constructor(...args) {
      super(...args);
      record('context-created',{rate:this.sampleRate,state:this.state});
      this.addEventListener('statechange', () => record('context-state',this.state));
    }
  };
  const NativeNode = window.AudioWorkletNode;
  if(NativeNode) window.AudioWorkletNode = class extends NativeNode {
    constructor(...args) {
      super(...args);
      record('node-created',args[1]);
      if(args[1]!=='poly-xeno') return;
      this.addEventListener('processorerror', () => record('processorerror',true));
      const port=this.port, original=port.postMessage;
      port.postMessage=function(message,...rest) {
        record('send',{id:message.id,args:message.args});
        return original.call(this,message,...rest);
      };
      port.addEventListener('message', ({data:m}) => {
        if(m.ready || 'ack' in m) record('receive',m);
      });
      // The application's assignment to onmessage starts delivery as usual.
    }
  };
})();
"""

SNAPSHOT = """
() => {
  const read = fn => {try {return fn();} catch(e) {return String(e);}};
  return {
    status: document.getElementById('status')?.textContent,
    active: read(()=>active), opening: read(()=>opening), epoch: read(()=>epoch),
    pending: read(()=>[...pending]), context: read(()=>ctx?.state),
    sampleRate: read(()=>ctx?.sampleRate), focus: document.hasFocus(),
    visibility: document.visibilityState, focusedElement: document.activeElement?.id,
    events: window.stereoDiagnostic || []
  };
}
"""

def qualify(root):
    with sync_playwright() as p:
        browser = p.chromium.launch(headless=True)
        page = browser.new_page()
        errors = []
        console = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.on("console", lambda m: console.append({"type": m.type, "text": m.text[:1000]}) if len(console)<128 else None)
        page.add_init_script(DIAGNOSTIC)
        page.goto((root / "Stereo Lattice.html").resolve().as_uri())
        for width in (0, 256):
            page.locator("#start").click()
            try:
                page.wait_for_function("()=>active && !opening && pending.size===0", timeout=15000)
            except Exception:
                try:
                    snapshot = page.evaluate(SNAPSHOT)
                except Exception as exc:
                    snapshot = {"snapshot_error": str(exc)}
                print("STEREO_STARTUP_DIAGNOSTIC", json.dumps({"width": width, "snapshot": snapshot, "pageerrors": errors, "console": console}), flush=True)
                raise
            page.locator("#width").evaluate("(el,v)=>{el.value=String(v);el.dispatchEvent(new Event('input'));}", width)
            page.wait_for_function("()=>active && pending.size===0 && q.latest.size===0 && q.flight.size===0")
            # Wait past the 128-frame pan slew before playing a fresh note.
            page.evaluate("()=>{window.panStart=ctx.currentTime}")
            page.wait_for_function("()=>ctx.currentTime-window.panStart>0.05")
            page.evaluate("""async source=>{
                const local=location.protocol==='file:';
                const url=local?'data:text/javascript;base64,'+btoa(source):URL.createObjectURL(new Blob([source],{type:'text/javascript'}));
                try{await ctx.audioWorklet.addModule(url);}finally{if(!local)URL.revokeObjectURL(url);}
                window.stereoReceipt=null;
                window.probe=new AudioWorkletNode(ctx,'stereo-qualification-probe',
                  {numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[2],
                   channelCount:2,channelCountMode:'explicit',channelInterpretation:'discrete'});
                probe.port.onmessage=e=>{window.stereoReceipt=e.data};
                node.connect(probe);probe.connect(ctx.destination);
            }""", PROBE)
            page.wait_for_function("()=>stereoReceipt && stereoReceipt.frames>=128")
            for key in ("z", "x", "c", "v"):
                page.keyboard.down(key)
            page.wait_for_function("()=>active && owners.size===4 && pending.size===0")
            page.wait_for_function("()=>stereoReceipt && stereoReceipt.peak>0 && stereoReceipt.frames>=1024", timeout=10000)
            if width:
                page.wait_for_function("()=>stereoReceipt.diff>1/32768", timeout=10000)
            receipt = page.evaluate("()=>stereoReceipt")
            if width == 0:
                assert receipt["diff"] <= 1/32768, receipt
            else:
                assert receipt["diff"] > 1/32768, receipt
            if width == 256:
                # Keep the four existing held owners; change spatial controls through real DOM events.
                page.evaluate("""()=>{
                    const layout=document.getElementById('panPattern');
                    layout.value='left';layout.dispatchEvent(new Event('change'));
                    const slot=document.getElementById('pan2');
                    slot.value='17';slot.dispatchEvent(new Event('input'));
                }""")
                page.wait_for_function("()=>active && owners.size===4 && pending.size===0 && !panFlight && panAck.join(',')==='0,48,17,144'")
                # Confirm the actual worklet acknowledged each issued slot update.
                events = page.evaluate("()=>window.stereoDiagnostic")
                sends = [e['value'] for e in events if e['kind']=='send' and e['value']['args'][0]==10]
                receives = {e['value']['ack'] for e in events if e['kind']=='receive' and e['value'].get('ok')}
                for slot, position in enumerate((0,48,17,144)):
                    # Slot zero was already at zero from the wide broadcast; no redundant write required.
                    if slot != 0:
                        assert any(m['args']==[10,slot,position,0,0] and m['id'] in receives for m in sends), events
                page.locator('#width').evaluate("el=>{el.value='137';el.dispatchEvent(new Event('input'));}")
                page.wait_for_function("()=>active && owners.size===4 && pending.size===0 && !panFlight && panAck.join(',')==='60,196,94,162'")
                events = page.evaluate("()=>window.stereoDiagnostic")
                sends = [e['value'] for e in events if e['kind']=='send' and e['value']['args']==[10,-1,137,0,0]]
                assert len(sends)==1 and any(e['kind']=='receive' and e['value'].get('ack')==sends[0]['id'] and e['value'].get('ok') for e in events), events
                print("PASS actual spatial slots and atomic width restoration with four held owners")
            for key in ("z", "x", "c", "v"):
                page.keyboard.up(key)
            page.wait_for_function("()=>owners.size===0 && pending.size===0")
            page.evaluate("()=>{window.retiredContext=ctx;probe.disconnect()}")
            page.locator("#stop").click()
            page.wait_for_function("()=>!active && !opening && retiredContext.state==='closed'")
            print("PASS actual stereo width", width, receipt)
        assert not errors, errors
        browser.close()

with tempfile.TemporaryDirectory(prefix="Stereo Lattice actual browser ") as tmp:
    root = pathlib.Path(tmp) / "extracted owner"
    with zipfile.ZipFile(sys.argv[1]) as z:
        assert z.testzip() is None
        z.extractall(root)
    manifest = {}
    for line in (root / "SHA256SUMS.txt").read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        assert name not in manifest
        manifest[name] = digest
    assert set(manifest) == {p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file() and p.name!="SHA256SUMS.txt"}
    for name, digest in manifest.items():
        assert hashlib.sha256((root / name).read_bytes()).hexdigest() == digest, name
    qualify(root)
    print("PASS extracted manifest, actual Chromium center/wide stereo, four input owners, stop and restart")
