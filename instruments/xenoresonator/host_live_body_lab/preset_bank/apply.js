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
