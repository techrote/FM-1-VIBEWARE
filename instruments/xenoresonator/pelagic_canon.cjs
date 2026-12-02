/* Original host composition for the pinned Habitat Takes engine. No new DSP,
 * target, MIDI transport or protocol. Times are integer 24 kHz samples. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const {takes,names,F}=require('./pelagic_score.cjs');
// Observe actual local state at completed 100ms sample boundaries, before
// applying any commands at that boundary. Never label this device telemetry.
function trace(t,wasm,chunk=173){
 const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 if(!e.ht_init(t.seed,t.preset))throw Error('init');
 const pcm=new Int16Array(t.frames*5),rows=[];let pos=0,index=0;
 while(pos<=t.frames){
  if(pos%2400===0)rows.push([pos,...Array.from({length:33},(_,i)=>e.ht_state(i))]);
  while(index<t.events.length&&t.events[index][0]===pos){if(!e.ht_command(...t.events[index++].slice(1)))throw Error('command at '+pos);}
  if(pos===t.frames)break;
  const end=Math.min(t.frames,t.events[index][0],(Math.floor(pos/2400)+1)*2400);
  while(pos<end){const n=Math.min(chunk,end-pos),p=e.ht_render(n);if(!p)throw Error('render');pcm.set(new Int16Array(e.memory.buffer,p,n*5),pos*5);pos+=n;}
 }
 if(index!==t.events.length||e.ht_info(2)!==1)throw Error('unsealed');
 const tail=e.ht_render(256);if(!tail||new Int16Array(e.memory.buffer,tail,1280).some(Boolean))throw Error('panic tail');
 const header=['frame',...Array.from({length:4},(_,i)=>'resource'+i),...Array.from({length:4},(_,i)=>'population'+i),'leftMean','rightMean','moved','chosen','offset','stopped','fertility','sharing','pressure','contactRequested','widthRequested','balanceRequested','balanceApplied',...Array.from({length:4},(_,i)=>'contactA'+i),...Array.from({length:4},(_,i)=>'contactB'+i),...Array.from({length:4},(_,i)=>'pan'+i)];
 return {pcm,csv:[header.join(','),...rows.map(r=>r.join(','))].join('\n')+'\n',rows};
}
function run(output){
 const wasm=fs.readFileSync(path.join(__dirname,'habitat_takes.wasm'));if(sha(wasm)!==TAKE_ENGINE)throw Error('engine identity');
 const all=takes(),receipt={schema:1,engine:TAKE_ENGINE,frames:F,files:{},variants:[]};
 fs.mkdirSync(output);const created=[];
 const write=(name,b)=>{const p=path.join(output,name),fd=fs.openSync(p,'wx');created.push(p);try{fs.writeFileSync(fd,b);}finally{fs.closeSync(fd);}receipt.files[name]=sha(b);};
 try{
  for(let i=0;i<all.length;i++){
   const t=all[i],n=names[i],r=trace(t,wasm),ref=renderTake(t,wasm,256);
   if(!Buffer.from(r.pcm.buffer).equals(Buffer.from(ref.buffer)))throw Error('trace altered PCM');
   write(n+'.json',JSON.stringify(t));write(n+'-state.csv',r.csv);
   for(const [stem,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])write(n+'-'+stem+'.wav',Buffer.from(takeWav(r.pcm,ch)));
   let peak=0,moved=0;for(let j=0;j<r.pcm.length;j+=5)peak=Math.max(peak,Math.abs(r.pcm[j+3]),Math.abs(r.pcm[j+4]));for(const row of r.rows)moved+=row[11];
   receipt.variants.push({name:n,events:t.events.length,peak,feedbackTransfer:moved,snapshots:r.rows.length});
  }
  write('receipt.json',JSON.stringify(receipt,null,2)+'\n');return receipt;
 }catch(e){for(const f of created)fs.unlinkSync(f);fs.rmdirSync(output);throw e;}
}
if(require.main===module){try{if(process.argv.length!==3)throw Error('Usage: node pelagic_canon.cjs NEW_OUTPUT_DIR');console.log(JSON.stringify(run(process.argv[2]).variants,null,2));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={run};
