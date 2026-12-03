/* Offline score renderer using the existing centered-pulse single-pass WASM.
 * No audio context, transport, external network, or new DSP.
 */
function parseScore(text) {
  if(typeof text!=='string'||text.length>42000||!text.endsWith('\n'))throw Error('Score must end with a newline and fit 42,000 characters.');
  const lines=text.slice(0,-1).split('\n');
  if(lines.length<2||lines.length>257)throw Error('Require 1–256 events.');
  function read(line,n){
    if(line.length>158||!/^[ \t]*[0-9]+(?:[ \t]+[0-9]+)*[ \t\r]*$/.test(line))throw Error('Invalid decimal fields.');
    const a=line.trim().split(/[ \t]+/).map(Number);
    if(a.length!==n||a.some(x=>!Number.isInteger(x)||x<0||x>4294967295))throw Error('Invalid field count or range.');
    return a;
  }
  const [seed,preset,blocks]=read(lines[0],3);
  if(preset>2||blocks<1||blocks>6000)throw Error('Preset or duration out of range.');
  let last=-1;
  const events=lines.slice(1).map((line,i)=>{
    const a=read(line,8),[b,f,s,p,t,k,c,w]=a;
    if((i===0&&b!==0)||b<=last||b>=blocks||f>255||s>255||p>255||t>8||k>100||c>1||w>256)throw Error('Event '+(i+1)+' out of range or order.');
    last=b;return a;
  });
  return {seed,preset,blocks,events};
}
function renderScore(wasm,text,progress=()=>{}) {
  const {seed,preset,blocks,events}=parseScore(text);
  const e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
  const frames=(blocks+1)*2400,buffer=new ArrayBuffer(44+frames*4),d=new DataView(buffer);
  const tag=(p,s)=>{for(let i=0;i<s.length;i++)d.setUint8(p+i,s.charCodeAt(i));};
  tag(0,'RIFF');d.setUint32(4,36+frames*4,true);tag(8,'WAVEfmt ');d.setUint32(16,16,true);d.setUint16(20,1,true);d.setUint16(22,2,true);d.setUint32(24,24000,true);d.setUint32(28,96000,true);d.setUint16(32,4,true);d.setUint16(34,16,true);tag(36,'data');d.setUint32(40,frames*4,true);
  const initial=events[0];if(!e.width(initial[7])||!e.reset(seed,preset,...initial.slice(1,7)))throw Error('Engine reset rejected.');
  let next=0,pos=44,peak=0;
  for(let b=0;b<=blocks;b++){
    if(b===blocks)e.mute(1);
    else if(next<events.length&&events[next][0]===b){const a=events[next++];if(!e.offer(...a.slice(1,7))||!e.width(a[7]))throw Error('Engine rejected event.');}
    for(let off=0;off<2400;){const n=Math.min(128,2400-off),ptr=e.render(n);if(!ptr)throw Error('Render rejected.');const pcm=new Int16Array(e.memory.buffer,ptr,2*n);
      for(let i=0;i<pcm.length;i++){const v=pcm[i];if(b===blocks&&v!==0)throw Error('Terminal mute failed.');peak=Math.max(peak,Math.abs(v));d.setInt16(pos,v,true);pos+=2;}off+=n;}
    if(b%100===0||b===blocks)progress(b,blocks);
  }
  if(next!==events.length||pos!==buffer.byteLength)throw Error('Render accounting failed.');
  return {buffer,frames,peak};
}
if(typeof self!=='undefined')self.onmessage=({data:m})=>{try{const result=renderScore(m.wasm,m.text,(done,total)=>self.postMessage({kind:'progress',done,total}));self.postMessage({kind:'done',...result},[result.buffer]);}catch(e){self.postMessage({kind:'error',message:String(e.message||e)});}};
