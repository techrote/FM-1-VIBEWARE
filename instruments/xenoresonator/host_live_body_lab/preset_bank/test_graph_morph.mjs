// Actual Body Lab handlers and WASM worklet, mocked DOM only.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
const script=fs.readFileSync(process.argv[2],'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
const wasm=Uint8Array.from(Buffer.from(script.match(/atob\('([^']+)'\)/)[1],'base64'));
const worklet=Buffer.from(script.match(/const worklet64='([^']+)'/)[1],'base64').toString();
let ctor;vm.runInNewContext(worklet,{sampleRate:24000,WebAssembly,Int16Array,AudioWorkletProcessor:class{constructor(){this.port={postMessage(){}};}},registerProcessor:(n,c)=>ctor=c});
const outDir=process.argv[3];
const A=[110,0,0,0,0,110],B=[115,85,65,0,0,0];
const lerp=t=>A.map((a,k)=>Math.round((a*(127-t)+B[k]*t)/127));
function trial(mode,part){
 const p=new ctor({processorOptions:{wasm}}),messages=[],elements=new Map();let ms=0;
 function element(tag='div'){return {tag,style:{},children:[],classList:{remove(){},toggle(){}},append(...x){this.children.push(...x);x.forEach(c=>c.parentElement=this)},setAttribute(){},focus(){},blur(){}};}
 const document={getElementById(id){if(!elements.has(id)){const e=element();element().append(e);elements.set(id,e);}return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener(){}};
 const sink={port:{postMessage(m){if(m.reset)messages.length=0;else messages.push(...m.events.map(row=>[ms,...row]));p.port.onmessage({data:m});}}};
 const context=vm.createContext({document,window:{addEventListener(){}},atob,Uint8Array,TextEncoder,sink,A,B});
 vm.runInContext(script+'\nnode=sink;$("octave").value=48;applyNetworkPreset(networkBank[1]);',context);
 const run=s=>vm.runInContext(s,context),json=s=>JSON.parse(run('JSON.stringify('+s+')'));
 run('setLinks(A);');let n=messages.length;run('morphControls.children[0].onclick();');assert.equal(messages.length,n);
 run('setLinks(B);');n=messages.length;run('morphControls.children[2].onclick();');assert.equal(messages.length,n);
 run('morphSlider.value=0;morphApply.onclick();');assert.deepEqual(json('links'),A);assert.deepEqual(json('graphMorphEnds'),[A,B]);
 n=messages.length;assert.equal(run('graphMorphAt(-1)||graphMorphAt(128)||graphMorphAt(0.5)||graphMorphAt(NaN)'),false);run('morphSlider.oninput();');assert.equal(messages.length,n);
 const body=json('bodies'),velocity=run('velocity'),gain=run('gain');
 run('on("a",0);on("d",4);on("g",7);on("j",11);$("pedal").onclick();');
 const held=json('[...held.values()]');assert.equal(held.length,4);
 const pcm=Buffer.alloc(6300*24*4);let pos=0;
 function renderTo(t){while(pos<t*24){const n=Math.min(t*24-pos,part),out=[new Float32Array(n),new Float32Array(n)];assert(p.process([], [out]));for(let i=0;i<n;i++)for(let c=0;c<2;c++)pcm.writeInt16LE(out[c][i]*32768,(pos+i)*4+c*2);pos+=n;}ms=t;}
 for(let i=0;i<=50;i++){
  renderTo(1000+50*i);const t=i<=25?Math.round(i*127/25):Math.round((50-i)*127/25);context.t=t;context.expected=lerp(t);
  n=messages.length;
  if(mode==='morph')run('morphSlider.value=t;morphSlider.oninput();');else if(mode==='explicit')run('if(expected.some((x,k)=>x!==links[k]))setLinks(expected);');
  if(mode!=='static'){assert.deepEqual(json('links'),lerp(t));assert(messages.slice(n).every(r=>r[1]===12));assert(messages.length-n<=6);}
  assert.deepEqual(json('bodies'),body);assert.equal(run('velocity'),velocity);assert.equal(run('gain'),gain);assert.deepEqual(json('[...held.values()]'),held);assert.equal(run('pedal'),true);
  for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),3);
 }
 renderTo(4000);run('off("a");off("d");off("g");off("j");');for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),2);
 renderTo(4500);run('$("pedal").onclick();');for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),1);
 renderTo(6000);run('panic();');renderTo(6300);assert(pcm.subarray(6000*24*4).every(x=>x===0));assert.equal(p.bad,0);
 return {pcm,messages};
}
const morph=trial('morph',113),explicit=trial('explicit',37),fixed=trial('static',128);
assert(morph.pcm.equals(explicit.pcm));assert.deepEqual(morph.messages,explicit.messages);
assert(morph.pcm.subarray(0,1050*24*4).equals(fixed.pcm.subarray(0,1050*24*4)));
assert(!morph.pcm.equals(fixed.pcm));
for(const [name,result] of [['morph',morph],['fixed',fixed]]){
 fs.writeFileSync(outDir+'/'+name+'.pcm',result.pcm);
 // Native verifier appends its own terminal panic at 6000ms.
 fs.writeFileSync(outDir+'/'+name+'.txt','12345 0 6000 4\n'+result.messages.filter(r=>r[0]<6000).map(r=>r.join(' ')).join('\n')+'\n');
}
console.log('PASS: endpoint capture, integer morph, no-op dedup, held/pedal continuity, release/panic, explicit command and partition PCM identity');
