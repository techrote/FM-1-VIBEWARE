#ifndef VW_CHRONO_PANEL_EVENTS_H
#define VW_CHRONO_PANEL_EVENTS_H
#include "chrono_ingress.h"
#include "chrono_pattern_toggle.h"
#include "pattern_transform.h"
/* Serialized local panel events, not a transport or wire contract. Producer
 * excludes the audio ISR. The ISR drains once before rendering; no stale
 * producer-side absolute macro or play snapshot is reapplied. */
#define CM_PANEL_CAPACITY 8u
enum { CM_PANEL_PRESET=1u, CM_PANEL_KEY=2u, CM_PANEL_PLAY=4u,
       CM_PANEL_SEQ=8u, CM_PANEL_HOME=16u };
typedef struct {
    int32_t tempo_delta, warp_delta, variation_delta;
    int8_t key_warp;
    uint8_t flags, pattern_lane;
    uint16_t pattern_toggle;
    int32_t rotation_delta, density_delta;
} CmPanelEvent;
typedef struct {
    CmPanelEvent events[CM_PANEL_CAPACITY];
    uint8_t count;
} CmPanelQueue;
static inline int cm_panel_event_submit(CmPanelQueue *p,CmIngress *q,const CmPanelEvent *e) {
    if(e->flags&~31u)return 0;
    /* HOME is global and non-droppable even when either queue is full. */
    if(e->flags&CM_PANEL_HOME) {p->count=0;cm_ingress_panel_panic(q);return 1;}
    if((e->flags&CM_PANEL_KEY)&&(e->key_warp< -60||e->key_warp>60))return 0;
    if((e->pattern_toggle||e->rotation_delta||e->density_delta)&&e->pattern_lane>=CM_LANES)return 0;
    if(!e->flags&&!e->tempo_delta&&!e->warp_delta&&!e->variation_delta&&!e->pattern_toggle&&!e->rotation_delta&&!e->density_delta)return 1;
    if(q->barrier==2||p->count==CM_PANEL_CAPACITY)return 0;
    p->events[p->count++]=*e;return 1;
}
static inline void cm_panel_event_apply(CmRuntime *r,const CmPanelEvent *e) {
    static const cm_scene_bank bank={.slots={
        {.bpm=112,.mask={0x49,0x15,0x529},.warp=24,.variation=12,.length={7,5,11}},
        {.bpm=142,.mask={0x15,0x129,0x55},.warp=-32,.variation=27,.length={5,9,7}},
        {.bpm=84,.mask={0x125,0x49,0x1255},.warp=48,.variation=4,.length={9,7,13}}
    },.occupied=7};
    unsigned playing=r->core.playing||r->retiring;
    if(e->flags&CM_PANEL_PRESET) {
        (void)cm_runtime_reset(r,(r->core.preset+1u)%3u,42);
        if(playing)(void)cm_runtime_transport(r,CM_ORIGIN_PANEL,CM_TRANSPORT_START);
    }
    /* Relative encoder changes start from the actual applied audio state,
     * including remote edits or the active score cue. Only changed values
     * cancel a score; untouched macros, patterns and transport are retained. */
    unsigned bpm=(unsigned)cm_panel_adjust(r->core.bpm,e->tempo_delta,40,220);
    int warp=cm_panel_adjust((e->flags&CM_PANEL_KEY)?e->key_warp:r->core.warp,e->warp_delta,-60,60);
    unsigned variation=(unsigned)cm_panel_adjust(r->core.variation,e->variation_delta,0,100);
    if(bpm!=r->core.bpm||warp!=r->core.warp||variation!=r->core.variation) {
        (void)cm_controls(&r->core,bpm,warp,variation);
        cm_sample_score_cancel(&r->score);
    }
    if(e->pattern_toggle)(void)cm_panel_pattern_toggle(&r->score,&r->core,e->pattern_lane,e->pattern_toggle);
    if(e->rotation_delta||e->density_delta)
        (void)cm_transform_relative(&r->score,&r->core,e->pattern_lane,e->rotation_delta,e->density_delta,0,0);
    if(e->flags&CM_PANEL_SEQ) {
        (void)cm_runtime_transport(r,CM_ORIGIN_PANEL,CM_TRANSPORT_START);
        (void)cm_runtime_score_begin(r,&bank,4);
    } else if(e->flags&CM_PANEL_PLAY) {
        (void)cm_runtime_transport(r,CM_ORIGIN_PANEL,playing?CM_TRANSPORT_STOP:CM_TRANSPORT_START);
    }
}
/* Remote loss/barrier/commands precede local edges at a common audio boundary.
 * Any global panic discards both pending queues; fresh actions must be
 * submitted after that boundary. Ordinary remote STOP cannot cancel local
 * panel actions or panel-owned scores. This does not acknowledge a wire event. */
static inline void cm_panel_boundary(CmPanelQueue *p,CmIngress *q,CmRuntime *r,int32_t *out,uint32_t n) {
    if(!r->initialized)(void)cm_runtime_reset(r,0,42);
    unsigned panic=q->barrier==2;
    (void)cm_ingress_drain(q,r);
    if(!panic)for(unsigned i=0;i<p->count;i++)cm_panel_event_apply(r,&p->events[i]);
    p->count=0;
    cm_runtime_audio(r,out,n);
}
#endif
