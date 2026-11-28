#ifndef VW_CHRONO_INGRESS_H
#define VW_CHRONO_INGRESS_H
#include "chrono_runtime.h"
/* Local semantic ingress, NOT a wire profile or a thread-safe queue. The
 * producer must validate transport/profile/sequence first. On the single-core
 * target, serialize producer calls with the audio ISR using the existing IRQ
 * exclusion; the consumer alone drains at an audio boundary. Never combine
 * this with the legacy level-triggered packed-panel renderer. */
#define CM_INGRESS_CAPACITY 8u
enum { CM_INGRESS_START, CM_INGRESS_STOP, CM_INGRESS_PANIC,
       CM_INGRESS_SCENE, CM_INGRESS_RESET };
typedef struct {
    cm_scene scene;
    uint32_t seed;
    uint8_t kind, preset;
} CmIngressEvent;
typedef struct {
    CmIngressEvent events[CM_INGRESS_CAPACITY];
    uint32_t generation;
    uint8_t live, count, loss, barrier;
} CmIngress;
/* The generation is local and never reused within this object's lifetime.
 * A new connection must follow explicit loss of the previous connection. */
static inline uint32_t cm_ingress_open(CmIngress *q,unsigned version) {
    if(version!=CM_PERFORMANCE_VERSION||q->live||q->generation==UINT32_MAX)return 0;
    q->live=1;return ++q->generation;
}
static inline int cm_ingress_live(const CmIngress *q,uint32_t generation) {
    return q->live && generation && generation==q->generation;
}
static inline int cm_ingress_close(CmIngress *q,uint32_t generation) {
    if(!cm_ingress_live(q,generation))return 0;
    q->live=0;q->count=0;q->loss=1;
    /* An already accepted explicit global panic survives session loss. */
    if(q->barrier==1)q->barrier=0;
    return 1;
}
/* STOP and PANIC are barriers, not droppable queue entries. Cancel all older
 * remote events and reject new normal events until the boundary acknowledges
 * the barrier. PANIC dominates STOP. A stale generation cannot set either. */
static inline int cm_ingress_submit(CmIngress *q,uint32_t generation,const CmIngressEvent *e) {
    if(!cm_ingress_live(q,generation))return 0;
    if(e->kind==CM_INGRESS_STOP||e->kind==CM_INGRESS_PANIC) {
        q->count=0;
        if(e->kind==CM_INGRESS_PANIC)q->barrier=2;
        else if(!q->barrier)q->barrier=1;
        return 1;
    }
    if(q->barrier||q->count==CM_INGRESS_CAPACITY)return 0;
    switch(e->kind) {
    case CM_INGRESS_START:break;
    case CM_INGRESS_SCENE:if(!cm_scene_valid(&e->scene))return 0;break;
    case CM_INGRESS_RESET:if(e->preset>=3u)return 0;break;
    default:return 0;
    }
    q->events[q->count++]=*e;return 1;
}
/* A panel HOME barrier is global and discards older remote ingress too. */
static inline void cm_ingress_panel_panic(CmIngress *q) {q->count=0;q->barrier=2;}
/* Up to eight normal events, one loss and one safety barrier per boundary.
 * Loss precedes any fresh-generation event; no stale replay after reconnect.
 * Caller must initialize the runtime before exposing ingress. This return
 * value counts consumed operations, NOT a transport acknowledgement. */
static inline unsigned cm_ingress_drain(CmIngress *q,CmRuntime *r) {
    unsigned n=0;
    if(!r->initialized)return 0;
    if(q->loss) {
        (void)cm_runtime_transport(r,CM_ORIGIN_SESSION_LOST,CM_TRANSPORT_STOP);
        q->loss=0;n++;
    }
    if(q->barrier) {
        (void)cm_runtime_transport(r,CM_ORIGIN_COMPANION,
            q->barrier==2?CM_TRANSPORT_PANIC:CM_TRANSPORT_STOP);
        q->barrier=0;n++;
    }
    for(unsigned i=0;i<q->count;i++) {
        const CmIngressEvent *e=&q->events[i];
        switch(e->kind) {
        case CM_INGRESS_START:(void)cm_runtime_transport(r,CM_ORIGIN_COMPANION,CM_TRANSPORT_START);break;
        case CM_INGRESS_SCENE:(void)cm_runtime_scene(r,&e->scene);break;
        case CM_INGRESS_RESET:(void)cm_runtime_reset(r,e->preset,e->seed);break;
        default:break;
        }
        n++;
    }
    q->count=0;return n;
}
#endif
