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
