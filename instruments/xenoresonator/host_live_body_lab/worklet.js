/* Browser audio owner. The C adapter and admitted engine are the only synth. */
class XenoLive extends AudioWorkletProcessor {
  constructor(options) {
    super();
    this.rate=sampleRate;
    if(!Number.isInteger(this.rate)||this.rate<24000||this.rate>192000) throw Error('Unsupported output rate');
    const module=new WebAssembly.Module(options.processorOptions.wasm);
    this.e=new WebAssembly.Instance(module,{}).exports;
    this.e.live_reset(12345,0); this.clear(); this.frames=0; this.bad=0;
    this.port.onmessage=({data:m})=>{
      if(!m||typeof m!=='object'){this.bad++;return;}
      if(m.reset===true){this.e.live_reset(12345,0);this.clear();return;}
      if(!Array.isArray(m.events)||m.events.length>32){this.bad++;return;}
      for(const row of m.events){
        if(!Array.isArray(row)||row.length!==5||!row.every(v=>Number.isInteger(v)&&v>=-32768&&v<=32768)){this.bad++;continue;}
        if(!this.e.live_event(...row)){this.bad++;continue;}
        if(row[0]===3)this.clear();
      }
    };
  }
  clear(){this.phase=this.rate;this.pl=0;this.pr=0;this.cl=0;this.cr=0;}
  pull(n){if(!this.e.live_render(n))throw Error('Render failure');return new Int16Array(this.e.memory.buffer,this.e.live_pcm(),2*n);}
  process(inputs,outputs){
    const out=outputs[0];if(!out||!out.length)return true;
    const n=out[0].length;
    for(let base=0;base<n;){
      const k=Math.min(128,n-base),p=this.rate===24000?this.pull(k):null;
      for(let i=0;i<k;i++){
        let l,r;
        if(p){l=p[2*i];r=p[2*i+1];}
        else{
          if(this.phase>=this.rate){this.phase-=this.rate;this.pl=this.cl;this.pr=this.cr;const s=this.pull(1);this.cl=s[0];this.cr=s[1];}
          l=Math.trunc(this.pl+(this.cl-this.pl)*this.phase/this.rate);
          r=Math.trunc(this.pr+(this.cr-this.pr)*this.phase/this.rate);this.phase+=24000;
        }
        if(out.length===1)out[0][base+i]=Math.max(-1,Math.min(32767/32768,(l+r)/32768));
        else{out[0][base+i]=l/32768;out[1][base+i]=r/32768;}
        for(let j=2;j<out.length;j++)out[j][base+i]=0;
      }base+=k;
    }
    this.frames+=n;
    if(this.frames>=this.rate/20){this.frames%=Math.ceil(this.rate/20);this.port.postMessage({voices:Array.from({length:4},(_,s)=>({note:this.e.live_note(s),state:this.e.live_state(s),levels:Array.from({length:6},(_,m)=>this.e.live_level(s,m))})),rejected:this.bad,rate:this.rate});}
    return true;
  }
}
registerProcessor('xeno-live',XenoLive);
