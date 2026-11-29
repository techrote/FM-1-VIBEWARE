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
/* Detached automation commands for the audio owner. Repeated requests are
 * idempotent: they neither restart a running score nor reset its phase.
 * HOLD retains the applied environment and stops only automation, not sound.
 * MEMORY is a readback mode, not a command; memory recall retains its own API.
 * Ordinary mode changes never request a rate-cache flush. */
typedef enum { ECO_AUTO_HOLD, ECO_AUTO_LIVE, ECO_AUTO_SCORE, ECO_AUTO_ARC,
               ECO_AUTO_MEMORY } EcoTargetMode;
static inline EcoTargetMode eco_target_mode(const EcoTargetPerformance *t) {
    if(t->tide.mode==1u) return ECO_AUTO_LIVE;
    if(t->tide.mode==2u) return ECO_AUTO_SCORE;
    if(t->tide.perf.arc.active) return ECO_AUTO_ARC;
    if(t->tide.perf.memory.active||t->tide.perf.memory_remaining) return ECO_AUTO_MEMORY;
    return ECO_AUTO_HOLD;
}
static inline EcoEdit eco_target_automation(EcoTargetPerformance *t,EcoTargetMode mode,unsigned goal) {
    if(!t->tide.perf.memory.running) return ECO_EDIT_INVALID;
    if(mode==ECO_AUTO_LIVE) {
        if(goal<1u||goal>ECO_AGENTS||!eco_tide_ready(&t->tide)) return ECO_EDIT_INVALID;
        if(t->tide.mode==1u&&t->tide.goal==goal) return ECO_EDIT_UNCHANGED;
        return eco_tide_start(&t->tide,goal)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
    }
    if(goal) return ECO_EDIT_INVALID;
    switch(mode) {
        case ECO_AUTO_HOLD:
            if(eco_target_mode(t)==ECO_AUTO_HOLD) return ECO_EDIT_UNCHANGED;
            eco_tide_stop(&t->tide); eco_perf_cancel(&t->tide.perf); return ECO_EDIT_CHANGED;
        case ECO_AUTO_SCORE:
            if(!eco_tide_ready(&t->tide)) return ECO_EDIT_INVALID;
            if(t->tide.mode==2u) return ECO_EDIT_UNCHANGED;
            return eco_tide_score(&t->tide)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
        case ECO_AUTO_ARC:
            if(!eco_tide_ready(&t->tide)) return ECO_EDIT_INVALID;
            if(eco_target_mode(t)==ECO_AUTO_ARC) return ECO_EDIT_UNCHANGED;
            return eco_tide_arc(&t->tide)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
        default: return ECO_EDIT_INVALID;
    }
}
/* Capture the applied habitat, including during an autonomous performance.
 * Recall is an explicit edge event (not an idempotent mode assignment): an
 * intentional second trigger restarts the four-second journey from the
 * current applied habitat. Consumer must not replay stale trigger events.
 * Neither operation resets the ecology or invalidates the rate cache. */
static inline EcoEdit eco_target_memory_capture(EcoTargetPerformance *t,unsigned slot) {
    if(slot>=2u||!t->tide.perf.memory.running) return ECO_EDIT_INVALID;
    const EcoMemory *m=&t->tide.perf.memory;
    EcoEnvironment v=eco_perf_environment(&t->tide.perf);
    if((m->valid&(1u<<slot))&&m->slots[slot].f==v.f&&m->slots[slot].s==v.s&&m->slots[slot].p==v.p)
        return ECO_EDIT_UNCHANGED;
    return eco_perf_capture(&t->tide.perf,slot)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
}
static inline EcoEdit eco_target_memory_recall(EcoTargetPerformance *t,unsigned slot) {
    return eco_tide_recall(&t->tide,slot)?ECO_EDIT_CHANGED:ECO_EDIT_INVALID;
}
typedef struct { EcoEnvironment slots[2]; uint8_t valid; } EcoTargetMemoryView;
static inline EcoTargetMemoryView eco_target_memory_view(const EcoTargetPerformance *t) {
    const EcoMemory *m=&t->tide.perf.memory;
    EcoTargetMemoryView v={{m->slots[0],m->slots[1]},m->valid};
    return v;
}
/* Actual audio-owner state, not producer predictions or a wire layout.
 * The consumer must serialize snapshot acquisition with render and copy it
 * out under its own synchronization before publishing or drawing it. */
typedef struct {
    uint32_t ticks;
    uint16_t resource[ECO_PATCHES];
    uint16_t remaining, completed;
    uint8_t mode, goal, playing, running, fertility, sharing, pressure, living, frozen;
} EcoTargetView;
static inline EcoTargetView eco_target_view(const EcoTargetPerformance *t) {
    const Eco *e=&t->tide.perf.core;
    EcoTargetView v={0};
    v.ticks=e->ticks; v.mode=(uint8_t)eco_target_mode(t);
    v.playing=t->playing; v.running=t->tide.perf.memory.running;
    v.fertility=e->fertility; v.sharing=e->sharing; v.pressure=e->pressure; v.frozen=e->ablation;
    for(unsigned i=0;i<ECO_AGENTS;++i) v.living+=(uint8_t)(e->a[i].alive!=0);
    for(unsigned i=0;i<ECO_PATCHES;++i) v.resource[i]=e->resource[i];
    if(v.mode==ECO_AUTO_LIVE||v.mode==ECO_AUTO_SCORE) {
        v.goal=t->tide.goal; v.remaining=t->tide.remaining; v.completed=t->tide.completed;
    } else if(v.mode==ECO_AUTO_ARC) {
        v.remaining=t->tide.perf.arc.remaining; v.completed=t->tide.perf.arc.completed;
    } else if(v.mode==ECO_AUTO_MEMORY) {
        v.remaining=t->tide.perf.memory_remaining;
        /* Progress advances when a control block is applied; report only
         * fully rendered blocks, consistently with Tide and Arc. */
        v.completed=t->tide.perf.memory.active?t->tide.perf.memory.progress:ECO_MEMORY_BLOCKS;
        if(v.remaining) --v.completed;
    }
    return v;
}
#endif
