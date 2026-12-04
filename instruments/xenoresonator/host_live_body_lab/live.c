/* Instrument-local audio-owner adapter. No target ABI or wire format. */
#include "graph.h"
#define LIVE_BLOCK 128u
static XenoGraph graph;
#define b (graph.bridge)
static uint16_t pan[4], target[4], gain, gain_target;
static int16_t pcm[2*LIVE_BLOCK];
static unsigned ready;
int live_reset(uint32_t seed, unsigned material){
    if(material>=XENO_PRESETS||!xg_reset(&graph,seed,material,4))return 0;
    for(unsigned i=0;i<4;i++)pan[i]=target[i]=128;
    gain=gain_target=256; ready=1;return 1;
}
/* Score-compatible local opcodes 0..10, plus 11 output gain Q8 (0..2048).
 * Whole command validated before mutation. Gain is intentionally host-only. */
int live_event(int op,int slot,int a,int c1,int c2){
    if(!ready||slot< -1||slot>3)return 0;
    if(op<=3||op==9||op==11){if(slot!=-1||c2)return 0;}
    switch(op){
    case 0:return xb_on(&b,(unsigned)a,(unsigned)c1);
    case 1:return !c1&&xb_off(&b,(unsigned)a);
    case 2:return !c1&&xb_pedal(&b,(unsigned)a);
    case 3:return !a&&!c1&&xb_panic(&b);
    case 4:return xb_prepare(&b,slot,3,a,c1,c2);
    case 5:return xb_prepare(&b,slot,4,a,c1,c2);
    case 6:return xb_prepare(&b,slot,7,a,c1,c2);
    case 7:return xb_prepare(&b,slot,0,a,c1,c2);
    case 8:return xb_prepare(&b,slot,5,a,c1,c2);
    case 9:return !c1&&a>=0&&a<=127&&xg_uniform(&graph,(unsigned)a);
    case 10:if(slot<0||a<0||a>256||c1||c2)return 0;target[slot]=(uint16_t)a;return 1;
    case 11:if(a<0||a>2048||c1)return 0;gain_target=(uint16_t)a;return 1;
    case 12:return !c2&&xg_pair(&graph,slot,a,c1);
    default:return 0;
    }
}
static uint16_t step(uint16_t v,uint16_t t){return (uint16_t)(v<t?v+1:v>t?v-1:v);}
static int16_t sat(int32_t v){return (int16_t)(v>32767?32767:v< -32768?-32768:v);}
int live_render(unsigned n){
    if(!ready||n>LIVE_BLOCK)return 0;
    for(unsigned i=0;i<n;i++){
        int16_t mono; if(!xg_render(&graph,&mono,1))return 0;
        int32_t l=0;
        for(unsigned j=0;j<4;j++){
            pan[j]=step(pan[j],target[j]);
            l+=(int32_t)b.last[j]*(256-(int32_t)pan[j]);
        }
        l/=1024;int32_t r=(int32_t)mono-l;
        gain=step(gain,gain_target);
        pcm[2*i]=sat(l*gain/256);pcm[2*i+1]=sat(r*gain/256);
    }
    return 1;
}
int16_t *live_pcm(void){return pcm;}
/* Audio-owner state; six actual core modal magnitudes per voice. */
unsigned live_level(unsigned slot,unsigned mode){return ready&&slot<4&&mode<6?xeno_mode_level(&b.keys.ensemble.voice[slot].prepared.core,mode):0;}
unsigned live_note(unsigned slot){return ready&&slot<4&&b.keys.state[slot]!=XK_IDLE?b.keys.note[slot]:0;}
unsigned live_state(unsigned slot){return ready&&slot<4?b.keys.state[slot]:0;}
