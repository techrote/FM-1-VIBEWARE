import assert from 'node:assert/strict';import fs from 'node:fs';import vm from 'node:vm';import path from 'node:path';import {fileURLToPath} from 'node:url';
const root=path.dirname(fileURLToPath(import.meta.url)),bank=JSON.parse(fs.readFileSync(path.join(root,'bank.json'))),html=fs.readFileSync(process.argv[2],'utf8'),script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const wasm=Uint8Array.from(Buffer.from(script.match(/atob\('([^']+)'\)/)[1],'base64')),worklet=Buffer.from((script.match(/const worklet64='([^']+)'/)||script.match(/const worklet=atob\('([^']+)'\)/))[1],'base64').toString();
let ctor;vm.runInNewContext(worklet,{sampleRate:24000,WebAssembly,Int16Array,AudioWorkletProcessor:class{constructor(){this.port={postMessage(){}};}},registerProcessor:(n,c)=>ctor=c});
const p=new ctor({processorOptions:{wasm}}),messages=[],elements=new Map();
function element(tag='div'){return {tag,style:{},children:[],classList:{remove(){},toggle(){}},append(...x){this.children.push(...x)},focus(){},blur(){}};}
const document={getElementById(id){if(!elements.has(id))elements.set(id,element());return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener(){}};
const sink={port:{postMessage(m){messages.push(JSON.parse(JSON.stringify(m)));p.port.onmessage({data:m});}}};
const context=vm.createContext({document,window:{addEventListener(){}},atob,Uint8Array,sink});vm.runInContext(script+'\nnode=sink;sync();',context);
const buttons=document.getElementById('presets').children;assert.equal(buttons.length,8);
for(let i=0;i<bank.length;i++){
 const q=bank[i];p.port.onmessage({data:{events:[[0,-1,60,100,0],[2,-1,1,0,0],[1,-1,60,0,0]]}});assert.equal(p.e.live_state(0),2);
 messages.length=0;buttons[i+4].onclick();assert.equal(p.e.live_state(0),0);assert.equal(vm.runInContext('pedal',context),false);assert.equal(p.bad,0);
 const sync=messages.at(-1).events;assert.equal(sync.length,31);assert.deepEqual(sync.slice(24,30).map(r=>r[3]),q.links);assert.deepEqual(sync[30],[11,-1,q.gain,0,0]);assert.equal(vm.runInContext('velocity',context),q.velocity);
 const name=q.name.toLowerCase().replaceAll(' ','-'),dir=process.argv[3],rows=fs.readFileSync(path.join(dir,name+'.txt'),'utf8').trim().split('\n').slice(1).map(l=>l.split(' ').map(Number));assert.deepEqual(sync,rows.filter(r=>r[0]===0).map(r=>r.slice(1)));
 const future=rows.filter(r=>r[0]>0),pcm=Buffer.alloc(5300*24*4);let pos=0,j=0;
 while(pos<127200){while(j<future.length&&future[j][0]*24===pos)p.port.onmessage({data:{events:[future[j++].slice(1)]}});if(pos===120000)p.port.onmessage({data:{events:[[3,-1,0,0,0]]}});let n=Math.min(127200-pos,113,j<future.length?future[j][0]*24-pos:127200-pos,pos<120000?120000-pos:127200-pos);assert(n>0);let out=[new Float32Array(n),new Float32Array(n)];assert(p.process([], [out]));for(let k=0;k<n;k++)for(let c=0;c<2;c++)pcm.writeInt16LE(out[c][k]*32768,4*(pos+k)+2*c);pos+=n;}
 assert.equal(p.bad,0);assert(pcm.equals(fs.readFileSync(path.join(dir,name+'.wav')).subarray(44)));console.log(q.name,'actual UI preset + worklet PCM exact');
}
const count=messages.length;assert.equal(vm.runInContext('applyNetworkPreset({...networkBank[0],links:[128,0,0,0,0,0]})',context),false);assert.equal(messages.length,count);console.log('invalid preset rejected without mutation');
