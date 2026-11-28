#ifndef VW_CHRONO_INGRESS_H
#define VW_CHRONO_INGRESS_H
#include "chrono_runtime.h"
#include "score_control.h"
/* Local semantic ingress, NOT a wire profile or a thread-safe queue. The
 * producer must validate transport/profile/sequence first. On the single-core
 * target, serialize producer calls with the audio ISR using the existing IRQ
 * exclusion; the consumer alone drains at an audio boundary. Never combine
 * this with the legacy level-triggered packed-panel renderer. */
#define CM_INGRESS_CAPACITY 8u
enum { CM_INGRESS_START, CM_INGRESS_STOP, CM_INGRESS_PANIC,
       CM_INGRESS_SCENE, CM_INGRESS_RESET, CM_INGRESS_KNOB, CM_INGRESS_PATTERN };
typedef struct {
    cm_scene scene;
    uint32_t seed;
    uint32_t request;
    uint16_t mask;
    uint8_t kind, preset, index, code, length;
} CmIngressEvent;
/* An edit receipt describes the state at application of that event, before
 * subsequent queued operations, panel edges or rendering. It is NOT a
 * current-state telemetry sample or a wire ACK. Request is a local opaque
 * nonzero correlation token, unique among outstanding edits. */
typedef struct {
    uint32_t generation, request;
    uint16_t mask;
    int16_t applied;
    uint8_t kind, index, result, canonical, length;
} CmIngressEditReceipt;
typedef struct {
    CmIngressEvent events[CM_INGRESS_CAPACITY];
    CmIngressEditReceipt receipts[CM_INGRESS_CAPACITY];
    uint32_t generation;
    uint8_t live, count, loss, barrier, receipt_count;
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
    q->live=0;q->count=0;q->receipt_count=0;q->loss=1;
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
        if(e->kind==CM_INGRESS_PANIC){q->barrier=2;q->receipt_count=0;}
        else if(!q->barrier)q->barrier=1;
        return 1;
    }
    if(q->barrier||q->count==CM_INGRESS_CAPACITY)return 0;
    switch(e->kind) {
    case CM_INGRESS_START:break;
    case CM_INGRESS_SCENE:if(!cm_scene_valid(&e->scene))return 0;break;
    case CM_INGRESS_RESET:if(e->preset>=3u)return 0;break;
    case CM_INGRESS_KNOB: {
        int value;
        if(!cm_knob_decode((cm_knob)e->index,e->code,&value))return 0;
        break;
    }
    case CM_INGRESS_PATTERN:
        if(e->index>=CM_LANES||e->length<1u||e->length>16u||
           e->mask>=(UINT32_C(1)<<e->length))return 0;
        break;
    default:return 0;
    }
    if(e->kind==CM_INGRESS_KNOB||e->kind==CM_INGRESS_PATTERN) {
        /* Conservatively reserve one result slot per queued event. Never
         * accept an edit whose applied receipt could be dropped for capacity. */
        if(!e->request||q->receipt_count+q->count>=CM_INGRESS_CAPACITY)return 0;
        for(unsigned i=0;i<q->receipt_count;i++)
            if(q->receipts[i].request==e->request)return 0;
        for(unsigned i=0;i<q->count;i++)
            if((q->events[i].kind==CM_INGRESS_KNOB||q->events[i].kind==CM_INGRESS_PATTERN)&&
               q->events[i].request==e->request)return 0;
    }
    q->events[q->count++]=*e;return 1;
}
/* Same IRQ exclusion as submit/open/close. A session loss or global panic
 * discards unread results and pending edits; cancellation is NOT success.
 * STOP discards queued edits but retains receipts of edits already applied. */
static inline int cm_ingress_take_edit(CmIngress *q,uint32_t generation,CmIngressEditReceipt *out) {
    if(!out||!cm_ingress_live(q,generation)||!q->receipt_count)return 0;
    *out=q->receipts[0];
    for(unsigned i=1;i<q->receipt_count;i++)q->receipts[i-1]=q->receipts[i];
    q->receipt_count--;
    return 1;
}
static inline void cm_ingress_apply_edit(CmIngress *q,CmRuntime *r,const CmIngressEvent *e) {
    CmIngressEditReceipt a={.generation=q->generation,.request=e->request,
        .kind=e->kind,.index=e->index,.result=CM_KNOB_REJECT};
    if(e->kind==CM_INGRESS_KNOB) {
        cm_knob_readback k={0};
        a.result=cm_score_knob_edit(&r->score,&r->core,(cm_knob)e->index,e->code,0);
        if(a.result!=CM_KNOB_REJECT) {
            if(cm_knob_read(&r->core,(cm_knob)e->index,&k)) {
                a.applied=(int16_t)k.applied;a.canonical=k.canonical;
            } else a.result=CM_KNOB_REJECT;
        }
    } else {
        a.result=cm_score_pattern_edit(&r->score,&r->core,e->index,e->length,e->mask);
        if(a.result!=CM_KNOB_REJECT) {
            a.length=r->core.lane[e->index].length;a.mask=r->core.lane[e->index].mask;
        }
    }
    /* Admission reserved this slot. Only the audio owner writes results. */
    q->receipts[q->receipt_count++]=a;
}
/* A panel HOME barrier is global and discards older remote ingress too. */
static inline void cm_ingress_panel_panic(CmIngress *q) {q->count=0;q->receipt_count=0;q->barrier=2;}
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
        case CM_INGRESS_KNOB:case CM_INGRESS_PATTERN:cm_ingress_apply_edit(q,r,e);break;
        default:break;
        }
        n++;
    }
    q->count=0;return n;
}
#endif
