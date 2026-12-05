// Actual Body Lab handlers and WASM worklet, mocked DOM only.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
const script=fs.readFileSync(process.argv[2],'utf8').match(/<script>([\s\S]*?)<\/script>/)[1];
const wasm=Uint8Array.from(Buffer.from(script.match(/atob\('([^']+)'\)/)[1],'base64'));
const worklet=Buffer.from(script.match(/const worklet64='([^']+)'/)[1],'base64').toString();
let ctor;vm.runInNewContext(worklet,{sampleRate:24000,WebAssembly,Int16Array,AudioWorkletProcessor:class{constructor(){this.port={postMessage(){}};}},registerProcessor:(n,c)=>ctor=c});
function trial(mode,part){
 const p=new ctor({processorOptions:{wasm}}),messages=[],elements=new Map();let ms=0;
 function element(tag='div'){return {tag,style:{},children:[],classList:{remove(){},toggle(){}},append(...x){this.children.push(...x);x.forEach(c=>c.parentElement=this)},setAttribute(){},setPointerCapture(){},focus(){},blur(){}};}
 const document={getElementById(id){if(!elements.has(id)){const e=element();element().append(e);elements.set(id,e);}return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener(){}};
 const sink={port:{postMessage(m){if(m.reset)messages.length=0;else messages.push(...m.events.map(row=>[ms,...row]));p.port.onmessage({data:m});}}};
 const listeners={};
 const context=vm.createContext({document,window:{addEventListener(name,fn){(listeners[name]??=[]).push(fn);}},atob,Uint8Array,TextEncoder,sink});
 vm.runInContext(script+'\nnode=sink;$("octave").value=48;applyNetworkPreset(networkBank[1]);',context);
 const run=s=>vm.runInContext(s,context),json=s=>JSON.parse(run('JSON.stringify('+s+')'));
 // Every root/inversion/octave voicing stays in the admitted MIDI range.
 for(const shape of json('chordShapes').map(x=>x[1]))for(const o of [36,48,60,72])for(let root=0;root<12;root++)for(let inv=0;inv<4;inv++){
  Object.assign(context,{shape,o,root,inv});const notes=json('chordOffsets(shape,root,inv,o)').map(x=>x+o);
  assert(notes.every(x=>x>=36&&x<=84));assert.equal(new Set(notes).size,shape.length);
 }
 const press=(i,id)=>{context.i=i;context.ev={pointerId:id,preventDefault(){}};run('chordButtons[i].onpointerdown(ev)');};
 const release=(i,id,handler)=>{context.i=i;context.ev={pointerId:id};context.handler=handler;run('chordButtons[i][handler](ev)');};
 run('chordRoot.value=0;chordInversion.value=0;');
 // Sharing note C with a normal key must not release that key when the pad ends.
 run('on("normal",0)');press(0,1);assert.equal(run('held.size'),5);release(0,1,'onpointercancel');assert.deepEqual(json('[...held.values()]'),[48]);assert.equal(messages.filter(r=>r[1]===1&&r[3]===48).length,0);run('off("normal");panic();reset();');
 // Independent activation keys must retain shared notes until the final release.
 for(const [first,second] of [['Enter','Space'],['Space','Enter']]){
  const key=(code,handler,repeat=false)=>{context.key={code,repeat,preventDefault(){},stopPropagation(){}};run('chordButtons[0].'+handler+'(key)');};
  run('panic();reset();');
  key(first,'onkeydown');key(second,'onkeydown');key(second,'onkeydown',true);
  assert.equal(run('held.size'),8);assert.equal(messages.filter(r=>r[1]===0).length,4);
  key(first,'onkeyup');assert.equal(run('held.size'),4);assert.equal(messages.filter(r=>r[1]===1).length,0);
  for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),3);
  key(second,'onkeyup');assert.equal(run('held.size'),0);assert.equal(messages.filter(r=>r[1]===1).length,4);
  for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),1);
  run('panic();reset();');key(first,'onkeydown');key(second,'onkeydown');run('chordButtons[0].onblur()');
  assert.equal(run('held.size'),0);assert.equal(messages.filter(r=>r[1]===1).length,4);
  key(first,'onkeyup');key(second,'onkeyup');assert.equal(messages.filter(r=>r[1]===1).length,4);
 }
 run('panic();reset();');
 // A Space pedal gesture originating elsewhere must reach the original window keyup.
 context.key={code:'Space',repeat:false,preventDefault(){},stopPropagation(){throw Error('captured existing pedal release');}};
 run('spaceOwned=true;updatePedal();chordButtons[0].onkeyup(key);spaceOwned=false;updatePedal();');assert.equal(run('pedal'),false);
 run('reset();');
 const shortcut=(type,code,extra={})=>{const ev={code,target:{matches:()=>false},preventDefault(){this.defaultPrevented=true;},...extra};for(const fn of listeners[type])fn(ev);return ev;};
 // Ordinary note and pedal acquisition must not hijack editor/OS shortcuts.
 for(const extra of [{ctrlKey:true},{altKey:true},{metaKey:true},{shiftKey:true},{isComposing:true},{repeat:true},{target:{matches:()=>true}},{target:{matches:()=>false,isContentEditable:true}},{defaultPrevented:true}]){
  const before=messages.length;
  for(const code of ['KeyA','Space']){shortcut('keydown',code,extra);assert.equal(run('held.size'),0,`unexpected note acquisition: ${JSON.stringify(extra)}`);assert.equal(run('pedal'),false);}
  assert.equal(messages.length,before);
 }
 assert(shortcut('keydown','KeyA').defaultPrevented);assert.deepEqual(json('[...held.values()]'),[48]);
 assert.equal(p.e.live_state(0),3);
 shortcut('keydown','KeyA',{repeat:true});assert.equal(messages.filter(r=>r[1]===0).length,1);
 shortcut('keydown','Space');shortcut('keyup','KeyA',{ctrlKey:true,target:{matches:()=>true}});assert.equal(run('held.size'),0);assert.equal(p.e.live_state(0),2);
 shortcut('keyup','Space',{isComposing:true,target:{matches:()=>true}});assert.equal(run('pedal'),false);assert.equal(p.e.live_state(0),1);
 run('panic();reset();');
 // Actual number-key handlers: ignored input, modifiers and repeat; shared ownership and focus-independent release.
 for(const extra of [{ctrlKey:true},{altKey:true},{metaKey:true},{shiftKey:true},{isComposing:true},{repeat:true},{target:{matches:()=>true}},{target:{matches:()=>false,isContentEditable:true}},{defaultPrevented:true}]){
  shortcut('keydown','Digit1',extra);assert.equal(run('held.size'),0);
 }
 assert(shortcut('keydown','Digit1').defaultPrevented);assert.equal(run('held.size'),4);
 shortcut('keydown','Digit1',{repeat:true});assert.equal(run('held.size'),4);assert.equal(messages.filter(r=>r[1]===0).length,4);
 press(0,99);assert.equal(run('held.size'),8);shortcut('keyup','Digit1',{target:{matches:()=>true}});assert.equal(run('held.size'),4);assert.equal(messages.filter(r=>r[1]===1).length,0);
 release(0,99,'onpointerup');assert.equal(run('held.size'),0);assert.equal(messages.filter(r=>r[1]===1).length,4);
 run('reset();');shortcut('keydown','Digit5');assert.equal(run('held.size'),3);run('$("octave").value=72;chordRoot.value=7;chordInversion.value=2;');shortcut('keyup','Digit5');assert.equal(run('held.size'),0);assert.equal(messages.filter(r=>r[1]===1).length,3);
 run('$("octave").value=48;chordRoot.value=0;chordInversion.value=0;reset();');
 for(let i=0;i<5;i++){
  const code='Digit'+(i+1);shortcut('keydown',code);assert.deepEqual(json('[...held.values()]'),json(`chordShapes[${i}][1]`).map(n=>n+48));shortcut('keyup',code);assert.equal(run('held.size'),0);
 }
 run('reset();');shortcut('keydown','Digit1');for(const fn of listeners.blur)fn();assert.equal(run('held.size'),0);shortcut('keydown','Digit1',{repeat:true});assert.equal(run('held.size'),0);shortcut('keyup','Digit1');run('reset();');
 const pcm=Buffer.alloc(6300*24*4);let pos=0;
 function renderTo(t){while(pos<t*24){const n=Math.min(t*24-pos,part),out=[new Float32Array(n),new Float32Array(n)];assert(p.process([], [out]));for(let i=0;i<n;i++)for(let c=0;c<2;c++)pcm.writeInt16LE(out[c][i]*32768,(pos+i)*4+c*2);pos+=n;}ms=t;}
 // Same events as ordinary keyboard note ownership; preserve graph and material state.
 const body=json('bodies');
 if(mode==='shortcuts')shortcut('keydown','Digit1');else if(mode==='pads')press(0,2);else run('[0,4,7,11].forEach((v,i)=>on("reference:"+i,v))');
 assert.deepEqual(json('[...held.values()]'),[48,52,55,59]);
 renderTo(800);run('$("pedal").onclick();');if(mode==='shortcuts')shortcut('keyup','Digit1');else if(mode==='pads')release(0,2,'onlostpointercapture');else run('[0,1,2,3].forEach(i=>off("reference:"+i))');assert.equal(run('held.size'),0);for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),2);
 renderTo(1400);run('$("pedal").onclick();');for(let s=0;s<4;s++)assert.equal(p.e.live_state(s),1);
 renderTo(1800);run('chordRoot.value=7;chordInversion.value=1;');if(mode==='shortcuts')shortcut('keydown','Digit2');else if(mode==='pads')press(1,3);else run('chordOffsets(chordShapes[1][1],7,1,48).forEach((v,i)=>on("reference:"+i,v))');
 renderTo(2400);run('graphMorphAt(127);');renderTo(3000);if(mode==='shortcuts')shortcut('keyup','Digit2');else if(mode==='pads')release(1,3,'onpointerup');else run('[0,1,2,3].forEach(i=>off("reference:"+i))');
 renderTo(4000);run('chordRoot.value=2;chordInversion.value=0;');if(mode==='shortcuts')shortcut('keydown','Digit4');else if(mode==='pads'){context.key={code:'Space',repeat:false,preventDefault(){},stopPropagation(){}};run('chordButtons[3].onkeydown(key)');}else run('chordOffsets(chordShapes[3][1],2,0,48).forEach((v,i)=>on("reference:"+i,v))');
 renderTo(4700);if(mode==='shortcuts')shortcut('keyup','Digit4');else if(mode==='pads')run('chordButtons[3].onblur()');else run('[0,1,2,3].forEach(i=>off("reference:"+i))');assert.equal(run('held.size'),0);
 renderTo(6000);run('panic();');renderTo(6300);assert(pcm.subarray(6000*24*4).every(x=>x===0));assert.equal(p.bad,0);assert.deepEqual(json('bodies'),body);
 return pcm;
}
const pads=trial('pads',113),explicit=trial('explicit',37);assert(pads.equals(explicit));assert(pads.equals(trial('shortcuts',79)));assert(pads.some(x=>x!==0));fs.writeFileSync(process.argv[3],pads);console.log('PASS: 960 bounded distinct voicings, shared-note ownership, mixed-key release in both orders, pedal, pointer loss/cancel, keyboard blur, graph morph, exact ordinary-key PCM and panic silence');
