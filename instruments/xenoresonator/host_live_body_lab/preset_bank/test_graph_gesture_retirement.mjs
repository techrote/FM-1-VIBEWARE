import assert from 'node:assert/strict';
import fs from 'node:fs';
function check(html){
 const els=new Map(), listeners=new Map(), messages=[];
 function el(tag='div'){return {tag,value:'0',children:[],style:{},classList:{remove(){},toggle(){}},append(...a){this.children.push(...a);for(const x of a)x.parentElement=this;},setAttribute(){},setPointerCapture(){},getBoundingClientRect(){return {left:0,top:0,width:100,height:100}},matches(){return false},focus(){},blur(){}};}
 const document={getElementById(id){if(!els.has(id)){const e=el();e.parentElement=el();if(id==='octave')e.value='60';els.set(id,e);}return els.get(id)},createElement:el,querySelectorAll(){return []},addEventListener(k,f){listeners.set(k,f)},hidden:false};
 const window={addEventListener(k,f){listeners.set(k,f)}};
 const sink={port:{postMessage(m){messages.push(structuredClone(m))}}};
 const script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
 const a=new Function('document','window','atob','sink',script+'\nnode=sink;return {graphField,graphAxis,factoryButtons,restorePerformanceSetup,capturePerformanceSetup,restoreUserPreparation,captureUserPreparation,networkBank,applyNetworkPreset,panic,reset,preset,presets,on,state:()=>({graphPointer,xyActive,links:links.slice(),bodies:structuredClone(bodies),held:[...held],pedal})};')(document,window,()=>'',sink);
 const f=a.graphField;let id=0;
 const fire=(k,p,x=20,y=20,button=0)=>f['on'+k]({pointerId:p,clientX:x,clientY:y,button,preventDefault(){}});
 const begin=()=>{const p=++id;fire('pointerdown',p);assert.equal(a.state().graphPointer,p,'fresh owner');return p;};
 const unchanged=(p)=>{const s=a.state(),n=messages.length;fire('pointermove',p,99,99);assert.deepEqual(a.state(),s,'stale graph move changes recalled state');assert.equal(messages.length,n,'stale graph move sends commands');};
 const retire=(name,fn)=>{const p=begin();fn();unchanged(p);assert.equal(a.state().graphPointer,null,name+' must retire graph owner');const q=begin();fire('lostpointercapture',p);assert.equal(a.state().graphPointer,q,'foreign capture loss');fire('pointerup',q);};
 for(const b of a.factoryButtons)retire(b.textContent,()=>b.onclick());
 retire('valid full restore',()=>assert(a.restorePerformanceSetup(JSON.stringify(a.capturePerformanceSetup()))));
 retire('valid preparation restore',()=>assert(a.restoreUserPreparation(JSON.stringify(a.captureUserPreparation()))));
 retire('network preset',()=>assert(a.applyNetworkPreset(a.networkBank[0])));
 retire('base preset',()=>a.preset(a.presets[0]));
 retire('panic',a.panic);retire('reset',a.reset);retire('blur',()=>listeners.get('blur')());retire('hidden',()=>{document.hidden=true;listeners.get('visibilitychange')();document.hidden=false});
 retire('octave',()=>document.getElementById('octave').onchange());
 let p=begin();a.on('key',0);document.getElementById('pedal').onclick();const s=a.state(),n=messages.length;
 assert.equal(a.restorePerformanceSetup('{}'),false);assert.equal(a.restoreUserPreparation('{}'),false);assert.deepEqual(a.state(),s);assert.equal(messages.length,n);
 fire('pointerdown',p+100,90,90);assert.equal(a.state().graphPointer,p);fire('pointermove',p,90,50);assert.deepEqual(a.state().held,s.held);assert.equal(a.state().pedal,s.pedal);fire('pointercancel',p);unchanged(p);
 for(const axis of ['contact','strength','damping']){a.graphAxis.value=axis;a.graphAxis.onchange();retire(axis+' recall',()=>a.factoryButtons[0].onclick());}
 console.log('Graph lifecycle PASS: factory recalls, preparation/setup, presets, panic/reset/blur/hidden/octave, invalid restore preservation, fresh ownership and all three axes (actual assembled JS; modeled DOM/port).');
}
const html=fs.readFileSync(process.argv[2],'utf8');
if(process.argv.includes('--expect-original-fail')){assert.throws(()=>check(html),/stale graph move changes recalled state/);console.log('Original stale graph move after factory recall reproduced.');}else check(html);
