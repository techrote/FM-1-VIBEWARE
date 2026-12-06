/* SPDX-License-Identifier: MIT */
#ifndef VIBEWARE_GRIMOIRE_ORDERED_H
#define VIBEWARE_GRIMOIRE_ORDERED_H
#include "grimoire_control.h"
#include "grimoire_panel_runtime.h"
/* Main is the sole producer; it excludes IRQs for queue operations and state
 * copies. Audio owns the performance, applied axes, gate token and rate cache.
 * Eight normal slots plus one reserved safety slot. No new wire operations. */
enum { GCO_PANEL=0, GCO_LOSS=255, GCO_CAPACITY=8 };
typedef struct { uint8_t kind,a,b; GrPanelEvent panel; } GrCydEvent;
typedef struct { GrCydEvent events[GCO_CAPACITY+1]; uint32_t revision; uint8_t count; } GrCydQueue;
typedef struct {
    GrPanelRuntime panel;
    CydState state;
    uint32_t peak,env,energy;
    uint8_t owner,note,clear_pending;
} GrCydRuntime;
static inline int gr_cyd_valid(GrCydEvent e) {
    switch(e.kind) {
    case GCO_PANEL: return !(e.panel.flags&~63u)&&e.panel.x<=127u;
    case GCO_LOSS: case CYD_PANIC: return 1;
    case CYD_SET_PARAMETER: return e.a<2u&&e.b<=127u;
    case CYD_SET_PRESET: return e.a<3u;
    case CYD_NOTE: return e.a>=36u&&e.a<=59u&&e.b<=127u;
    default: return 0;
    }
}
static inline int gr_cyd_global_mute(GrCydEvent e) {
    return e.kind==CYD_PANIC||(e.kind==GCO_PANEL&&(e.panel.flags&GRP_HOME));
}
static inline int gr_cyd_submit(GrCydQueue *q,GrCydEvent e) {
    if(!gr_cyd_valid(e))return 0;
    if(q->count>=GCO_CAPACITY) {
        if(e.kind!=GCO_LOSS&&!gr_cyd_global_mute(e))return 0;
        /* When the reserved slot is occupied it is necessarily a safety
         * event, and no ordinary commands can have followed it. Global
         * mute supersedes loss; loss must never erase a global mute. */
        if(q->count==GCO_CAPACITY+1u) {
            if(gr_cyd_global_mute(e))q->events[GCO_CAPACITY]=e;
            q->revision++;return 1;
        }
    }
    q->events[q->count++]=e;q->revision++;return 1;
}
/* Foreground generation retirement: discard pending normal remote work,
 * retain panel/global mute order and the EARLIEST queued loss barrier.
 * Once that barrier executes, retained panel/PANIC events cannot acquire
 * remote ownership; later losses are redundant until a new remote command
 * survives to an audio boundary. Keep at most one loss, within the same
 * eight normal + one safety slots; an existing terminal global mute also
 * subsumes a new loss when the safety slot is full. Caller excludes IRQ. */
static inline void gr_cyd_retire(GrCydQueue *q) {
    unsigned kept=0,loss=0;
    for(unsigned i=0;i<q->count;i++) {
        const GrCydEvent e=q->events[i];
        if(e.kind==GCO_LOSS) {
            if(loss)continue;
            loss=1;
        } else if(e.kind!=GCO_PANEL&&e.kind!=CYD_PANIC)continue;
        if(kept!=i) {
            /* Explicit scalar stores: the freestanding target has no
             * memmove; do not let aggregate compaction lower to that call. */
            volatile GrCydEvent *d=&q->events[kept];
            d->kind=e.kind;d->a=e.a;d->b=e.b;
            d->panel.flags=e.panel.flags;d->panel.x=e.panel.x;d->panel.delta=e.panel.delta;
        }
        kept++;
    }
    q->count=(uint8_t)kept;
    if(loss)q->revision++;
    else (void)gr_cyd_submit(q,(GrCydEvent){GCO_LOSS,0,0,{0}});
}
static inline void gr_cyd_clear_peaks(GrCydRuntime *r) {r->peak=0;r->env=0;r->energy=0;}
static inline void gr_cyd_mute(GrCydRuntime *r) {
    gr_panel_apply(&r->panel,(GrPanelEvent){GRP_HOME,0,0});
    gr_cyd_clear_peaks(r);r->owner=CYD_ORBIT_OWNER_NONE;
}
static inline void gr_cyd_apply(GrCydRuntime *r,GrCydEvent e) {
    GrPanelRuntime *p=&r->panel;GrTargetPerformance *t=&p->target;Orbit *o=&t->orbit;
    switch(e.kind) {
    case GCO_LOSS:
        if(r->owner==CYD_ORBIT_OWNER_REMOTE)gr_cyd_mute(r);
        break;
    case CYD_PANIC: gr_cyd_mute(r);break;
    case CYD_SET_PARAMETER: (void)grt_axis(t,e.a,e.b);break;
    case CYD_SET_PRESET:
        (void)grp_reset(&t->performance,o,e.a);vw_rate_clear(&p->rate);
        p->muted=1;r->note=44;r->owner=CYD_ORBIT_OWNER_NONE;gr_cyd_clear_peaks(r);break;
    case CYD_NOTE:
        if(e.b){r->note=e.a;r->owner=CYD_ORBIT_OWNER_REMOTE;p->muted=0;orbit_gate(o,1);}
        else if(r->owner!=CYD_ORBIT_OWNER_PANEL&&r->note==e.a)orbit_gate(o,0);
        break;
    case GCO_PANEL:
        if(e.panel.flags&GRP_HOME){gr_cyd_mute(r);break;}
        gr_panel_apply(p,e.panel);
        if(e.panel.flags&GRP_PRESET)gr_cyd_clear_peaks(r);
        if((e.panel.flags&GRP_PLAY)&&o->gate){r->note=(uint8_t)(36u+o->x*23u/127u);r->owner=CYD_ORBIT_OWNER_PANEL;}
        if((e.panel.flags&GRP_SEQ)&&t->performance.left)r->owner=CYD_ORBIT_OWNER_PANEL;
        break;
    default: break;
    }
}
static inline int16_t gr_cyd_next(void *ctx) {
    GrCydRuntime *r=ctx;int16_t v=grt_next(&r->panel.target);Orbit *o=&r->panel.target.orbit;
    if(o->env>r->env)r->env=o->env;
    if(o->energy>r->energy)r->energy=o->energy;
    return v;
}
static inline void gr_cyd_boundary(GrCydQueue *q,GrCydRuntime *r,int32_t *out,uint32_t n) {
    if(!r->panel.initialized){gr_panel_init(&r->panel);r->note=44;}
    if(r->clear_pending){r->clear_pending=0;gr_cyd_clear_peaks(r);}
    for(unsigned i=0;i<q->count;i++)gr_cyd_apply(r,q->events[i]);
    q->count=0;
    if(!r->panel.muted)for(uint32_t i=0;i<n;i++) {
        int32_t v=vw_rate_step(&r->panel.rate,gr_cyd_next,r);uint32_t mag=(uint32_t)(v<0?-v:v);
        if(mag>r->peak)r->peak=mag;
        out[2u*i]+=v;out[2u*i+1u]+=v;
    }
    Orbit *o=&r->panel.target.orbit;
    r->state=(CydState){{0},0,0,0,{0},0,0};
    r->state.values[0]=o->x;r->state.values[1]=o->y;r->state.preset=o->preset;
    r->state.note=r->note;r->state.gate=o->gate;
    r->state.meters[0]=cyd_orbit_meter(r->env,32767u);r->state.meters[1]=cyd_orbit_meter(r->energy,28000u);
    r->state.output_peak=cyd_orbit_meter(r->peak,32768u);r->state.revision=(uint16_t)(q->revision&16383u);
}
static inline int gr_cyd_read(const GrCydQueue *q,GrCydRuntime *r,CydState *s) {
    if(q->count||!r->panel.initialized)return 0;
    *s=r->state;r->clear_pending=1;return 1;
}
#endif
