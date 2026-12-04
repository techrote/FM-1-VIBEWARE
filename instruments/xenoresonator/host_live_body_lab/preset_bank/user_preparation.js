// Optional local performance snapshots; no storage, device telemetry or wire protocol.
const userPreparationFormat='vibeware.xeno.preparation';
const bodyFields=['material','interval','excitation','damping','coupling','contactA','contactB','pan'];
function captureUserPreparation(){
 return {format:userPreparationFormat,version:1,preparation:{name:'User preparation',bodies:bodies.map(b=>bodyFields.map(k=>b[k])),links:links.slice(),gain,velocity}};
}
function restoreUserPreparation(raw){
 if(typeof raw!=='string'||raw.length>4096||new TextEncoder().encode(raw).length>4096)return false;
 let s;try{s=JSON.parse(raw);}catch{return false;}
 if(!s||s.format!==userPreparationFormat||s.version!==1||!validNetworkPreset(s.preparation))return false;
 return applyNetworkPreset(s.preparation);
}
const userPanel=document.createElement('div');userPanel.className='panel';
const userHeading=document.createElement('h2');userHeading.textContent='Save / restore your preparation';
const userHelp=document.createElement('p');userHelp.className='small';userHelp.textContent='Capture all four bodies, six links, gain and velocity. Copy the JSON to a local UTF-8 text file (4096 bytes maximum); paste it here to restore. Restore clears active notes and pedal. No automatic storage or device writes.';
const userText=document.createElement('textarea');userText.rows=6;userText.maxLength=4096;userText.style.width='100%';userText.style.boxSizing='border-box';userText.placeholder='Preparation JSON';userText.setAttribute('aria-label','Preparation JSON');
const userControls=document.createElement('div');userControls.className='row';
const userCapture=document.createElement('button');userCapture.textContent='Capture current';
const userRestore=document.createElement('button');userRestore.textContent='Restore pasted JSON';
const userStatus=document.createElement('p');userStatus.className='small';userStatus.setAttribute('role','status');
userCapture.onclick=()=>{userText.value=JSON.stringify(captureUserPreparation(),null,2);userStatus.textContent='Captured. Copy this text to save your preparation.';};
userRestore.onclick=()=>{userStatus.textContent=restoreUserPreparation(userText.value)?'Preparation restored; active notes cleared.':'Invalid or unsupported preparation; nothing changed.';};
userControls.append(userCapture,userRestore);userPanel.append(userHeading,userHelp,userText,userControls,userStatus);$('presets').parentElement.append(userPanel);

// Complete local performance setup, separate from v1 preparation compatibility.
const performanceSetupFormat='vibeware.xeno.performance-setup';
function capturePerformanceSetup(){
 return {format:performanceSetupFormat,version:1,preparation:captureUserPreparation().preparation,ends:graphMorphEnds.map(a=>a.slice()),morph:+morphSlider.value,root:+chordRoot.value,inversion:+chordInversion.value,octave:+$('octave').value};
}
function restorePerformanceSetup(raw){
 if(typeof raw!=='string'||raw.length>4096||new TextEncoder().encode(raw).length>4096)return false;
 let s;try{s=JSON.parse(raw);}catch{return false;}
 const inRange=(v,lo,hi)=>Number.isInteger(v)&&v>=lo&&v<=hi;
 if(!s||s.format!==performanceSetupFormat||s.version!==1||!validNetworkPreset(s.preparation)||!Array.isArray(s.ends)||s.ends.length!==2||!s.ends.every(a=>Array.isArray(a)&&a.length===6&&a.every(v=>inRange(v,0,127)))||!inRange(s.morph,0,127)||!inRange(s.root,0,11)||!inRange(s.inversion,0,3)||![36,48,60,72].includes(s.octave))return false;
 // Restore is intentionally an idle/new-performance operation, like preparation recall.
 applyNetworkPreset(s.preparation);
 for(let i=0;i<2;i++){graphMorphEnds[i]=s.ends[i].slice();morphLabels[i].textContent=(i?'B: ':'A: ')+graphMorphEnds[i].join(' / ');}
 morphSlider.value=String(s.morph);morphReadout.textContent='Staged: '+s.morph+'/127 (apply to morph)';
 chordRoot.value=String(s.root);chordInversion.value=String(s.inversion);$('octave').value=String(s.octave);refreshKeys();return true;
}
const setupCapture=document.createElement('button');setupCapture.textContent='Capture full performance setup';
const setupRestore=document.createElement('button');setupRestore.textContent='Restore full setup';
setupCapture.onclick=()=>{userText.value=JSON.stringify(capturePerformanceSetup(),null,2);userStatus.textContent='Full setup captured: preparation, graph A/B, morph position and chord selectors.';};
setupRestore.onclick=()=>{userStatus.textContent=restorePerformanceSetup(userText.value)?'Setup restored; active notes cleared. Morph position staged, current graph preserved.':'Invalid or unsupported setup; nothing changed.';};
userControls.append(setupCapture,setupRestore);
userHelp.textContent+=' Full setup additionally stores both graph endpoints, morph position and chord root, inversion and octave. Restore clears notes; the saved current graph is restored independently of the staged morph slider.';
