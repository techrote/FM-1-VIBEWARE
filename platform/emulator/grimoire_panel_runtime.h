#ifndef VIBEWARE_GRIMOIRE_PANEL_RUNTIME_H
#define VIBEWARE_GRIMOIRE_PANEL_RUNTIME_H
#include "target_performance.h"
#include "rate.h"
/* One main producer, one audio consumer. Caller excludes IRQs on submit and
 * on observation. No rendering under producer lock. HOME is an unconditional
 * barrier, including when the queue is full. */
enum { GRP_KEY=1, GRP_PRESET=2, GRP_PLAY=4, GRP_SEQ=8, GRP_RESUME=16, GRP_HOME=32 };
typedef struct { uint8_t flags,x; int8_t delta; } GrPanelEvent;
typedef struct { GrPanelEvent events[8]; uint8_t count; } GrPanelQueue;
typedef struct { GrTargetPerformance target; VwRate rate; uint8_t initialized,muted,shape; } GrPanelRuntime;
static inline int gr_panel_submit(GrPanelQueue *q,GrPanelEvent e) {
    if(e.flags&GRP_HOME){q->count=1;q->events[0]=(GrPanelEvent){GRP_HOME,0,0};return 1;}
    /* Wait for the audio owner to consume HOME before re-arming. */
    if(q->count==8u||(q->count&&q->events[0].flags==GRP_HOME))return 0;
    q->events[q->count++]=e;return 1;
}
static inline void gr_panel_init(GrPanelRuntime *r) {
    if(r->initialized)return;
    (void)grp_reset(&r->target.performance,&r->target.orbit,0);
    vw_rate_clear(&r->rate);r->muted=1;r->shape=2;r->initialized=1;
}
static inline void gr_panel_apply(GrPanelRuntime *r,GrPanelEvent e) {
    GrTargetPerformance *t=&r->target;Orbit *o=&t->orbit;
    if(e.flags&GRP_HOME){grp_panic(&t->performance,o);vw_rate_clear(&r->rate);r->muted=1;return;}
    if(e.flags&GRP_PRESET){unsigned x=o->x,y=o->y,g=o->gate;
        (void)grp_reset(&t->performance,o,(o->preset+1u)%3u);
        orbit_xy(o,x,y);orbit_gate(o,g);vw_rate_clear(&r->rate);}
    if(e.flags&GRP_KEY)(void)grt_axis(t,0,e.x);
    if(e.delta)(void)grp_edit_delta(&t->performance,o,1,e.delta);
    if(e.flags&GRP_PLAY){orbit_gate(o,!o->gate);r->muted=0;}
    if((e.flags&GRP_SEQ)&&!r->muted){r->shape=(uint8_t)((r->shape+1u)%3u);(void)grp_start(&t->performance,r->shape,4,1,1);}
    if(e.flags&GRP_RESUME)grp_resume(&t->performance,o);
}
static inline void gr_panel_boundary(GrPanelQueue *q,GrPanelRuntime *r,int32_t *out,uint32_t n) {
    gr_panel_init(r);
    for(unsigned i=0;i<q->count;i++)gr_panel_apply(r,q->events[i]);
    q->count=0;
    if(!r->muted)for(uint32_t i=0;i<n;i++){
        int32_t v=vw_rate_step(&r->rate,grt_next,&r->target);out[2u*i]+=v;out[2u*i+1u]+=v;
    }
}
#endif
