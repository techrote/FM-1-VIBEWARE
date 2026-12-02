/* Host-only local semantic v1. One audio owner; no target or wire ABI. */
#include "resonant_bridge.h"
#ifdef __wasm__
void *memset(void *p,int v,size_t n){unsigned char *q=p;while(n--)*q++=(unsigned char)v;return p;}
#endif
static XenoBridge voice;
static int16_t pcm[256];
static int range(int x,int lo,int hi){return x>=lo&&x<=hi;}
int panel_init(uint32_t seed,int count){return range(count,1,4)&&xb_reset(&voice,seed,2,(unsigned)count);}
/* op 0 note-on, 1 off, 2 pedal, 3 panic, 4 material, 5 interval,
 * 6 contact A/B (XY), 7 bridge/smooth, 8 excitation/damping/coupling,
 * 9 selective touch. Slot -1 broadcasts preparation. */
int panel_command(int op,int slot,int a,int b,int c){
    if(!xk_valid(&voice.keys))return 0;
    if(op<4||op==7){if(slot!=-1||c)return 0;
        switch(op){
        case 0:return range(a,36,84)&&range(b,0,127)&&xb_on(&voice,(unsigned)a,(unsigned)b);
        case 1:return !b&&range(a,36,84)&&xb_off(&voice,(unsigned)a);
        case 2:return !b&&range(a,0,1)&&xb_pedal(&voice,(unsigned)a);
        case 3:return !a&&!b&&xb_panic(&voice);
        case 7:return range(a,0,127)&&range(b,0,1)&&xb_set(&voice,(unsigned)b,(unsigned)a);
        default:return 0;}
    }
    if(slot< -1||slot>=(int)voice.keys.ensemble.count)return 0;
    switch(op){
    case 4:return !b&&!c&&xb_prepare(&voice,slot,3,a,0,0);
    case 5:return !b&&!c&&xb_prepare(&voice,slot,4,a,0,0);
    case 6:return !c&&range(a,0,127)&&range(b,0,127)&&xb_prepare(&voice,slot,7,0,a,0)&&xb_prepare(&voice,slot,7,1,b,0);
    case 8:return xb_prepare(&voice,slot,0,a,b,c);
    case 9:return !c&&xb_prepare(&voice,slot,5,a,b,0);
    default:return 0;}
}
int16_t *panel_render(unsigned n){return n<=256&&xb_render(&voice,pcm,n)?pcm:0;}
/* Actual local state, read only: state, note, material, interval, A/B, six magnitudes. */
int panel_state(int slot,int field){
    if(!xk_valid(&voice.keys)||slot<0||slot>=(int)voice.keys.ensemble.count)return -1;
    const XenoContact *v=&voice.keys.ensemble.voice[slot];
    switch(field){case 0:return voice.keys.state[slot];case 1:return voice.keys.note[slot];
    case 2:return v->prepared.core.material;case 3:return v->prepared.interval;
    case 4:return v->strength[0];case 5:return v->strength[1];
    default:return range(field,6,11)?(int)xeno_mode_level(&v->prepared.core,(unsigned)(field-6)):-1;}
}
