#ifndef XENO_RESONANT_ENSEMBLE_H
#define XENO_RESONANT_ENSEMBLE_H
#include "sustained_contact.h"
/* Host/portable experiment: four explicitly addressed prepared bodies.
 * No wire or FM-1 ABI, MIDI allocation, implicit stealing, heap or I/O.
 * One audio owner applies events at deterministic sample boundaries. */
#define XENO_ENSEMBLE_MAX 4u
#define XENO_ENSEMBLE_BLOCK 128u
typedef struct { XenoContact voice[XENO_ENSEMBLE_MAX]; unsigned count; } XenoEnsemble;
static inline uint32_t xeno_ensemble_seed(uint32_t seed, unsigned slot) {
    return seed ^ (UINT32_C(0x9e3779b9)*slot);
}
static inline int xeno_ensemble_reset(XenoEnsemble *s,uint32_t seed,unsigned material,unsigned count) {
    if(!s || !count || count>XENO_ENSEMBLE_MAX || material>=XENO_PRESETS)return 0;
    s->count=count;
    for(unsigned i=0;i<XENO_ENSEMBLE_MAX;i++)xeno_contact_reset(&s->voice[i],xeno_ensemble_seed(seed,i),material);
    return 1;
}
/* Local score opcodes only. Validate entire event before changing any slot.
 * Slot -1 broadcasts non-strike events; strike is always explicit. */
static inline int xeno_ensemble_valid(int op,int a,int b,int c) {
    switch(op){
    case 0:return a>=0&&a<=127&&b>=0&&b<=127&&c>=0&&c<=127;
    case 1:return a>=36&&a<=84&&b>=1&&b<=127&&c==0;
    case 2:case 6:return a==0&&b==0&&c==0;
    case 3:return a>=0&&a<4&&b==0&&c==0;
    case 4:return a>=-12&&a<=12&&b==0&&c==0;
    case 5:return a>=0&&a<=1&&b>=0&&b<=32768&&c==0;
    case 7:return a>=0&&a<=1&&b>=0&&b<=127&&c==0;
    default:return 0;
    }
}
static inline int xeno_ensemble_event(XenoEnsemble *s,int slot,int op,int a,int b,int c) {
    if(!s||!s->count||s->count>XENO_ENSEMBLE_MAX||slot< -1||slot>=(int)s->count||(slot==-1&&op==1)||!xeno_ensemble_valid(op,a,b,c))return 0;
    unsigned first=slot<0?0u:(unsigned)slot,last=slot<0?s->count:first+1;
    for(unsigned i=first;i<last;i++){
        XenoContact *v=&s->voice[i];XenoPrepared *p=&v->prepared;
        switch(op){
        case 0:xeno_controls(&p->core,(unsigned)a,(unsigned)b,(unsigned)c);break;
        case 1:xeno_prepared_strike(p,(unsigned)a,(unsigned)b);break;
        case 2:xeno_release(&p->core);break;
        case 3:(void)xeno_prepared_material(p,(unsigned)a);break;
        case 4:(void)xeno_prepared_interval(p,a);break;
        case 5:(void)xeno_prepared_touch(p,(unsigned)a,(unsigned)b);break;
        case 6:xeno_panic(&p->core);break;
        case 7:(void)xeno_contact_set(v,(unsigned)a,(unsigned)b);break;
        }
    }
    return 1;
}
/* Fixed attenuation by configured voice count, not active voice count.
 * Therefore no pumping on release; 1-slot operation is PCM-exact to #99.
 * Scratch is 768 bytes, maximum four core renders per sample. */
static inline int xeno_ensemble_render(XenoEnsemble *s,int16_t *out,size_t n) {
    if(!s||!s->count||s->count>XENO_ENSEMBLE_MAX||(!out&&n))return 0;
    if(s->count==1){xeno_contact_render(&s->voice[0],out,n);return 1;}
    int32_t sum[XENO_ENSEMBLE_BLOCK];int16_t buf[XENO_ENSEMBLE_BLOCK];
    while(n){
        size_t k=n>XENO_ENSEMBLE_BLOCK?XENO_ENSEMBLE_BLOCK:n;
        for(size_t j=0;j<k;j++)sum[j]=0;
        for(unsigned i=0;i<s->count;i++){
            xeno_contact_render(&s->voice[i],buf,k);
            for(size_t j=0;j<k;j++)sum[j]+=buf[j];
        }
        for(size_t j=0;j<k;j++)out[j]=(int16_t)(sum[j]/(int32_t)s->count);
        out+=k;n-=k;
    }
    return 1;
}
#endif
