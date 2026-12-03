/* Habitat Takes host-only SMF importer. No MIDI transport or embedded ABI. */
(function(root){
'use strict';
const ENGINE='22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01';
function importMidi(bytes,opt={}){
 const fail=s=>{throw Error(s)},integer=(x,a,b)=>Number.isInteger(x)&&x>=a&&x<=b;
 const {channel=0,seed=42,preset=0,feedback=96,contact=256,width=256,balance=256,bridge=128,tailMs=1200,transpose=0,macros=false}=opt;
 for(const [v,a,b] of [[channel,0,15],[seed,0,4294967295],[preset,0,2],[feedback,0,127],[contact,0,256],[width,0,256],[balance,0,768],[bridge,0,128],[tailMs,0,10000],[transpose,-48,48]])if(!integer(v,a,b))fail('Invalid import option');
 if(typeof macros!=='boolean'||!(bytes instanceof Uint8Array)||bytes.length>1048576)fail('Invalid MIDI input or size');
 const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);let p=0,end=bytes.length;
 function u8(){if(p>=end)fail('Truncated MIDI');return d.getUint8(p++);}
 function u16(){return u8()*256+u8();}function u32(){return u16()*65536+u16();}
 function tag(s){for(const c of s)if(u8()!==c.charCodeAt(0))fail('Expected '+s);}
 function vlq(){let n=0;for(let i=0;i<4;i++){const v=u8();n=n*128+(v&127);if(v<128)return n;}fail('Overlong VLQ');}
 function skip(n){if(n>end-p)fail('Truncated MIDI payload');p+=n;}
 function data(){const v=u8();if(v>=128)fail('Invalid MIDI data byte');return v;}
 tag('MThd');const header=u32();if(header<6||header>end-p)fail('Invalid header');const format=u16(),tracks=u16(),division=u16();skip(header-6);
 if(![0,1].includes(format)||!integer(tracks,1,64)||(format===0&&tracks!==1)||!integer(division,1,32767))fail('Only SMF 0/1 with PPQN timing supported');
 const timeline=[];let duration=0,scanned=0,ignored=0;
 for(let t=0;t<tracks;t++){
  end=bytes.length;tag('MTrk');const length=u32();if(length>end-p)fail('Truncated track');end=p+length;
  let tick=0,running=0,eot=false;
  while(p<end){
   if(++scanned>100000)fail('MIDI event limit');tick+=vlq();if(tick>0xffffffff)fail('MIDI tick limit');
   let s=u8();if(s<128){if(!running)fail('Missing running status');p--;s=running;}
   if(s===255){running=0;const type=u8(),n=vlq();if(type===47){if(n||p!==end)fail('Invalid end of track');eot=true;break;}
    if(type===81){if(n!==3)fail('Invalid tempo');const tempo=u8()*65536+u16();if(!tempo)fail('Zero tempo');timeline.push({tick,tempo});}else skip(n);continue;}
   if(s===240||s===247){running=0;skip(vlq());continue;}
   if(s<128||s>239)fail('Unsupported system event');running=s;
   const kind=s>>4,a=data(),b=kind===12||kind===13?0:data();
   if((s&15)!==channel)continue;
   if(kind===8||kind===9)timeline.push({tick,cmd:[kind===9&&b?0:1,a+transpose,kind===9&&b?b:0,0]});
   else if(kind===11&&a===64)timeline.push({tick,cmd:[2,b>=64?1:0,0,0]});
   else if(kind===11&&macros&&a>=20&&a<=24){const op=[4,11,12,6,13][a-20],max=[127,256,256,128,768][a-20];timeline.push({tick,cmd:[op,Math.round(b*max/127),0,0]});}
   else ignored++;
  }
  if(!eot)fail('Missing end of track');duration=Math.max(duration,tick);
 }
 if(p!==bytes.length)fail('Trailing MIDI bytes');
 timeline.sort((a,b)=>a.tick-b.tick);let lastTick=0,tempo=500000,tempoTick=-1,elapsed=0n;
 const denominator=BigInt(division)*1000000n;
 function advance(tick){elapsed+=BigInt(tick-lastTick)*BigInt(tempo)*24000n;lastTick=tick;const f=(elapsed+denominator/2n)/denominator;if(f>2880000n)fail('Take exceeds 120 seconds');return Number(f);}
 const events=[[0,5,1,0,0],[0,4,feedback,0,0],[0,6,bridge,0,0],[0,11,contact,0,0],[0,12,width,0,0],[0,13,balance,0,0]];
 const held=new Set();let notes=0,maxHeld=0,pedal=0;
 for(const e of timeline){const frame=advance(e.tick);if(e.tempo!==undefined){if(tempoTick===e.tick&&tempo!==e.tempo)fail('Conflicting simultaneous tempos');tempo=e.tempo;tempoTick=e.tick;continue;}
  const [op,a]=e.cmd;if(op===0||op===1){if(!integer(a,36,84))fail('Pitch outside 36..84 after transpose: '+a);
   if(op===0){if(held.has(a))fail('Overlapping same-pitch note: '+a);held.add(a);notes++;maxHeld=Math.max(maxHeld,held.size);}
   else if(!held.delete(a))fail('Unmatched note release: '+a);
  }else if(op===2)pedal=a;
  events.push([frame,...e.cmd]);if(events.length>4094)fail('Take event limit');
 }
 if(!notes||held.size)fail('Selected channel has no notes or unreleased keys');
 const finish=advance(duration);if(pedal)events.push([finish,2,0,0,0]);
 const frames=finish+tailMs*24;if(frames>2880000)fail('Tail exceeds take limit');events.push([frames,3,0,0,0]);
 return {take:{schema:1,engine:ENGINE,sampleRate:24000,seed,preset,frames,events},notes,maxHeld,ignored,forcedPedalRelease:!!pedal};
}
if(typeof module==='object'&&module.exports)module.exports={importMidi};else root.importMidi=importMidi;
})(typeof globalThis==='object'?globalThis:this);
