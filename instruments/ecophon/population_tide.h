#ifndef ECOPHON_POPULATION_TIDE_H
#define ECOPHON_POPULATION_TIDE_H
/* Native 10 Hz population feedback; serialized audio owner only. No wire ABI. */
#include "sample_performance.h"
#define ECO_TIDE_BLOCKS 320u
typedef struct {
    EcoPerformance perf;
    uint16_t remaining, completed;
    uint8_t mode, goal; /* 0 idle, 1 live, 2 authored score */
} EcoTide;
static inline void eco_tide_stop(EcoTide *t) {
    t->mode=0; t->remaining=0;
}
static inline int eco_tide_reset(EcoTide *t,uint32_t seed,unsigned preset) {
    if(!eco_perf_reset(&t->perf,seed,preset)) return 0;
    eco_tide_stop(t); t->completed=0; t->goal=0; return 1;
}
static inline int eco_tide_ready(const EcoTide *t) {
    return t->perf.memory.running&&!t->perf.core.muted&&!t->perf.core.ablation;
}
static inline int eco_tide_start(EcoTide *t,unsigned goal) {
    if(goal<1u||goal>ECO_AGENTS||!eco_tide_ready(t)) return 0;
    if(t->mode==1u) { t->goal=(uint8_t)goal; return 1; }
    eco_perf_cancel(&t->perf); t->remaining=0; t->completed=0;
    t->goal=(uint8_t)goal; t->mode=1; return 1;
}
static inline int eco_tide_score(EcoTide *t) {
    if(!eco_tide_ready(t)) return 0;
    eco_perf_cancel(&t->perf); t->remaining=0; t->completed=0;
    t->goal=5; t->mode=2; return 1;
}
static inline int eco_tide_manual(EcoTide *t,unsigned f,unsigned s,unsigned p,unsigned freeze) {
    if(!eco_perf_manual(&t->perf,f,s,p,freeze)) return 0;
    eco_tide_stop(t); return 1;
}
static inline int eco_tide_arc(EcoTide *t) {
    if(!eco_perf_arc(&t->perf)) return 0;
    eco_tide_stop(t); return 1;
}
static inline int eco_tide_recall(EcoTide *t,unsigned slot) {
    if(!eco_perf_recall(&t->perf,slot)) return 0;
    eco_tide_stop(t); return 1;
}
static inline void eco_tide_panic(EcoTide *t) {
    eco_tide_stop(t); eco_perf_panic(&t->perf);
}
static inline unsigned eco_tide_slew(unsigned a,unsigned b) {
    if(b>a) return b-a>12u?a+12u:b;
    return a-b>12u?a-12u:b;
}
static inline void eco_tide_update(EcoTide *t) {
    Eco *e=&t->perf.core;
    if(t->mode==2u) {
        t->goal=(uint8_t)(t->completed<120u?5u:t->completed<220u?3u:6u);
        if(t->completed<40u) return;
    }
    unsigned living=0;
    for(unsigned i=0;i<ECO_AGENTS;++i) living+=e->a[i].alive!=0;
    unsigned f=180,s=190,p=60;
    if(living>(unsigned)t->goal+1u) {f=75;s=100;p=160;}
    else if(living+1u<t->goal) {f=255;s=220;p=0;}
    eco_controls(e,eco_tide_slew(e->fertility,f),eco_tide_slew(e->sharing,s),
                 eco_tide_slew(e->pressure,p),0);
}
static inline void eco_tide_render(EcoTide *t,int16_t *out,size_t frames) {
    if(!frames) return;
    if(!eco_tide_ready(t)) eco_tide_stop(t);
    while(frames) {
        if(!t->mode) { eco_perf_render(&t->perf,out,frames); return; }
        if(!t->remaining) { eco_tide_update(t); t->remaining=ECO_ARC_FRAMES; }
        size_t n=frames<t->remaining?frames:t->remaining;
        eco_perf_render(&t->perf,out,n);
        out+=n; frames-=n; t->remaining=(uint16_t)(t->remaining-n);
        if(!t->remaining&&t->mode==2u&&++t->completed==ECO_TIDE_BLOCKS) eco_tide_stop(t);
    }
}
#endif
