// Instrument-local extension of the frozen Body Lab UI; no wire semantics.
const networkBank=__BANK__;
function validNetworkPreset(p){
 const bounded=(v,l,h)=>Number.isInteger(v)&&v>=l&&v<=h;
 const ranges=[[0,3],[-12,12],[0,127],[0,127],[0,127],[0,127],[0,127],[0,256]];
 return !!p&&typeof p.name==='string'&&Array.isArray(p.bodies)&&p.bodies.length===4&&p.bodies.every(b=>Array.isArray(b)&&b.length===8&&b.every((v,i)=>bounded(v,...ranges[i])))&&Array.isArray(p.links)&&p.links.length===6&&p.links.every(v=>bounded(v,0,127))&&bounded(p.gain,0,2048)&&bounded(p.velocity,1,127);
}
function applyNetworkPreset(p){
 if(!validNetworkPreset(p))return false;
 panic();
 bodies=p.bodies.map(([material,interval,excitation,damping,coupling,contactA,contactB,pan])=>({material,interval,excitation,damping,coupling,contactA,contactB,pan}));
 links=p.links.slice();bridge=Math.round(links.reduce((a,b)=>a+b,0)/6);gain=p.gain;velocity=p.velocity;
 reset();refresh();return true;
}
for(const p of networkBank){const b=document.createElement('button');b.textContent=p.name;b.title=p.description;b.onclick=()=>applyNetworkPreset(p);$('presets').append(b);}

// Live graph morph: capture link weights only; never reset or reassign voices.
const graphMorphEnds=[topologyPresets[1][1].slice(),topologyPresets[3][1].slice()];
function graphMorphAt(t){
 if(!Number.isInteger(t)||t<0||t>127)return false;
 const v=graphMorphEnds[0].map((a,k)=>Math.round((a*(127-t)+graphMorphEnds[1][k]*t)/127));
 if(v.some((x,k)=>x!==links[k]))setLinks(v);
 return true;
}
const morphPanel=document.createElement('div');morphPanel.className='panel';
const morphTitle=document.createElement('h2');morphTitle.textContent='Live graph morph';
const morphHelp=document.createElement('p');morphHelp.className='small';morphHelp.textContent='Capture two resonance networks, then sweep between them while playing. Only the six links change; notes, pedal and materials stay intact. Manual graph edits or presets can replace the last morph. Captures are session-local.';
const morphControls=document.createElement('div');morphControls.className='row';
const morphLabels=[];
for(let i=0;i<2;i++){
 const b=document.createElement('button');b.textContent='Capture '+(i?'B':'A');
 const label=document.createElement('span');label.className='small';morphLabels.push(label);
 label.textContent=(i?'B: ':'A: ')+graphMorphEnds[i].join(' / ');
 b.onclick=()=>{graphMorphEnds[i]=links.slice();label.textContent=(i?'B: ':'A: ')+graphMorphEnds[i].join(' / ');};
 morphControls.append(b,label);
}
const morphSlider=document.createElement('input');morphSlider.type='range';morphSlider.min=0;morphSlider.max=127;morphSlider.step=1;morphSlider.value=0;morphSlider.setAttribute('aria-label','Resonance network morph A to B');
const morphReadout=document.createElement('b');morphReadout.textContent='A → B';
const morphApply=document.createElement('button');morphApply.textContent='Apply morph';
function applyGraphMorph(){const t=Number(morphSlider.value);if(graphMorphAt(t))morphReadout.textContent='Last applied: '+t+'/127';}
morphSlider.oninput=applyGraphMorph;morphApply.onclick=applyGraphMorph;
const morphRange=document.createElement('label');morphRange.className='ctl';morphRange.append(morphReadout,morphSlider);
morphPanel.append(morphTitle,morphHelp,morphControls,morphRange,morphApply);$('topologies').parentElement.append(morphPanel);

// Two-dimensional expression without flattening the captured resonance network.
// One bounded message applies both axes at the same worklet command boundary.
const graphField=document.createElement('div'),graphDot=document.createElement('span'),graphStatus=document.createElement('p');
graphField.id='graph-expression';graphField.style.cssText='position:relative;height:150px;touch-action:none;cursor:crosshair;border:1px solid #5a7582;border-radius:8px;background:linear-gradient(135deg,#233149,#426b62)';
graphField.setAttribute('aria-label','Graph morph and contact expression field');
graphDot.style.cssText='position:absolute;display:none;width:14px;height:14px;background:white;border-radius:50%;transform:translate(-50%,-50%);pointer-events:none';
graphStatus.className='small';graphStatus.textContent='Drag: left A / right B; up increases contact A for the selected body or all bodies. Marker shows last gesture, not live state. Keyboard: use the morph and Contact A sliders.';
graphField.append(graphDot);morphPanel.append(graphStatus,graphField);
function graphExpressionAt(t,c,key="contactA"){
 if(!["contactA","damping"].includes(key)||![t,c].every(v=>Number.isInteger(v)&&v>=0&&v<=127))return false;
 const v=graphMorphEnds[0].map((a,k)=>Math.round((a*(127-t)+graphMorphEnds[1][k]*t)/127)),rows=[];
 if(v.some((x,k)=>x!==links[k])){links=v;bridge=Math.round(v.reduce((a,b)=>a+b,0)/6);rows.push(...linkRows());}
 for(let i=0;i<4;i++)if((slot<0||slot===i)&&bodies[i][key]!==c){const b=bodies[i];b[key]=c;rows.push(key==="damping"?[7,i,b.excitation,b.damping,b.coupling]:[6,i,0,c,0]);}
 if(rows.length)send(rows);
 morphSlider.value=String(t);morphReadout.textContent='Last applied: '+t+'/127';refresh();
 graphDot.style.display='block';graphDot.style.left=t/127*100+'%';graphDot.style.top=(1-c/127)*100+'%';return true;
}
// Alternate axis: scale the interpolated six-link shape without touching body preparation.
const graphAxis=document.createElement('select');graphAxis.setAttribute('aria-label','Graph expression vertical axis');
for(const [value,label] of [['contact','Contact A'],['strength','Network strength'],['damping','Damping']]){const o=document.createElement('option');o.value=value;o.textContent=label;graphAxis.append(o);}graphAxis.value='contact';
const strengthSlider=document.createElement('input');strengthSlider.type='range';strengthSlider.min=0;strengthSlider.max=127;strengthSlider.step=1;strengthSlider.value=127;strengthSlider.setAttribute('aria-label','Network strength');
const strengthLabel=document.createElement('label');strengthLabel.className='ctl';strengthLabel.textContent='Apply network strength at staged morph position';strengthLabel.append(strengthSlider);
const axisRow=document.createElement('label');axisRow.textContent='Vertical axis ';axisRow.append(graphAxis);morphPanel.append(axisRow,strengthLabel);
function graphStrengthAt(t,c){
 if(![t,c].every(v=>Number.isInteger(v)&&v>=0&&v<=127))return false;
 const v=graphMorphEnds[0].map((a,k)=>Math.round(Math.round((a*(127-t)+graphMorphEnds[1][k]*t)/127)*c/127));
 if(v.some((x,k)=>x!==links[k]))setLinks(v);
 morphSlider.value=String(t);strengthSlider.value=String(c);morphReadout.textContent='Last applied: '+t+'/127 × '+c+'/127';
 if(graphAxis.value==='strength'){graphDot.style.display='block';graphDot.style.left=t/127*100+'%';graphDot.style.top=(1-c/127)*100+'%';}else graphDot.style.display='none';
 return true;
}
strengthSlider.oninput=()=>graphStrengthAt(+morphSlider.value,+strengthSlider.value);
let graphPointer=null;
graphAxis.onchange=()=>{graphPointer=null;graphDot.style.display='none';graphStatus.textContent=graphAxis.value==='strength'?'Drag: left A / right B; up increases the six-link network strength. Zero isolates bodies; full strength restores the interpolated shape. Marker shows last gesture. Keyboard: use morph position then Network strength. The ordinary morph slider and Contact A field apply full-strength links; strength is a staged gesture, not a persistent multiplier.':graphAxis.value==='damping'?'Drag: left A / right B; up increases damping of the selected body or all bodies. Low damping lets resonances ring; high damping suppresses them. Keyboard: use the morph and Damping sliders. Marker shows last gesture.':'Drag: left A / right B; up increases contact A for the selected body or all bodies. Marker shows last gesture, not live state. Keyboard: use the morph and Contact A sliders.';};
function graphGesture(e){const b=graphField.getBoundingClientRect();if(!(b.width>0&&b.height>0))return;const quant=v=>Math.round(Math.max(0,Math.min(1,v))*127);const t=quant((e.clientX-b.left)/b.width),c=quant(1-(e.clientY-b.top)/b.height);if(graphAxis.value==='strength')graphStrengthAt(t,c);else graphExpressionAt(t,c,graphAxis.value==='damping'?'damping':'contactA');}
graphField.onpointerdown=e=>{if(graphPointer!==null||e.button!==0)return;e.preventDefault();graphField.setPointerCapture(e.pointerId);graphPointer=e.pointerId;graphGesture(e);};
graphField.onpointermove=e=>{if(e.pointerId===graphPointer)graphGesture(e);};
graphField.onpointerup=graphField.onpointercancel=graphField.onlostpointercapture=e=>{if(e.pointerId===graphPointer)graphPointer=null;};

// Momentary chord pads share the normal key ownership and pedal lifecycle.
const chordShapes=[['Major 7',[0,4,7,11]],['Minor 7',[0,3,7,10]],['Sus 7',[0,5,7,10]],['Quartal',[0,5,10,15]],['Open fifth',[0,7,12]]];
const chordPanel=document.createElement('div');chordPanel.className='panel';
const chordTitle=document.createElement('h2');chordTitle.textContent='Performance chord pads';
const chordHelp=document.createElement('p');chordHelp.className='small';chordHelp.textContent='Hold a pad to play its voicing; release to let it decay or hold with the pedal. Use the root and inversion selectors, then morph the resonance network. Four-voice limit and normal voice stealing apply. Hold number keys 1–5 (top row) to play the five pads while dragging the expression field.';
const chordRow=document.createElement('div');chordRow.className='row';
function chordSelect(label,values){const wrap=document.createElement('label'),s=document.createElement('select');const t=document.createElement('span');t.textContent=label+' ';wrap.append(t,s);for(const [i,name] of values.entries()){const o=document.createElement('option');o.value=String(i);o.textContent=name;s.append(o);}s.value='0';chordRow.append(wrap);return s;}
const chordRoot=chordSelect('Root',names),chordInversion=chordSelect('Inversion',['Root','First','Second','Third']);
function chordOffsets(shape,root,inversion,octave){
 if(!Number.isInteger(root)||root<0||root>11||!Number.isInteger(inversion)||inversion<0||inversion>3||![36,48,60,72].includes(octave))return null;
 const v=shape.slice(),n=inversion%v.length;
 for(let i=0;i<n;i++){let x=v.shift()+12;while(x<=v[v.length-1])x+=12;v.push(x);}
 const notes=v.map(x=>octave+root+x);while(Math.max(...notes)>84)for(let i=0;i<notes.length;i++)notes[i]-=12;
 return notes.map(x=>x-octave);
}
function chordRelease(owner){for(const k of [...held.keys()])if(typeof k==='string'&&k.startsWith(owner+':'))off(k);}
function chordPress(owner,shape){
 if(!node||[...held.keys()].some(k=>typeof k==='string'&&k.startsWith(owner+':')))return;
 const offsets=chordOffsets(shape,+chordRoot.value,+chordInversion.value,+$('octave').value);if(!offsets)return;
 offsets.forEach((x,i)=>on(owner+':'+i,x));
}
const chordButtons=[];
for(const [i,[label,shape]] of chordShapes.entries()){
 const b=document.createElement('button');b.textContent=label;b.type='button';
 const keyOwner=code=>'chord-key-'+i+'-'+code;
 b.onpointerdown=e=>{e.preventDefault();b.setPointerCapture(e.pointerId);chordPress('chord-pointer-'+i+'-'+e.pointerId,shape);};
 const release=e=>chordRelease('chord-pointer-'+i+'-'+e.pointerId);
 b.onpointerup=release;b.onpointercancel=release;b.onlostpointercapture=release;
 b.onkeydown=e=>{if(e.code==='Enter'||(e.code==='Space'&&!spaceOwned)){e.preventDefault();e.stopPropagation();if(!e.repeat)chordPress(keyOwner(e.code),shape);}};
 b.onkeyup=e=>{if(e.code==='Enter'||(e.code==='Space'&&!spaceOwned)){e.preventDefault();e.stopPropagation();chordRelease(keyOwner(e.code));}};
 b.onblur=()=>{chordRelease(keyOwner('Enter'));chordRelease(keyOwner('Space'));};
 chordButtons.push(b);chordRow.append(b);
}
chordPanel.append(chordTitle,chordHelp,chordRow);$('keys').parentElement.append(chordPanel);

// Momentary number-row chords use the existing per-note ownership contract.
function shortcutIndex(code){return /^Digit[1-5]$/.test(code)?Number(code.slice(-1))-1:-1;}
window.addEventListener('keydown',e=>{
 const i=shortcutIndex(e.code);
 if(i<0||!node||ignoresPerformanceKey(e))return;
 e.preventDefault();if(!e.repeat)chordPress('chord-shortcut-'+i,chordShapes[i][1]);
});
window.addEventListener('keyup',e=>{
 const i=shortcutIndex(e.code);if(i>=0)chordRelease('chord-shortcut-'+i);
});
