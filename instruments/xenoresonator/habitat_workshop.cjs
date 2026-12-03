/* Offline host audition builder; no DSP or device changes. Node 22+ to build only. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {TAKE_ENGINE}=require('./takes_replay.js');
const encode=b=>Buffer.from(b).toString('base64');
function build(dir=__dirname){
 const read=n=>fs.readFileSync(path.join(dir,n)), wasm=read('habitat_takes.wasm');
 if(crypto.createHash('sha256').update(wasm).digest('hex')!==TAKE_ENGINE)throw Error('Wrong frozen WASM');
 const modules=Object.fromEntries(['takes_replay.js','habitat_midi.js','adaptive_arranger.cjs'].map(n=>[n,encode(read(n))]));
 const demos=Object.fromEntries(['Estuary.mid','Pelagic.json','Undertow.mid'].map(n=>[n,encode(read(n))]));
 return `<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Habitat Workshop</title><style>
 body{font:16px system-ui;background:#111c23;color:#e8f3f1;max-width:900px;margin:32px auto;padding:0 20px}h1{font-size:34px}p{color:#c0d1d2;line-height:1.5}fieldset,article{border:1px solid #41616a;border-radius:10px;padding:16px;margin:14px 0;background:#182830}label{display:block;margin:12px 0}button,select,input{font:inherit}button,select{padding:8px;color:inherit;background:#263e49;border:1px solid #5a818b;border-radius:6px}a{color:#a1e1cb}audio{width:100%}pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:12px}#status{min-height:2em}button:disabled{opacity:.5}</style>
 <h1>Habitat Workshop</h1><p>Four-voice Xenoresonator and Ecophon. Arrange your own score using the frozen synthesis engine, compare the original and adaptive voicings, and export actual PCM stems. No connection or device required. Local synthesis state only.</p>
 <fieldset><legend>Score and preparation</legend><label>Demo <select id="demo"><option>Estuary.mid</option><option>Pelagic.json</option><option>Undertow.mid</option></select></label><label>Or use your MIDI / take <input id="file" type="file" accept=".mid,.midi,.json"></label><label>Adaptation <input id="strength" type="range" min="0" max="100" value="75"> <output id="amount">75%</output></label><label>MIDI channel (1–16) <input id="channel" type="number" min="1" max="16" value="1"></label><label>Feedback <select id="feedback"><option value="source">Preserve source</option><option value="0">Disabled</option><option value="100">Enabled</option></select></label><button id="render">Render comparison</button> <button id="cancel" disabled>Cancel</button><p id="status" role="status">Ready</p></fieldset><div id="results"></div><p>SMF 0/1 PPQN, one channel; pitch 36–84, at most four distinct attacks per phrase, 120 seconds and 4096 events. Arbitrary overlapping polyphony unsupported. Rendering is offline in a dedicated worker, not live MIDI. Cancel stops the render without changing the source score.</p>
 <script>const DATA=${JSON.stringify({modules,demos,wasm:encode(wasm)})};(${browser.toString()})(DATA,${engine.toString()});</script></html>`;
}
function engine(data){
 const decode=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0)), str=s=>new TextDecoder().decode(decode(s));
 const wasm=decode(data.wasm), cache={};
 let verifiedHash=null;
 function load(name){
  name=name.replace(/^\.\//,'');if(cache[name])return cache[name];
  if(!data.modules[name])throw Error('Unavailable module '+name);
  const m={exports:{}};
  const require=n=>n==='node:fs'||n==='node:path'?{}:n==='node:crypto'?{createHash:algorithm=>({update:bytes=>({digest:format=>{if(algorithm!=='sha256'||format!=='hex'||bytes!==wasm||!verifiedHash)throw Error('Unverified digest request');return verifiedHash;}})})}:load(n);
  new Function('require','module','exports',str(data.modules[name]))(require,m,m.exports);return cache[name]=m.exports;
 }
 async function compare(bytes,name,strength,channel,gain){
  if(!globalThis.crypto?.subtle)throw Error('Web Crypto unavailable; use a current browser or supplied Node renderer.');
  verifiedHash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',wasm)),x=>x.toString(16).padStart(2,'0')).join('');
  const {TAKE_ENGINE,takeWav}=load('takes_replay.js'),{importMidi}=load('habitat_midi.js'),{arrange,feedback}=load('adaptive_arranger.cjs');
  if(verifiedHash!==TAKE_ENGINE)throw Error('Frozen engine identity mismatch');
  const midi=/\.midi?$/i.test(name);if(bytes.length>(midi?1048576:262144))throw Error('Input too large');
  let t=midi?importMidi(bytes,{channel,macros:true}).take:JSON.parse(new TextDecoder().decode(bytes));
  if(gain!=='source')t=feedback(t,Number(gain));
  return [0,strength].map(s=>{const r=arrange(t,wasm,s),wav={};for(const [name,ch] of [['mix',[3,4]],['resonator',[0,1]],['ecology',[2]]])wav[name]=takeWav(r.pcm,ch);return {strength:s,take:r.take,decisions:r.decisions,wav};});
 }
 return compare;
}
function browser(data,engine){
 const $=id=>document.getElementById(id),decode=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0)),urls=[];
 let active=null;
 const compare=engine(data);
 globalThis.habitatWorkshopCompare=compare;
 function finish(job){if(active!==job)return false;active=null;if(job.worker)job.worker.terminate();$('render').disabled=false;$('cancel').disabled=true;return true;}
 function fail(job,e){if(finish(job)){clear();$('status').textContent='Cannot render: '+e.message;}}
 function startWorker(job,args){
  if(typeof Worker!=='function')throw Error('Dedicated workers unavailable; use the supplied Node renderer.');
  const source=`const compare=(${engine.toString()})(${JSON.stringify(data)});self.onmessage=async e=>{try{const result=await compare(...e.data);const transfer=result.flatMap(r=>Object.values(r.wav));self.postMessage({result},transfer);}catch(err){self.postMessage({error:String(err.message||err)});}};`;
  const u=URL.createObjectURL(new Blob([source],{type:'text/javascript'}));
  try{job.worker=new Worker(u);}finally{URL.revokeObjectURL(u);}
  job.worker.onmessage=e=>{if(active!==job)return;if(e.data.error){fail(job,Error(e.data.error));return;}try{present(e.data.result);finish(job);$('status').textContent='Complete. Play or save either preparation.';}catch(err){fail(job,err);}};
  job.worker.onerror=e=>{e.preventDefault();fail(job,Error(e.message||'Worker execution failed'));};
  job.worker.onmessageerror=()=>fail(job,Error('Worker result could not be decoded'));
  job.worker.postMessage(args,[args[0].buffer]);
 }
 $('cancel').onclick=()=>{if(active&&finish(active)){$('status').textContent='Cancelled. Ready for another score.';}};
 function link(parent,label,bytes,type,name){const a=document.createElement('a'),u=URL.createObjectURL(new Blob([bytes],{type}));urls.push(u);a.href=u;a.download=name;a.textContent=label;parent.append(a,document.createTextNode(' · '));return u;}
 function clear(){for(const u of urls)URL.revokeObjectURL(u);urls.length=0;$('results').replaceChildren();}
 $('strength').oninput=()=>{$('amount').textContent=$('strength').value+'%';};
 $('render').onclick=async()=>{if(active)return;const job={worker:null};active=job;$('render').disabled=true;$('cancel').disabled=false;clear();$('status').textContent='Rendering actual synthesis…';try{
  const f=$('file').files[0],name=f?f.name:$('demo').value,limit=/\.midi?$/i.test(name)?1048576:262144;if(f&&f.size>limit)throw Error('Input too large');
  const channel=Number($('channel').value)-1;if(!Number.isInteger(channel)||channel<0||channel>15)throw Error('Channel must be 1–16');
  const strength=Number($('strength').value),gain=$('feedback').value;
  const bytes=f?new Uint8Array(await f.arrayBuffer()):decode(data.demos[name]);
  if(active!==job)return;startWorker(job,[bytes,name,strength,channel,gain]);
 }catch(e){fail(job,e);}};
 function present(results){
  for(const [i,r] of results.entries()){
   const article=document.createElement('article'),h=document.createElement('h2');h.textContent=i?'Adaptive '+r.strength+'%':'Original voicing';article.append(h);
   const p=document.createElement('p');article.append(p);const u=link(p,'Stereo mix',r.wav.mix,'audio/wav',`take-${i}-mix.wav`);link(p,'Resonator',r.wav.resonator,'audio/wav',`take-${i}-resonator.wav`);link(p,'Ecology',r.wav.ecology,'audio/wav',`take-${i}-ecology.wav`);link(p,'Editable take',JSON.stringify(r.take),'application/json',`take-${i}.json`);link(p,'Decisions',JSON.stringify(r.decisions,null,2),'application/json',`take-${i}-decisions.json`);
   const audio=document.createElement('audio');audio.controls=true;audio.src=u;article.append(audio);const d=document.createElement('details'),s=document.createElement('summary'),pre=document.createElement('pre');s.textContent=r.decisions.length+' phrase decisions';pre.textContent=r.decisions.map(x=>`${(x.frame/24000).toFixed(2)}s: ${x.base.join(' ')} → ${x.notes.join(' ')} | resources ${x.resources.join(' ')}`).join('\n');d.append(s,pre);article.append(d);$('results').append(article);
  }
 }
}
if(require.main===module){try{if(process.argv.length!==3)throw Error('Usage: node habitat_workshop.cjs NEW.html');fs.writeFileSync(process.argv[2],build(),{flag:'wx'});}catch(e){console.error(e.message);process.exitCode=1;}}
module.exports={build};
