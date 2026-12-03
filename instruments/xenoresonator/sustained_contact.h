#ifndef XENO_SUSTAINED_CONTACT_H
#define XENO_SUSTAINED_CONTACT_H
#include "prepared_performance.h"
/* Optional held-note contact driver. One update per 24 rendered samples,
 * phase aligned with existing modal motion. No change to core or wire ABI. */
#define XENO_CONTACT_PERIOD (XENO_RATE/1000u)
typedef struct { XenoPrepared prepared; uint8_t strength[2], phase; } XenoContact;
static inline void xeno_contact_reset(XenoContact *p,uint32_t seed,unsigned material){
    xeno_prepared_reset(&p->prepared,seed,material);
    p->strength[0]=p->strength[1]=p->phase=0;
}
static inline int xeno_contact_set(XenoContact *p,unsigned body,unsigned strength){
    if(!p||body>1||strength>127)return 0;
    p->strength[body]=(uint8_t)strength;return 1;
}
/* Integer square root, at most 25 iterations for the admitted Q8 state. */
static inline uint32_t xeno_contact_root(uint64_t n){
    uint64_t r=0,b=UINT64_C(1)<<48;
    while(b>n)b>>=2;
    while(b){if(n>=r+b){n-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}
    return (uint32_t)r;
}
static inline void xeno_contact_drive(XenoContact *p){
    Xeno *s=&p->prepared.core;
    if(!s->held)return;
    const int fractional=(s->material==0u||s->material==2u)&&s->damping<24u;
    const int32_t unit=fractional?256:1;
    for(unsigned m=0;m<XENO_MODES;m++){
        unsigned strength=p->strength[m/3];if(!strength)continue;
        int32_t a=s->re[m]*unit+(fractional?s->re_frac[m]:0);
        int32_t b=s->im[m]*unit+(fractional?s->im_frac[m]:0);
        uint64_t norm=(uint64_t)((int64_t)a*a)+(uint64_t)((int64_t)b*b);
        uint32_t mag=xeno_contact_root(norm);
        if((uint64_t)mag*mag<norm)++mag;
        uint32_t goal=strength*(32u-8u*(m%3))*unit;
        uint32_t step=strength*6u*unit;
        if(mag>=goal)continue;
        uint32_t next=goal-mag<step?goal:mag+step;
        if(mag){a=(int32_t)((int64_t)a*next/mag);b=(int32_t)((int64_t)b*next/mag);}
        else{a=(int32_t)next;b=0;}
        s->re[m]=a/unit;s->im[m]=b/unit;
        s->re_frac[m]=(int16_t)(fractional?a%unit:0);
        s->im_frac[m]=(int16_t)(fractional?b%unit:0);
    }
}
static inline void xeno_contact_render_with_release(XenoContact *p,int16_t *out,size_t n,const uint8_t *loss){
    /* Disabled path uses original render block partition. Clock still advances. */
    if(!(p->strength[0]||p->strength[1])||!p->prepared.core.held){
        if(loss)xeno_render_release(&p->prepared.core,out,n,*loss);
        else xeno_render(&p->prepared.core,out,n);
        p->phase=(uint8_t)((p->phase+n%XENO_CONTACT_PERIOD)%XENO_CONTACT_PERIOD);return;
    }
    while(n){
        if(!p->phase)xeno_contact_drive(p);
        size_t k=XENO_CONTACT_PERIOD-p->phase;if(k>n)k=n;
        if(loss)xeno_render_release(&p->prepared.core,out,k,*loss);
        else xeno_render(&p->prepared.core,out,k);
        p->phase=(uint8_t)((p->phase+k)%XENO_CONTACT_PERIOD);out+=k;n-=k;
    }
}
static inline void xeno_contact_render(XenoContact *p,int16_t *out,size_t n){
    xeno_contact_render_with_release(p,out,n,NULL);
}
#endif
