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
 const context=vm.createContext({document,window:{addEventListener(){}},atob,Uint8Array,TextEncoder,sink});
 vm.runInContext(script+'\nnode=sink;$("octave").value=48;applyNetworkPreset(networkBank[1]);',context);
 const run=s=>vm.runInContext(s,context),json=s=>JSON.parse(run('JSON.stringify('+s+')'));

 run('applyNetworkPreset(networkBank[1]);graphMorphEnds[0]=[0,10,20,30,40,50];graphMorphEnds[1]=[127,117,107,97,87,77];graphMorphAt(46);morphSlider.value=\'46\';chordRoot.value=\'7\';chordInversion.value=\'2\';$("octave").value=\'48\';');
 // Manual graph edit can differ from the staged slider; preserve both.
 run('setLinks([12,23,34,45,56,67]);setupCapture.onclick();');
 const saved=run('userText.value'), expected=json('capturePerformanceSetup()');
 assert.deepEqual(expected.preparation.links,[12,23,34,45,56,67]);
 if(mode==='restore'){
  run('applyNetworkPreset(networkBank[0]);graphMorphEnds[0]=[1,1,1,1,1,1];graphMorphEnds[1]=[2,2,2,2,2,2];morphSlider.value=0;chordRoot.value=0;chordInversion.value=0;$("octave").value=60;on("other",0);');
  context.saved=saved;run('userText.value=saved;setupRestore.onclick();');
  assert.equal(run('held.size'),0);assert.deepEqual(json('capturePerformanceSetup()'),expected);
  assert.equal(run('morphReadout.textContent'),'Staged: 46/127 (apply to morph)');
 }
 // Invalid data must leave current state and queued commands unchanged, even with held notes.
 run('on("guard",0);');const before=json('capturePerformanceSetup()'),count=messages.length;
 const invalid=[null,{}, {...expected,version:2},{...expected,ends:[[1,2],[3,4]]},{...expected,ends:[[0,0,0,0,0,128],expected.ends[1]]},{...expected,morph:-1},{...expected,root:12},{...expected,inversion:4},{...expected,octave:49},{...expected,preparation:{...expected.preparation,gain:2049}}];
 for(const v of invalid){context.raw=JSON.stringify(v);assert.equal(run('restorePerformanceSetup(raw)'),false);assert.deepEqual(json('capturePerformanceSetup()'),before);assert.equal(run('held.size'),1);assert.equal(messages.length,count);}
 context.raw=' '.repeat(4097);assert.equal(run('restorePerformanceSetup(raw)'),false);run('off("guard");reset();');
 const pcm=Buffer.alloc(48000*4);let pos=0;function renderTo(t){while(pos<t){const n=Math.min(t-pos,part),out=[new Float32Array(n),new Float32Array(n)];assert(p.process([], [out]));for(let i=0;i<n;i++)for(let c=0;c<2;c++)pcm.writeInt16LE(out[c][i]*32768,(pos+i)*4+c*2);pos+=n;}}
 run('chordPress("test",chordShapes[1][1]);');renderTo(12000);run('applyGraphMorph();');renderTo(24000);run('chordRelease("test");');renderTo(40800);run('panic();');renderTo(48000);assert(pcm.subarray(40800*4).every(x=>x===0));assert(pcm.some(x=>x!==0));return pcm;
}
assert(trial('direct',113).equals(trial('restore',37)));console.log('PASS: full setup round trip, invalid import nonmutation, staged/current graph independence, active-note retirement, exact restored chord+morph PCM, panic silence');

// Factory buttons must use exactly the existing validated full-setup contract.
{
 const elements=new Map(), messages=[];
 function element(){return {style:{},children:[],classList:{remove(){},toggle(){}},append(...x){this.children.push(...x);x.forEach(c=>c.parentElement=this)},setAttribute(){},focus(){},blur(){}};}
 const document={getElementById(id){if(!elements.has(id)){const e=element();element().append(e);elements.set(id,e);}return elements.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener(){}};
 const p=new ctor({processorOptions:{wasm}}),sink={port:{postMessage(m){messages.push(m);p.port.onmessage({data:m});}}};
 const context=vm.createContext({document,window:{addEventListener(){}},atob,Uint8Array,TextEncoder,sink});
 vm.runInContext(script+'\nnode=sink;$("octave").value=48;',context);
 const run=s=>vm.runInContext(s,context),json=s=>JSON.parse(run('JSON.stringify('+s+')'));
 assert.deepEqual(json('factoryButtons.map(b=>b.textContent)'),['Amber Estuary','Obsidian Bell Arcade','Silver Tidal Loom','Basalt Nocturne','Porcelain Current']);
 for(let i=0;i<5;i++){
  run('chordPress("factory-guard",chordShapes[0][1]);$("pedal").onclick();');
  assert.equal(run('held.size'),4);assert.equal(run('pedal'),true);
  run(`factoryButtons[${i}].onclick();`);
  const expected=json(`factoryPerformanceSetups[${i}]`), actual=json('capturePerformanceSetup()');
  assert.deepEqual({...actual,preparation:{...actual.preparation,name:expected.preparation.name}},expected);
  assert.deepEqual(JSON.parse(run('userText.value')),expected);assert.equal(run('held.size'),0);assert.equal(run('pedal'),false);
  run('chordPress("factory-audition",chordShapes[1][1]);slot=-1;graphExpressionAt(127,90);');
  const pcm=[];for(let n=0;n<20;n++){const out=[new Float32Array(128),new Float32Array(128)];assert(p.process([], [out]));pcm.push(...out[0],...out[1]);}
  assert(pcm.some(v=>v!==0));assert.equal(p.bad,0);run('panic();');
  const out=[new Float32Array(128),new Float32Array(128)];assert(p.process([], [out]));assert(out.every(a=>a.every(v=>v===0)));
 }
 console.log('PASS: five factory recall buttons, full setup parity, held/pedal retirement, graph expression audio, panic silence');
}
