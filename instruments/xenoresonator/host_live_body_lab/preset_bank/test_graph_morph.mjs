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
 function element(tag='div'){return {tag,style:{},children:[],classList:{remove(){},toggle(){}},append(...x){this.children.push(...x);x.forEach(c=>c.parentElement=this)},setAttribute(){},setPointerCapture(){},focus(){},blur(){}};}
 const document={getElementById(id){if(!elements.has(id)){const e=element();element().append(e);elements.set(id,e);}return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener(){}};
 const sink={port:{postMessage(m){if(m.reset)messages.length=0;else messages.push(...m.events.map(row=>[ms,...row]));p.port.onmessage({data:m});}}};
 const context=vm.createContext({document,window:{addEventListener(){}},atob,Uint8Array,TextEncoder,sink,A,B});
 vm.runInContext(script+'\nnode=sink;$("octave").value=48;applyNetworkPreset(networkBank[1]);',context);
 const run=s=>vm.runInContext(s,context),json=s=>JSON.parse(run('JSON.stringify('+s+')'));
 run('setLinks(A);');let n=messages.length;run('morphControls.children[0].onclick();');assert.equal(messages.length,n);
 run('setLinks(B);');n=messages.length;run('morphControls.children[2].onclick();');assert.equal(messages.length,n);
 run('morphSlider.value=0;morphApply.onclick();');assert.deepEqual(json('links'),A);assert.deepEqual(json('graphMorphEnds'),[A,B]);
 n=messages.length;assert.equal(run('graphMorphAt(-1)||graphMorphAt(128)||graphMorphAt(0.5)||graphMorphAt(NaN)'),false);run('morphSlider.oninput();');assert.equal(messages.length,n);
 const expression=['expression','manual','expression-static'].includes(mode);
 const strength=['strength','strength-manual','strength-static'].includes(mode);
 const damping=['damping','damping-manual','damping-static'].includes(mode);
 if(damping){run('graphAxis.value="damping";graphAxis.onchange();graphField.getBoundingClientRect=()=>({left:0,top:0,width:127,height:127});');const old=json('bodies');n=messages.length;assert.equal(run('graphExpressionAt(0,128,"damping")||graphExpressionAt(0,0,"bad")'),false);assert.equal(messages.length,n);assert.deepEqual(json('bodies'),old);}
 if(expression){
  run('graphField.getBoundingClientRect=()=>({left:0,top:0,width:127,height:127});slot=2;');
  const initial=json('bodies'),before=json('links');n=messages.length;
  assert.equal(run('graphExpressionAt(-1,0)||graphExpressionAt(0,128)||graphExpressionAt(0,NaN)'),false);
  assert.equal(messages.length,n);assert.deepEqual(json('links'),before);assert.deepEqual(json('bodies'),initial);
  run('graphField.onpointerdown({pointerId:1,button:0,clientX:64,clientY:27,preventDefault(){}});');
  assert.deepEqual(json('links'),lerp(64));assert.equal(run('bodies[2].contactA'),100);
  assert.deepEqual(json('bodies').filter((_,i)=>i!==2),initial.filter((_,i)=>i!==2));
  n=messages.length;run('graphField.onpointermove({pointerId:1,clientX:64,clientY:27});graphField.onpointerdown({pointerId:2,button:0,clientX:0,clientY:0,preventDefault(){}});graphField.onpointermove({pointerId:2,clientX:0,clientY:0});graphField.onpointercancel({pointerId:1});graphField.onpointermove({pointerId:1,clientX:127,clientY:0});');assert.equal(messages.length,n);
  run('slot=-1;applyNetworkPreset(networkBank[1]);setLinks(A);morphSlider.value=0;');
 }
 if(strength){
  run('graphAxis.value="strength";graphAxis.onchange();graphField.getBoundingClientRect=()=>({left:0,top:0,width:127,height:127});');
  const before=json('links');n=messages.length;assert.equal(run('graphStrengthAt(-1,0)||graphStrengthAt(0,128)||graphStrengthAt(0,NaN)'),false);assert.equal(messages.length,n);assert.deepEqual(json('links'),before);
  run('graphStrengthAt(0,0)');assert.deepEqual(json('links'),Array(6).fill(0));run('graphStrengthAt(0,127)');assert.deepEqual(json('links'),A);
  n=messages.length;run('graphStrengthAt(0,127)');assert.equal(messages.length,n);
  run('strengthSlider.value=0;strengthSlider.oninput();');assert.deepEqual(json('links'),Array(6).fill(0));run('strengthSlider.value=127;strengthSlider.oninput();');assert.deepEqual(json('links'),A);
  n=messages.length;run('graphAxis.value="contact";graphAxis.onchange();graphAxis.value="strength";graphAxis.onchange();');assert.equal(messages.length,n);
 }
 const body=json('bodies'),velocity=run('velocity'),gain=run('gain');
 run('on("a",0);on("d",4);on("g",7);on("j",11);$("pedal").onclick();');
 const held=json('[...held.values()]');assert.equal(held.length,4);
 const pcm=Buffer.alloc(6300*24*4);let pos=0;
 function renderTo(t){while(pos<t*24){const n=Math.min(t*24-pos,part),out=[new Float32Array(n),new Float32Array(n)];assert(p.process([], [out]));for(let i=0;i<n;i++)for(let c=0;c<2;c++)pcm.writeInt16LE(out[c][i]*32768,(pos+i)*4+c*2);pos+=n;}ms=t;}
 for(let i=0;i<=50;i++){
  renderTo(1000+50*i);const t=i<=25?Math.round(i*127/25):Math.round((50-i)*127/25);context.t=t;context.expected=lerp(t);
  n=messages.length;
  if(strength){context.c=127-t;context.scaled=lerp(t).map(v=>Math.round(v*context.c/127));if(mode==='strength')run('graphField.onpointerdown({pointerId:1,button:0,clientX:t,clientY:127-c,preventDefault(){}});graphField.onpointerup({pointerId:1});');else if(mode==='strength-manual')run('if(scaled.some((x,k)=>x!==links[k]))setLinks(scaled);');if(mode!=='strength-static'){assert.deepEqual(json('links'),context.scaled);assert(messages.slice(n).every(r=>r[1]===12));assert(messages.length-n<=6);} }
  else if(damping){context.c=127-t;context.target=i<26?-1:2;run('slot=target;');if(mode==='damping')run('graphField.onpointerdown({pointerId:1,button:0,clientX:t,clientY:127-c,preventDefault(){}});graphField.onpointerup({pointerId:1});');else if(mode==='damping-manual')run('graphMorphAt(t);change("damping",c);');if(mode!=='damping-static'){assert.deepEqual(json('links'),lerp(t));assert(messages.slice(n).every(r=>r[1]===12||r[1]===7));assert(messages.length-n<=10);assert(json('bodies').every((b,k)=>context.target<0||k===context.target?b.damping===context.c:true));}}
  else if(expression){context.c=20+Math.round(t*80/127);context.target=i<26?-1:2;run('slot=target;');if(mode==='expression')run('graphExpressionAt(t,c);');else if(mode==='manual')run('graphMorphAt(t);change("contactA",c);');if(mode!=='expression-static'){assert.deepEqual(json('links'),lerp(t));assert(messages.slice(n).every(r=>r[1]===12||r[1]===6));assert(messages.length-n<=10);assert(json('bodies').every((b,k)=>context.target<0||k===context.target?b.contactA===context.c:true));}}
  else if(mode==='morph')run('morphSlider.value=t;morphSlider.oninput();');else if(mode==='explicit')run('if(expected.some((x,k)=>x!==links[k]))setLinks(expected);');
  if(!expression&&!strength&&!damping&&mode!=='static'){assert.deepEqual(json('links'),lerp(t));assert(messages.slice(n).every(r=>r[1]===12));assert(messages.length-n<=6);}
  if(expression){const withoutContact=a=>a.map(({contactA,...rest})=>rest);assert.deepEqual(withoutContact(json('bodies')),withoutContact(body));}else if(damping){const withoutDamping=a=>a.map(({damping,...rest})=>rest);assert.deepEqual(withoutDamping(json('bodies')),withoutDamping(body));}else assert.deepEqual(json('bodies'),body);assert.equal(run('velocity'),velocity);assert.equal(run('gain'),gain);assert.deepEqual(json('[...held.values()]'),held);assert.equal(run('pedal'),true);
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

const gesture=trial('expression',113),manual=trial('manual',37),staticGesture=trial('expression-static',128);
assert(gesture.pcm.equals(manual.pcm));assert(!gesture.pcm.equals(staticGesture.pcm));assert(gesture.pcm.subarray(0,1000*24*4).equals(staticGesture.pcm.subarray(0,1000*24*4)));
for(const [name,result] of [['expression',gesture],['expression-static',staticGesture]]){
 fs.writeFileSync(outDir+'/'+name+'.pcm',result.pcm);
 fs.writeFileSync(outDir+'/'+name+'.txt','12345 0 6000 4\n'+result.messages.filter(r=>r[0]<6000).map(r=>r.join(' ')).join('\n')+'\n');
}
console.log('PASS: graph/contact XY selected/all scope, pointer cancellation and competing pointer rejection, no-op and invalid input, four held owners, exact manual PCM, pedal release and panic');

const strengthGesture=trial('strength',113),strengthManual=trial('strength-manual',37),strengthFixed=trial('strength-static',128);
assert(strengthGesture.pcm.equals(strengthManual.pcm));assert.deepEqual(strengthGesture.messages,strengthManual.messages);assert(!strengthGesture.pcm.equals(strengthFixed.pcm));
for(const [name,result] of [['network-strength',strengthGesture],['network-strength-fixed',strengthFixed]]){
 fs.writeFileSync(outDir+'/'+name+'.pcm',result.pcm);
 fs.writeFileSync(outDir+'/'+name+'.txt','12345 0 6000 4\n'+result.messages.filter(r=>r[0]<6000).map(r=>r.join(' ')).join('\n')+'\n');
}
console.log('PASS: network strength pointer gestures, zero/full restoration, invalid/no-op, untouched preparations and held/pedal state, explicit-command PCM parity and panic silence');

const dampGesture=trial('damping',113),dampManual=trial('damping-manual',37),dampFixed=trial('damping-static',128);
assert(dampGesture.pcm.equals(dampManual.pcm));assert(!dampGesture.pcm.equals(dampFixed.pcm));
for(const [name,result] of [['graph-damping',dampGesture],['graph-damping-fixed',dampFixed]]){
 fs.writeFileSync(outDir+'/'+name+'.pcm',result.pcm);
 fs.writeFileSync(outDir+'/'+name+'.txt','12345 0 6000 4\n'+result.messages.filter(r=>r[0]<6000).map(r=>r.join(' ')).join('\n')+'\n');
}
console.log('PASS: damping axis selected/all, exact explicit-command PCM, held/pedal continuity and panic silence');
