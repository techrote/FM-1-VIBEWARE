#ifndef ECOPHON_SAMPLE_PERFORMANCE_H
#define ECOPHON_SAMPLE_PERFORMANCE_H
/* Instrument-local audio-owner adapter, not a transport or shared ABI.
 * All calls are serialized by the consumer. Reset before first render;
 * initialize the enclosing object to zero before first reset. */
#include "habitat_arc.h"
#include "environment_memory.h"
typedef struct {
    Eco core;
    EcoArc arc;
    EcoMemory memory;
    uint16_t memory_remaining;
} EcoPerformance;
static inline EcoEnvironment eco_perf_environment(const EcoPerformance *p) {
    return (EcoEnvironment){p->core.fertility,p->core.sharing,p->core.pressure};
}
static inline void eco_perf_cancel(EcoPerformance *p) {
    eco_arc_cancel(&p->arc);
    eco_memory_cancel(&p->memory);
    p->memory_remaining=0;
}
static inline int eco_perf_reset(EcoPerformance *p,uint32_t seed,unsigned preset) {
    if(preset>=3u) return 0;
    eco_perf_cancel(p);
    eco_reset(&p->core,seed,preset);
    eco_memory_reset(&p->memory,eco_perf_environment(p));
    return 1;
}
static inline int eco_perf_manual(EcoPerformance *p,unsigned f,unsigned s,unsigned pressure,unsigned freeze) {
    if(!p->memory.running||f>255u||s>255u||pressure>255u||freeze>1u) return 0;
    eco_perf_cancel(p);
    eco_controls(&p->core,f,s,pressure,freeze);
    eco_memory_manual(&p->memory,f,s,pressure);
    eco_memory_freeze(&p->memory,freeze);
    return 1;
}
static inline int eco_perf_arc(EcoPerformance *p) {
    if(!p->memory.running||!eco_arc_arm(&p->arc,&p->core)) return 0;
    eco_memory_cancel(&p->memory);
    p->memory_remaining=0;
    return 1;
}
static inline int eco_perf_capture(EcoPerformance *p,unsigned slot) {
    if(!p->memory.running||slot>=2u) return 0;
    p->memory.current=eco_perf_environment(p);
    return eco_memory_capture(&p->memory,slot);
}
static inline int eco_perf_recall(EcoPerformance *p,unsigned slot) {
    if(!p->memory.running||p->core.muted||p->core.ablation||slot>=2u||!(p->memory.valid&(1u<<slot))) return 0;
    p->memory.current=eco_perf_environment(p);
    if(!eco_memory_recall(&p->memory,slot)) return 0;
    eco_arc_cancel(&p->arc);
    p->memory_remaining=0;
    return 1;
}
static inline void eco_perf_panic(EcoPerformance *p) {
    eco_perf_cancel(p);
    eco_memory_stop(&p->memory);
    eco_mute(&p->core,1);
}
static inline void eco_perf_render(EcoPerformance *p,int16_t *out,size_t frames) {
    while(frames) {
        if(!p->memory_remaining&&!p->memory.active) {
            eco_arc_render(&p->arc,&p->core,out,frames);
            return;
        }
        if(!p->memory_remaining) {
            EcoEnvironment v=eco_memory_next(&p->memory);
            eco_controls(&p->core,v.f,v.s,v.p,0);
            p->memory_remaining=(uint16_t)ECO_ARC_FRAMES;
        }
        size_t n=frames<p->memory_remaining?frames:p->memory_remaining;
        eco_render(&p->core,out,n);
        p->memory_remaining=(uint16_t)(p->memory_remaining-n);
        out+=n; frames-=n;
    }
}
#endif
