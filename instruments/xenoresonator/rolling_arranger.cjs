/* Host-only rolling voicing, sustain-aware legato scores. No held-note retuning,
 * voice stealing, device protocol or changes to the frozen synthesis core. */
'use strict';
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const {importMidi}=require('./habitat_midi.js');
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
const int=(v,a,b)=>Number.isInteger(v)&&v>=a&&v<=b;
function check(t){
 if(!t||t.schema!==1||t.engine!==TAKE_ENGINE||t.sampleRate!==24000||!int(t.seed,0,4294967295)||!int(t.preset,0,2)||!int(t.frames,1,2880000)||!Array.isArray(t.events)||!int(t.events.length,1,4096))throw Error('Invalid take');
 const held=new Set(),latched=new Set();let prev=0,attacks=0,pedal=false;
 for(const [i,e] of t.events.entries()){
  const last=i===t.events.length-1;
  if(!Array.isArray(e)||e.length!==5||!int(e[0],prev,t.frames)||!int(e[1],0,13)||!e.slice(2).every(x=>int(x,0,4096))||(e[1]===3)!==last||(last&&(e[0]!==t.frames||e.slice(2).some(Boolean))))throw Error('Invalid event '+i);
  const [at,op,a,b,c]=e;prev=at;
  if(op===2){if(a>1||b||c)throw Error('Invalid pedal');pedal=!!a;if(!pedal)latched.clear();}
  if(op===0||op===1){
   if(!int(a,36,84)||c||(op===0?!int(b,1,127):b!==0))throw Error('Invalid note');
   if(op===0){if(held.has(a)||(!latched.has(a)&&held.size+latched.size===4))throw Error('Duplicate or fifth sounding note');latched.delete(a);held.add(a);attacks++;}
   else {if(!held.delete(a))throw Error('Unmatched release');if(pedal)latched.add(a);}
  }
  if(last&&held.size)throw Error('Held note at terminal panic');
 }
 if(!attacks)throw Error('No notes');
}
const span=a=>Math.max(...a)-Math.min(...a);
function rolling(t,wasm,strength=75,chunk=173){
 check(t);if(!int(strength,0,100)||!int(chunk,1,256)||hash(wasm)!==TAKE_ENGINE)throw Error('Invalid options or engine');
 const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 if(!e.ht_init(t.seed,t.preset))throw Error('Init refused');
 const pcm=new Int16Array(t.frames*5),active=new Map(),latched=new Set(),events=[],decisions=[];let pos=0,pedal=false;
 for(const original of t.events){
  const v=original.slice(),[at,op,a]=v;
  while(pos<at){const n=Math.min(chunk,at-pos),p=e.ht_render(n);if(!p)throw Error('Render refused');pcm.set(new Int16Array(e.memory.buffer,p,n*5),pos*5);pos+=n;}
  if(op===0){
   const retrigger=latched.has(a),held=[...active].filter(([key])=>key!==a).map(([,note])=>note),resources=Array.from({length:4},(_,j)=>e.ht_state(j));
   if(!resources.every(x=>int(x,0,4096)))throw Error('Invalid resources');
   const originalSpan=span([...active.keys(),a]);
   const desired=Math.round(held.length*(4+resources.reduce((x,y)=>x+y,0)*28/(3*16384)));
   const target=Math.round((originalSpan*(100-strength)+desired*strength)/100);
   let note=retrigger?active.get(a):null,best=Infinity;
   for(const d of retrigger?[]:strength?[0,-12,12]:[0]){
    const n=a+d;if(!int(n,36,84)||held.includes(n))continue;
    const cost=1000*Math.abs(span([...held,n])-target)+(200-strength)*Math.abs(d);
    if(cost<best){best=cost;note=n;}
   }
   // A source pitch may have been occupied by an earlier transposition.
   // Fall back to the wider octave range, never steal or retune an active key.
   if(note===null&&strength)for(const d of [-24,24,-36,36,-48,48]){
    const n=a+d;if(!int(n,36,84)||held.includes(n))continue;
    const cost=1000*Math.abs(span([...held,n])-target)+(200-strength)*Math.abs(d);
    if(cost<best){best=cost;note=n;}
   }
   if(note===null)throw Error('No unoccupied octave for note '+a+' at '+at);
   latched.delete(a);active.set(a,note);v[2]=note;decisions.push({frame:at,source:a,note,held,resources,target});
  }else if(op===1){v[2]=active.get(a);if(pedal)latched.add(a);else active.delete(a);}
  else if(op===2){pedal=!!a;if(!pedal){for(const key of latched)active.delete(key);latched.clear();}}
  if(!e.ht_command(...v.slice(1))&&!(op===3&&pos===2880000&&e.ht_info(2)===1))throw Error('Command refused at '+at);
  events.push(v);
 }
 if(e.ht_info(2)!==1||e.ht_info(1)!==t.frames||e.ht_info(0)!==events.length)throw Error('Incomplete journal');
 for(let i=0;i<events.length;i++)for(let j=0;j<5;j++)if(e.ht_event(i,j)!==events[i][j])throw Error('Journal divergence');
 const p=e.ht_render(256);if(!p||new Int16Array(e.memory.buffer,p,1280).some(Boolean))throw Error('Nonzero panic tail');
 return {take:{...t,events},pcm,decisions};
}
// Original legato study: sustained bass, two interleaved inner lines and melody.
function demo(){
 const events=[],add=(s,op,a=0,b=0,c=0)=>events.push([Math.round(s*24000),op,a,b,c]);
 add(0,5,1);add(0,4,100);add(0,13,256);add(0,6,64);add(0,7,220,150,35);add(0,8,0);
 for(let i=0;i<8;i++){
  const t=i*3, bass=[43,45,41,48,43,46,41,43][i],mid=[55,57,53,60,55,58,53,55][i];
  add(t,0,bass,100);add(t+2.98,1,bass);
  add(t+.05,0,mid,88);add(t+1.45,1,mid);add(t+1.45,0,mid+3,83);add(t+2.95,1,mid+3);
  add(t+.3,0,mid+7,79);add(t+1.9,1,mid+7);add(t+1.9,0,mid+9,90);add(t+2.9,1,mid+9);
  for(let j=0;j<3;j++){const n=mid+12+[0,2,0][j];add(t+.2+j*.8,0,n,100-j*7);add(t+.96+j*.8,1,n);}
  add(t,11,120+i*16);add(t,12,80+i*24);add(t,6,40+i*9);
 }
 add(6,7,36,45,200);add(12,9,0);add(18,7,245,180,15);add(26,3);
 events.sort((a,b)=>a[0]-b[0]||(a[1]===1?0:1)-(b[1]===1?0:1));
 return {schema:1,engine:TAKE_ENGINE,sampleRate:24000,seed:73421,preset:0,frames:624000,events};
}
function run(input,out,strength=75,channel=0){
 const wasm=fs.readFileSync(path.join(__dirname,'habitat_takes.wasm'));
 let t;if(input==='--demo')t=demo();else{
  const midi=/\.midi?$/i.test(input),limit=midi?1048576:262144;
  if(!int(channel,0,15)||fs.statSync(input).size>limit)throw Error('Invalid input');
  const b=fs.readFileSync(input);if(b.length>limit)throw Error('Input too large');
  t=midi?importMidi(b,{channel,macros:true}).take:JSON.parse(b);
 }
 check(t);const results=[['original',rolling(t,wasm,0)],['rolling',rolling(t,wasm,strength)]];
 for(const [,r] of results)if(!Buffer.from(r.pcm.buffer).equals(Buffer.from(renderTake(r.take,wasm,256).buffer)))throw Error('Replay divergence');
 fs.mkdirSync(out);const files=[];
 const write=(n,b)=>{const p=path.join(out,n),fd=fs.openSync(p,'wx');files.push(p);try{fs.writeFileSync(fd,b);}finally{fs.closeSync(fd);}};
 try{for(const [name,r] of results){write(name+'.json',JSON.stringify(r.take));write(name+'-decisions.json',JSON.stringify(r.decisions,null,2));for(const [stem,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])write(name+'-'+stem+'.wav',Buffer.from(takeWav(r.pcm,ch)));}}
 catch(e){for(const p of files)fs.unlinkSync(p);fs.rmdirSync(out);throw e;}
}
if(require.main===module){try{if(process.argv.length<4||process.argv.length>6)throw Error('Usage: node rolling_arranger.cjs --demo|INPUT.mid|json NEW_DIR [strength 0..100] [channel 0..15]');run(process.argv[2],process.argv[3],process.argv[4]===undefined?75:Number(process.argv[4]),process.argv[5]===undefined?0:Number(process.argv[5]));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={check,rolling,demo,run};
