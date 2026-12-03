/* Host-only score overlay for frozen Habitat Takes. No new core or wire ABI. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const integer=(v,lo,hi)=>Number.isInteger(v)&&v>=lo&&v<=hi;
const scalar=new Map([[4,127],[5,1],[6,128],[11,256],[12,256],[13,768]]);
function compose(base,score){
 if(!base||base.schema!==1||base.engine!==TAKE_ENGINE||base.sampleRate!==24000||!integer(base.frames,1,2880000)||!Array.isArray(base.events)||!integer(base.events.length,1,4096))throw Error('Invalid base take');
 let previous=0;for(let i=0;i<base.events.length;i++){
  const e=base.events[i],last=i===base.events.length-1;
  if(!Array.isArray(e)||e.length!==5||!integer(e[0],previous,base.frames)||!integer(e[1],0,13)||!e.slice(2).every(x=>integer(x,0,4096))||(e[1]===3)!==last||(last&&(e[0]!==base.frames||e.slice(2).some(Boolean))))throw Error('Invalid base event');previous=e[0];
 }
 if(!score||score.schema!==1||Object.keys(score).some(k=>!['schema','replace','cues','ramps'].includes(k))||!Array.isArray(score.replace)||!Array.isArray(score.cues)||!Array.isArray(score.ramps)||score.cues.length>4095||score.ramps.length>64)throw Error('Invalid choreography schema');
 const replace=new Set(score.replace);if(replace.size!==score.replace.length||[...replace].some(op=>!scalar.has(op)))throw Error('Only scalar lanes can be replaced');
 const events=base.events.slice(0,-1).filter(e=>!replace.has(e[1])).map(e=>e.slice());
 const cues=[];
 function add(e){
  if(!Array.isArray(e)||e.length!==5)throw Error('Invalid cue');const [at,op,a,b,c]=e;
  if(!integer(at,0,base.frames-1)||!integer(op,4,13))throw Error('Invalid cue time or operation');
  if(op!==13&&at%2400)throw Error('Ecological/resonance cues must align to 100 ms');
  let valid=scalar.has(op)?integer(a,0,scalar.get(op))&&b===0&&c===0:
    op===7?[a,b,c].every(v=>integer(v,0,255)):
    op===8||op===9?integer(a,0,1)&&b===0&&c===0:
    op===10?integer(a,0,3)&&integer(b,0,4096)&&c===0:false;
  if(!valid)throw Error('Invalid cue operands');if(events.length+cues.length>=4095)throw Error('Take event limit');cues.push(e.slice());
 }
 for(const cue of score.cues)add(cue);
 for(const ramp of score.ramps){
  if(!Array.isArray(ramp)||ramp.length!==6)throw Error('Invalid ramp');const [op,start,end,from,to,step]=ramp;
  if(!scalar.has(op)||op===5||op===6||!integer(start,0,base.frames-1)||!integer(end,start+1,base.frames-1)||!integer(step,1,end-start)||!integer(from,0,scalar.get(op))||!integer(to,0,scalar.get(op))||(op!==13&&(start%2400||end%2400||step%2400)))throw Error('Invalid scalar ramp');
  for(let t=start;t<end;t+=step)add([t,op,Math.round(from+(to-from)*(t-start)/(end-start)),0,0]);add([end,op,to,0,0]);
 }
 const seen=new Set();for(const [at,op] of cues){const key=at+':'+op;if(seen.has(key))throw Error('Duplicate cue/ramp at same frame and lane');seen.add(key);}
 for(const op of replace)if(!seen.has('0:'+op))throw Error('Replaced lane requires a frame-zero value');
 // At equal timestamps original events execute first; overlay order is authored.
 events.push(...cues);events.sort((a,b)=>a[0]-b[0]);events.push(base.events.at(-1).slice());
 return {...base,events};
}
function read(p,max){const s=fs.statSync(p);if(!s.isFile()||s.size>max)throw Error('File too large or not regular');const b=fs.readFileSync(p);if(b.length>max)throw Error('File too large');return b;}
function run(input,scorePath,output){
 const ib=read(input,262144),sb=read(scorePath,262144),wasm=read(path.join(__dirname,'habitat_takes.wasm'),1048576);
 if(sha(wasm)!==TAKE_ENGINE)throw Error('Engine identity mismatch');
 const t=compose(JSON.parse(ib),JSON.parse(sb)),pcm=renderTake(t,wasm,256);
 const files=new Map([['take.json',Buffer.from(JSON.stringify(t))]]);
 for(const [name,channels] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])files.set(name+'.wav',Buffer.from(takeWav(pcm,channels)));
 const receipt={schema:1,inputSHA256:sha(ib),scoreSHA256:sha(sb),engineSHA256:TAKE_ENGINE,frames:t.frames,events:t.events.length,files:Object.fromEntries([...files].map(([n,b])=>[n,sha(b)]))};
 files.set('receipt.json',Buffer.from(JSON.stringify(receipt,null,2)+'\n'));
 fs.mkdirSync(output);const created=[];try{for(const [n,b] of files){const f=path.join(output,n),fd=fs.openSync(f,'wx');created.push(f);try{fs.writeFileSync(fd,b);}finally{fs.closeSync(fd);}}}catch(e){for(const f of created)fs.unlinkSync(f);fs.rmdirSync(output);throw e;}return receipt;
}
if(require.main===module){try{if(process.argv.length!==5)throw Error('Usage: node habitat_choreography.cjs TAKE.json CHOREOGRAPHY.json NEW_OUTPUT_DIR');console.log(JSON.stringify(run(...process.argv.slice(2)),null,2));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={compose,run};
