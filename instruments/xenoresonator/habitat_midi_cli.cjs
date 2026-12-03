/* Host-only batch renderer for frozen Habitat Takes. No transport or target ABI. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {importMidi}=require('./habitat_midi.js');
const {renderTake,takeWav,TAKE_ENGINE}=require('./takes_replay.js');
const sha=b=>crypto.createHash('sha256').update(b).digest('hex');
function boundedRead(p,max){const s=fs.statSync(p);if(!s.isFile()||s.size>max)throw Error('Invalid file or size: '+p);const b=fs.readFileSync(p);if(b.length>max)throw Error('File exceeds size limit: '+p);return b;}
function run(input,output,config){
 const midi=boundedRead(input,1048576),wasm=boundedRead(path.join(__dirname,'habitat_takes.wasm'),1048576);
 if(sha(wasm)!==TAKE_ENGINE)throw Error('Engine identity mismatch');
 const variants=config?JSON.parse(boundedRead(config,65536).toString('utf8')):[{name:'default',options:{}}];
 const keys=new Set(['channel','seed','preset','feedback','contact','width','balance','bridge','tailMs','transpose','macros']);
 if(!Array.isArray(variants)||!variants.length||variants.length>8)throw Error('Expected 1–8 preparations');
 const names=new Set(),plans=[];
 for(const v of variants){
  if(!v||typeof v.name!=='string'||!/^[a-z][a-z0-9-]{0,39}$/.test(v.name)||/^(con|prn|aux|nul|com[1-9]|lpt[1-9])$/.test(v.name)||names.has(v.name)||!v.options||typeof v.options!=='object'||Array.isArray(v.options)||Object.keys(v.options).some(k=>!keys.has(k)))throw Error('Invalid or duplicate preparation');
  names.add(v.name);plans.push({name:v.name,...importMidi(midi,v.options)});
 }
 // Reserve a fresh directory only after validation. Never replace a previous take.
 fs.mkdirSync(output);let complete=false;
 try{
  const receipt={schema:1,inputSHA256:sha(midi),engineSHA256:TAKE_ENGINE,preparations:[],files:{}};
  const write=(name,b)=>{const data=Buffer.from(b);fs.writeFileSync(path.join(output,name),data,{flag:'wx'});receipt.files[name]=sha(data);};
  for(const {name,take,notes,maxHeld,ignored,forcedPedalRelease} of plans){
   const pcm=renderTake(take,wasm,256);let peak=0;for(let i=0;i<pcm.length;i+=5)peak=Math.max(peak,Math.abs(pcm[i+3]),Math.abs(pcm[i+4]));
   write(name+'.json',JSON.stringify(take));
   for(const [stem,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])write(name+'-'+stem+'.wav',takeWav(pcm,ch));
   receipt.preparations.push({name,frames:take.frames,events:take.events.length,notes,maxHeld,ignored,forcedPedalRelease,peak});
  }
  fs.writeFileSync(path.join(output,'receipt.json'),JSON.stringify(receipt,null,2)+'\n',{flag:'wx'});complete=true;return receipt;
 }finally{if(!complete)fs.rmSync(output,{recursive:true,force:true});}
}
if(require.main===module){try{const args=process.argv.slice(2);if(args.length<2||args.length>3)throw Error('Usage: node habitat_midi_cli.cjs INPUT.mid NEW_OUTPUT_DIR [preparations.json]');const r=run(...args);console.log(JSON.stringify(r.preparations,null,2));}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={run};
