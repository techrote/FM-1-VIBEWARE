#ifndef GRIMOIRE_TARGET_PERFORMANCE_H
#define GRIMOIRE_TARGET_PERFORMANCE_H
#include "panel_edit.h"
/* Instrument-side audio-owner context for the shared VwNext callback.
 * Zero-initialize, then grp_reset. PLATFORM owns the rate cache, gate origin,
 * command ordering and transport. Reset/panic must also clear that cache;
 * ordinary gestures, release and resume must not clear it. */
typedef struct {
    Orbit orbit;
    GrPanelPerformance performance;
} GrTargetPerformance;
static inline int16_t grt_next(void *ctx) {
    GrTargetPerformance *t=ctx;
    int16_t v;
    grp_render(&t->performance,&t->orbit,&v,1);
    return v;
}
/* A detached absolute-axis command reads the other applied axis at execution. */
static inline int grt_axis(GrTargetPerformance *t,unsigned axis,unsigned value) {
    if(axis>1u||value>127u)return GR_EDIT_INVALID;
    return grp_edit_xy(&t->performance,&t->orbit,axis?t->orbit.x:value,axis?value:t->orbit.y);
}
/* Capture only at the serialized audio owner, after rendering the block.
 * This is generated audio-owner state, not a playback-clock or wire receipt. */
typedef struct {
    uint32_t ticks, left, energy;
    uint8_t x,y,preset,gate,phase,speed,manual,blend;
    int8_t direction;
} GrTargetSnapshot;
static inline GrTargetSnapshot grt_snapshot(const GrTargetPerformance *t) {
    const Orbit *o=&t->orbit;
    const GrSampleRibbon *r=&t->performance.ribbon;
    GrTargetSnapshot s={o->ticks,t->performance.left,o->energy,o->x,o->y,o->preset,o->gate,
        r->phase,r->speed,r->manual,r->blend,r->speed?r->direction:0};
    return s;
}
#endif
