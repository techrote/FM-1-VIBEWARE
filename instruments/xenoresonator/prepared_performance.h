#ifndef XENO_PREPARED_PERFORMANCE_H
#define XENO_PREPARED_PERFORMANCE_H
#include "sympathetic_interval.h"
/* Optional audio-owner state, not a target ABI or a wire profile. */
typedef struct { Xeno core; int8_t interval; } XenoPrepared;
static inline void xeno_prepared_reset(XenoPrepared *p, uint32_t seed, unsigned material) {
    xeno_reset(&p->core, seed, material); p->interval=0;
}
static inline int xeno_prepared_interval(XenoPrepared *p, int interval) {
    if(!p || !xeno_sympathetic_interval(&p->core,interval)) return 0;
    p->interval=(int8_t)interval; return 1;
}
static inline void xeno_prepared_strike(XenoPrepared *p, unsigned note, unsigned velocity) {
    xeno_strike(&p->core,note,velocity);
    if(velocity && p->interval) (void)xeno_sympathetic_interval(&p->core,p->interval);
}
static inline int xeno_prepared_material(XenoPrepared *p, unsigned material) {
    if(!p || material>=XENO_PRESETS) return 0;
    xeno_material(&p->core,material);
    if(p->interval) (void)xeno_sympathetic_interval(&p->core,p->interval);
    return 1;
}
/* One bounded contact gesture: retain Q15 fraction of one body's modal
 * state. Call on the audio owner at explicit score/event boundaries, not
 * once per arbitrary render block. Repeated mild touches simulate damping.
 * No excitation, coefficient, gate, RNG or other-body changes. */
static inline void xeno_prepared_scale(int32_t *whole, int16_t *frac, unsigned retain) {
    int64_t q=((int64_t)*whole*256+*frac)*(int64_t)retain/32768;
    *whole=(int32_t)(q/256); *frac=(int16_t)(q%256);
}
static inline int xeno_prepared_touch(XenoPrepared *p, unsigned body, unsigned retain) {
    if(!p || body>1 || retain>32768) return 0;
    if(retain==32768) return 1;
    for(unsigned m=body*3;m<body*3+3;m++) {
        xeno_prepared_scale(&p->core.re[m],&p->core.re_frac[m],retain);
        xeno_prepared_scale(&p->core.im[m],&p->core.im_frac[m],retain);
    }
    return 1;
}
#endif
