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
 return {e,key,messages,document,click:id=>document.getElementById(id).onclick(),fire:k=>listeners.get(k)(),pedal:()=>vm.runInContext('pedal',context),state:()=>Array.from({length:4},(_,i)=>e.live_state(i)),events:()=>messages.flatMap(m=>m.events||[])};
}
function release(tag){const a=make();a.key('keydown');a.key('keydown','KeyA');a.key('keyup','KeyA',tag);assert(a.state().includes(2),'note must be sustained');a.key('keyup','Space',tag);assert.equal(a.pedal(),false,'accepted Space must release across focus changes');assert(!a.state().includes(2),'actual WASM voice must leave pedal state');assert.deepEqual(a.events().filter(r=>r[0]===2),[[2,-1,1,0,0],[2,-1,0,0,0]]);}
if(old){assert.throws(()=>release('input'),/accepted Space must release/);console.log('original focus defect reproduced with actual WASM');process.exit(0);}
for(const tag of ['input','select','textarea','button','div'])release(tag);
for(const tag of ['input','select','textarea','button']){const a=make();assert.equal(a.key('keydown','Space',tag),false);a.key('keyup');assert.equal(a.events().length,0);assert.equal(a.pedal(),false);}
{const a=make();a.key('keydown');assert(a.key('keydown','Space','input',true));a.key('keyup','Space','select');a.key('keyup');assert.equal(a.events().length,2);}
{const a=make();a.click('pedal');a.key('keydown');a.key('keyup','Space','input');assert.equal(a.pedal(),true);assert.equal(a.events().length,1);a.click('pedal');assert.equal(a.pedal(),false);assert.equal(a.events().length,2);}
{const a=make();a.key('keydown');a.click('pedal');a.key('keyup','Space','input');assert.equal(a.pedal(),true);a.click('pedal');assert.equal(a.pedal(),false);assert.equal(a.events().length,2);}
for(const action of ['panic','reset','blur','visibilitychange','Escape']){const a=make();a.click('pedal');a.key('keydown');a.key('keydown','KeyA');a.key('keyup','KeyA');if(action==='blur')a.fire(action);else if(action==='visibilitychange'){a.document.hidden=true;a.fire(action);}else if(action==='Escape')a.key('keydown','Escape');else a.click(action);assert.equal(a.pedal(),false);assert(!a.state().includes(2));const n=a.events().length;a.key('keyup','Space','input');assert.equal(a.events().length,n);a.key('keydown');a.key('keyup');assert.equal(a.pedal(),false);}
console.log('focus crossing, unowned releases, repeat, latch overlap, panic/reset/blur/hidden/Escape: PASS (actual JS + WASM; mocked DOM)');
