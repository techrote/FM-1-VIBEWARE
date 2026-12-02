class TakesProcessor extends AudioWorkletProcessor {
 constructor(o){super();this.failed=false;this.sent=false;this.count=0;this.seed=o.processorOptions.seed;this.preset=o.processorOptions.preset;this.e=new WebAssembly.Instance(new WebAssembly.Module(o.processorOptions.wasm)).exports;
  if(!this.e.ht_init(this.seed,this.preset))this.failed=true;
  this.port.onmessage=({data:m})=>{
   if(this.failed)return;
   if(m.finish===true){const ok=!!this.e.ht_finish();this.port.postMessage({ack:m.id,ok});if(ok)this.exportTake();return;}
   const ok=Array.isArray(m.commands)&&m.commands.length>0&&m.commands.length<=4&&m.commands.every(v=>Array.isArray(v)&&v.length===4&&v.every(x=>Number.isInteger(x)&&x>=0&&x<=4096)&&v[0]<=13&&this.e.ht_command(...v));
   if(this.e.ht_info(2)===1){this.exportTake();this.port.postMessage({ack:m.id,ok});return;}
   if(!ok){this.failed=true;this.e.ht_finish();}this.port.postMessage({ack:m.id,ok});
  };
 }
 exportTake(){if(this.sent)return;this.sent=true;const events=[];for(let i=0;i<this.e.ht_info(0);i++)events.push(Array.from({length:5},(_,j)=>this.e.ht_event(i,j)));this.port.postMessage({take:{schema:1,engine:'22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01',sampleRate:24000,seed:this.seed,preset:this.preset,frames:this.e.ht_info(1),events}});}
 process(inputs,outputs){const l=outputs[0]?.[0],r=outputs[0]?.[1];if(!l||!r||l.length!==r.length||!l.length||l.length>256||this.failed){l?.fill(0);r?.fill(0);this.failed=true;return false;}
  const p=this.e.ht_render(l.length);if(!p){l.fill(0);r.fill(0);this.failed=true;return false;}const a=new Int16Array(this.e.memory.buffer,p,l.length*5);
  for(let i=0;i<l.length;i++){l[i]=a[i*5+3]/32768;r[i]=a[i*5+4]/32768;}
  this.count+=l.length;if(this.count>=2400){this.count-=2400;this.port.postMessage({state:Array.from({length:33},(_,i)=>this.e.ht_state(i))});}
  // At automatic cap notify without copying the journal in the render callback.
  if(this.e.ht_info(2)===1&&!this.sent&&!this.capNotified){this.capNotified=true;this.port.postMessage({sealed:true});}return true;
 }
}
registerProcessor('habitat-takes',TakesProcessor);
