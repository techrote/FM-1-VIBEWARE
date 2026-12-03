/* Host-local note-on dynamics, before orchestration; never a wire protocol. */
'use strict';
const {check}=require('./rolling_arranger.cjs');
const PROFILES=Object.freeze({
 swell:Object.freeze({gain:Object.freeze([55,135,115,65]),register:0,retrigger:0}),
 strata:Object.freeze({gain:Object.freeze([95,105,110,85]),register:35,retrigger:-15}),
 ember:Object.freeze({gain:Object.freeze([110,80,135,65]),register:-15,retrigger:35})
});
function express(t,id='source',strength=100){
 if(!Number.isInteger(strength)||strength<0||strength>100)throw Error('Invalid expression strength');
 if(id!=='source'&&!Object.prototype.hasOwnProperty.call(PROFILES,id))throw Error('Unknown expression profile');
 if(id==='source'||strength===0)return t;
 check(t);
 const p=PROFILES[id],last=new Map();
 const events=t.events.map(e=>{
  if(e[1]!==0)return e.slice();
  const [at,,note,velocity]=e,segment=Math.min(2,Math.floor(at*3/t.frames)),phase=at*3-segment*t.frames;
  const contour=Math.round((p.gain[segment]*(t.frames-phase)+p.gain[segment+1]*phase)/t.frames);
  const register=Math.round(p.register*(note-60)/24);
  const previous=last.get(note),repeat=previous!==undefined&&at-previous<=18000?p.retrigger:0;
  last.set(note,at);
  const target=Math.max(1,Math.min(127,Math.round(velocity*(contour+register+repeat)/100)));
  const next=Math.max(1,Math.min(127,Math.round((velocity*(100-strength)+target*strength)/100)));
  return [at,0,note,next,e[4]];
 });
 return {...t,events};
}
module.exports={PROFILES,express};
