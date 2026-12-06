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

// Authored factory setups: complete snapshots, not live note or gesture automation.
const factoryPerformanceSetups=[{"format":"vibeware.xeno.performance-setup","version":1,"preparation":{"name":"Amber Estuary","bodies":[[2,7,64,0,95,35,42,12],[0,12,58,3,83,35,60,88],[2,-5,72,0,100,35,50,168],[1,0,80,8,72,35,30,244]],"links":[105,0,0,92,0,116],"gain":1536,"velocity":90},"ends":[[105,0,0,92,0,116],[20,115,35,15,112,70]],"morph":0,"root":0,"inversion":1,"octave":48},{"format":"vibeware.xeno.performance-setup","version":1,"preparation":{"name":"Obsidian Bell Arcade","bodies":[[2,0,104,4,94,12,14,128],[1,-12,60,12,62,12,25,16],[0,7,68,8,70,12,32,240],[3,12,88,37,40,12,4,178]],"links":[127,94,72,0,0,0],"gain":1280,"velocity":100},"ends":[[127,94,72,0,0,0],[0,0,105,110,0,80]],"morph":0,"root":2,"inversion":0,"octave":48},{"format":"vibeware.xeno.performance-setup","version":1,"preparation":{"name":"Silver Tidal Loom","bodies":[[0,12,90,6,82,44,35,0],[2,7,80,0,96,44,42,256],[1,-5,95,18,58,44,12,60],[2,0,72,4,85,44,54,196]],"links":[82,121,29,62,104,93],"gain":1280,"velocity":96},"ends":[[82,121,29,62,104,93],[112,0,84,12,96,0]],"morph":0,"root":5,"inversion":2,"octave":48},{"format":"vibeware.xeno.performance-setup","version":1,"preparation":{"name":"Basalt Nocturne","bodies":[[2,0,104,4,94,52,14,128],[1,-12,60,12,62,52,25,16],[0,7,68,8,70,52,32,240],[3,12,88,37,40,52,4,178]],"links":[110,0,50,0,85,30],"gain":1280,"velocity":100},"ends":[[110,0,50,0,85,30],[15,116,0,103,0,90]],"morph":0,"root":2,"inversion":1,"octave":48},{"format":"vibeware.xeno.performance-setup","version":1,"preparation":{"name":"Porcelain Current","bodies":[[2,7,64,0,95,75,42,12],[0,12,58,3,83,75,60,88],[2,-5,72,0,100,75,50,168],[1,0,80,8,72,75,30,244]],"links":[127,82,0,40,0,104],"gain":1536,"velocity":90},"ends":[[127,82,0,40,0,104],[0,0,122,96,87,15]],"morph":0,"root":0,"inversion":0,"octave":60}];
const factoryHeading=document.createElement('h3');factoryHeading.textContent='Factory performance setups';
const factoryHelp=document.createElement('p');factoryHelp.className='small';factoryHelp.textContent='Recall clears held notes and pedal. Then hold a chord pad and drag the graph/contact field to explore the captured A/B networks.';
const factoryRow=document.createElement('div');factoryRow.className='row';
const factoryButtons=factoryPerformanceSetups.map(s=>{
 const b=document.createElement('button');b.type='button';b.textContent=s.preparation.name;
 b.onclick=()=>{const raw=JSON.stringify(s,null,2);if(restorePerformanceSetup(raw)){userText.value=raw;userStatus.textContent=s.preparation.name+' restored; active notes cleared.';}else userStatus.textContent='Invalid factory setup; nothing changed.';};
 factoryRow.append(b);return b;
});
userPanel.append(factoryHeading,factoryHelp,factoryRow);
