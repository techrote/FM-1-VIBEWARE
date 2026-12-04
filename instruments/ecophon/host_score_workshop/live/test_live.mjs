import assert from 'node:assert/strict';import fs from 'node:fs';import vm from 'node:vm';
const [wasmPath,scorePath,outPath]=process.argv.slice(2),wasm=fs.readFileSync(wasmPath),score=fs.readFileSync(scorePath,'utf8').trim().split('\n').map(s=>s.trim().split(/\s+/).map(Number));
const [seed,preset,blocks]=score.shift();let Processor;const messages=[];
class MockProcessor {constructor(){this.port={postMessage:m=>messages.push(m)}}}
vm.runInNewContext(fs.readFileSync(new URL('./eco_live_worklet.js',import.meta.url),'utf8'),{AudioWorkletProcessor:MockProcessor,registerProcessor:(name,c)=>{assert.equal(name,'eco-live');Processor=c},sampleRate:24000,WebAssembly,Int16Array,Number,Array,Math,Error});
const first=score[0].slice(1),options={processorOptions:{wasm,seed,preset,controls:[...first,0]}};
assert.throws(()=>new Processor({processorOptions:{wasm,seed,preset,controls:[256,...first.slice(1),0]}}));
const p=new Processor(options);let seq=0,idx=0,pos=44,metricAck=0;const frames=(blocks+1)*2400,wav=Buffer.alloc(44+frames*4);wav.write('RIFF');wav.writeUInt32LE(wav.length-8,4);wav.write('WAVEfmt ',8);wav.writeUInt32LE(16,16);wav.writeUInt16LE(1,20);wav.writeUInt16LE(2,22);wav.writeUInt32LE(24000,24);wav.writeUInt32LE(96000,28);wav.writeUInt16LE(4,32);wav.writeUInt16LE(16,34);wav.write('data',36);wav.writeUInt32LE(frames*4,40);
const send=(values,s=++seq)=>p.port.onmessage({data:{kind:'controls',seq:s,values}});
for(let b=0;b<=blocks;b++){
 if(b===blocks)send([...score.at(-1).slice(1),1]);else if(idx<score.length&&score[idx][0]===b){const v=score[idx++].slice(1);send([...v,0]);const count=messages.length;send([256,...v.slice(1),0],seq+1);send([...v,1],seq);assert.equal(messages.length,count,'invalid/stale commands cannot ack');}
 for(let off=0;off<2400;){const n=Math.min(128,2400-off),out=[new Float32Array(n),new Float32Array(n)];assert.equal(p.process([], [out]),true);for(let i=0;i<n;i++)for(let c=0;c<2;c++){const v=out[c][i]*32768;assert(Number.isInteger(v));if(b===blocks)assert.equal(v,0);wav.writeInt16LE(v,pos);pos+=2;}off+=n;
  const metric=messages.at(-1);if(metric?.kind==='metrics'&&metric.frames!==metricAck&&b>=10){p.port.onmessage({data:{kind:'metrics-ack',frames:metric.frames}});metricAck=metric.frames;}
 }
 if(b===9)assert.equal(messages.filter(m=>m.kind==='metrics').length,1,'unacknowledged metrics must not accumulate');
}
assert.equal(pos,wav.length);assert.equal(idx,score.length);assert.equal(messages.filter(m=>m.kind==='ack').length,score.length+1);const metrics=messages.filter(m=>m.kind==='metrics');assert(metrics.length>1);assert(metrics.every(m=>m.metrics[0]<=8&&m.metrics[1]<=16384));assert(metrics.some(m=>m.metrics[9]>0));assert(metrics.every((m,i)=>!i||m.frames>metrics[i-1].frames));fs.writeFileSync(outPath,wav,{flag:'wx'});fs.writeFileSync(outPath+'.metrics.json',JSON.stringify(metrics,null,2),{flag:'wx'});console.log('PASS actual WASM worklet',frames,'frames;',metrics.length,'metric snapshots');
