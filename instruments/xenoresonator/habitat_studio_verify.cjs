/* Source-backed packaging witness, not browser/Windows/target qualification. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto'),assert=require('node:assert/strict'),{Worker}=require('node:worker_threads');
const EXPECTED='1e6d0d8f1c8ab809d5518d351f5b5c055ef2862156412ebed8e90feb8dfc7983';
const STEMS=['mix','resonator','ecology'];
const HASHES=[['59631ea5847303da9229cbe5a915373ab01b49012aa8e2ec646dd56be265c0bf','4e7c7fd9aca02842b418b2cc0cac8fc6d15cb3328a2ba8956b007504098ad5c5','dc8bac6df9f576820c5ae3f90b98d428cd03bbd9c82e2624fa5daddb181a72a9'],['ff5d1ff6980887cdd7cfa5e162630fbf402c49c5267dc3a8cfdc1d22d415626d','a81b535a4f719bba7b6881d9987793f50e28254b5e9fb8e8d152ed4c8da365fc','16c69325033d5f2c23cf83b9ab4f9a46aa6080d98f086ced5acf6cbd61981449']];
const PROFILE={version:1,steps:8,stages:[[12,1,16,72,64,128],[110,1,112,256,240,640],[75,0,72,160,176,384],[24,1,20,88,96,192]]};
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
async function verify(htmlPath,out){
 const bytes=fs.readFileSync(htmlPath);assert.equal(hash(bytes),EXPECTED,'Frozen standalone identity');
 const script=bytes.toString('utf8').split('<script>')[1].split('</script>')[0];
 const start=script.indexOf('const DATA=')+11,end=script.indexOf('};(function browser',start)+1;
 const data=JSON.parse(script.slice(start,end)),engine=script.slice(script.indexOf('})(DATA,function engine(data)')+8,-2);
 const source=`const {parentPort,workerData}=require('node:worker_threads');const compare=(${engine})(workerData);parentPort.on('message',async args=>{try{const r=await compare(...args);parentPort.postMessage({r},r.flatMap(x=>Object.values(x.wav)));}catch(e){parentPort.postMessage({error:e.message});}});`;
 async function run(prep,expression){
  const args=[Uint8Array.from(Buffer.from(data.demos['Sustain.json'],'base64')),'Sustain.json',75,0,'source','rolling',prep,expression,100];
  const w=new Worker(source,{eval:true,workerData:data});let timer;
  try{return await new Promise((resolve,reject)=>{timer=setTimeout(()=>reject(Error('Worker timed out')),60000);w.once('error',reject);w.once('message',m=>m.error?reject(Error(m.error)):resolve(m.r));w.postMessage(args);});}
  finally{clearTimeout(timer);await w.terminate();}
 }
 const original=await run('source','source'),ember=await run('source','ember');
 for(const [i,r] of [original[0],ember[1]].entries())for(const [j,stem] of STEMS.entries())assert.equal(hash(Buffer.from(r.wav[stem])),HASHES[i][j],stem);
 const combo=await run(PROFILE,'ember');const results={};
 for(const [i,r] of combo.entries()){
  assert.equal(r.take.frames,576000);assert.deepEqual(r.take.events.at(-1),[576000,3,0,0,0]);
  const name=i?'adaptive':'fixed',mix=Buffer.from(r.wav.mix);assert.equal(mix.toString('ascii',0,4),'RIFF');assert.equal(mix.length,44+576000*4);
  let peak=0,ss=0,changed=0;const base=Buffer.from(original[0].wav.mix);
  for(let j=44;j<mix.length;j+=4){const l=mix.readInt16LE(j),rr=mix.readInt16LE(j+2);peak=Math.max(peak,Math.abs(l),Math.abs(rr));ss+=l*l+rr*rr;changed+=Number(l!==base.readInt16LE(j)||rr!==base.readInt16LE(j+2));}
  assert(peak>0&&peak<32767&&changed>0);results[name]={peak,rms:Math.sqrt(ss/(2*576000)),changed,hashes:Object.fromEntries(STEMS.map(s=>[s,hash(Buffer.from(r.wav[s]))]))};
 }
 assert.notEqual(results.fixed.hashes.mix,results.adaptive.hashes.mix);
 if(out){fs.mkdirSync(out);for(const [i,r] of combo.entries()){const n=i?'adaptive':'fixed';for(const stem of STEMS)fs.writeFileSync(path.join(out,n+'-'+stem+'.wav'),Buffer.from(r.wav[stem]),{flag:'wx'});for(const [name,obj] of [['take',r.take],['decisions',r.decisions]])fs.writeFileSync(path.join(out,n+'-'+name+'.json'),JSON.stringify(obj),{flag:'wx'});}fs.writeFileSync(path.join(out,'profile.json'),JSON.stringify(PROFILE),{flag:'wx'});fs.writeFileSync(path.join(out,'metrics.json'),JSON.stringify(results,null,2),{flag:'wx'});}
 console.log('PASS: exact HTML, six frozen stem hashes, two combined preparations via actual Node worker.');console.log(JSON.stringify(results,null,2));
}
if(require.main===module){if(process.argv.length<3||process.argv.length>4){console.error('Usage: node habitat_studio_verify.cjs BUILT.html [NEW_DIR]');process.exitCode=1;}else verify(process.argv[2],process.argv[3]).catch(e=>{console.error(e);process.exitCode=1;});}
