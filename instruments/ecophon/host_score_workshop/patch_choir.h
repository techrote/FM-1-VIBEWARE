#ifndef ECOPHON_PATCH_CHOIR_H
#define ECOPHON_PATCH_CHOIR_H
/* Host-only stereo projection of the pinned Ecophon oscillator state.
 * No ecology or oscillator advancement here; et_render remains authoritative.
 * Width 0..256; L+R equals native mono, without normalization.
 * Call on serialized audio owner. The pan state slews at one unit/frame. */
#include "tending_runtime.h"
#ifndef ECO_BALANCED_PULSE
#define ECO_BALANCED_PULSE 0
#endif
#if ECO_BALANCED_PULSE != 0 && ECO_BALANCED_PULSE != 1
#error ECO_BALANCED_PULSE must be 0 or 1
#endif
typedef struct { EcoTending tending; int16_t pan[ECO_AGENTS]; unsigned width; } EcoChoir;
static inline int choir_width(EcoChoir *c,unsigned width){
    if(width>256u)return 0;
    c->width=width;return 1;
}
static inline int choir_reset(EcoChoir *c,uint32_t seed,unsigned preset,EcoTendingRequest q,unsigned width){
    if(width>256u||!et_reset(&c->tending,seed,preset,q))return 0;
    c->width=width;for(unsigned i=0;i<ECO_AGENTS;++i)c->pan[i]=0;return 1;
}
static inline int32_t choir_voice(const EcoAgent *a){
    unsigned q=a->phase>>16;
    int32_t tri=(q<32768u?(int32_t)q:(int32_t)(65535u-q))*2-32767;
    int32_t wave=a->species?(tri*3+(q<16384u?32767+ECO_BALANCED_PULSE*16384:-32767+ECO_BALANCED_PULSE*16384))/4:tri;
    return wave*(int32_t)a->envelope/32768;
}
static inline void choir_render(EcoChoir *c,int16_t *out,size_t frames){
    static const int patch_pan[ECO_PATCHES]={-128,-43,43,128};
#ifdef ECO_SINGLE_PASS_CHOIR
    int targets[ECO_PATCHES];for(unsigned i=0;i<ECO_PATCHES;++i)targets[i]=patch_pan[i]*(int)c->width/256;
    while(frames){
        if(!c->tending.remaining){et_update(&c->tending);c->tending.remaining=ECO_TENDING_PERIOD;}
        size_t n=frames<c->tending.remaining?frames:c->tending.remaining;
        eco_render_stereo(&c->tending.core,out,n,c->pan,targets);
        out+=2*n;frames-=n;c->tending.remaining-=(unsigned)n;
    }
#else
    for(size_t n=0;n<frames;++n){
        int16_t mono;et_render(&c->tending,&mono,1);
        int32_t side=0;
        for(unsigned i=0;i<ECO_AGENTS;++i){
            const EcoAgent *a=&c->tending.core.a[i];
            int target=patch_pan[a->patch]*(int)c->width/256;
            int p=c->pan[i];p+=(target>p)-(target<p);c->pan[i]=(int16_t)p;
            side+=choir_voice(a)*p/256;
        }
        int32_t left=(int32_t)mono/2-side;
        if(c->tending.core.muted)left=0;
        out[2*n]=(int16_t)left;out[2*n+1]=(int16_t)((int32_t)mono-left);
    }
#endif
}
#endif
