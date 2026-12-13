// Actual panel handlers and WASM processor, deterministic asynchronous port scheduling.
// This is an author-level queue/recovery witness, not actual browser execution.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
const wasm=fs.readFileSync(process.argv[2]);
let Processor, node, ctx;
const toAudio=[], toUI=[], sent=[], received=[];
const ids={};
class Element {
  constructor(){this.children=[];this.value='';this.checked=false;this.disabled=false;this.textContent='';}
  append(...v){this.children.push(...v)} prepend(v){this.children.unshift(v)} setAttribute(){}
}
for(const id of ['ecoSeed','ecoRegime','ecoControls','ecoScenes','ecoStart','ecoStop','ecoMute','ecoStatus','ecoMetrics'])ids[id]=new Element();
ids.ecoSeed.value='991'; ids.ecoRegime.value='2';
class ProcessorBase {constructor(){this.port={postMessage:m=>toUI.push(structuredClone(m))}}}
vm.runInNewContext(fs.readFileSync(new URL('./eco_live_worklet.js',import.meta.url),'utf8'),{AudioWorkletProcessor:ProcessorBase,registerProcessor:(_,c)=>Processor=c,sampleRate:24000,WebAssembly,Int16Array,Number,Array,Math,Error});
class Context{constructor(o){this.sampleRate=o.sampleRate;this.destination={};this.audioWorklet={addModule:async()=>{}};ctx=this}resume(){return Promise.resolve()}close(){this.closed=true;return Promise.resolve()}}
class Node{constructor(c,n,o){this.processor=new Processor(o);this.port={postMessage:m=>{sent.push(structuredClone(m));toAudio.push(structuredClone(m))}};node=this}connect(){this.connected=true}disconnect(){this.connected=false}}
const src=fs.readFileSync(new URL('./live_panel.js',import.meta.url),'utf8').replace('__LIVE_WORKLET64__','"YWJj"');
vm.runInNewContext(src,{document:{createElement:()=>new Element(),getElementById:id=>ids[id],querySelector:()=>new Element()},window:{addEventListener(){}},AudioContext:Context,AudioWorkletNode:Node,location:{protocol:'file:'},wasm,URL,Blob,atob});
const pumpAudio=()=>{while(toAudio.length)node.processor.port.onmessage({data:toAudio.shift()})};
const pumpUI=()=>{while(toUI.length){const m=toUI.shift();received.push(m);node.port.onmessage?.({data:m})}};
const pump=()=>{for(let i=0;i<8&&(toAudio.length||toUI.length);i++){pumpAudio();pumpUI()}assert.equal(toAudio.length+toUI.length,0)};
function render(frames){let peak=0;for(let at=0;at<frames;){const n=Math.min(128,frames-at),out=[new Float32Array(n),new Float32Array(n)];assert(node.processor.process([], [out]));for(const ch of out)for(const v of ch)peak=Math.max(peak,Math.abs(v));at+=n;}return peak;}
const slider=i=>ids.ecoControls.children[i].children[1];
function set(i,value){slider(i).value=String(value);slider(i).oninput()}
await ids.ecoStart.onclick(); assert(node.connected);assert(render(4800)>0);pump();
// Freeze delivery to the UI (including a control ACK) while audio continues.
set(3,8);pumpAudio(); const tick=node.processor.e.metric(9);
for(let i=0;i<2048;i++){set(0,i%256);set(3,i%9);}
ids.ecoScenes.children[1].onclick(); // latest complete Sparse Winter scene
ids.ecoMute.checked=true;ids.ecoMute.onchange();
assert.equal(toAudio.length,0,'while ACK withheld, no extra snapshots');
assert(render(24000)>0,'old unmuted ecology continues while UI delivery stalled');
assert(node.processor.e.metric(9)>tick,'ecology progresses during UI stall');
assert.equal(toUI.filter(m=>m.kind==='metrics').length,1);assert.equal(toUI.filter(m=>m.kind==='ack').length,1);
const before=sent.filter(m=>m.kind==='controls').length;
pump();assert.equal(sent.filter(m=>m.kind==='controls').length,before+1,'only latest desired snapshot sent after ACK');
assert.deepEqual(sent.filter(m=>m.kind==='controls').at(-1).values,[40,35,210,2,100,1,48,1]);
const beforeMuteTick=node.processor.e.metric(9);assert.equal(render(9600),0,'mute exact silence');pump();
assert(node.processor.e.metric(9)>beforeMuteTick);assert.match(ids.ecoStatus.textContent,/muted/);assert.match(ids.ecoMetrics.textContent,/Target 2 .*Feedback 100% .*Contraction 1/);
// Apply open habitat to a fresh generation: avoid demanding sound from an extinct ecology.
const stale=node.port.onmessage,oldNode=node,oldCtx=ctx;await ids.ecoStop.onclick();assert(!oldNode.connected&&oldCtx.closed);assert.equal(ids.ecoMetrics.textContent,'No live state.');
stale({data:{kind:'metrics',frames:1,metrics:Array(12).fill(8)}});assert.equal(ids.ecoMetrics.textContent,'No live state.');
ids.ecoScenes.children[0].onclick();ids.ecoMute.checked=false;ids.ecoMute.onchange();await ids.ecoStart.onclick();assert.notEqual(node,oldNode);assert(render(9600)>0);pump();assert.match(ids.ecoStatus.textContent,/actual engine/);assert.match(ids.ecoMetrics.textContent,/Target 8/);await ids.ecoStop.onclick();
console.log('PASS: 4096 slider edits, scene and mute coalesced during one-second UI delivery stall; bounded ACK/metrics; actual WASM ecology progress, exact mute, stop and restart');
