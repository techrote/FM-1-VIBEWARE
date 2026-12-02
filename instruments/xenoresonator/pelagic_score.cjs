/* Pelagic Canon: authored host composition, frozen Habitat Takes engine. */
'use strict';
const {TAKE_ENGINE}=require('./takes_replay.js');
const {compose}=require('./habitat_choreography.cjs');
const S=24000,F=34*S;
// Four independent melodic lines. Alternate rising and contrary-motion entries;
// each phrase ends with a pedal release before the next four-note preparation.
const chords=[[43,50,62,69],[45,53,64,72],[41,55,65,74],[46,53,63,70],[48,55,67,76],[43,58,65,74],[40,52,64,71],[43,50,62,67]];
function score(){
 const events=[[0,5,1,0,0],[0,4,100,0,0],[0,6,128,0,0],[0,11,224,0,0],[0,12,224,0,0],[0,13,256,0,0]];
 const add=(t,op,a=0,b=0,c=0)=>events.push([t,op,a,b,c]);
 for(let i=0;i<8;i++){
  const t=i*4*S;add(t+2400,2,1);
  const order=i%2?[3,1,2,0]:[0,2,1,3];
  for(let j=0;j<4;j++){
   const slot=order[j],n=chords[i][slot],on=t+2400+j*6000;
   add(on,0,n,100-7*j+(i%3)*3);add(on+3600+j*1200,1,n);
  }
  add(t+81600,2,0);
 }
 add(F,3);events.sort((a,b)=>a[0]-b[0]);
 return {schema:1,engine:TAKE_ENGINE,sampleRate:S,seed:314159,preset:0,frames:F,events};
}
function overlay(feedback,staticEnvironment=false){
 if(staticEnvironment)return {schema:1,replace:[],cues:[],ramps:[]};
 const cues=[[0,4,feedback,0,0],[0,7,225,165,25],[0,8,0,0,0],
 [8*S,7,45,25,200],[8*S,8,1,0,0],[16*S,9,0,0,0],[24*S,9,1,0,0],[28*S,9,0,0,0]];
 for(let i=0;i<4;i++){const t=(3+i*8)*S;cues.push([t,10,i,560,0],[t+2400,10,i,0,0]);}
 return {schema:1,replace:[4,11,12,6],cues:[...cues,[0,6,40,0,0],[12*S,6,128,0,0],[24*S,6,85,0,0]],ramps:[
 [11,0,8*S,144,256,4800],[11,8*S+2400,16*S,256,56,4800],[11,16*S+2400,32*S,56,240,4800],
 [12,0,16*S,0,256,4800],[12,16*S+2400,32*S,256,32,4800]]};
}
const names=['reference','pelagic-open','pelagic-closed'];
function takes(){const base=score();return [base,compose(base,overlay(0)),compose(base,overlay(100))];}
module.exports={score,overlay,takes,names,F};
