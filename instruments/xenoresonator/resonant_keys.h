#ifndef XENO_RESONANT_KEYS_H
#define XENO_RESONANT_KEYS_H
#include "resonant_ensemble.h"
/* Local single-channel performance semantics, not MIDI transport or target ABI.
 * One key owns at most one voice; repeated note-on retriggers that voice.
 * Prefer idle, then released, pedal-held, and finally key-held voices, oldest
 * strike first within each class. Stealing hard-clears the old resonant state;
 * per-slot preparation persists. One audio owner, bounded O(4) admission. */
enum { XK_IDLE, XK_RELEASED, XK_PEDAL, XK_HELD };
typedef struct {
    XenoEnsemble ensemble;
    uint8_t state[4], note[4], order[4], pedal;
} XenoKeys;
static inline int xk_reset(XenoKeys *k,uint32_t seed,unsigned material,unsigned count){
    if(!k||!xeno_ensemble_reset(&k->ensemble,seed,material,count))return 0;
    for(unsigned i=0;i<4;i++){k->state[i]=XK_IDLE;k->note[i]=0;k->order[i]=(uint8_t)i;}
    k->pedal=0;return 1;
}
static inline int xk_valid(const XenoKeys *k){return k&&k->ensemble.count&&k->ensemble.count<=4;}
static inline int xk_find(const XenoKeys *k,unsigned note){
    for(unsigned i=0;i<k->ensemble.count;i++)if(k->state[i]>=XK_PEDAL&&k->note[i]==note)return (int)i;
    return -1;
}
static inline int xk_off(XenoKeys *k,unsigned note){
    if(!xk_valid(k)||note<36||note>84)return 0;
    int i=xk_find(k,note);if(i<0||k->state[i]!=XK_HELD)return 1;
    k->state[i]=k->pedal?XK_PEDAL:XK_RELEASED;
    if(!k->pedal)xeno_release(&k->ensemble.voice[i].prepared.core);
    return 1;
}
static inline int xk_on(XenoKeys *k,unsigned note,unsigned velocity){
    if(!xk_valid(k)||note<36||note>84||velocity>127)return 0;
    if(!velocity)return xk_off(k,note);
    int i=xk_find(k,note);
    if(i<0){
        unsigned best=0;
        for(unsigned j=1;j<k->ensemble.count;j++)if(k->state[k->order[j]]<k->state[k->order[best]])best=j;
        i=k->order[best];xeno_panic(&k->ensemble.voice[i].prepared.core);
    }
    unsigned pos=0;while(k->order[pos]!=(unsigned)i)pos++;
    for(;pos+1<k->ensemble.count;pos++)k->order[pos]=k->order[pos+1];
    k->order[pos]=(uint8_t)i;k->state[i]=XK_HELD;k->note[i]=(uint8_t)note;
    xeno_prepared_strike(&k->ensemble.voice[i].prepared,note,velocity);return 1;
}
static inline int xk_pedal(XenoKeys *k,unsigned down){
    if(!xk_valid(k)||down>1)return 0;
    k->pedal=(uint8_t)down;
    if(!down)for(unsigned i=0;i<k->ensemble.count;i++)if(k->state[i]==XK_PEDAL){
        k->state[i]=XK_RELEASED;xeno_release(&k->ensemble.voice[i].prepared.core);
    }
    return 1;
}
static inline int xk_panic(XenoKeys *k){
    if(!xk_valid(k))return 0;
    xeno_ensemble_event(&k->ensemble,-1,6,0,0,0);k->pedal=0;
    for(unsigned i=0;i<4;i++){k->state[i]=XK_IDLE;k->note[i]=0;k->order[i]=(uint8_t)i;}
    return 1;
}
static inline int xk_prepare(XenoKeys *k,int slot,int op,int a,int b,int c){
    if(!xk_valid(k)||op==1||op==2||op==6)return 0;
    return xeno_ensemble_event(&k->ensemble,slot,op,a,b,c);
}
static inline int xk_render(XenoKeys *k,int16_t *out,size_t n){
    return xk_valid(k)&&xeno_ensemble_render(&k->ensemble,out,n);
}
#endif
