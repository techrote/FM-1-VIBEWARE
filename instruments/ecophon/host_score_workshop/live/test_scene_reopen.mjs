// Generated standalone UI + canonical WASM; browser/port scheduling is modeled.
import assert from 'node:assert/strict';import fs from 'node:fs';import vm from 'node:vm';import path from 'node:path';
const [htmlPath,scorePath,outPath]=process.argv.slice(2),html=fs.readFileSync(htmlPath,'utf8'),wasm=fs.readFileSync(path.join(path.dirname(htmlPath),'choir.wasm')),score=fs.readFileSync(scorePath,'utf8');
class Element{constructor(){this.children=[];this.value='';this.checked=false;this.disabled=false;this.textContent='';}append(...v){this.children.push(...v)}prepend(v){this.children.unshift(v)}setAttribute(){}setPointerCapture(){}getBoundingClientRect(){return {left:10,top:20,width:200,height:100};}}
const ids=Object.fromEntries(['score','ecoSeed','ecoRegime','ecoControls','ecoScenes','ecoStart','ecoStop','ecoMute','ecoStatus','ecoMetrics'].map(id=>[id,new Element()]));ids.ecoSeed.value='991';ids.ecoRegime.value='2';ids.score.value=score;
const root=new Element(),nodes=[],sent=[];let Processor;
class Base{constructor(){this.port={postMessage:m=>this.messages.push(m)};this.messages=[];}}
vm.runInNewContext(fs.readFileSync(new URL('./eco_live_worklet.js',import.meta.url),'utf8'),{AudioWorkletProcessor:Base,registerProcessor:(_,c)=>Processor=c,sampleRate:24000,WebAssembly,Int16Array});
class Context{constructor(o){this.sampleRate=o.sampleRate;this.destination={};this.audioWorklet={addModule:async()=>{}}}resume(){return Promise.resolve()}close(){return Promise.resolve()}}
class Node{constructor(c,n,o){this.options=o;this.processor=new Processor(o);this.port={postMessage:m=>sent.push(structuredClone(m))};nodes.push(this)}connect(){}disconnect(){}}
const src=html.slice(html.indexOf('/* Injected into the existing offline Score Workshop.'),html.lastIndexOf('</script>'));
assert(src.startsWith('/* Injected'));assert(!src.includes('__SCORE_PARSER__'));
vm.runInNewContext(src,{document:{createElement:()=>new Element(),getElementById:id=>ids[id],querySelector:()=>root},window:{addEventListener(){}},AudioContext:Context,AudioWorkletNode:Node,location:{protocol:'file:'},wasm,URL,Blob,atob,setScore:s=>ids.score.value=s});
const sketch=root.children[0].children.at(-1),duration=sketch.children[2].children[1],pos=sketch.children[3].children[1],[,,send,load,apply,remove]=sketch.children[4].children;
const renderer=vm.createContext({WebAssembly,ArrayBuffer,DataView,Int16Array,wasm});vm.runInContext(fs.readFileSync(new URL('../choir_score_worker.js',import.meta.url),'utf8'),renderer);
const parse=vm.runInContext('parseScore',renderer),renderScore=vm.runInContext('renderScore',renderer),original=parse(score);
await ids.ecoStart.onclick();const n=nodes[0],p=n.processor;function render(frames){const output=[new Float32Array(frames),new Float32Array(frames)];assert(p.process([], [output]));return output;}
render(2400);const tick=p.e.metric(9);load.onclick();assert.equal(sent.length,0);assert.equal(duration.value,String(original.blocks));send.onclick();assert.deepEqual(parse(ids.score.value),original);
for(const bad of [score.trim(),score.replace(/^\d+/,'4294967296'),score+'0 0 0 0 0 0 0 0\n','0 0 1\n0 256 0 0 0 0 0 0\n','x'.repeat(42001)]){ids.score.value=bad;load.onclick();assert.match(sketch.children.at(-1).textContent,/not loaded/);assert.equal(ids.score.value,bad);send.onclick();assert.deepEqual(parse(ids.score.value),original);}
const selected=original.events[1];pos.value=String(selected[0]);apply.onclick();assert.equal(sent.length,1);assert.deepEqual(sent[0].values,[...selected.slice(1),0]);assert.equal(nodes.length,1);p.port.onmessage({data:sent[0]});n.port.onmessage({data:p.messages.shift()});assert(render(4800).some(c=>c.some(x=>x!==0)));assert(p.e.metric(9)>tick);
ids.ecoMute.checked=true;ids.ecoMute.onchange();const last=original.events.at(-1);pos.value=String(last[0]);apply.onclick();assert.equal(sent.length,2);p.port.onmessage({data:sent[1]});n.port.onmessage({data:p.messages.find(m=>m.kind==='ack'&&m.seq===2)});assert.equal(sent.length,3);assert.deepEqual(sent[2].values,[...last.slice(1),1]);p.port.onmessage({data:sent[2]});assert(render(2400).every(c=>c.every(x=>x===0)));assert.equal(ids.ecoSeed.value,'991');assert.equal(ids.ecoRegime.value,'2');
const before=sent.length;pos.value='0';remove.onclick();assert.match(sketch.children.at(-1).textContent,/noninitial/);pos.value=String(selected[0]);remove.onclick();remove.onclick();assert.equal(sent.length,before);send.onclick();const edited=parse(ids.score.value);assert.deepEqual(edited.events,original.events.filter(e=>e[0]!==selected[0]));assert.equal(edited.seed,original.seed);assert.equal(edited.preset,original.preset);
const wav=Buffer.from(renderScore(wasm,ids.score.value).buffer),baseline=Buffer.from(renderScore(wasm,score).buffer);assert(!wav.equals(baseline));assert(wav.subarray(-9600).every(x=>x===0));fs.writeFileSync(outPath+'.txt',ids.score.value,{flag:'wx'});fs.writeFileSync(outPath,wav,{flag:'wx'});
console.log('PASS imported score round-trip, invalid nonmutation, actual live application, bounded mute coalescing, initial scene protection, deletion and edited WASM score');
// Live blend uses the existing one-outstanding control path; no reset or mute change.
await ids.ecoStop.onclick();ids.ecoMute.checked=false;ids.ecoScenes.children[0].onclick();
const blend=root.children[0].children.at(-2),[capA,capB]=blend.children.slice(2,4),range=blend.children[5].children[1],applyBlend=blend.children[6];
capA.onclick();ids.ecoScenes.children[1].onclick();capB.onclick();range.value='0';applyBlend.onclick();
await ids.ecoStart.onclick();const bn=nodes.at(-1),bp=bn.processor;
const beforeBlend=sent.length;const tick0=bp.e.metric(9);
function pump(){const m=sent.at(-1);bp.port.onmessage({data:m});const ack=bp.messages.find(x=>x.kind==='ack'&&x.seq===m.seq);assert(ack);bn.port.onmessage({data:ack});}
range.value='25';range.oninput();assert.equal(sent.length,beforeBlend+1);assert.deepEqual(sent.at(-1).values,[168,185,83,7,100,0,204,0]);
for(let i=0;i<1000;i++){range.value=String(i%101);range.oninput();}range.value='50';range.oninput();assert.equal(sent.length,beforeBlend+1);
pump();assert.equal(sent.length,beforeBlend+2);assert.deepEqual(sent.at(-1).values,[125,135,125,5,100,1,152,0]);pump();
range.oninput();assert.equal(sent.length,beforeBlend+2);
const audio=[new Float32Array(4800),new Float32Array(4800)];assert(bp.process([], [audio]));assert(audio.some(c=>c.some(x=>x!==0)));assert(bp.e.metric(9)>tick0);assert.equal(nodes.length,2);
ids.ecoMute.checked=true;ids.ecoMute.onchange();pump();range.value='100';range.oninput();pump();assert.deepEqual(sent.at(-1).values,[40,35,210,2,100,1,48,1]);assert(bp.process([], [audio]));assert(audio.every(c=>c.every(x=>x===0)));
assert.equal(ids.ecoSeed.value,'991');assert.equal(ids.ecoRegime.value,'2');assert.equal(ids.ecoMute.checked,true);
console.log('PASS live captured habitat blend, discrete contraction, rapid coalescing, actual engine continuity and mute');
// Author performance via the actual blend and existing score capture surface.
await ids.ecoStop.onclick();ids.ecoMute.checked=false;range.value='0';applyBlend.onclick();
const [startSketch,captureScene]=sketch.children[4].children;duration.value='240';startSketch.onclick();
send.onclick();const fixedScore=ids.score.value;
for(const [b,t] of [[30,15],[60,35],[90,55],[120,75],[150,100],[180,60],[210,20]]){range.value=String(t);range.oninput();pos.value=String(b);captureScene.onclick();}
send.onclick();const movingScore=ids.score.value;
for(const [name,scoreText] of [['blend',movingScore],['fixed',fixedScore]]){
  const audio=Buffer.from(renderScore(wasm,scoreText).buffer);assert(audio.subarray(-9600).every(x=>x===0));
  fs.writeFileSync(outPath+'-'+name+'.txt',scoreText,{flag:'wx'});fs.writeFileSync(outPath+'-'+name+'.wav',audio,{flag:'wx'});
}
assert.notEqual(movingScore,fixedScore);console.log('PASS authored 24-second captured habitat score and fixed comparison');

// Factory recall is the same bounded live control path, with no implicit reset.
const [reef,winter,quiet]=blend.children.at(-1).children.slice(1,4);
reef.onclick();assert.equal(ids.ecoSeed.value,'2817');assert.equal(ids.ecoRegime.value,'1');
assert.equal(range.value,'0');await ids.ecoStart.onclick();const fn=nodes.at(-1),fp=fn.processor;
assert.deepEqual(Array.from(fn.options.processorOptions.controls),[160,75,155,4,65,0,220,0]);
const factoryBefore=sent.length;winter.onclick();quiet.onclick();assert.equal(sent.length,factoryBefore+1);
assert.deepEqual(sent.at(-1).values,[40,35,210,2,100,1,48,0]);
function factoryAck(){const m=sent.at(-1);fp.port.onmessage({data:m});const ack=fp.messages.find(x=>x.kind==='ack'&&x.seq===m.seq);assert(ack);fn.port.onmessage({data:ack});}
factoryAck();assert.equal(sent.length,factoryBefore+2);assert.deepEqual(sent.at(-1).values,[145,205,65,6,0,0,96,0]);factoryAck();
range.value='100';range.oninput();factoryAck();assert.deepEqual(sent.at(-1).values,[190,155,95,7,100,0,240,0]);
assert.equal(ids.ecoSeed.value,'2817');assert.equal(ids.ecoRegime.value,'1');assert.equal(nodes.at(-1),fn);
ids.ecoMute.checked=true;ids.ecoMute.onchange();factoryAck();reef.onclick();factoryAck();assert.equal(sent.at(-1).values[7],1);
assert(fp.process([], [audio]));assert(audio.every(c=>c.every(x=>x===0)));await ids.ecoStop.onclick();
winter.onclick();assert.equal(ids.ecoSeed.value,'1729');assert.equal(ids.ecoRegime.value,'2');
quiet.onclick();assert.equal(ids.ecoSeed.value,'5541');assert.equal(ids.ecoRegime.value,'0');assert.equal(ids.ecoMute.checked,true);
console.log('PASS factory habitat recall, authored stopped identity, live coalescing, endpoint B and mute preservation');

// User setup JSON round-trip through actual handler and actual live WASM.
const [setupHelp,setupText,saveSetup,restoreSetup,setupStatus]=blend.children.at(-1).children.at(-1).children;
range.value='37';range.oninput();saveSetup.onclick();const saved=setupText.value,o=JSON.parse(saved);
assert.equal(o.seed,5541);assert.equal(o.regime,0);assert.equal(o.blend,37);
winter.onclick();restoreSetup.onclick();assert.equal(range.value,'37');assert.equal(ids.ecoSeed.value,'5541');assert.equal(ids.ecoRegime.value,'0');assert.equal(ids.ecoMute.checked,true);
saveSetup.onclick();assert.equal(setupText.value,saved);
for(const bad of ['null','[]','{}','x'.repeat(2049),JSON.stringify({...o,version:2}),JSON.stringify({...o,a:[0,0,0,0,0,2,0]}),JSON.stringify({...o,seed:-1}),JSON.stringify({...o,blend:101}),JSON.stringify({...o,b:[0,0,0,0,0,0,1.5]}),JSON.stringify({...o,extra:0})]){
 setupText.value=bad;restoreSetup.onclick();assert.match(setupStatus.textContent,/nothing changed/);saveSetup.onclick();assert.equal(setupText.value,saved);
}
reef.onclick();await ids.ecoStart.onclick();const un=nodes.at(-1),up=un.processor;const uBefore=sent.length;
setupText.value=saved;restoreSetup.onclick();assert.equal(sent.length,uBefore+1);assert.equal(ids.ecoSeed.value,'2817');assert.equal(ids.ecoRegime.value,'1');assert.equal(nodes.at(-1),un);assert.equal(ids.ecoMute.checked,true);
const u=sent.at(-1);assert.deepEqual(u.values,[162,187,76,6,37,0,149,1]);up.port.onmessage({data:u});assert(up.process([], [audio]));assert(audio.every(c=>c.every(x=>x===0)));
await ids.ecoStop.onclick();console.log('PASS portable habitat setup round-trip, invalid nonmutation, live identity and mute preservation');

// Two-axis performance via actual handlers: bounded queue, mute, score capture.
const field=blend.children[7].children[1];
const event=(x,y,id=1,button=0)=>({clientX:10+2*x,clientY:120-y,pointerId:id,button,preventDefault(){}});
const point=(x,y)=>{field.onpointerdown(event(x,y));field.onpointerup(event(x,y));};
ids.ecoMute.checked=false;winter.onclick();await ids.ecoStart.onclick();const en=nodes.at(-1),ep=en.processor;
const start=sent.length;
function ackExpression(){const m=sent.at(-1);ep.port.onmessage({data:m});const ack=ep.messages.find(x=>x.kind==='ack'&&x.seq===m.seq);assert(ack);en.port.onmessage({data:ack});}
field.onpointerdown(event(25,40));assert.deepEqual(sent.at(-1).values,[83,85,168,4,40,1,100,0]);
field.onpointermove(event(90,90,2));assert.equal(range.value,'25');
for(let i=0;i<2048;i++)field.onpointermove(event(i%101,(i*3)%101));
field.onpointermove(event(75,60));assert.equal(sent.length,start+1);ackExpression();assert.deepEqual(sent.at(-1).values,[168,185,83,7,60,0,204,0]);ackExpression();
field.onpointercancel(event(75,60));field.onpointermove(event(10,10));assert.equal(range.value,'75');
field.onpointerdown(event(20,20,1,2));assert.equal(range.value,'75');
point(150,-25);assert.deepEqual(sent.at(-1).values,[210,235,40,8,0,0,256,0]);ackExpression();
range.value='100';range.oninput();assert.equal(sent.at(-1).values[4],100);ackExpression();
assert.equal(nodes.at(-1),en);assert.equal(ids.ecoSeed.value,'1729');assert.equal(ids.ecoRegime.value,'2');
ids.ecoMute.checked=true;ids.ecoMute.onchange();ackExpression();point(0,10);ackExpression();assert.equal(sent.at(-1).values[7],1);assert(ep.process([], [audio]));assert(audio.every(c=>c.every(x=>x===0)));
await ids.ecoStop.onclick();ids.ecoMute.checked=false;winter.onclick();point(0,100);duration.value='240';startSketch.onclick();send.onclick();const baselineExpression=ids.score.value;
for(const [b,t,f] of [[30,20,75],[60,50,35],[90,75,0],[120,100,100],[150,80,25],[180,40,80],[210,0,100]]){point(t,f);pos.value=String(b);captureScene.onclick();}
send.onclick();const expressiveScore=ids.score.value;assert.equal(parse(expressiveScore).events[3][5],0);
winter.onclick();point(0,100);startSketch.onclick();
for(const [b,t] of [[30,20],[60,50],[90,75],[120,100],[150,80],[180,40],[210,0]]){point(t,100);pos.value=String(b);captureScene.onclick();}
send.onclick();const blendOnlyScore=ids.score.value;
assert.deepEqual(parse(blendOnlyScore).events.map(e=>e.filter((_,i)=>i!==5)),parse(expressiveScore).events.map(e=>e.filter((_,i)=>i!==5)));
assert.notEqual(blendOnlyScore,expressiveScore);
for(const [name,scoreText] of [['expression',expressiveScore],['expression-fixed',baselineExpression],['expression-blend-only',blendOnlyScore]]){
 const pcm=Buffer.from(renderScore(wasm,scoreText).buffer);assert(pcm.subarray(-9600).every(x=>x===0));fs.writeFileSync(outPath+'-'+name+'.txt',scoreText,{flag:'wx'});fs.writeFileSync(outPath+'-'+name+'.wav',pcm,{flag:'wx'});
}
console.log('PASS two-axis expression, pointer isolation and cancellation, 2048 rapid edits, clamp, normal slider, mute, captured actual-core performance');
