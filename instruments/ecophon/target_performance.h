#ifndef ECOPHON_TARGET_PERFORMANCE_H
#define ECOPHON_TARGET_PERFORMANCE_H
/* Serialized audio-owner semantics for the FM-1 adapter. No transport, rate
 * converter, queue, or hardware assumptions. Zero-init before first reset.
 * Consumer clears its rate cache on every effective play/pause transition,
 * successful reset or panic; ordinary edits must preserve the rate phase. */
#include "population_tide.h"
typedef struct { EcoTide tide; uint8_t playing; } EcoTargetPerformance;
typedef enum { ECO_EDIT_INVALID=-1, ECO_EDIT_UNCHANGED=0, ECO_EDIT_CHANGED=1 } EcoEdit;
typedef enum { ECO_FIELD_FERTILITY, ECO_FIELD_SHARING, ECO_FIELD_PRESSURE } EcoField;
static inline int eco_target_reset(EcoTargetPerformance *t,uint32_t seed,unsigned preset) {
    if(preset>3u) return 0;
    if(!eco_tide_reset(&t->tide,seed,preset==3u?0u:preset)) return 0;
    if(preset==3u) eco_tide_manual(&t->tide,180,200,40,1);
    return 1;
}
static inline EcoEdit eco_target_play(EcoTargetPerformance *t,unsigned play) {
    if(play>1u||!t->tide.perf.memory.running) return ECO_EDIT_INVALID;
    if(t->playing==play) return ECO_EDIT_UNCHANGED;
    t->playing=(uint8_t)play; return ECO_EDIT_CHANGED;
}
static inline void eco_target_panic(EcoTargetPerformance *t) {
    t->playing=0; eco_tide_panic(&t->tide);
}
static inline int16_t eco_target_next(void *ctx) {
    EcoTargetPerformance *t=(EcoTargetPerformance *)ctx;
    int16_t sample=0;
    if(t->playing) eco_tide_render(&t->tide,&sample,1);
    return sample;
}
static inline EcoEdit eco_target_apply(EcoTargetPerformance *t,unsigned f,unsigned s,unsigned p) {
    const Eco *e=&t->tide.perf.core;
    if(!t->tide.perf.memory.running||f>255u||s>255u||p>255u) return ECO_EDIT_INVALID;
    if(f==e->fertility&&s==e->sharing&&p==e->pressure) return ECO_EDIT_UNCHANGED;
    return eco_tide_manual(&t->tide,f,s,p,e->ablation)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
}
static inline EcoEdit eco_target_edit(EcoTargetPerformance *t,EcoField field,int32_t value,unsigned relative) {
    const Eco *e=&t->tide.perf.core;
    unsigned f=e->fertility,s=e->sharing,p=e->pressure,*selected;
    if(relative>1u) return ECO_EDIT_INVALID;
    switch(field) {
        case ECO_FIELD_FERTILITY: selected=&f; break;
        case ECO_FIELD_SHARING: selected=&s; break;
        case ECO_FIELD_PRESSURE: selected=&p; break;
        default: return ECO_EDIT_INVALID;
    }
    if(relative) {
        if(value>255) value=255;
        if(value< -255) value=-255;
        value+=(int32_t)*selected;
        if(value<0) value=0;
        if(value>255) value=255;
    } else if(value<0||value>255) return ECO_EDIT_INVALID;
    *selected=(unsigned)value;
    return eco_target_apply(t,f,s,p);
}
static inline EcoEdit eco_target_xy(EcoTargetPerformance *t,unsigned fertility,unsigned pressure) {
    return eco_target_apply(t,fertility,t->tide.perf.core.sharing,pressure);
}
#endif
