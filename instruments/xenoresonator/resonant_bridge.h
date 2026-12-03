#ifndef XENO_RESONANT_BRIDGE_H
#define XENO_RESONANT_BRIDGE_H
#include "resonant_keys.h"
/* Optional local four-voice performance layer. A 2 ms held-sample fade
 * removes the hard replacement edge on stolen slots (not an old-voice tail).
 * A bounded 1 kHz bridge exchanges secondary-body modal motion between
 * admitted slots; no extra excitation or oscillator. No wire or target ABI. */
#define XB_FADE 48u
#define XB_PERIOD (XENO_RATE/1000u)
typedef struct {
    XenoKeys keys;
    int16_t last[4], anchor[4];
    uint8_t remaining[4], smooth, bridge, phase;
} XenoBridge;
static inline int xb_reset(XenoBridge *s,uint32_t seed,unsigned material,unsigned count){
    if(!s||!xk_reset(&s->keys,seed,material,count))return 0;
    for(unsigned i=0;i<4;i++){s->last[i]=s->anchor[i]=0;s->remaining[i]=0;}
    s->smooth=1;s->bridge=s->phase=0;return 1;
}
static inline int xb_set(XenoBridge *s,unsigned smooth,unsigned bridge){
    if(!s||!xk_valid(&s->keys)||smooth>1||bridge>127)return 0;
    s->smooth=(uint8_t)smooth;s->bridge=(uint8_t)bridge;
    if(!smooth)for(unsigned i=0;i<4;i++)s->remaining[i]=0;
    return 1;
}
static inline int xb_on(XenoBridge *s,unsigned note,unsigned velocity){
    if(!s||!xk_valid(&s->keys)||note<36||note>84||velocity>127)return 0;
    XenoKeys *k=&s->keys;
    int old=xk_find(k,note);
    if(velocity&&old<0&&s->smooth){
        unsigned best=0;
        for(unsigned j=1;j<k->ensemble.count;j++)if(k->state[k->order[j]]<k->state[k->order[best]])best=j;
        unsigned slot=k->order[best];
        if(k->state[slot]!=XK_IDLE){s->anchor[slot]=s->last[slot];s->remaining[slot]=XB_FADE;}
    }
    return xk_on(k,note,velocity);
}
static inline int xb_off(XenoBridge *s,unsigned note){return s&&xk_off(&s->keys,note);}
static inline int xb_pedal(XenoBridge *s,unsigned down){return s&&xk_pedal(&s->keys,down);}
static inline int xb_prepare(XenoBridge *s,int slot,int op,int a,int b,int c){return s&&xk_prepare(&s->keys,slot,op,a,b,c);}
static inline int xb_panic(XenoBridge *s){
    if(!s||!xk_panic(&s->keys))return 0;
    for(unsigned i=0;i<4;i++){s->last[i]=s->anchor[i]=0;s->remaining[i]=0;}
    return 1;
}
static inline int xb_fractional(const Xeno *v){return (v->material==0u||v->material==2u)&&v->damping<24u;}
static inline void xb_exchange(int32_t *a,int16_t *af,int fa,int32_t *b,int16_t *bf,int fb,unsigned gain){
    int32_t x=*a*256+(fa?*af:0),y=*b*256+(fb?*bf:0);
    int32_t delta=(int32_t)((int64_t)(y-x)*gain/32768);
    x+=delta;y-=delta;
    *a=x/256;*b=y/256;*af=(int16_t)(fa?x%256:0);*bf=(int16_t)(fb?y%256:0);
}
static inline void xb_couple(XenoBridge *s){
    unsigned gain=(unsigned)s->bridge*16u;
    if(!gain)return;
    XenoKeys *k=&s->keys;
    for(unsigned i=0;i<k->ensemble.count;i++){
        if(k->state[i]==XK_IDLE)continue;
        Xeno *a=&k->ensemble.voice[i].prepared.core;int fa=xb_fractional(a);
        for(unsigned j=i+1;j<k->ensemble.count;j++){
            if(k->state[j]==XK_IDLE)continue;
            Xeno *b=&k->ensemble.voice[j].prepared.core;int fb=xb_fractional(b);
            for(unsigned m=3;m<XENO_MODES;m++){
                xb_exchange(&a->re[m],&a->re_frac[m],fa,&b->re[m],&b->re_frac[m],fb,gain);
                xb_exchange(&a->im[m],&a->im_frac[m],fa,&b->im[m],&b->im_frac[m],fb,gain);
            }
        }
    }
}
/* Optional explicit per-slot loss array, at least count entries. Validate before advancing state. */
static inline int xb_render_with_release(XenoBridge *s,int16_t *out,size_t n,const uint8_t *loss){
    if(!s||!xk_valid(&s->keys)||(!out&&n))return 0;
    unsigned count=s->keys.ensemble.count;
    if(loss)for(unsigned i=0;i<count;i++)if(loss[i]>210u)return 0;
    int32_t sum[XENO_ENSEMBLE_BLOCK];int16_t buf[XENO_ENSEMBLE_BLOCK];
    while(n){
        if(!s->phase)xb_couple(s);
        size_t k=n>XENO_ENSEMBLE_BLOCK?XENO_ENSEMBLE_BLOCK:n;
        if(s->bridge&&count>1&&k>XB_PERIOD-s->phase)k=XB_PERIOD-s->phase;
        for(size_t j=0;j<k;j++)sum[j]=0;
        for(unsigned i=0;i<count;i++){
            xeno_contact_render_with_release(&s->keys.ensemble.voice[i],buf,k,loss?loss+i:NULL);
            unsigned left=s->remaining[i];
            for(size_t j=0;j<k;j++){
                int32_t v=buf[j];
                if(left){v=((int32_t)s->anchor[i]*(int32_t)left+v*(int32_t)(XB_FADE-left))/(int32_t)XB_FADE;--left;}
                sum[j]+=v;s->last[i]=(int16_t)v;
            }
            s->remaining[i]=(uint8_t)left;
        }
        for(size_t j=0;j<k;j++)out[j]=(int16_t)(sum[j]/(int32_t)count);
        s->phase=(uint8_t)((s->phase+k%XB_PERIOD)%XB_PERIOD);out+=k;n-=k;
    }
    return 1;
}
static inline int xb_render(XenoBridge *s,int16_t *out,size_t n){
    return xb_render_with_release(s,out,n,NULL);
}
/* Local preparation, not a wire profile. Slot settings persist across
 * release, retrigger, stealing and panic; reset restores the legacy loss. */
typedef struct { XenoBridge bridge; uint8_t loss[4]; } XenoReleaseBridge;
static inline int xrb_reset(XenoReleaseBridge *s,uint32_t seed,unsigned material,unsigned count){
    if(!s||!xb_reset(&s->bridge,seed,material,count))return 0;
    for(unsigned i=0;i<4;i++)s->loss[i]=210;
    return 1;
}
static inline int xrb_loss(XenoReleaseBridge *s,int slot,unsigned loss){
    if(!s||!xk_valid(&s->bridge.keys)||slot< -1||slot>=(int)s->bridge.keys.ensemble.count||loss>210u)return 0;
    unsigned first=slot<0?0u:(unsigned)slot,last=slot<0?s->bridge.keys.ensemble.count:first+1;
    for(unsigned i=first;i<last;i++)s->loss[i]=(uint8_t)loss;
    return 1;
}
static inline int xrb_render(XenoReleaseBridge *s,int16_t *out,size_t n){
    return s&&xb_render_with_release(&s->bridge,out,n,s->loss);
}
#endif
