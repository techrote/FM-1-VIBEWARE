import fs from 'node:fs';import path from 'node:path';import vm from 'node:vm';import assert from 'node:assert/strict';
const root=process.argv[2],html=fs.readFileSync(path.join(root,'Stereo Lattice.html'),'utf8');const scripts=[...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map(x=>x[1]);new vm.Script(scripts[1]);
const Q=vm.runInNewContext(scripts[0]+'\nGestureQueue'),q=new Q();let seq=0,sent=[];const send=args=>{sent.push(Array.from(args));return ++seq;};
for(let i=0;i<1000;i++){q.offer('width',[10,-1,i%257,0,0]);q.pump(send);}assert.equal(sent.length,1);q.ack(1);q.pump(send);assert.equal(sent[1][2],999%257);q.reset();assert.equal(q.ids.size,0);
const wasm=Buffer.from(html.match(/<script id="wasm"[^>]*>([^<]+)<\/script>/)[1],'base64'),source=html.match(/<script id="worklet"[^>]*>([\s\S]*?)<\/script>/)[1];let Proc;const Dummy=class{constructor(){this.port={postMessage:m=>{this.last=m;}};}};vm.runInNewContext(source,{AudioWorkletProcessor:Dummy,registerProcessor:(n,p)=>{assert.equal(n,'poly-xeno');Proc=p;},WebAssembly,Int16Array});
for(const [name,events] of Object.entries(JSON.parse(fs.readFileSync(path.join(root,'fixtures.json'))))){const expected=fs.readFileSync(path.join(root,'gallery',name+'.wav')).subarray(44);for(const size of [37,128,256]){const p=new Proc({processorOptions:{wasm}});let pos=0,id=0;for(const [t,...args] of events){let n=t*24-pos;while(n){const k=Math.min(n,size),l=new Float32Array(k),r=new Float32Array(k);assert(p.process([],[[l,r]]));for(let i=0;i<k;i++){assert.equal(l[i]*32768,expected.readInt16LE(4*(pos+i)));assert.equal(r[i]*32768,expected.readInt16LE(4*(pos+i)+2));}pos+=k;n-=k;}p.port.onmessage({data:{id:++id,args}});assert.equal(p.last.ok,true);}assert.equal(pos*4,expected.length);}console.log(name,expected.length/4,'stereo frames exact at 37/128/256');}
const p=new Proc({processorOptions:{wasm}}),e=p.e;assert.equal(e.panel_pan(0,1),128);assert.equal(e.panel_command(10,-1,256,0,0),1);assert.equal(e.panel_pan(0,0),0);assert.equal(e.panel_pan(1,0),256);assert.equal(e.panel_pan(0,1),128);assert(e.panel_stereo(37));assert.equal(e.panel_pan(0,1),91);assert.equal(e.panel_pan(1,1),165);assert(e.panel_stereo(91));assert.equal(e.panel_pan(0,1),0);assert.equal(e.panel_pan(1,1),256);assert.equal(e.panel_command(10,1,0,0,0),1);assert.equal(e.panel_pan(1,0),0);assert.equal(e.panel_pan(0,0),0);assert.equal(e.panel_command(10,-1,-1,0,0),0);assert.equal(e.panel_pan(1,0),0);assert.equal(e.panel_init(42,1),1);assert.equal(e.panel_pan(0,1),128);assert.equal(e.panel_pan(1,0),-1);assert.equal(e.panel_command(10,1,100,0,0),0);assert.equal(e.panel_stereo(257),0);const l=new Float32Array(128).fill(1);assert.equal(p.process([],[[l]]),false);assert(l.every(x=>x===0));console.log('width coalescing, bounded slew, individual control, reset, invalid and missing-channel mute PASS');

// Changed-scope UI witness: execute the generated UI against the real worklet/WASM.
// DOM, browser scheduling, and port delivery are modeled; actual browser witness is separate.
{
function setup(){
 const map=new Map(),intervals=[],notifications=[],requests=[];let proc,node,closed=false,disconnected=false;
 class Element{constructor(){this.value='';this.textContent='';this.checked=false;this.selectedIndex=0;this.style={};this.children=[];this.classList={add(){},remove(){},toggle(){}}}append(...x){this.children.push(...x)}setAttribute(){}blur(){}}
 function get(id){if(!map.has(id))map.set(id,new Element());return map.get(id)}
 for(const [id,v] of Object.entries({width:192,bridge:64,slot:-1,a:80,b:60,gain:50,oct:48,velocity:105,mat:0,interval:0,excite:96,damp:0,couple:72,panPattern:'width'}))get(id).value=String(v);
 get('smooth').checked=true;get('wasm').textContent=wasm.toString('base64');get('worklet').textContent=source;
 let Proc;vm.runInNewContext(source,{AudioWorkletProcessor:class{constructor(){this.port={postMessage:m=>notifications.push(m)}}},registerProcessor:(_,C)=>Proc=C,WebAssembly,Int16Array});
 class Context{constructor(o){this.sampleRate=o.sampleRate;this.audioWorklet={addModule:async()=>{}};this.currentTime=0;this.state='running';this.destination={}}async resume(){}async close(){closed=true}createGain(){return{gain:{value:1,setTargetAtTime(){}},connect(){},disconnect(){disconnected=true}}}}
 class Node{constructor(c,n,o){node=this;proc=new Proc(o);this.port={postMessage:m=>{requests.push(m);proc.port.onmessage({data:m})},onmessage:null}}connect(){}disconnect(){disconnected=true}}
 const document={getElementById:get,createElement:()=>new Element(),addEventListener(){}};const window={addEventListener(){}};
 const c=vm.createContext({document,window,AudioContext:Context,AudioWorkletNode:Node,location:{protocol:'file:'},atob,btoa,Blob,URL,Uint8Array,setInterval:f=>intervals.push(f),setTimeout:()=>0});
 vm.runInContext(scripts.join('\n'),c);const run=s=>vm.runInContext(s,c);const flush=()=>{let guard=0;while(notifications.length){assert(++guard<10000);node.port.onmessage?.({data:notifications.shift()})}};const pump=()=>{intervals.forEach(f=>f());flush()};
 const settle=()=>{for(let i=0;i<3;i++)pump()};const select=name=>{get('panPattern').value=name;get('panPattern').onchange()};const edit=(i,v)=>{get('pan'+i).value=String(v);get('pan'+i).oninput()};const width=v=>{get('width').value=String(v);get('width').oninput()};
 const start=async()=>{await get('start').onclick();flush();settle();assert(run('active'));};
 function render(frames,block=113){const b=Buffer.alloc(frames*4);let pos=0;while(pos<frames){const n=Math.min(block,frames-pos),l=new Float32Array(n),r=new Float32Array(n);assert(proc.process([],[[l,r]]));for(let j=0;j<n;j++){b.writeInt16LE(l[j]*32768,(pos+j)*4);b.writeInt16LE(r[j]*32768,(pos+j)*4+2)}pos+=n;flush()}return b;}
 const pans=applied=>Array.from({length:4},(_,i)=>proc.e.panel_pan(i,applied));return{get,run,flush,pump,settle,select,edit,width,start,render,pans,requests,get closed(){return closed},get disconnected(){return disconnected}};
}

const x=setup();x.select('left');await x.start();assert.deepEqual(x.pans(0),[0,48,96,144]);x.render(256);assert.deepEqual(x.pans(1),x.pans(0));
// A pending atomic width must retire before newer individual edits can be sent.
x.width(256);x.run('spatialPump()');assert(x.run('panFlight!==null'));const sent=x.requests.length;
for(let j=0;j<1000;j++)x.edit(j%4,j%257);x.select('right');x.edit(2,17);
x.run('spatialPump()');assert.equal(x.requests.length,sent);assert.equal(x.run('panWant.length'),4);
x.flush();x.settle();assert.deepEqual(x.pans(0),[112,160,17,256]);assert(x.run('panFlight===null'));
// Reverse the order: a new broadcast must supersede the outstanding individual edit.
x.edit(0,21);x.run('spatialPump()');x.width(137);x.flush();x.settle();assert.deepEqual(x.pans(0),[60,196,94,162]);assert.deepEqual(x.requests.filter(m=>m.args[0]===10).at(-1).args.join(','),'10,-1,137,0,0');
x.edit(1,-2);x.settle();assert.deepEqual(x.pans(0),[60,196,94,162]);
// Exhaustively compare UI signed width rounding to the unchanged engine broadcast.
const reference=new Proc({processorOptions:{wasm}});
for(let w=0;w<=256;w++){x.width(w);x.settle();assert.equal(reference.e.panel_command(10,-1,w,0,0),1);assert.deepEqual(x.pans(0),Array.from({length:4},(_,i)=>reference.e.panel_pan(i,0)));}
x.run('on(0,"test-a");on(4,"test-b");on(7,"test-c");on(11,"test-d")');x.flush();assert.equal(x.run('owners.size'),4);x.select('center');x.get('apply').onclick();x.flush();x.settle();assert.deepEqual(x.pans(0),[128,128,128,128]);assert.equal(x.run('owners.size'),4);x.select('cross');x.get('prepare').onclick();x.flush();x.settle();assert.deepEqual(x.pans(0),[0,256,208,48]);assert.equal(x.run('owners.size'),4);
x.edit(0,23);x.run('spatialPump()');assert(x.run('panFlight!==null'));x.flush();x.get('stop').onclick();assert(x.closed&&x.disconnected&&!x.run('active'));assert.equal(x.run('owners.size'),0);assert(x.run('panFlight===null'));await x.start();assert.deepEqual(x.pans(0),[23,256,208,48]);x.get('stop').onclick();
console.log('PASS spatial UI: staged startup, 1000 rapid edits, one spatial flight, atomic width supersession, all 257 widths exact, invalid pan, preset/prepare retention, four owners, stop/restart');
}
