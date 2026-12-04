/* Exact local performance receipt. No browser/transport timestamps. */
const TAKE_ENGINE='22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01';
function renderTake(t,wasm,chunk=256){
 const integer=(v,a,b)=>Number.isInteger(v)&&v>=a&&v<=b;
 if(!t||t.schema!==1||t.engine!==TAKE_ENGINE||t.sampleRate!==24000||!integer(t.seed,0,4294967295)||!integer(t.preset,0,2)||!integer(t.frames,0,2880000)||!integer(chunk,1,256)||!Array.isArray(t.events)||!integer(t.events.length,1,4096))throw Error('Invalid take identity or bounds');
 let prev=0;
 for(let i=0;i<t.events.length;i++){
  const v=t.events[i],last=i===t.events.length-1;
  if(!Array.isArray(v)||v.length!==5||!integer(v[0],prev,t.frames)||!integer(v[1],0,13)||!v.slice(2).every(x=>integer(x,0,4096))||(v[1]===3)!==last||(last&&(v[0]!==t.frames||v.slice(2).some(x=>x))))throw Error('Invalid take event at '+i);
  prev=v[0];
 }
 const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 if(!e.ht_init(t.seed,t.preset))throw Error('Reset refused');
 const pcm=new Int16Array(t.frames*5);let pos=0;
 for(const [at,...cmd] of t.events){
  while(pos<at){const n=Math.min(chunk,at-pos),p=e.ht_render(n);if(!p)throw Error('Render refused');pcm.set(new Int16Array(e.memory.buffer,p,n*5),pos*5);pos+=n;}
  if(!e.ht_command(...cmd)){
   // Reaching exactly the time cap seals the engine during the final render.
   if(!(cmd[0]===3&&e.ht_info(2)===1&&pos===2880000))throw Error('Command refused at frame '+at);
  }
 }
 if(e.ht_info(2)!==1||e.ht_info(1)!==t.frames)throw Error('Incomplete take');
 return pcm;
}
function takeWav(pcm,channels){
 const n=pcm.length/5, bytes=new ArrayBuffer(44+n*channels.length*2),v=new DataView(bytes);
 const ascii=(at,s)=>{for(let i=0;i<s.length;i++)v.setUint8(at+i,s.charCodeAt(i));};
 ascii(0,'RIFF');v.setUint32(4,bytes.byteLength-8,true);ascii(8,'WAVEfmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,channels.length,true);v.setUint32(24,24000,true);v.setUint32(28,48000*channels.length,true);v.setUint16(32,2*channels.length,true);v.setUint16(34,16,true);ascii(36,'data');v.setUint32(40,bytes.byteLength-44,true);
 let j=44;for(let i=0;i<n;i++)for(const c of channels){v.setInt16(j,pcm[i*5+c],true);j+=2;}return bytes;
}
if(typeof module!=='undefined')module.exports={renderTake,takeWav,TAKE_ENGINE};
