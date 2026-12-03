#ifndef XENO_HOST_GRAPH_H
#define XENO_HOST_GRAPH_H
#include "resonant_bridge.h"
/* Host-only graph, symmetric pair gains. The admitted pair order is retained:
 * 01 02 03 12 13 23. Each exchange is a convex blend, never amplification.
 * Caller owns event/render ordering; no transport or target ABI. */
typedef struct { XenoBridge bridge; uint8_t gain[6]; } XenoGraph;
static inline int xg_reset(XenoGraph *g,uint32_t seed,unsigned material,unsigned count){
    if(!g||!xb_reset(&g->bridge,seed,material,count))return 0;
    for(unsigned k=0;k<6;k++)g->gain[k]=0;
    return 1;
}
static inline unsigned xg_index(unsigned i,unsigned j){return i*(7u-i)/2u+j-i-1u;}
static inline int xg_pair(XenoGraph *g,int i,int j,int gain){
    if(!g||!xk_valid(&g->bridge.keys)||i<0||j<=i||j>=(int)g->bridge.keys.ensemble.count||gain<0||gain>127)return 0;
    g->gain[xg_index((unsigned)i,(unsigned)j)]=(uint8_t)gain;return 1;
}
static inline int xg_uniform(XenoGraph *g,unsigned gain){
    if(!g||!xk_valid(&g->bridge.keys)||gain>127)return 0;
    for(unsigned k=0;k<6;k++)g->gain[k]=(uint8_t)gain;
    return 1;
}
static inline void xg_couple(XenoGraph *g){
    XenoKeys *k=&g->bridge.keys;
    for(unsigned i=0;i<k->ensemble.count;i++){
        if(k->state[i]==XK_IDLE)continue;
        Xeno *a=&k->ensemble.voice[i].prepared.core;int fa=xb_fractional(a);
        for(unsigned j=i+1;j<k->ensemble.count;j++){
            unsigned gain=g->gain[xg_index(i,j)]*16u;
            if(!gain||k->state[j]==XK_IDLE)continue;
            Xeno *b=&k->ensemble.voice[j].prepared.core;int fb=xb_fractional(b);
            for(unsigned m=3;m<XENO_MODES;m++){
                xb_exchange(&a->re[m],&a->re_frac[m],fa,&b->re[m],&b->re_frac[m],fb,gain);
                xb_exchange(&a->im[m],&a->im_frac[m],fa,&b->im[m],&b->im_frac[m],fb,gain);
            }
        }
    }
}
static inline int xg_render(XenoGraph *g,int16_t *out,size_t n){
    if(!g||!xk_valid(&g->bridge.keys)||(!out&&n))return 0;
    /* Internal bridge remains disabled; advance its clock and stealing fade
     * using the admitted renderer, split at the actual coupling frontier. */
    while(n){
        if(!g->bridge.phase)xg_couple(g);
        size_t span=XB_PERIOD-g->bridge.phase;if(span>n)span=n;
        if(!xb_render(&g->bridge,out,span))return 0;
        out+=span;n-=span;
    }
    return 1;
}
#endif
