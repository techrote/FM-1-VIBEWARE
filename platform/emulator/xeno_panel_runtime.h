#ifndef VW_XENO_PANEL_RUNTIME_H
#define VW_XENO_PANEL_RUNTIME_H
#include "target_performance.h"
#include "rate.h"
/* Standalone panel events, not CY1 IDs. Main submits under IRQ exclusion;
 * only the audio owner applies commands. PLAY is an explicit latch. */
#define XENO_PANEL_CAPACITY 8u
#define XENO_PANEL_JOURNEY_STEPS 200u
#define XENO_PANEL_SEED 0x43594431u
enum { XP_PRESET=1u, XP_KEY=2u, XP_PLAY=4u, XP_SEQ=8u, XP_HOME=16u, XP_CAPTURE=32u, XP_RECALL=64u };
typedef struct {
    int32_t damping, excitation, coupling;
    uint8_t flags, note, slot;
} XenoPanelEvent;
typedef struct {
    XenoPanelEvent event[XENO_PANEL_CAPACITY];
    uint8_t count, panic;
} XenoPanelQueue;
typedef struct {
    XenoTargetPerformance target;
    VwRate rate;
    uint8_t initialized, preset, playing, note, next_factory;
} XenoPanelRuntime;
static inline int xeno_panel_submit(XenoPanelQueue *q,const XenoPanelEvent *e) {
    if(e->flags&XP_HOME) {q->count=0;q->panic=1;return 1;}
    if(e->flags&~127u || ((e->flags&XP_KEY) && (e->note<48u || e->note>74u)))return 0;
    unsigned memory=e->flags&(XP_CAPTURE|XP_RECALL);
    if(memory && (e->slot>=2u || memory==(XP_CAPTURE|XP_RECALL) ||
       (e->flags&(XP_KEY|XP_SEQ|XP_PRESET|XP_PLAY))))return 0;
    if(q->panic||q->count>=XENO_PANEL_CAPACITY)return 0;
    q->event[q->count++]=*e;return 1;
}
static inline void xeno_panel_mute(XenoPanelRuntime *r) {
    xeno_performance_panic(&r->target.perf,&r->target.core);
    vw_rate_clear(&r->rate);r->playing=0;
}
static inline void xeno_panel_reset(XenoPanelRuntime *r,unsigned preset) {
    (void)xeno_performance_reset(&r->target.perf,&r->target.core,XENO_PANEL_SEED,preset);
    vw_rate_clear(&r->rate);r->initialized=1;r->preset=(uint8_t)preset;
    r->playing=0;r->note=48;r->next_factory=0;
}
static inline void xeno_panel_apply(XenoPanelRuntime *r,const XenoPanelEvent *e) {
    XenoTargetPerformance *t=&r->target;
    if(e->flags&XP_PRESET)xeno_panel_reset(r,(r->preset+1u)%XENO_PRESETS);
    if(e->damping)(void)xeno_performance_edit(&t->perf,&t->core,XENO_EDIT_DAMPING,e->damping,1);
    if(e->excitation)(void)xeno_performance_edit(&t->perf,&t->core,XENO_EDIT_EXCITATION,e->excitation,1);
    if(e->coupling)(void)xeno_performance_edit(&t->perf,&t->core,XENO_EDIT_COUPLING,e->coupling,1);
    if(e->flags&XP_CAPTURE)(void)xeno_memory_capture(&t->perf.bank,e->slot,&t->core);
    if(e->flags&XP_RECALL)(void)xeno_performance_recall(&t->perf,&t->core,e->slot,XENO_PANEL_JOURNEY_STEPS);
    if(e->flags&XP_SEQ) {
        if(xeno_target_factory(t,r->next_factory,XENO_PANEL_JOURNEY_STEPS))
            r->next_factory=(uint8_t)((r->next_factory+1u)%XENO_FACTORY_PATCHES);
    }
    if(e->flags&XP_KEY)r->note=e->note;
    if(e->flags&XP_PLAY) {
        if(r->playing)xeno_panel_mute(r);
        else {r->playing=1;xeno_strike(&t->core,r->note,110);}
    } else if((e->flags&XP_KEY)&&r->playing)xeno_strike(&t->core,r->note,110);
}
static inline void xeno_panel_boundary(XenoPanelQueue *q,XenoPanelRuntime *r,int32_t *out,uint32_t n) {
    if(!r->initialized)xeno_panel_reset(r,0);
    if(q->panic)xeno_panel_mute(r);
    else for(unsigned i=0;i<q->count;++i)xeno_panel_apply(r,&q->event[i]);
    q->count=0;q->panic=0;
    /* Even with PLAY off, a material journey advances at the audio clock;
     * panic cancels it and clears the cached sample. */
    if(!r->playing&&!r->target.perf.morph.active){vw_rate_clear(&r->rate);return;}
    for(uint32_t i=0;i<n;++i) {
        int32_t v=vw_rate_step(&r->rate,xeno_target_next,&r->target);
        if(r->playing) {out[2u*i]+=v;out[2u*i+1u]+=v;}
        else if(!r->target.perf.morph.active){vw_rate_clear(&r->rate);break;}
    }
}
#endif
