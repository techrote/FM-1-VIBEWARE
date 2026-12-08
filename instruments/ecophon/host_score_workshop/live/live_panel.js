/* Injected into the existing offline Score Workshop. No transport or new DSP. */
(()=>{
const panel=document.createElement('section');panel.innerHTML=`<h2>Live ecological performance</h2><p>Start a resident 24 kHz stereo ecosystem. Change conditions while sound continues; feedback controls take effect on the next 100 ms ecology-control boundary. Stop disconnects the audio graph. This is host-local engine state, not FM-1 telemetry.</p><label>Seed <input id="ecoSeed" type="number" min="0" max="4294967295" value="991"></label><label>Initial regime <select id="ecoRegime"><option value="0">Shared</option><option value="1">Competition</option><option value="2">Seasonal</option></select></label><div id="ecoControls"></div><div id="ecoScenes"></div><button id="ecoStart">Start live</button><button id="ecoStop" disabled>Stop / silence</button><label><input id="ecoMute" type="checkbox"> Mute (ecology continues)</label><p id="ecoStatus" role="status">Stopped.</p><output id="ecoMetrics">No live state.</output>`;
document.querySelector('main').prepend(panel);
const get=id=>document.getElementById(id), labels=['Fertility','Sharing','Pressure','Target population','Feedback strength','Contraction','Stereo width'], max=[255,255,255,8,100,1,256], initial=[120,180,65,5,70,0,128];
const sliders=labels.map((label,i)=>{const row=document.createElement('label'),v=document.createElement('output'),s=document.createElement('input');s.type='range';s.min='0';s.max=String(max[i]);s.value=String(initial[i]);s.setAttribute('aria-label',label);v.textContent=s.value;row.append(label+' ',s,' ',v);get('ecoControls').append(row);s.oninput=()=>{retireGesture();v.textContent=s.value;send();};return {s,v};});
let ctx=null,node=null,generation=0,seq=0,inflight=0,last='',started=false,scoreSession=null;
const parseLiveScore=text=>(__SCORE_PARSER__)(text);
const values=()=>[...sliders.map(({s})=>Number(s.value)),Number(get('ecoMute').checked)];
function send(){if(!node||!started||inflight)return;const v=scoreSession?[Number(scoreTrim.value),Number(get('ecoMute').checked)]:values(),key=v.join(',');if(key===last)return;last=key;inflight=++seq;node.port.postMessage({kind:scoreSession?'score-expression':'controls',seq,values:v});}
function stop(message='Stopped.'){
  retireGesture();generation++;started=false;scoreSession=null;scoreStart.disabled=false;scoreTrim.disabled=true;inflight=0;last='';const n=node,c=ctx;node=null;ctx=null;
  if(n){n.port.onmessage=null;n.disconnect();}if(c)c.close().catch(()=>{});
  get('ecoStart').disabled=false;get('ecoStop').disabled=true;get('ecoSeed').disabled=false;get('ecoRegime').disabled=false;get('ecoMetrics').textContent='No live state.';get('ecoStatus').textContent=message;
}
for(const [name,scene] of Object.entries({'Shared garden':[210,235,40,8,100,0,256],'Sparse winter':[40,35,210,2,100,1,48],'Competitive reef':[160,75,155,4,65,0,220],'Open habitat':[130,130,100,5,0,0,128]})){
  const b=document.createElement('button');b.textContent=name;b.onclick=()=>{retireGesture();sliders.forEach(({s,v},i)=>{s.value=String(scene[i]);v.textContent=s.value;});send();};get('ecoScenes').append(b);
}
get('ecoMute').onchange=send;get('ecoStop').onclick=()=>stop();
get('ecoStart').onclick=()=>startLive(null);
async function startLive(score){
  if(ctx)return;const seed=score?score.seed:Number(get('ecoSeed').value),preset=score?score.preset:Number(get('ecoRegime').value);if((!score&&!get('ecoSeed').value)||!Number.isInteger(seed)||seed<0||seed>4294967295||!Number.isInteger(preset)||preset<0||preset>2){get('ecoStatus').textContent='Invalid seed or regime.';return;}
  retireGesture();scoreSession=score;scoreStart.disabled=true;scoreTrim.disabled=!score;scoreTrim.value='100';const g=++generation;get('ecoStart').disabled=true;get('ecoStop').disabled=false;get('ecoSeed').disabled=true;get('ecoRegime').disabled=true;get('ecoStatus').textContent='Starting audio…';let url;
  try{const c=new AudioContext({sampleRate:24000});ctx=c;if(c.sampleRate!==24000)throw Error('24 kHz context unavailable');await c.resume();if(g!==generation)return;
    const worklet64=__LIVE_WORKLET64__;const u=location.protocol==='file:'?'data:text/javascript;base64,'+worklet64:(url=URL.createObjectURL(new Blob([atob(worklet64)],{type:'text/javascript'})));await c.audioWorklet.addModule(u);if(g!==generation)return;
    const controls=score?[...score.events[0].slice(1),Number(get('ecoMute').checked)]:values();const n=new AudioWorkletNode(c,'eco-live',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{wasm,seed,preset,controls,score}});node=n;seq=0;inflight=0;last=(score?[100,controls[7]]:controls).join(',');
    n.onprocessorerror=()=>{if(g===generation)stop('Audio processor failed.');};n.port.onmessage=({data:m})=>{if(g!==generation)return;if(m.kind==='score-done'){stop('Score completed.');return;}if(m.kind==='fault'){stop('Engine fault.');return;}if(m.kind==='ack'&&m.seq===inflight){inflight=0;send();}if(m.kind==='metrics'&&Array.isArray(m.metrics)){const [pop,res,f,s,p,t,k,contract,muted,ticks,births,deaths]=m.metrics;get('ecoStatus').textContent=(score?'Score '+Math.min(score.blocks*0.1,m.frames/24000).toFixed(1)+' / '+(score.blocks*0.1).toFixed(1)+' s':'Live')+(muted?' · muted':' · actual engine');get('ecoMetrics').textContent=`Population ${pop}/8 · Resources ${res} · Applied fertility/sharing/pressure ${f}/${s}/${p} · Target ${t} · Feedback ${k}% · Contraction ${contract} · Births ${births} · Deaths ${deaths} · Tick ${ticks}`;n.port.postMessage({kind:'metrics-ack',frames:m.frames});}};
    n.connect(c.destination);started=true;send();
  }catch(e){if(g===generation)stop('Live unavailable: '+e.message);}finally{if(url)URL.revokeObjectURL(url);}
}
// Morph requested ecological controls without restarting the resident engine.
const blend=document.createElement('section'),blendTitle=document.createElement('h3');blendTitle.textContent='Live habitat blend';
const blendHelp=document.createElement('p');blendHelp.textContent='Blend two captured control states; seed, regime and mute stay unchanged. Contraction switches at 50%. The slider describes the last applied gesture, not engine telemetry.';
let ends=[[210,235,40,8,100,0,256],[40,35,210,2,100,1,48]];
const blendStatus=document.createElement('output'),blendRow=document.createElement('label'),blendSlider=document.createElement('input');
blendSlider.type='range';blendSlider.min='0';blendSlider.max='100';blendSlider.step='1';blendSlider.value='0';blendSlider.setAttribute('aria-label','Habitat blend percent');
const blendReadout=document.createElement('output');blendReadout.textContent='Not applied';blendRow.append('Habitat blend A → B ',blendSlider,' ',blendReadout);
function showEnds(){blendStatus.textContent='A: '+ends[0].join(' / ')+' · B: '+ends[1].join(' / ');}
function blendAt(t,feedback=100){
  if(![t,feedback].every(x=>Number.isInteger(x)&&x>=0&&x<=100))return;
  const v=ends[0].map((a,i)=>i===5?(t<50?a:ends[1][i]):Math.round((a*(100-t)+ends[1][i]*t)/100));
  v[4]=Math.round(v[4]*feedback/100);
  sliders.forEach(({s,v:out},i)=>{s.value=String(v[i]);out.textContent=s.value;});send();
  blendSlider.value=String(t);blendReadout.textContent='Last applied: '+t+'%'+(feedback===100?'':' · feedback trim '+feedback+'%');
}
blend.append(blendTitle,blendHelp);
for(const i of [0,1]){const b=document.createElement('button');b.textContent='Capture habitat '+(i?'B':'A');b.onclick=()=>{retireGesture();ends[i]=values().slice(0,7);showEnds();blendReadout.textContent='Endpoints changed; apply blend';};blend.append(b);}
const blendApply=document.createElement('button');blendApply.textContent='Apply habitat blend';blendApply.onclick=blendSlider.oninput=()=>{retireGesture();blendAt(Number(blendSlider.value));};
blend.append(blendStatus,blendRow,blendApply);showEnds();
// Two-axis local expression: one atomic requested-control update per gesture.
const expression=document.createElement('div'),expressionHelp=document.createElement('p'),field=document.createElement('div'),marker=document.createElement('span');
expressionHelp.textContent='Habitat expression: left A / right B; up restores the interpolated feedback strength, down attenuates it to zero. The marker shows the last gesture, not engine telemetry. The ordinary blend slider restores full interpolated feedback; keyboard users can use the blend and Feedback strength sliders. Setup JSON stores the blend position, not this temporary trim; score capture stores the actual requested controls.';
field.id='eco-habitat-expression';field.setAttribute('aria-label','Habitat blend and feedback expression');
field.setAttribute('style','position:relative;height:150px;touch-action:none;cursor:crosshair;border:1px solid #708c89;border-radius:8px;background:linear-gradient(135deg,#29354b,#326c57)');
const markerStyle='position:absolute;width:14px;height:14px;border-radius:50%;background:white;transform:translate(-50%,-50%);pointer-events:none';
marker.setAttribute('style',markerStyle+';display:none');
field.append(marker);expression.append(expressionHelp,field);blend.append(expression);
let pointer=null;
function retireGesture(){
  const id=pointer;pointer=null;
  if(id!==null&&field.hasPointerCapture?.(id))field.releasePointerCapture(id);
}
function gesturePoint(e){
  const b=field.getBoundingClientRect();
  if(![b.left,b.top,b.width,b.height,e.clientX,e.clientY].every(Number.isFinite)||!(b.width>0&&b.height>0))return null;
  const quant=x=>Math.round(Math.max(0,Math.min(1,x))*100);
  return [quant((e.clientX-b.left)/b.width),quant(1-(e.clientY-b.top)/b.height)];
}
function gesture(point){
  const [t,f]=point;blendAt(t,f);marker.setAttribute('style',markerStyle+';left:'+t+'%;top:'+(100-f)+'%');
}
field.onpointerdown=e=>{
  if(pointer!==null||e.button!==0)return;
  const point=gesturePoint(e);if(!point)return;
  e.preventDefault();field.setPointerCapture(e.pointerId);pointer=e.pointerId;gesture(point);
};
field.onpointermove=e=>{if(e.pointerId===pointer){const point=gesturePoint(e);if(point)gesture(point);}};
field.onpointerup=field.onpointercancel=e=>{if(e.pointerId===pointer)retireGesture();};
field.onlostpointercapture=e=>{if(e.pointerId===pointer)pointer=null;};
window.addEventListener('blur',retireGesture);
document.addEventListener?.('visibilitychange',()=>{if(document.hidden)retireGesture();});

// Factory performance preparations: local controls, never a transport or telemetry change.
const factory=document.createElement('div'),factoryHelp=document.createElement('p'),factoryStatus=document.createElement('output');
factoryHelp.textContent='Factory preparations recall both endpoints and apply A. While stopped they also select the authored seed and regime; while starting or live they preserve the current session, seed, regime and mute.';
factory.append(factoryHelp);
for(const [name,seed,regime,a,b] of [
  ['Reef Lanterns',2817,1,[160,75,155,4,65,0,220],[235,185,45,8,92,0,256]],
  ['Winter Migration',1729,2,[40,35,210,2,100,1,48],[210,235,40,8,100,0,256]],
  ['Quiet Mycelium',5541,0,[145,205,65,6,0,0,96],[190,155,95,7,100,0,240]]
]){
  const button=document.createElement('button');button.textContent=name;button.onclick=()=>{
    retireGesture();ends=[a.slice(),b.slice()];if(!ctx){get('ecoSeed').value=String(seed);get('ecoRegime').value=String(regime);}
    showEnds();blendAt(0);factoryStatus.textContent=name+(ctx?' · current session retained':' · authored seed and regime selected');
  };factory.append(button);
}
factory.append(factoryStatus);blend.append(factory);
// Portable user preparations: explicit JSON, no storage, telemetry, or transport.
const userSetup=document.createElement('section'),userHelp=document.createElement('p'),setupText=document.createElement('textarea'),setupStatus=document.createElement('output');
userHelp.textContent='Save or restore both custom habitats and a blend position using JSON. Copy the text to keep it. Recall while stopped also restores seed and regime; live recall preserves the session and mute. The position describes the blend, not subsequent manual slider edits.';
setupText.rows=5;setupText.setAttribute('aria-label','User habitat setup JSON');
const exportSetup=document.createElement('button'),importSetup=document.createElement('button');
exportSetup.textContent='Export habitat setup';importSetup.textContent='Import habitat setup';
function validSetup(o){
  const integer=(n,hi)=>Number.isInteger(n)&&n>=0&&n<=hi;
  return o!==null&&typeof o==='object'&&!Array.isArray(o)&&Object.keys(o).sort().join(',')==='a,b,blend,regime,seed,version'&&o.version===1&&integer(o.seed,4294967295)&&integer(o.regime,2)&&integer(o.blend,100)&&[o.a,o.b].every(v=>Array.isArray(v)&&v.length===7&&v.every((n,i)=>integer(n,max[i])));
}
exportSetup.onclick=()=>{
  const o={version:1,seed:Number(get('ecoSeed').value),regime:Number(get('ecoRegime').value),a:ends[0].slice(),b:ends[1].slice(),blend:Number(blendSlider.value)};
  if(!get('ecoSeed').value||!validSetup(o)){setupStatus.textContent='Invalid setup; export refused.';return;}
  setupText.value=JSON.stringify(o,null,2);setupStatus.textContent='Setup exported; copy JSON to retain it.';
};
importSetup.onclick=()=>{
  let o;try{if(setupText.value.length>2048)throw Error();o=JSON.parse(setupText.value);if(!validSetup(o))throw Error();}
  catch{setupStatus.textContent='Invalid setup; nothing changed.';return;}
  retireGesture();ends=[o.a.slice(),o.b.slice()];if(!ctx){get('ecoSeed').value=String(o.seed);get('ecoRegime').value=String(o.regime);}
  showEnds();blendAt(o.blend);setupStatus.textContent=ctx?'Setup restored; current session retained.':'Setup restored; seed and regime selected.';
};
userSetup.append(userHelp,setupText,exportSetup,importSetup,setupStatus);factory.append(userSetup);



// Compose from the live control surface without changing the running engine.
const sketch=document.createElement('section'), heading=document.createElement('h3');heading.textContent='Compose from live scenes';
const help=document.createElement('p');help.textContent='Capture requested controls at explicit 100 ms score positions, not live audio or measured engine state. Mute is not part of the score. Sending replaces the offline editor only.';
const input=(name,min,max,val)=>{const row=document.createElement('label'),s=document.createElement('input');s.type='number';s.min=String(min);s.max=String(max);s.step='1';s.value=String(val);row.append(name+' ',s);sketch.append(row);return s;};
const buttons=document.createElement('div'), preview=document.createElement('pre'), result=document.createElement('p');result.setAttribute('role','status');
let draft=null;
const integer=(s,min,max)=>s.value.trim()!==''&&Number.isInteger(Number(s.value))&&Number(s.value)>=min&&Number(s.value)<=max;
const capture=()=>values().slice(0,7);
const show=()=>{preview.textContent=draft?draft.events.map(e=>e.join(' ')).join('\n'):'No sketch yet.';};
const action=(name,fn)=>{const b=document.createElement('button');b.textContent=name;b.onclick=fn;buttons.append(b);};
sketch.append(heading,help);
const duration=input('Duration (100 ms blocks)',1,6000,320), position=input('Scene position (100 ms blocks)',0,5999,40);
action('Start new sketch',()=>{
  if(!integer(get('ecoSeed'),0,4294967295)||!integer(get('ecoRegime'),0,2)){result.textContent='Invalid seed or regime.';return;}
  draft={seed:Number(get('ecoSeed').value),preset:Number(get('ecoRegime').value),events:[[0,...capture()]]};show();result.textContent='New sketch; initial scene captured.';
});
action('Capture scene at position',()=>{
  if(!draft||!integer(position,0,5999)){result.textContent='Start a sketch and enter a valid position.';return;}
  const b=Number(position.value),i=draft.events.findIndex(e=>e[0]===b);
  if(i<0&&draft.events.length>=256){result.textContent='256-event limit reached.';return;}
  const e=[b,...capture()];if(i>=0)draft.events[i]=e;else draft.events.push(e);draft.events.sort((a,b)=>a[0]-b[0]);show();result.textContent='Scene captured at block '+b+'.';
});
action('Send sketch to offline editor',()=>{
  if(!draft||!integer(duration,1,6000)||Number(duration.value)<=draft.events.at(-1)[0]){result.textContent='Duration must exceed the last scene position.';return;}
  setScore([ [draft.seed,draft.preset,Number(duration.value)],...draft.events].map(e=>e.join(' ')).join('\n')+'\n');result.textContent='Score transferred. Render or save it in the offline editor.';
});
action('Load score from offline editor',()=>{
  try{
    const parse=parseLiveScore;
    const score=parse(get('score').value);
    draft={seed:score.seed,preset:score.preset,events:score.events};duration.value=String(score.blocks);position.value='0';show();
    result.textContent=`Loaded ${draft.events.length} scenes (seed ${draft.seed}, regime ${draft.preset}). Live state unchanged.`;
  }catch(e){result.textContent='Score not loaded: '+e.message;}
});
function selectedScene(){
  if(!draft||!integer(position,0,5999))return null;
  return draft.events.find(e=>e[0]===Number(position.value))||null;
}
action('Apply scene at position to live controls',()=>{
  const e=selectedScene();if(!e){result.textContent='No scene at that exact position.';return;}
  retireGesture();sliders.forEach(({s,v},i)=>{s.value=String(e[i+1]);v.textContent=s.value;});send();
  result.textContent='Scene applied to requested controls; current seed, regime and mute unchanged.';
});
action('Delete scene at position',()=>{
  const e=selectedScene();if(!e||e[0]===0){result.textContent='Select an existing noninitial scene to delete.';return;}
  draft.events.splice(draft.events.indexOf(e),1);show();result.textContent='Scene deleted from sketch only.';
});
sketch.append(buttons,preview,result);show();
const transport=document.createElement('section'),scoreStart=document.createElement('button'),scoreTrim=document.createElement('input'),scoreReadout=document.createElement('output'),scoreHelp=document.createElement('p');
scoreHelp.textContent='Play the current offline score on the same live engine, with exact scene timing. Feedback trim and mute work live; habitat sliders and XY prepare the next manual session only. Stop ends playback immediately. Starting again resets to the score seed.';
scoreStart.textContent='Play editor score live';scoreTrim.type='range';scoreTrim.min='0';scoreTrim.max='100';scoreTrim.value='100';scoreTrim.disabled=true;scoreTrim.setAttribute('aria-label','Live score feedback trim');scoreReadout.textContent='100%';
scoreTrim.oninput=()=>{scoreReadout.textContent=scoreTrim.value+'%';send();};
scoreStart.onclick=()=>{if(ctx)return;try{const score=parseLiveScore(get('score').value);scoreReadout.textContent='100%';return startLive(score);}catch(e){get('ecoStatus').textContent='Score not started: '+e.message;}};
const trimRow=document.createElement('label');trimRow.append('Score feedback trim ',scoreTrim,' ',scoreReadout);transport.append(scoreHelp,scoreStart,trimRow);panel.append(transport);panel.append(blend);panel.append(sketch);
window.addEventListener('pagehide',()=>stop());
})();
