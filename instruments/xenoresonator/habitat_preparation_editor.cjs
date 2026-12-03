/* Host-local profile schema; no device protocol or DSP changes. */
'use strict';
const {prepare}=require('./habitat_preparations.cjs');
const OPS=Object.freeze([4,5,6,11,12,13]);
const MAX=Object.freeze([127,1,128,256,256,768]);
function validateProfile(p){
 if(!p||typeof p!=='object'||Array.isArray(p)||p.version!==1||!Number.isInteger(p.steps)||![1,4,8].includes(p.steps)||!Array.isArray(p.stages)||p.stages.length!==4||Object.keys(p).some(k=>!['version','steps','stages'].includes(k)))throw Error('Invalid preparation profile');
 for(const s of p.stages)if(!Array.isArray(s)||s.length!==6||MAX.some((m,i)=>!Number.isInteger(s[i])||s[i]<0||s[i]>m))throw Error('Invalid preparation stage');
 return {version:1,steps:p.steps,stages:p.stages.map(s=>s.slice())};
}
function prepareEditable(t,profile='source'){
 if(typeof profile==='string')return prepare(t,profile);
 const p=validateProfile(profile);
 if(!t||!Number.isInteger(t.frames)||t.frames<1||t.frames>2880000||!Array.isArray(t.events)||t.events.length<1||t.events.length>4096)throw Error('Invalid preparation input');
 let last=-1;
 for(const e of t.events){
  if(!Array.isArray(e)||e.length!==5||!Number.isInteger(e[0])||e[0]<last||e[0]<0||e[0]>t.frames)throw Error('Invalid preparation event');last=e[0];
  const i=OPS.indexOf(e[1]);if(i>=0&&(!Number.isInteger(e[2])||e[2]<0||e[2]>MAX[i]||e[3]!==0||e[4]!==0))throw Error('Invalid source macro');
 }
 const stages=new Map();
 // Quantize to existing 100 ms control boundaries. An earlier authored
 // point wins if multiple points collapse onto the same boundary.
 for(let i=0;i<=3*p.steps;i++){
  const stage=Math.floor(i/p.steps),frac=i%p.steps,from=p.stages[stage],to=p.stages[Math.min(3,stage+1)];
  const at=Math.floor(t.frames*i/(4*p.steps*2400))*2400;
  if(!stages.has(at))stages.set(at,from.map((v,j)=>j===1?v:Math.round((v*(p.steps-frac)+to[j]*frac)/p.steps)));
 }
 const events=t.events.filter(e=>!OPS.includes(e[1])).map(e=>e.slice()),controls=[];
 let previous=null;
 for(const [at,values] of stages){for(const [i,op] of OPS.entries())if(!previous||values[i]!==previous[i])controls.push([at,op,values[i],0,0]);previous=values;}
 if(events.length+controls.length>4096)throw Error('Preparation exceeds journal capacity');
 return {...t,events:[...controls,...events].sort((a,b)=>a[0]-b[0])};
}
module.exports={validateProfile,prepareEditable};
