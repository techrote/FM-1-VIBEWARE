/* Original SYNTH/CYBER136 scores, 5 Dec 2026; source package SHA256 6335c74acea9e73bdd82a790a627c39457e9a7104fe7547ce5fd4d5ecf6173d6. */
function score(name,seed,preset,duration,author){const ev=[];const add=(ms,op,a=0,b=0,c=0)=>{if(!Number.isInteger(ms)||ms<0||ms>=duration)throw Error("Invalid authored event");ev.push([ms*24,op,a,b,c])};const ctl=(ms,op,a)=>add(ms,op,a);const chord=(ms,len,notes,spread=70)=>notes.forEach((n,i)=>{add(ms+i*spread,0,n,100);add(ms+len+i*spread,1,n)});author({add,ctl,chord});ev.sort((a,b)=>a[0]-b[0]);return {name,seed,preset,frames:duration*24,events:ev};}
const tidal=score('01-Tidal-Glass',41027,0,24000,({add,ctl,chord})=>{ctl(0,5,1);ctl(0,4,112);ctl(0,13,210);ctl(0,11,240);ctl(0,12,232);chord(400,3100,[48,55,59],190);ctl(1800,6,112);ctl(3700,13,360);chord(4400,3200,[50,53,57],180);ctl(5500,6,128);ctl(7500,11,145);chord(8500,3200,[52,55,60],160);ctl(9600,12,80);ctl(11300,13,500);chord(12500,3300,[48,53,57,60],120);ctl(13200,11,256);ctl(15000,12,256);chord(17000,3900,[48,55,59,60],160);ctl(18400,13,200);ctl(21500,11,0);ctl(22000,13,550);});
const pulse=score('02-Basalt-Pulse',991,1,20000,({ctl,chord})=>{ctl(0,5,1);ctl(0,4,127);ctl(0,13,128);ctl(0,6,90);for(let i=0;i<24;i++){const t=300+i*760;const notes=[[48,55],[50,57],[53,60],[51,58]][Math.floor(i/3)%4];chord(t,210+(i%3)*80,notes,25);if(i%4===0){ctl(t,11,[256,128,200,64][Math.floor(i/4)%4]);ctl(t,12,[256,96,180,0][Math.floor(i/4)%4]);}}ctl(7000,13,310);ctl(14000,6,128);ctl(18000,13,440);});
const canopy=score('03-Canopy-Dusk',27183,2,28000,({add,ctl,chord})=>{ctl(0,5,1);ctl(0,4,88);ctl(0,13,500);ctl(0,11,160);ctl(0,12,256);for(let i=0;i<4;i++){const t=1300+i*6000;const notes=[[48,52,55,59],[50,53,57,60],[48,53,55,57],[48,52,55,60]][i];add(t-100,2,1);chord(t,2200,notes,350);add(t+3900,2,0);ctl(t+900,11,[96,240,176,64][i]);ctl(t+1900,13,[350,220,430,600][i]);ctl(t+2500,12,[160,256,64,224][i]);}ctl(26000,11,0);ctl(26500,13,680);});
const fixed={...tidal,name:'04-Tidal-Glass-Feedback-Off',events:tidal.events.map(e=>e[1]===4?[e[0],4,0,0,0]:e.slice())};
const library=[tidal,pulse,canopy,fixed].map(s=>({name:s.name.slice(3).replaceAll('-',' '),take:{schema:1,engine:TAKE_ENGINE,sampleRate:24000,seed:s.seed,preset:s.preset,frames:s.frames,events:[...s.events,[s.frames,3,0,0,0]]}}));
// Estuary Counterpoint: the four directional variants share one authored journal.
const estuaryEvents=[];
const estuaryAdd=(ms,op,a=0,b=0,c=0)=>estuaryEvents.push([ms*24,op,a,b,c]);
const estuarySections=[
 [[48,55,59,62],87,160,256,300,100],[[50,57,60,64],99,232,224,230,127],
 [[53,60,64,67],91,200,192,360,112],[[52,59,62,67],105,252,256,200,127],
 [[45,52,55,60],82,80,144,530,70],[[50,53,57,64],94,192,256,360,120],
 [[43,50,57,62],100,246,256,240,127],[[48,55,60,64],80,128,208,480,90]
];
estuaryAdd(0,5,1);estuaryAdd(0,6,128);estuaryAdd(0,7,42,56,200);estuaryAdd(0,8,0);
estuaryAdd(0,7,224,212,36);estuaryAdd(0,8,1);estuaryAdd(0,7,42,56,200);
for(const [ms,slot] of [[6000,1],[24000,0],[30000,1],[42000,0]])estuaryAdd(ms,9,slot);
for(const [i,[notes,v,contact,width,mix,gain]] of estuarySections.entries()){
 const t=i*6000;
 estuaryAdd(t,4,gain);estuaryAdd(t,11,contact);estuaryAdd(t,12,width);estuaryAdd(t,13,mix);estuaryAdd(t+200,2,1);
 for(let j=0;j<4;j++){estuaryAdd(t+400+j*260,0,notes[j],v-j*6);estuaryAdd(t+2600+j*130,1,notes[j]);}
 estuaryAdd(t+1700,11,Math.min(256,contact+36));estuaryAdd(t+3200,13,Math.min(768,mix+110));
 estuaryAdd(t+4000,2,0);estuaryAdd(t+4400,11,Math.floor(contact/3));
 if(i<7){estuaryAdd(t+4650,0,notes[2]+12,64);estuaryAdd(t+5050,1,notes[2]+12);}
}
estuaryAdd(46800,11,0);estuaryAdd(47000,13,650);estuaryAdd(48000,3);estuaryEvents.sort((a,b)=>a[0]-b[0]);
for(const [name,forward,reverse] of [['Duet',true,true],['No resonator-to-ecology',true,false],['No ecology-to-resonator',false,true],['Both directions off',false,false]]){
 library.push({name:'Estuary Counterpoint — '+name,take:{schema:1,engine:TAKE_ENGINE,sampleRate:24000,seed:19573,preset:2,frames:1152000,events:estuaryEvents.map(e=>e[1]===5&&!forward?[e[0],5,0,0,0]:e[1]===4&&!reverse?[e[0],4,0,0,0]:e.slice())}});
}
// Tidal Suite: original CYBER160 compositions and matched explicit-routing references.
const tidalSuiteSpecs=[
 {name:'Tidal Relay',seed:16042,preset:1,notes:[[36,48,55,72],[38,50,57,74],[41,53,60,77],[43,55,62,79],[40,52,59,76],[36,48,60,84]],route:[0,1,3,2,1,0],amount:[320,640,960,512,768,256]},
 {name:'Abyssal Bloom',seed:16043,preset:2,notes:[[45,52,60,69],[46,53,65,74],[43,50,58,70],[48,55,63,75],[41,53,60,72],[38,50,57,69],[40,52,59,71],[45,57,64,81]],route:[3,2,0,1,3,0,2,1],amount:[128,256,512,1024,768,640,384,128]}
];
for(const s of tidalSuiteSpecs){
 const events=[],duration=4000*s.notes.length,add=(ms,op,a=0,b=0,c=0)=>events.push([ms*24,op,a,b,c]);
 add(0,5,1);add(0,4,100);add(0,6,128);add(0,7,48,60,190);add(0,8,0);add(0,7,216,208,42);add(0,8,1);add(0,7,48,60,190);
 for(let i=0;i<s.notes.length;i++){
  const t=i*4000,n=s.notes[i];add(t,10,s.route[i],s.amount[i]);add(t,11,i%2?160:240);add(t,12,i%2?192:256);add(t,13,260+35*i);if(i===2)add(t,9,1);if(i===s.notes.length-2)add(t,9,0);
  if(s.preset===1){
   for(let j=0;j<4;j++){const start=t+200+[0,420,1050,1720][j];add(start,0,n[j],[110,76,93,55][j]);add(start+[280,500,390,580][j],1,n[j]);}
   add(t+2500,0,n[1],72);add(t+2660,0,n[2],88);add(t+2840,0,n[3],64);add(t+3100,1,n[1]);add(t+3260,1,n[2]);add(t+3410,1,n[3]);
  }else{
   add(t+100,2,1);for(let j=0;j<4;j++){add(t+200+j*240,0,n[j],[84,96,70,59][j]);add(t+1850+j*150,1,n[j]);}add(t+2450,11,96);add(t+2800,2,0);add(t+3200,13,480);
  }
  add(t+3500,10,0,0);
 }
 add(duration-300,11,0);add(duration,3);events.sort((a,b)=>a[0]-b[0]);
 for(const routed of [true,false])library.push({name:s.name+(routed?' - Routed':' - Reference'),take:{schema:1,engine:TAKE_ENGINE,sampleRate:24000,seed:s.seed,preset:s.preset,frames:duration*24,events:events.map(e=>!routed&&e[1]===10?[e[0],10,0,0,0]:e.slice())}});
}
/* Revision surface over the admitted Habitat Takes contract. */
const macroSpecs = Object.freeze({4:['Feedback',127],5:['Responsive ecology',1],6:['Bridge',128],11:['Contact',256],12:['Stereo width',256],13:['Ecology monitor',768]});
const cloneTake=t=>JSON.parse(JSON.stringify(t));
function editMacro(t,i,frame,value){
 if(!t||!Array.isArray(t.events)||!Number.isInteger(i)||i<0||i>=t.events.length-1)throw Error('Choose a macro event');
 const v=t.events[i],spec=macroSpecs[v[1]];
 if(!spec||!Number.isInteger(value)||value<0||value>spec[1])throw Error('Macro value out of range');
 const min=i?t.events[i-1][0]:0,max=t.events[i+1][0];
 if(!Number.isInteger(frame)||frame<min||frame>max)throw Error('Frame must stay between adjacent events');
 const out=cloneTake(t);out.events[i][0]=frame;out.events[i][2]=value;return out;
}
function transposeTake(t,delta){
 if(!t||!Number.isInteger(delta)||delta< -24||delta>24)throw Error('Transpose must be an integer from -24 to +24');
 const out=cloneTake(t);for(const v of out.events)if(v[1]===0||v[1]===1){const n=v[2]+delta;if(n<36||n>84)throw Error('Transposition exceeds engine note range 36–84');v[2]=n;}return out;
}
// Tempo is a journal-time transform, not PCM resampling. Preserve simultaneous groups.
function tempoTake(t,percent){
 if(!t||!Array.isArray(t.events)||!Number.isInteger(percent)||percent<50||percent>200)throw Error('Tempo must be an integer from 50 to 200 percent');
 const scale=f=>Math.floor((f*100+Math.floor(percent/2))/percent);
 const out=cloneTake(t);out.frames=scale(t.frames);
 if(out.frames>2880000)throw Error('Revised take exceeds 120 seconds');
 let prev=-1,prevScaled=-1;
 for(const e of out.events){const f=e[0],at=scale(f);
  if(f>prev&&at===prevScaled)throw Error('Tempo would collapse distinct event frames');
  if(e[1]!==3&&at===2880000)throw Error('Event would reach automatic take limit');
  e[0]=at;prev=f;prevScaled=at;
 }
 return out;
}
if(typeof module!=='undefined')module.exports={editMacro,transposeTake,tempoTake};
/* Runs in the same lexical scope as the original instrument's script.
   The original capture, parser, DSP and worklet stay unchanged. */
let undoTake=null;
const editStatus=s=>{$('revisionStatus').textContent=s};
const revisionIds=['revisionLibrarySelect','revisionLoad','revisionEvents','revisionFrame','revisionValue','revisionApply','revisionTranspose','revisionShift','revisionTempo','revisionRetime','revisionUndo'];
const originalRefresh=refresh,originalSetTake=setTake;
function revisionRefresh(){
 const idle=phase==='idle',has=!!take,selected=$('revisionEvents').value!=='',valid=idle&&has&&selected;
 for(const id of revisionIds)$(id).disabled=!idle;
 for(const id of ['revisionEvents','revisionTranspose','revisionShift','revisionTempo','revisionRetime'])$(id).disabled=!idle||!has;
 for(const id of ['revisionFrame','revisionValue','revisionApply'])$(id).disabled=!valid;
 $('revisionUndo').disabled=!idle||!undoTake;
}
function eventFields(){
 const value=$('revisionEvents').value,i=Number(value),v=take?.events[i];
 if(value===''||!v||!macroSpecs[v[1]]){$('revisionFrame').value='';$('revisionValue').value='';revisionRefresh();return;}
 const f=$('revisionFrame'),p=$('revisionValue');f.min=i?take.events[i-1][0]:0;f.max=take.events[i+1][0];f.value=v[0];p.min=0;p.max=macroSpecs[v[1]][1];p.value=v[2];revisionRefresh();
}
function rebuildEvents(preferred=''){
 const s=$('revisionEvents');s.replaceChildren();
 if(take)for(let i=0;i<take.events.length-1;i++){
  const e=take.events[i],spec=macroSpecs[e[1]];if(!spec)continue;
  const opt=document.createElement('option');opt.value=String(i);opt.textContent=(e[0]/24000).toFixed(3)+' s · '+spec[0]+' = '+e[2];s.append(opt);
 }
 if([...s.options].some(o=>o.value===preferred))s.value=preferred;
 eventFields();
}
refresh=function(){originalRefresh();revisionRefresh()};
setTake=function(t){undoTake=null;originalSetTake(t);rebuildEvents();editStatus('Take ready for revision. Original JSON on disk is unchanged.');revisionRefresh()};
function commitRevision(candidate,label,remember,preferred=''){
 if(phase!=='idle')return false;
 // Canonical engine validates and renders before state changes. No mutation on a refused edit.
 let p,wav;try{p=render(candidate);wav=takeWav(p,[3,4]);}catch(e){editStatus('Revision refused: '+e.message);return false;}
 const old=take;importSerial++;originalSetTake(candidate);undoTake=remember?old:null;
 pcm=p;audioUrl=URL.createObjectURL(new Blob([wav],{type:'audio/wav'}));$('audio').src=audioUrl;
 rebuildEvents(preferred);editStatus(label+' · '+candidate.frames+' frames rendered. Press Play or export WAV/JSON.');revisionRefresh();originalRefresh();return true;
}
function action(fn,label,preferred=''){
 if(phase!=='idle')return;
 try{commitRevision(fn(),label,true,preferred)}catch(e){editStatus('Revision refused: '+e.message)}
}
function numberField(id){const v=$(id).value;if(String(v).trim()==='')throw Error('Enter a number');return Number(v)}
for(let i=0;i<library.length;i++){const o=document.createElement('option');o.value=String(i);o.textContent=library[i].name;$('revisionLibrarySelect').append(o)}
$('revisionLoad').onclick=()=>{if(phase==='idle')action(()=>cloneTake(library[Number($('revisionLibrarySelect').value)].take),'Library take loaded')};
$('revisionEvents').onchange=eventFields;
$('revisionApply').onclick=()=>{const id=$('revisionEvents').value;action(()=>{if(id==='')throw Error('Choose a macro event');return editMacro(take,Number(id),numberField('revisionFrame'),numberField('revisionValue'))},'Macro revised',id)};
$('revisionShift').onclick=()=>action(()=>transposeTake(take,numberField('revisionTranspose')),'Notes transposed',$('revisionEvents').value);
$('revisionRetime').onclick=()=>action(()=>tempoTake(take,numberField('revisionTempo')),'Tempo revised',$('revisionEvents').value);
$('revisionUndo').onclick=()=>{if(phase==='idle'&&undoTake)commitRevision(undoTake,'Previous take restored',false)};
rebuildEvents();revisionRefresh();
