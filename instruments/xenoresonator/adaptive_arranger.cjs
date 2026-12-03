/* Host-only adaptive arrangement of pedal-delimited or pedal-free MIDI/Take phrases.
 * Frozen Habitat Takes engine; no DSP, target or transport modifications. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const {importMidi}=require('./habitat_midi.js');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
const int=(n,a,b)=>Number.isInteger(n)&&n>=a&&n<=b;
const fail=s=>{throw Error(s);};
function phrases(t){
 if(!t||t.schema!==1||t.engine!==TAKE_ENGINE||t.sampleRate!==24000||!int(t.seed,0,4294967295)||!int(t.preset,0,2)||!int(t.frames,1,2880000)||!Array.isArray(t.events)||!int(t.events.length,1,4096))fail('Invalid take identity or bounds');
 const pedalMode=t.events.some(e=>Array.isArray(e)&&e[1]===2&&e[2]===1);
 const groups=new Map(),held=new Set();let group=null,previous=0;
 for(let i=0;i<t.events.length;i++){
  const e=t.events[i],last=i===t.events.length-1;
  if(!Array.isArray(e)||e.length!==5||!int(e[0],previous,t.frames)||!int(e[1],0,13)||!e.slice(2).every(x=>int(x,0,4096))||(e[1]===3)!==last||(last&&(e[0]!==t.frames||e.slice(2).some(Boolean))))fail('Invalid event '+i);
  const [at,op,a,b,c]=e;previous=at;
  if(op===4&&(!int(a,0,127)||b||c))fail('Invalid source feedback');
  if(op===2){
   if(!int(a,0,1)||b||c)fail('Invalid pedal');
   if(!pedalMode)continue; // redundant pedal-off messages remain in the journal
   if(a){if(group||held.size)fail('Overlapping pedal phrase');group=[];groups.set(i,group);}
   else{if(!group||!group.length||held.size)fail('Empty phrase or keys held at pedal release');group=null;}
  }else if(op===0||op===1){
   if(!pedalMode&&op===0&&!held.size){group=[];groups.set(i,group);}
   if(!group||!int(a,36,84)||c||(op===0?!int(b,1,127):b!==0))fail('Note outside valid phrase');
   if(op===0){if(group.includes(a)||group.length===4)fail('Phrase requires 1–4 distinct note attacks');group.push(a);held.add(a);}
   else if(!held.delete(a))fail('Unmatched release');
   else if(!pedalMode&&!held.size)group=null;
  }else if(op===3&&(group||held.size))fail('Unclosed pedal phrase');
 }
 if(!groups.size)fail('No playable phrases');
 for(const g of groups.values())g.sort((a,b)=>a-b);
 return groups;
}
function choose(base,previous,resources,strength){
 if(!int(strength,0,100)||!Array.isArray(base)||!int(base.length,1,4)||!base.every((n,i)=>int(n,36,84)&&(!i||n>base[i-1]))||!Array.isArray(previous)||!int(previous.length,1,4)||!previous.every((n,i)=>int(n,36,84)&&(!i||n>previous[i-1]))||!Array.isArray(resources)||resources.length!==4||!resources.every(n=>int(n,0,4096)))fail('Invalid arrangement state');
 const total=resources.reduce((a,b)=>a+b,0),originalSpan=base.at(-1)-base[0];
 const desired=Math.round((base.length-1)*(4+total*28/(3*16384)));
 const targetSpan=Math.round((originalSpan*(100-strength)+desired*strength)/100);
 if(!strength)return {notes:base.slice(),targetSpan,cost:0};
 let best=null,cost=Infinity;
 function visit(v){
  if(v.length===base.length){
   const ordered=v.slice().sort((a,b)=>a-b);
   const movement=ordered.reduce((s,n,i)=>s+Math.abs(n-previous[Math.round((previous.length-1)*(ordered.length===1?0.5:i/(ordered.length-1)))]),0);
   const displacement=v.reduce((s,n,i)=>s+Math.abs(n-base[i]),0);
   const c=1000*Math.abs(ordered.at(-1)-ordered[0]-targetSpan)+100*movement+(200-strength)*displacement;
   if(c<cost){cost=c;best=v.slice();}return;
  }
  const k=v.length;for(const d of [0,-12,12]){const n=base[k]+d;if(int(n,36,84)&&!v.includes(n))visit([...v,n]);}
 }
 visit([]);if(!best)fail('No valid voicing');return {notes:best,targetSpan,cost};
}
function arrange(t,wasm,strength=100,chunk=173){
 const groups=phrases(t);if(!int(strength,0,100)||!int(chunk,1,256)||sha(wasm)!==TAKE_ENGINE)fail('Invalid engine or render options');
 const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 if(!e.ht_init(t.seed,t.preset))fail('Init refused');
 const pcm=new Int16Array(t.frames*5),events=[],decisions=[];let pos=0,previous=null,mapping=null;
 for(let i=0;i<t.events.length;i++){
  const v=t.events[i].slice(),[at,op,a]=v;
  while(pos<at){const n=Math.min(chunk,at-pos),p=e.ht_render(n);if(!p)fail('Render refused');pcm.set(new Int16Array(e.memory.buffer,p,n*5),pos*5);pos+=n;}
  if(groups.has(i)){
   const base=groups.get(i),resources=Array.from({length:4},(_,j)=>e.ht_state(j)),d=choose(base,previous||base,resources,strength);
   mapping=new Map(base.map((n,j)=>[n,d.notes[j]]));previous=d.notes.slice().sort((x,y)=>x-y);
   decisions.push({frame:at,resources,base:base.slice(),...d});
  }
  if(op===0||op===1)v[2]=mapping.get(a);
  if(!e.ht_command(...v.slice(1))&&!(op===3&&pos===2880000&&e.ht_info(2)===1))fail('Command refused at event '+i);
  events.push(v);
 }
 if(e.ht_info(2)!==1||e.ht_info(1)!==t.frames||e.ht_info(0)!==events.length)fail('Incomplete journal');
 for(let i=0;i<events.length;i++)for(let j=0;j<5;j++)if(e.ht_event(i,j)!==events[i][j])fail('Journal divergence');
 const p=e.ht_render(256);if(!p||new Int16Array(e.memory.buffer,p,1280).some(Boolean))fail('Panic tail');
 return {take:{...t,events},pcm,decisions};
}
function feedback(t,gain){
 if(!int(gain,0,127))fail('Invalid feedback');
 const events=t.events.map(e=>e[1]===4?[e[0],4,gain,0,0]:e.slice());
 if(!events.some(e=>e[0]===0&&e[1]===4)){if(events.length===4096)fail('No room for feedback setup');events.unshift([0,4,gain,0,0]);}
 return {...t,events};
}
const equal=(a,b)=>Buffer.from(a.buffer,a.byteOffset,a.byteLength).equals(Buffer.from(b.buffer,b.byteOffset,b.byteLength));
function run(input,output,strength=100,channel=0){
 if(!int(strength,0,100)||!int(channel,0,15))fail('Invalid strength/channel');
 const midi=/\.midi?$/i.test(input),max=midi?1048576:262144,s=fs.statSync(input);
 if(!s.isFile()||s.size>max)fail('Input too large or not regular');
 const b=fs.readFileSync(input);if(b.length>max)fail('Input too large');
 const t=midi?importMidi(b,{channel,macros:true}).take:JSON.parse(b),wasm=fs.readFileSync(path.join(__dirname,'habitat_takes.wasm'));
 phrases(t);if(fs.existsSync(output))fail('Output already exists');
 const receipt={schema:1,engine:TAKE_ENGINE,input:sha(b),strength,channel:midi?channel:null,frames:t.frames,variants:[],files:{}};
 fs.mkdirSync(output);const created=[];
 const write=(n,v)=>{const p=path.join(output,n),fd=fs.openSync(p,'wx');created.push(p);try{fs.writeFileSync(fd,v);}finally{fs.closeSync(fd);}receipt.files[n]=sha(v);};
 function save(name,r){
  if(!equal(r.pcm,renderTake(r.take,wasm,256)))fail('Replay divergence');
  write(name+'.json',JSON.stringify(r.take));if(r.decisions)write(name+'-decisions.json',JSON.stringify(r.decisions,null,2)+'\n');
  for(const [stem,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])write(name+'-'+stem+'.wav',Buffer.from(takeWav(r.pcm,ch)));
  let peak=0;for(let j=0;j<r.pcm.length;j+=5)peak=Math.max(peak,Math.abs(r.pcm[j+3]),Math.abs(r.pcm[j+4]));receipt.variants.push({name,peak,phrases:r.decisions?.length??null});
 }
 try{
  save('reference',arrange(feedback(t,100),wasm,0));
  save('adaptive-open',arrange(feedback(t,0),wasm,strength));
  const closed=arrange(feedback(t,100),wasm,strength);save('adaptive-closed',closed);
  const locked=feedback(closed.take,0);save('locked-open',{take:locked,pcm:renderTake(locked,wasm,127)});
  write('receipt.json',JSON.stringify(receipt,null,2)+'\n');return receipt;
 }catch(e){for(const f of created)fs.unlinkSync(f);fs.rmdirSync(output);throw e;}
}
if(require.main===module){try{if(process.argv.length<4||process.argv.length>6)fail('Usage: node adaptive_arranger.cjs INPUT.mid|json NEW_DIR [strength 0..100] [MIDI channel 0..15]');console.log(JSON.stringify(run(process.argv[2],process.argv[3],process.argv[4]===undefined?100:Number(process.argv[4]),process.argv[5]===undefined?0:Number(process.argv[5])).variants,null,2));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={phrases,choose,arrange,feedback,run};
