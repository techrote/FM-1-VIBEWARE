import assert from 'node:assert/strict';import fs from 'node:fs';import vm from 'node:vm';
const [wasmPath,scorePath,referencePath]=process.argv.slice(2),wasm=fs.readFileSync(wasmPath),text=fs.readFileSync(scorePath,'utf8');
const env=vm.createContext({WebAssembly,ArrayBuffer,DataView,Int16Array});vm.runInContext(fs.readFileSync(new URL('../choir_score_worker.js',import.meta.url),'utf8'),env);const score=env.parseScore(text),first=score.events[0].slice(1);let P;
class Base{constructor(){this.messages=[];this.port={postMessage:m=>this.messages.push(m)}}}
vm.runInNewContext(fs.readFileSync(new URL('./eco_live_worklet.js',import.meta.url),'utf8'),{AudioWorkletProcessor:Base,registerProcessor:(_,c)=>P=c,sampleRate:24000,WebAssembly,Int16Array,Number,Array,Math,Error});
const options={processorOptions:{wasm,seed:score.seed,preset:score.preset,controls:[...first,0],score}};
const total=(score.blocks+1)*2400,reference=fs.readFileSync(referencePath).subarray(44);
assert.throws(()=>new P({processorOptions:{...options.processorOptions,score:{...score,events:[[1,...first]]}}}));
function run(sizes,changes=[]){const p=new P(options),pcm=Buffer.alloc(total*4);let pos=0,i=0,j=0,alive=true;while(alive){if(changes[j]?.[0]===pos){const [,trim,mute]=changes[j++];p.port.onmessage({data:{kind:'score-expression',seq:j,values:[trim,mute]}});p.port.onmessage({data:{kind:'score-expression',seq:j,values:[0,1]}});p.port.onmessage({data:{kind:'controls',seq:j+1,values:[...first,1]}});}
let n=sizes[i++%sizes.length];if(changes[j])n=Math.min(n,changes[j][0]-pos);const out=[new Float32Array(n),new Float32Array(n)];alive=p.process([],[out]);for(let k=0;k<n;k++)for(let c=0;c<2;c++){const v=out[c][k]*32768;assert(Number.isInteger(v));if(pos+k<total)pcm.writeInt16LE(v,4*(pos+k)+2*c);else assert.equal(v,0);}pos+=n;assert(pos<=total+Math.max(...sizes));}
assert.equal(p.messages.filter(m=>m.kind==='score-done').length,1);assert.equal(p.messages.filter(m=>m.kind==='ack').length,changes.length);assert(pcm.subarray(pcm.length-9600).every(x=>x===0));return pcm;}
for(const sizes of [[128],[1,17,127,239,512],[4096]])assert.deepEqual(run(sizes),reference);
const changes=[[131,40,0],[2400*8+19,100,0],[2400*120+77,30,1],[2400*121+17,80,0],[2400*359+1,100,0]];
// Independent direct core reference with the same exact sample boundaries and expression events.
const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;assert(e.width(first[6]));assert(e.reset(score.seed,score.preset,...first.slice(0,6)));let scene=first,j=0,k=0,trim=100,mute=0,pos=0;const expected=Buffer.alloc(total*4),end=score.blocks*2400;
function apply(){e.mute(mute);assert(e.offer(...scene.slice(0,4),Math.round(scene[4]*trim/100),scene[5]));assert(e.width(scene[6]));}
while(pos<total){if(pos===end)e.mute(1);if(changes[j]?.[0]===pos){[,trim,mute]=changes[j++];if(pos<end)apply();}if(score.events[k]?.[0]*2400===pos){scene=score.events[k++].slice(1);apply();}const n=Math.min(128,total-pos,pos<end?end-pos:total-pos,changes[j]?changes[j][0]-pos:total-pos,score.events[k]?score.events[k][0]*2400-pos:total-pos);assert(n>0);const ptr=e.render(n);assert(ptr);const v=new Int16Array(e.memory.buffer,ptr,n*2);for(let z=0;z<n*2;z++)expected.writeInt16LE(v[z],pos*4+z*2);pos+=n;}
const actual=run([128,37,511],changes);assert.deepEqual(actual,expected);assert.notDeepEqual(actual,reference);assert.deepEqual(run([128,37,511],changes),actual);console.log('PASS',total,'frames; 3 callback partitions exact; five live interventions exact direct core; stale/invalid command refusal, terminal silence, deterministic restart');
