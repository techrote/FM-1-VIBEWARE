import assert from 'node:assert/strict';import fs from 'node:fs';import vm from 'node:vm';
const [wasmPath,outPath]=process.argv.slice(2),wasm=fs.readFileSync(wasmPath);
class Element{constructor(){this.children=[];this.value='';this.checked=false;this.disabled=false;this.textContent='';}append(...v){this.children.push(...v)}prepend(v){this.children.unshift(v)}setAttribute(){}}
const ids=Object.fromEntries(['ecoSeed','ecoRegime','ecoControls','ecoScenes','ecoStart','ecoStop','ecoMute','ecoStatus','ecoMetrics'].map(id=>[id,new Element()]));ids.ecoSeed.value='991';ids.ecoRegime.value='2';
const root=new Element(),nodes=[],scores=[];
class Context{constructor(o){this.sampleRate=o.sampleRate;this.destination={};this.audioWorklet={addModule:async()=>{}}}resume(){return Promise.resolve()}close(){return Promise.resolve()}}
class Node{constructor(){this.sent=[];this.port={postMessage:m=>this.sent.push(m)};nodes.push(this)}connect(){}disconnect(){}}
const src=fs.readFileSync(new URL('./live_panel.js',import.meta.url),'utf8').replace('__LIVE_WORKLET64__','"YWJj"');
vm.runInNewContext(src,{document:{createElement:()=>new Element(),getElementById:id=>ids[id],querySelector:()=>root},window:{addEventListener(){}},AudioContext:Context,AudioWorkletNode:Node,location:{protocol:'file:'},wasm,URL,Blob,atob,setScore:s=>scores.push(s)});
const sketch=root.children[0].children.at(-1),duration=sketch.children[2].children[1],pos=sketch.children[3].children[1],[start,capture,send]=sketch.children[4].children;
send.onclick();assert.equal(scores.length,0);await ids.ecoStart.onclick();const n=nodes[0];start.onclick();assert.equal(n.sent.length,0);
function scene(index,block){ids.ecoScenes.children[index].onclick();pos.value=String(block);const before=n.sent.length;capture.onclick();assert.equal(n.sent.length,before);}
scene(0,40);scene(1,90);scene(2,140);scene(3,190);scene(0,230);scene(1,280);scene(2,90);scene(1,90);
ids.ecoMute.checked=true;ids.ecoMute.onchange();const before=n.sent.length;
duration.value='280';send.onclick();assert.equal(scores.length,0);duration.value='320';send.onclick();assert.equal(n.sent.length,before);
assert.equal(scores[0],fs.readFileSync(new URL('./succession.txt',import.meta.url),'utf8'));fs.writeFileSync(outPath+'.txt',scores[0],{flag:'wx'});
const renderer=vm.createContext({WebAssembly,ArrayBuffer,DataView,Int16Array,wasm,text:scores[0]});vm.runInContext(fs.readFileSync(new URL('../choir_score_worker.js',import.meta.url),'utf8'),renderer);
const rendered=vm.runInContext('renderScore(wasm,text)',renderer);fs.writeFileSync(outPath,Buffer.from(rendered.buffer),{flag:'wx'});
start.onclick();for(let b=1;b<256;b++){pos.value=String(b);capture.onclick();}pos.value='256';capture.onclick();assert.match(sketch.children.at(-1).textContent,/limit/);pos.value='255';capture.onclick();duration.value='257';send.onclick();assert.equal(scores.at(-1).split('\n').length,258);assert.equal(vm.runInContext('parseScore',renderer)(scores.at(-1)).events.length,256);
pos.value='1.5';capture.onclick();assert.match(sketch.children.at(-1).textContent,/valid position/);assert.equal(n.sent.length,before);
console.log('PASS scene capture, sorted replacement, bounded event list, invalid duration, no live messages, existing score/WASM rendering');
