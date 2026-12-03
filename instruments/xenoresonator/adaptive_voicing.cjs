/* Host-only causal four-voice octave orchestration over frozen Habitat Takes.
 * Observe completed local ecology before each phrase; record exact admitted
 * events for ordinary take replay. No DSP, target, or wire protocol changes. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const {takes}=require('./pelagic_score.cjs');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const names=['adaptive-open','adaptive-closed','locked-closed-score-open'];
const int=(x,a,b)=>Number.isInteger(x)&&x>=a&&x<=b;
function choose(base,previous,resources){
 if(!Array.isArray(base)||base.length!==4||!base.every((n,i)=>int(n,36,84)&&(!i||n>base[i-1]))||!Array.isArray(previous)||previous.length!==4||!previous.every((n,i)=>int(n,36,84)&&(!i||n>previous[i-1]))||!Array.isArray(resources)||resources.length!==4||!resources.every(n=>int(n,0,4096)))throw Error('Invalid voicing state');
 const total=resources.reduce((a,b)=>a+b,0),span=12+Math.floor(total*28/16384);
 let best=null,cost=Infinity;
 function visit(v){
  if(v.length===4){const ordered=v.slice().sort((a,b)=>a-b);const c=20*Math.abs(ordered[3]-ordered[0]-span)+ordered.reduce((s,n,i)=>s+Math.abs(n-previous[i]),0)+v.reduce((s,n,i)=>s+Math.abs(n-base[i]),0);if(c<cost){cost=c;best=v.slice();}return;}
  const k=v.length;for(const d of [-12,0,12]){const n=base[k]+d;if(int(n,36,84)&&!v.includes(n))visit([...v,n]);}
 }
 visit([]);if(!best)throw Error('No valid voicing');return {notes:best,span,total,cost};
}
function adaptive(base,wasm,chunk=173){
 if(!int(chunk,1,256)||sha(wasm)!==TAKE_ENGINE||base.frames!==816000)throw Error('Unexpected engine or phrase bounds');
 const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 if(!e.ht_init(base.seed,base.preset))throw Error('init');
 const pcm=new Int16Array(base.frames*5),events=[],decisions=[];let pos=0,previous=null,mapping=null;
 const advance=at=>{while(pos<at){const n=Math.min(chunk,at-pos),p=e.ht_render(n);if(!p)throw Error('render');pcm.set(new Int16Array(e.memory.buffer,p,n*5),pos*5);pos+=n;}};
 for(const original of base.events){
  const [at,op,a,b,c]=original;advance(at);
  if(op===2&&a===1){
   const notes=base.events.filter(v=>v[0]>=at&&v[0]<at+24000&&v[1]===0).map(v=>v[2]).sort((x,y)=>x-y);
   const resources=Array.from({length:4},(_,i)=>e.ht_state(i)),v=choose(notes,previous||notes,resources);
   mapping=new Map(notes.map((n,i)=>[n,v.notes[i]]));previous=v.notes.slice().sort((x,y)=>x-y);
   decisions.push({frame:at,resources,base:notes,notes:v.notes,targetSpan:v.span,cost:v.cost});
  }
  let event=original.slice();if(op===0||op===1){if(!mapping||!mapping.has(a))throw Error('Unmapped note');event[2]=mapping.get(a);}
  if(!e.ht_command(...event.slice(1)))throw Error('command at '+at);events.push(event);
 }
 if(decisions.length!==8||e.ht_info(2)!==1||e.ht_info(1)!==base.frames||e.ht_info(0)!==events.length)throw Error('Incomplete take');
 for(let i=0;i<events.length;i++)for(let j=0;j<5;j++)if(e.ht_event(i,j)!==events[i][j])throw Error('Journal divergence');
 const p=e.ht_render(256);if(!p||new Int16Array(e.memory.buffer,p,1280).some(Boolean))throw Error('Panic tail');
 return {take:{...base,events},pcm,decisions};
}
const equal=(a,b)=>Buffer.from(a.buffer,a.byteOffset,a.byteLength).equals(Buffer.from(b.buffer,b.byteOffset,b.byteLength));
function run(output){
 const wasm=fs.readFileSync(path.join(__dirname,'habitat_takes.wasm'));if(sha(wasm)!==TAKE_ENGINE)throw Error('Engine identity');
 const [,open,closed]=takes(),a=adaptive(open,wasm),b=adaptive(closed,wasm);
 const locked={...b.take,events:b.take.events.map(v=>v[0]===0&&v[1]===4?[0,4,0,0,0]:v.slice())};
 const variants=[a,b,{take:locked,pcm:renderTake(locked,wasm,127),decisions:null}];
 const receipt={schema:1,engine:TAKE_ENGINE,frames:open.frames,variants:[],files:{}};
 fs.mkdirSync(output);const created=[];
 const write=(n,v)=>{const p=path.join(output,n),fd=fs.openSync(p,'wx');created.push(p);try{fs.writeFileSync(fd,v);}finally{fs.closeSync(fd);}receipt.files[n]=sha(v);};
 try{
  for(let i=0;i<variants.length;i++){
   const {take,pcm,decisions}=variants[i],n=names[i];if(!equal(pcm,renderTake(take,wasm,256)))throw Error('Replay changed PCM');
   write(n+'.json',JSON.stringify(take));if(decisions)write(n+'-decisions.json',JSON.stringify(decisions,null,2)+'\n');
   for(const [stem,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])write(n+'-'+stem+'.wav',Buffer.from(takeWav(pcm,ch)));
   let peak=0;for(let j=0;j<pcm.length;j+=5)peak=Math.max(peak,Math.abs(pcm[j+3]),Math.abs(pcm[j+4]));receipt.variants.push({name:n,peak,events:take.events.length});
  }
  write('receipt.json',JSON.stringify(receipt,null,2)+'\n');return receipt;
 }catch(e){for(const f of created)fs.unlinkSync(f);fs.rmdirSync(output);throw e;}
}
if(require.main===module){try{if(process.argv.length!==3)throw Error('Usage: node adaptive_voicing.cjs NEW_OUTPUT_DIR');console.log(JSON.stringify(run(process.argv[2]).variants,null,2));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={choose,adaptive,run};
