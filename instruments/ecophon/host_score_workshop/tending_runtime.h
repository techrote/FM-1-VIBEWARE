#ifndef ECOPHON_TENDING_RUNTIME_H
#define ECOPHON_TENDING_RUNTIME_H
/* Instrument-local, serialized control/render API. No transport or allocation.
 * Feedback law derived from frozen 513a1165f87aaf9e0123b80e6100f0b166c8e91f.
 * A request takes effect at the next 2400-frame boundary (<=100ms at 24kHz).
 * Muting is immediate; ecological time continues. Reset discards pending state.
 * Callers serialize all operations on the audio owner; snapshots are value copies. */
#include "ecophon.h"
#define ECO_TENDING_PERIOD 2400u
#define ECO_TENDING_PROFILE 1u

typedef struct {
    unsigned fertility, sharing, pressure, target, strength, contraction;
} EcoTendingRequest;
typedef struct {
    Eco core;
    EcoTendingRequest request, active;
    unsigned remaining, fertility, sharing, pressure;
} EcoTending;
typedef struct {
    unsigned population, resources, fertility, sharing, pressure;
    unsigned target, strength, contraction, muted, remaining;
    uint32_t ticks, births, deaths;
} EcoTendingSnapshot;
static inline int et_valid(EcoTendingRequest q) {
    return q.fertility<=255u && q.sharing<=255u && q.pressure<=255u &&
        q.target<=ECO_AGENTS && q.strength<=100u && q.contraction<=1u;
}
static inline int et_clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static inline unsigned et_slew(unsigned old,int target){return (unsigned)((int)old+et_clamp(target-(int)old,-8,8));}
static inline unsigned et_population(const Eco *e){unsigned n=0;for(unsigned i=0;i<ECO_AGENTS;++i)n+=e->a[i].alive!=0;return n;}
static inline unsigned et_resources(const Eco *e){unsigned n=0;for(unsigned i=0;i<ECO_PATCHES;++i)n+=e->resource[i];return n;}
static inline int et_reset(EcoTending *t,uint32_t seed,unsigned preset,EcoTendingRequest q){
    if(!et_valid(q)||preset>2u)return 0;
    eco_reset(&t->core,seed,preset);t->request=q;t->active=q;t->remaining=0;
    t->fertility=q.fertility;t->sharing=q.sharing;t->pressure=q.pressure;
    eco_controls(&t->core,q.fertility,q.sharing,q.pressure,0);return 1;
}
static inline int et_offer(EcoTending *t,EcoTendingRequest q){
    if(!et_valid(q))return 0;
    t->request=q;return 1;
}
static inline void et_mute(EcoTending *t,unsigned mute){eco_mute(&t->core,mute);}
static inline void et_update(EcoTending *t){
    EcoTendingRequest q=t->request;t->active=q;
    int deficit=(int)q.target-(int)et_population(&t->core);
    int scarcity=et_clamp((1800-(int)(et_resources(&t->core)/ECO_PATCHES))/16,-80,100);
    int surplus=q.contraction && deficit<0;
    if(surplus)scarcity=0;
    int f=et_clamp((int)q.fertility+(deficit*22+scarcity-(surplus?85:0))*(int)q.strength/100,0,255);
    int s=et_clamp((int)q.sharing+(deficit*12+scarcity/2-(surplus?30:0))*(int)q.strength/100,0,255);
    int p=et_clamp((int)q.pressure+(-deficit*24-scarcity/2+(surplus?70:0))*(int)q.strength/100,0,255);
    t->fertility=q.strength?et_slew(t->fertility,f):(unsigned)f;
    t->sharing=q.strength?et_slew(t->sharing,s):(unsigned)s;
    t->pressure=q.strength?et_slew(t->pressure,p):(unsigned)p;
    eco_controls(&t->core,t->fertility,t->sharing,t->pressure,0);
}
static inline void et_render(EcoTending *t,int16_t *out,size_t frames){
    while(frames){
        if(!t->remaining){et_update(t);t->remaining=ECO_TENDING_PERIOD;}
        size_t n=frames<t->remaining?frames:t->remaining;
        eco_render(&t->core,out,n);out+=n;frames-=n;t->remaining-=(unsigned)n;
    }
}
static inline EcoTendingSnapshot et_snapshot(const EcoTending *t){
    EcoTendingSnapshot v={et_population(&t->core),et_resources(&t->core),t->fertility,t->sharing,t->pressure,
        t->active.target,t->active.strength,t->active.contraction,t->core.muted,t->remaining,
        t->core.ticks,t->core.births,t->core.deaths};return v;
}
#endif
