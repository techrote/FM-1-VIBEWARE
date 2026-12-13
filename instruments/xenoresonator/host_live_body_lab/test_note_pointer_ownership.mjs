// Executes the shipped template's actual note-handler and note-ownership code with modeled DOM events.
// Does not qualify real browser event delivery, audio, or hardware.
import {readFileSync} from 'node:fs';
function checkTemplate(template) {
  const lines=template.split("\n");
  const logic=lines.find(x=>x.startsWith("const codes="));
  const handlers=lines.find(x=>x.startsWith("for(let i=0;i<12;i++)"));
  if(!logic||!handlers)throw Error("missing exact source anchors");
  const prelude="const messages=[];let held=new Map(),velocity=105,node={};const keys={children:[],append(b){this.children.push(b)}};const octave={value:60};const document={createElement(){return {classList:{toggle(){}},captures:0,setPointerCapture(){this.captures++;if(this.failCapture)throw Error('capture');}}}};const $=id=>id==='keys'?keys:octave;function send(x){messages.push(...x);}";
  const make=new Function(prelude+"\n"+logic+"\n"+handlers+"\nreturn {keys:keys.children,messages,held,off,on,disable(){node=null}};");
  const cases=[];
  const ev=(id,button=0,buttons=1,pointerType="mouse")=>({pointerId:id,button,buttons,pointerType,preventDefault(){}});
  const check=b=>{if(!b)throw Error("predicate failed")};
  const test=(name,fn)=>{try{fn(make());cases.push({name,pass:true})}catch(e){cases.push({name,pass:false,error:String(e)})}};
  const events=s=>s.messages.map(x=>x[0]).join(",");
  test("ordinary primary note and release",s=>{s.keys[0].onpointerdown(ev(1));s.keys[0].onpointerup(ev(1,0,0));check(events(s)==="0,1"&&s.messages[1][2]===60&&s.held.size===0)});
  test("secondary and middle buttons do not strike or capture",s=>{for(const [b,m] of [[2,2],[1,4]])s.keys[0].onpointerdown(ev(1,b,m));check(!s.messages.length&&!s.held.size&&!s.keys[0].captures)});
  for(const type of ["mouse","pen"]){
    test(type+" primary release during secondary hold",s=>{s.keys[0].onpointerdown(ev(1,0,1,type));s.keys[0].onpointermove?.(ev(1,-1,2,type));check(events(s)==="0,1"&&s.held.size===0);s.keys[0].onpointerup(ev(1,2,0,type));check(s.messages.length===2)});
    test(type+" primary remains held during secondary press",s=>{s.keys[0].onpointerdown(ev(1,0,1,type));s.keys[0].onpointermove?.(ev(1,-1,3,type));check(events(s)==="0"&&s.held.size===1)});
  }
  test("independent touch notes",s=>{s.keys[0].onpointerdown(ev(4,0,1,"touch"));s.keys[4].onpointerdown(ev(5,0,1,"touch"));s.keys[0].onpointercancel(ev(4,0,0,"touch"));check(s.held.size===1&&events(s)==="0,0,1");s.keys[4].onlostpointercapture(ev(5,0,0,"touch"));check(s.held.size===0&&s.messages[3][2]===64)});
  test("shared keyboard and pointer note ownership",s=>{s.on("KeyA",0);s.keys[0].onpointerdown(ev(1));s.keys[0].onpointermove?.(ev(1,-1,2));check(s.held.size===1&&s.messages.length===1);s.off("KeyA");check(events(s)==="0,1"&&s.held.size===0)});
  test("capture refusal does not throw or strike",s=>{s.keys[0].failCapture=true;s.keys[0].onpointerdown(ev(1));check(!s.messages.length&&!s.held.size)});
  test("inactive audio does not capture",s=>{s.disable();s.keys[0].onpointerdown(ev(1));check(!s.messages.length&&!s.held.size&&!s.keys[0].captures)});
  test("duplicate pointer cannot acquire another key",s=>{s.keys[0].onpointerdown(ev(1));s.keys[3].onpointerdown(ev(1));check(s.held.get("p1")===60&&events(s)==="0"&&!s.keys[3].captures)});
  test("pointer cancel plus capture loss releases once",s=>{s.keys[0].onpointerdown(ev(1));s.keys[0].onpointercancel(ev(1,0,0));s.keys[0].onlostpointercapture(ev(1,0,0));check(events(s)==="0,1"&&s.held.size===0)});
  return cases;
}
const file=process.argv[2]??new URL('./Live.template.html',import.meta.url);
const cases=checkTemplate(readFileSync(file,'utf8'));
console.log(JSON.stringify(cases,null,2));
if(cases.some(x=>!x.pass))process.exitCode=1;
