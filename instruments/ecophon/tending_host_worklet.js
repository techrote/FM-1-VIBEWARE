class EcophonTending extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.rate=sampleRate;
    if(!Number.isInteger(this.rate)||this.rate<24000||this.rate>192000) throw Error('Unsupported output sample rate');
    this.e = new WebAssembly.Instance(new WebAssembly.Module(options.processorOptions.wasm)).exports;
    this.e.reset(991,1,95,65,130,5,100,0); this.e.mute(1); this.count=0;
    this.clearRate();
    const valid=(v,n)=>Array.isArray(v)&&v.length===n&&v.every(x=>Number.isInteger(x)&&x>=0&&x<=4294967295);
    this.port.onmessage=({data:m})=>{
      if(m.kind==='controls' && valid(m.values,6)) this.e.offer(...m.values);
      else if(m.kind==='reset' && valid(m.values,8)) { if(this.e.reset(...m.values)) { this.e.mute(0); this.count=0; this.clearRate(); } }
      else if(m.kind==='mute') {this.e.mute(m.value?1:0);if(m.value){this.previous=0;this.current=0;}}
    };
  }
  clearRate(){this.phase=0;this.previous=0;this.current=0;}
  process(inputs,outputs) {
    const channels=outputs[0]; if(!channels || !channels.length) return true;
    const n=channels[0].length;
    for(let off=0;off<n;off+=128) {
      const k=Math.min(128,n-off);
      // The exact-rate path is unchanged. Other rates consume only the source
      // frames due by the end of this output block; no future-frame prefetch.
      const due=Math.floor((this.phase+k*24000)/this.rate);
      const p=due?this.e.render(due):0;
      const pcm=new Int16Array(this.e.memory.buffer,p,due);
      if(this.rate===24000){
        for(const ch of channels) for(let i=0;i<k;i++) ch[off+i]=pcm[i]/32768;
      } else {
        let j=0;
        for(let i=0;i<k;i++) {
          this.phase+=24000;
          if(this.phase>=this.rate){this.phase-=this.rate;this.previous=this.current;this.current=pcm[j++];}
          // Causal linear interpolation, one source-frame delay.
          const v=(this.previous*(this.rate-this.phase)+this.current*this.phase)/(this.rate*32768);
          for(const ch of channels) ch[off+i]=v;
        }
      }
      this.count+=due;
    }
    if(this.count>=2400){this.count%=2400;this.port.postMessage(Array.from({length:12},(_,i)=>this.e.metric(i)));}
    return true;
  }
}
registerProcessor('ecophon-tending',EcophonTending);
