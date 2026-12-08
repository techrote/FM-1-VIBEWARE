import assert from 'node:assert/strict';
import fs from 'node:fs';
import {fileURLToPath} from 'node:url';
function check(html,assert){
 const script=html.match(/<script>([\s\S]*?)<\/script>/)[1].replaceAll('__WASM__','').replaceAll('__WORKLET__','');
 const els=new Map(),listeners=new Map(),messages=[],captures=[];
 let rect={left:0,top:0,width:100,height:100};
 function element(tag='div'){return {tag,value:tag==='select'?'60':'0',children:[],style:{},classList:{remove(){},toggle(){}},append(...x){this.children.push(...x)},matches(q){return q.split(',').includes(tag)},focus(){},blur(){},getBoundingClientRect(){return rect},setPointerCapture(id){captures.push(id)}};}
 const document={getElementById(id){if(!els.has(id))els.set(id,element(id==='octave'?'select':id==='pedal'?'button':'div'));return els.get(id)},createElement:element,querySelectorAll:()=>[],addEventListener:(k,f)=>listeners.set(k,f),hidden:false};
 const sink={port:{postMessage(m){messages.push(JSON.parse(JSON.stringify(m)))}}};
 const window={addEventListener:(k,f)=>listeners.set(k,f)};
 const api=new Function('document','window','atob','Uint8Array','sink',script+'\nnode=sink;sync();return {state:()=>({xyActive,bridge,links:links.slice(),contacts:bodies.map(b=>b.contactA),held:[...held],pedal}),panic,reset,on,off};')(document,window,()=>'',Uint8Array,sink);
 const field=document.getElementById('xy');
 function fire(kind,id,x=50,y=75,button=0){const fn=field['on'+kind];if(fn)fn({pointerId:id,clientX:x,clientY:y,button,preventDefault(){}});}
 function same(a,b,msg){assert(JSON.stringify(a)===JSON.stringify(b),msg);}
 function noChange(kind,id,x=10,y=10,button=0,msg='unexpected command'){const n=messages.length,s=api.state(),c=captures.length;fire(kind,id,x,y,button);same(api.state(),s,msg);assert(messages.length===n&&captures.length===c,msg);}
 api.on('key',0);document.getElementById('pedal').onclick();messages.length=0;
 fire('pointerdown',11);
 const first=api.state();assert(first.xyActive===11&&first.bridge===64&&first.contacts.every(x=>x===32),'first owner coordinates');
 same(messages.flatMap(m=>m.events||[]),[[9,-1,64,0,0],[6,0,0,32,0],[6,1,0,32,0],[6,2,0,32,0],[6,3,0,32,0]],'existing uniform bridge/contact command mapping');
 noChange('pointerdown',22,90,10,0,'competing pointer steals expression');
 noChange('pointermove',22);fire('lostpointercapture',22);assert(api.state().xyActive===11,'foreign lost capture retires owner');
 fire('pointermove',11,100,0);assert(api.state().bridge===127&&api.state().contacts.every(x=>x===127),'owner move after foreign loss');
 same(api.state().held,first.held,'held notes preserved');assert(api.state().pedal,'pedal preserved');
 fire('pointerup',11);assert(api.state().xyActive===null,'owner up retires');noChange('pointermove',11);
 noChange('pointerdown',33,10,10,2,'secondary button changes expression');
 fire('pointerdown',44,0,100);assert(api.state().xyActive===44,'new owner');
 fire('pointercancel',11);assert(api.state().xyActive===44,'stale cancel does not retire new owner');
 fire('pointercancel',44);noChange('pointermove',44);
 fire('pointerdown',55);api.panic();assert(api.state().xyActive===null,'panic retires gesture');noChange('pointermove',55);
 fire('pointerdown',66);api.reset();assert(api.state().xyActive===null,'reset retires gesture');noChange('pointermove',66);
 fire('pointerdown',77);listeners.get('blur')();assert(api.state().xyActive===null,'blur retires gesture');
 fire('pointerdown',88);document.hidden=true;listeners.get('visibilitychange')();assert(api.state().xyActive===null,'hidden retires gesture');
 rect={left:0,top:0,width:0,height:0};const n=messages.length;fire('pointerdown',99);fire('pointermove',99);assert(messages.length===n,'zero geometry must not emit commands');fire('pointerup',99);
 rect={left:0,top:0,width:100,height:100};fire('pointerdown',100);noChange('pointermove',100,NaN,50,0,'nonfinite coordinate emits commands');fire('pointerup',100);
 return 'uniform XY single ownership, foreign/stale capture loss, cancel/up, secondary button, panic/reset/blur/hidden, invalid geometry and held-note/pedal preservation PASS (actual template JS, modeled DOM/port)';
}
const html=fs.readFileSync(process.argv[2]||fileURLToPath(new URL('./Live.template.html',import.meta.url)),'utf8');
if(process.argv.includes('--expect-original-fail')){assert.throws(()=>check(html,assert),/competing pointer steals expression/);console.log('original competing-pointer defect reproduced');}else console.log(check(html,assert));
