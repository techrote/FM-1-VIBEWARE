class EcophonChoir extends AudioWorkletProcessor {
  constructor(options) {
    super();this.rate=sampleRate;
    if(!Number.isInteger(this.rate)||this.rate<24000||this.rate>192000)throw Error('Unsupported output sample rate');
    this.e=new WebAssembly.Instance(new WebAssembly.Module(options.processorOptions.wasm)).exports;
    this.e.width(256);this.e.reset(991,1,95,65,130,5,100,0);this.e.mute(1);this.count=0;this.clearRate();
    const valid=(v,n)=>Array.isArray(v)&&v.length===n&&v.every(x=>Number.isInteger(x)&&x>=0&&x<=4294967295);
    this.port.onmessage=({data:m})=>{
      if(m.kind==='controls'&&valid(m.values,6))this.e.offer(...m.values);
      else if(m.kind==='width'&&Number.isInteger(m.value)&&m.value>=0&&m.value<=256)this.e.width(m.value);
      else if(m.kind==='reset'&&valid(m.values,8)){if(this.e.reset(...m.values)){this.e.mute(0);this.count=0;this.clearRate();}}
      else if(m.kind==='mute'){this.e.mute(m.value?1:0);if(m.value)this.clearHistory();}
    };
  }
  clearHistory(){this.pl=0;this.pr=0;this.cl=0;this.cr=0;}
  clearRate(){this.phase=0;this.clearHistory();}
  process(inputs,outputs){
    const ch=outputs[0];if(!ch||!ch.length)return true;
    const n=ch[0].length;
    for(let off=0;off<n;off+=128){
      const k=Math.min(128,n-off),due=Math.floor((this.phase+k*24000)/this.rate);
      const pcm=new Int16Array(this.e.memory.buffer,due?this.e.render(due):0,2*due);let j=0;
      for(let i=0;i<k;i++){
        let l,r;
        if(this.rate===24000){l=pcm[2*i]/32768;r=pcm[2*i+1]/32768;}
        else{this.phase+=24000;if(this.phase>=this.rate){this.phase-=this.rate;this.pl=this.cl;this.pr=this.cr;this.cl=pcm[j++];this.cr=pcm[j++];}
          l=(this.pl*(this.rate-this.phase)+this.cl*this.phase)/(this.rate*32768);
          r=(this.pr*(this.rate-this.phase)+this.cr*this.phase)/(this.rate*32768);}
        ch[0][off+i]=ch.length===1?l+r:l;if(ch.length>1)ch[1][off+i]=r;
        for(let c=2;c<ch.length;c++)ch[c][off+i]=0;
      }
      this.count+=due;
    }
    if(this.count>=2400){this.count%=2400;this.port.postMessage(Array.from({length:12},(_,i)=>this.e.metric(i)));}return true;
  }
}
registerProcessor('ecophon-tending',EcophonChoir);
