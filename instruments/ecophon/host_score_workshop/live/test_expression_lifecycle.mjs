// Focused actual panel-JS command regression; no browser or audio engine execution.
import fs from 'node:fs';
async function check(src, original=false){
const assert=(v,m)=>{if(!v)throw Error(m);};
const same=(a,b,m)=>assert(JSON.stringify(a)===JSON.stringify(b),m);
class Element {
 constructor(){this.children=[];this.value='';this.checked=false;this.disabled=false;this.textContent='';this.captured=new Set();this.rect={left:10,top:20,width:200,height:100};}
 append(...v){this.children.push(...v)} prepend(v){this.children.unshift(v)} setAttribute(){}
 getBoundingClientRect(){return this.rect}
 setPointerCapture(id){this.captured.add(id)} hasPointerCapture(id){return this.captured.has(id)}
 releasePointerCapture(id){this.captured.delete(id);this.onlostpointercapture?.({pointerId:id});}
}
const ids=Object.fromEntries(['ecoSeed','ecoRegime','ecoControls','ecoScenes','ecoStart','ecoStop','ecoMute','ecoStatus','ecoMetrics','score'].map(id=>[id,new Element()]));
ids.ecoSeed.value='991';ids.ecoRegime.value='2';
const root=new Element(),nodes=[],listeners={},docListeners={};
const document={createElement:()=>new Element(),getElementById:id=>ids[id],querySelector:()=>root,addEventListener:(e,f)=>docListeners[e]=f,hidden:false};
const window={addEventListener:(e,f)=>listeners[e]=f};
class Context{constructor(o){this.sampleRate=o.sampleRate;this.destination={};this.audioWorklet={addModule:async()=>{}};}resume(){return Promise.resolve()}close(){return Promise.resolve()}}
class Node{constructor(c,n,o){this.options=o;this.sent=[];this.port={postMessage:m=>this.sent.push(m)};nodes.push(this)}connect(){}disconnect(){}}
new Function('document','window','AudioContext','AudioWorkletNode','location','wasm','URL','Blob','atob','setScore',src.replace('__LIVE_WORKLET64__','"YWJj"'))(document,window,Context,Node,{protocol:'file:'},new Uint8Array(),undefined,undefined,undefined,()=>{});
const panel=root.children[0],blend=panel.children.at(-2),field=blend.children[7].children[1],range=blend.children[5].children[1];
const [reef,winter,quiet]=blend.children.at(-1).children.slice(1,4);
const [,setupText,saveSetup,restoreSetup]=blend.children.at(-1).children.at(-1).children;
const sliders=()=>ids.ecoControls.children.map(r=>Number(r.children[1].value));
const event=(x=25,y=60,id=1,button=0)=>({clientX:10+2*x,clientY:120-y,pointerId:id,button,preventDefault(){}});
const down=(...a)=>field.onpointerdown(event(...a)),move=(...a)=>field.onpointermove(event(...a)),up=(...a)=>field.onpointerup(event(...a));
await ids.ecoStart.onclick();const n=nodes.at(-1);
const ack=()=>{let m=n.sent.at(-1);if(m)n.port.onmessage({data:{kind:'ack',seq:m.seq}})};
down();ack();winter.onclick();ack();const recalled=sliders(),before=n.sent.length;move(90,90);
if(original){assert(JSON.stringify(sliders())!==JSON.stringify(recalled)&&n.sent.length===before+1,'original stale pointer not reproduced');return 'original stale drag overwrites live factory recall and emits control command';}
same(sliders(),recalled,'factory recall overridden by stale pointer');same(n.sent.length,before,'stale command emitted');assert(!field.hasPointerCapture(1),'capture retained');
down(30,50,2);ack();field.onlostpointercapture(event(0,0,1));move(45,70,2);ack();same(range.value,'45','foreign capture loss retired fresh owner');up(45,70,2);
saveSetup.onclick();let saved=setupText.value;down(60,50,3);ack();setupText.value='{}';restoreSetup.onclick();move(65,50,3);ack();same(range.value,'65','invalid restore retired gesture');
setupText.value=saved;restoreSetup.onclick();ack();const restored=sliders(),nRestore=n.sent.length;move(85,80,3);same(sliders(),restored,'valid restore overridden');same(n.sent.length,nRestore,'stale restore command');
same(ids.ecoSeed.value,'991','live seed changed');same(ids.ecoRegime.value,'2','live regime changed');
ids.ecoMute.checked=true;ids.ecoMute.onchange();ack();down(20,50,4);ack();same(n.sent.at(-1).values[7],1,'mute lost');await ids.ecoStop.onclick();const stopped=sliders();move(80,80,4);same(sliders(),stopped,'stop leaves stale gesture');await ids.ecoStart.onclick();same(nodes.at(-1).options.processorOptions.controls.slice(0,7),stopped,'restart picks stale control values');same(nodes.at(-1).options.processorOptions.controls[7],1,'restart lost mute');
down(10,10,5);listeners.blur();const blurred=sliders();move(90,90,5);same(sliders(),blurred,'blur leaves stale gesture');
down(12,12,6);document.hidden=true;docListeners.visibilitychange();const hidden=sliders();move(80,80,6);same(sliders(),hidden,'hidden leaves stale gesture');document.hidden=false;
field.rect.width=0;const zero=sliders();down(50,50,7);assert(!field.hasPointerCapture(7),'zero geometry acquired capture');same(sliders(),zero,'zero geometry changed controls');field.rect.width=200;
down(NaN,50,7);assert(!field.hasPointerCapture(7),'nonfinite geometry acquired capture');
down(40,60,8);same(range.value,'40','fresh gesture refused');up(40,60,8);
down(50,50,9);range.value='75';range.oninput();const manual=sliders();move(80,80,9);same(sliders(),manual,'manual blend overridden');
down(55,55,10);ids.ecoScenes.children[0].onclick();const scene=sliders();move(85,85,10);same(sliders(),scene,'scene overridden');
down(55,55,11);const first=ids.ecoControls.children[0].children[1];first.value='42';first.oninput();const direct=sliders();move(85,85,11);same(sliders(),direct,'direct slider overridden');
down(55,55,12);blend.children[2].onclick();const capture=sliders();move(85,85,12);same(sliders(),capture,'endpoint capture overridden');
const sketch=panel.children.at(-1),start=sketch.children[4].children[0],apply=sketch.children[4].children[4],pos=sketch.children[3].children[1];start.onclick();down(55,55,13);pos.value='0';apply.onclick();const applied=sliders();move(85,85,13);same(sliders(),applied,'score scene application overridden');
return 'PASS factory/valid restore/stop/restart/blur/hidden retirement, invalid restore preservation, foreign capture loss, geometry refusal, fresh gesture, manual controls, scene and endpoint retirement';
}
const source=process.argv[2]?fs.readFileSync(process.argv[2],'utf8'):fs.readFileSync(new URL('./live_panel.js',import.meta.url),'utf8');
console.log(await check(source,process.argv.includes('--expect-original-fail')));
