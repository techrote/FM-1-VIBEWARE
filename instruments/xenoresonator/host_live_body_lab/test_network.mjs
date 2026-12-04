import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const root=path.dirname(fileURLToPath(import.meta.url));
const html=fs.readFileSync(process.argv[2]||path.join(root,'Body Lab.html'),'utf8');
const script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const old=process.argv.includes('--expect-original-fail');
function make(){
 const elements=new Map(),listeners=new Map(),messages=[];
 function element(tag='div'){const tokens=new Set();return {tag,value:tag==='select'?'60':'0',children:[],style:{},classList:{remove:k=>tokens.delete(k),toggle:(k,b)=>b?tokens.add(k):tokens.delete(k)},append(...x){this.children.push(...x)},matches(q){return q.split(',').includes(tag)},focus(){},blur(){}};}
 const document={getElementById(id){if(!elements.has(id))elements.set(id,element(id==='octave'?'select':id==='pedal'?'button':'div'));return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener:(k,f)=>listeners.set(k,f),hidden:false};
 const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(path.join(root,'live.wasm')))).exports;assert(e.live_reset(42,0));
 const sink={port:{postMessage(m){messages.push(JSON.parse(JSON.stringify(m)));if(m.reset)assert(e.live_reset(42,0));for(const row of m.events||[])assert(e.live_event(...row));}}};
 const context=vm.createContext({document,window:{addEventListener:(k,f)=>listeners.set(k,f)},atob,Uint8Array,sink});
 vm.runInContext(script.replaceAll('__WASM__','').replaceAll('__WORKLET__','')+'\nnode=sink;sync();',context);messages.length=0;
 function key(kind,code='Space',tag='div',repeat=false){let prevented=false;listeners.get(kind)({code,target:element(tag),repeat,preventDefault(){prevented=true;}});return prevented;}
 return {e,key,messages,document,context,click:id=>document.getElementById(id).onclick(),fire:k=>listeners.get(k)(),pedal:()=>vm.runInContext('pedal',context),state:()=>Array.from({length:4},(_,i)=>e.live_state(i)),events:()=>messages.flatMap(m=>m.events||[])};
}
const a=make();
const values=()=>Array.from(vm.runInContext('links',a.context));
const top=a.document.getElementById('topologies').children;
assert.equal(top.length,5);
for(const [i,w] of [[0,[0,0,0,0,0,0]],[1,[110,0,0,0,0,110]],[2,[100,0,0,85,0,100]],[3,[115,85,65,0,0,0]],[4,[100,100,100,100,100,100]]]){
 top[i].onclick();assert.deepEqual(values(),w);assert.deepEqual(a.messages.at(-1).events.map(r=>r[3]),w);
}
const link=a.document.getElementById('links').children[3].children[1];link.value=17;link.oninput();assert.deepEqual(values(),[100,100,100,17,100,100]);assert.deepEqual(a.messages.at(-1).events,[[12,1,2,17,0]]);
vm.runInContext("change('bridge',47)",a.context);assert.deepEqual(values(),Array(6).fill(47));assert.deepEqual(a.messages.at(-1).events,[[9,-1,47,0,0]]);
top[3].onclick();a.click('reset');assert.deepEqual(values(),[115,85,65,0,0,0]);assert.equal(a.messages.at(-1).events.length,31);
a.click('pedal');vm.runInContext('sync()',a.context);assert.equal(a.messages.at(-1).events.length,32);assert.deepEqual(a.messages.at(-1).events.at(-1),[2,-1,1,0,0]);
for(const r of [[12,1,0,10,0],[12,0,4,10,0],[12,0,1,128,0],[12,0,1,10,1],[12,-1,1,10,0]])assert(!a.e.live_event(...r));
assert(a.e.live_event(3,-1,0,0,0));assert(a.e.live_render(128));assert(new Int16Array(a.e.memory.buffer,a.e.live_pcm(),256).every(v=>v===0));
console.log('actual UI graph presets, pair edit, uniform bridge, reset sync, 32-event limit, rejected invalid links, panic: PASS (mocked DOM + WASM)');
