/* Host-only musical preparations. Operates on the frozen Takes journal;
 * no DSP changes, wire semantics or mutation of the source score. */
'use strict';
const PROFILES=Object.freeze({
 source:null,
 glass:Object.freeze([Object.freeze([72,1,38,208,256,128]),Object.freeze([96,1,70,256,192,192]),Object.freeze([45,1,24,176,256,96]),Object.freeze([18,1,12,96,224,128])]),
 abyss:Object.freeze([Object.freeze([115,1,100,112,80,384]),Object.freeze([127,1,112,160,128,512]),Object.freeze([95,1,84,200,160,448]),Object.freeze([60,1,64,80,64,320])]),
 reef:Object.freeze([Object.freeze([0,1,48,176,256,256]),Object.freeze([84,1,76,240,160,320]),Object.freeze([115,1,96,256,256,384]),Object.freeze([32,1,32,128,112,192])])
});
const OPS=Object.freeze([4,5,6,11,12,13]);
function prepare(t,id='source'){
 if(!Object.prototype.hasOwnProperty.call(PROFILES,id))throw Error('Unknown preparation');
 if(id==='source')return t;
 if(!t||!Number.isInteger(t.frames)||t.frames<1||t.frames>2880000||!Array.isArray(t.events)||t.events.length<1||t.events.length>4096)throw Error('Invalid preparation input');
 // Replace only explicitly selected expressive automation. Keep environment,
 // memory, resource routes, notes, velocity, pedal, seed and terminal panic.
 // Changes are scheduled on existing 100 ms preparation boundaries.
 let last=-1;
 for(const e of t.events){if(!Array.isArray(e)||e.length!==5||!Number.isInteger(e[0])||e[0]<last||e[0]<0||e[0]>t.frames)throw Error('Invalid preparation event');last=e[0];
  if(OPS.includes(e[1])){const max=[127,1,128,256,256,768][OPS.indexOf(e[1])];if(!Number.isInteger(e[2])||e[2]<0||e[2]>max||e[3]!==0||e[4]!==0)throw Error('Invalid source macro');}
 }
 const events=t.events.filter(e=>!OPS.includes(e[1])).map(e=>e.slice());
 const stages=new Map();
 for(const [i,values] of PROFILES[id].entries()){
  const at=Math.floor(t.frames*i/4/2400)*2400;
  if(!stages.has(at))stages.set(at,values);
 }
 const controls=[];for(const [at,values] of stages)for(const [i,op] of OPS.entries())controls.push([at,op,values[i],0,0]);
 if(events.length+controls.length>4096)throw Error('Preparation exceeds journal capacity');
 return {...t,events:[...controls,...events].sort((a,b)=>a[0]-b[0])};
}
module.exports={PROFILES,prepare};
