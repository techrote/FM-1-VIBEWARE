#ifndef VW_ECOPHON_PANEL_RUNTIME_H
#define VW_ECOPHON_PANEL_RUNTIME_H
#include "target_performance.h"
#include "rate.h"
/* Main submits under IRQ exclusion; the audio owner alone applies edits.
 * This is a standalone panel seam, not a companion wire contract. */
#define ECO_PANEL_CAPACITY 8u
enum { EP_PRESET=1u, EP_KEY=2u, EP_PLAY=4u, EP_SEQ=8u, EP_HOME=16u };
typedef struct {
    int32_t fertility_delta, pressure_delta, sharing_delta;
    uint8_t flags, pressure, memory; /* memory: 1/2 capture, 3/4 recall */
} EcoPanelEvent;
typedef struct {
    EcoPanelEvent event[ECO_PANEL_CAPACITY];
    uint8_t count, panic;
} EcoPanelQueue;
typedef struct {
    EcoTargetPerformance target;
    VwRate rate;
    uint8_t initialized, preset;
} EcoPanelRuntime;
static inline int eco_panel_submit(EcoPanelQueue *q,const EcoPanelEvent *e) {
    if(e->flags&~31u||e->memory>4u)return 0;
    if(e->flags&EP_HOME) {q->count=0;q->panic=1;return 1;}
    if(q->panic||q->count==ECO_PANEL_CAPACITY)return 0;
    q->event[q->count++]=*e;return 1;
}
static inline void eco_panel_reset_target(EcoPanelRuntime *r,unsigned preset) {
    if(eco_target_reset(&r->target,42,preset)) {
        r->initialized=1;r->preset=(uint8_t)preset;vw_rate_clear(&r->rate);
    }
}
static inline void eco_panel_event_apply(EcoPanelRuntime *r,const EcoPanelEvent *e) {
    EcoTargetPerformance *t=&r->target;
    if(e->flags&EP_PRESET)eco_panel_reset_target(r,(r->preset+1u)&3u);
    if(e->flags&EP_KEY)(void)eco_target_edit(t,ECO_FIELD_PRESSURE,e->pressure,0);
    if(e->fertility_delta)(void)eco_target_edit(t,ECO_FIELD_FERTILITY,e->fertility_delta,1);
    if(e->pressure_delta)(void)eco_target_edit(t,ECO_FIELD_PRESSURE,e->pressure_delta,1);
    if(e->sharing_delta)(void)eco_target_edit(t,ECO_FIELD_SHARING,e->sharing_delta,1);
    if(e->memory<=2u&&e->memory)(void)eco_target_memory_capture(t,e->memory-1u);
    else if(e->memory)(void)eco_target_memory_recall(t,e->memory-3u);
    if(e->flags&EP_SEQ) {
        EcoTargetMode mode=eco_target_mode(t);
        if(mode==ECO_AUTO_LIVE)(void)eco_target_automation(t,ECO_AUTO_SCORE,0);
        else if(mode==ECO_AUTO_SCORE)(void)eco_target_automation(t,ECO_AUTO_ARC,0);
        else if(mode==ECO_AUTO_ARC)(void)eco_target_automation(t,ECO_AUTO_HOLD,0);
        else (void)eco_target_automation(t,ECO_AUTO_LIVE,3);
    }
    if(e->flags&EP_PLAY&&eco_target_play(t,!t->playing)==ECO_EDIT_CHANGED)
        vw_rate_clear(&r->rate);
}
static inline void eco_panel_boundary(EcoPanelQueue *q,EcoPanelRuntime *r,int32_t *out,uint32_t n) {
    if(!r->initialized)eco_panel_reset_target(r,0);
    if(q->panic) {eco_target_panic(&r->target);vw_rate_clear(&r->rate);}
    else for(unsigned i=0;i<q->count;++i)eco_panel_event_apply(r,&q->event[i]);
    q->count=0;q->panic=0;
    if(!r->target.playing)return;
    for(uint32_t i=0;i<n;++i) {
        int32_t v=vw_rate_step(&r->rate,eco_target_next,&r->target);
        out[2u*i]+=v;out[2u*i+1u]+=v;
    }
}
#endif
