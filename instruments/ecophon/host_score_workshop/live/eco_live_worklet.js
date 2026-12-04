/* Host-only live performance of the admitted Ecophon score WASM. */
const valid=(v,limits)=>Array.isArray(v)&&v.length===limits.length&&v.every((x,i)=>Number.isInteger(x)&&x>=0&&x<=limits[i]);
const limits=[255,255,255,8,100,1,256,1];
class EcoLive extends AudioWorkletProcessor {
  constructor(o){
    super(); const {wasm,seed,preset,controls}=o.processorOptions;
    if(sampleRate!==24000||!valid([seed,preset],[4294967295,2])||!valid(controls,limits))throw Error('Invalid live session');
    this.e=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
    if(!this.e.width(controls[6])||!this.e.reset(seed,preset,...controls.slice(0,6)))throw Error('Reset rejected');
    this.e.mute(controls[7]);this.seq=0;this.frames=0;this.nextMetric=4800;this.metricPending=0;this.failed=false;this.pcm=null;
    this.port.onmessage=({data:m})=>{
      if(this.failed||!m)return;
      if(m.kind==='metrics-ack'){if(m.frames===this.metricPending)this.metricPending=0;return;}
      if(m.kind!=='controls'||!Number.isSafeInteger(m.seq)||m.seq<=this.seq||!valid(m.values,limits))return;
      const v=m.values;
      if(!this.e.offer(...v.slice(0,6))||!this.e.width(v[6])){this.fail();return;}
      this.e.mute(v[7]);this.seq=m.seq;this.port.postMessage({kind:'ack',seq:this.seq});
    };
  }
  fail(){this.failed=true;this.e.mute(1);this.port.postMessage({kind:'fault'});}
  process(_inputs,outputs){
    const out=outputs[0];if(!out||out.length!==2){this.fail();return false;}
    const n=out[0].length;
    if(this.failed||out[1].length!==n){for(const c of out)c.fill(0);return false;}
    for(let i=0;i<n;){const k=Math.min(128,n-i),ptr=this.e.render(k);
      if(!ptr){this.fail();for(const c of out)c.fill(0);return false;}
      if(!this.pcm||this.pcm.buffer!==this.e.memory.buffer||this.pcm.byteOffset!==ptr)this.pcm=new Int16Array(this.e.memory.buffer,ptr,256);
      for(let j=0;j<k;j++){out[0][i+j]=this.pcm[2*j]/32768;out[1][i+j]=this.pcm[2*j+1]/32768;}i+=k;
    }
    this.frames+=n;
    if(!this.metricPending&&this.frames>=this.nextMetric){this.nextMetric=this.frames+4800;this.metricPending=this.frames;const metrics=[];for(let i=0;i<12;i++)metrics.push(this.e.metric(i));this.port.postMessage({kind:'metrics',frames:this.frames,metrics});}
    return true;
  }
}
registerProcessor('eco-live',EcoLive);
