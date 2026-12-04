#ifndef VW_ECOPHON_PANEL_RUNTIME_H
#define VW_ECOPHON_PANEL_RUNTIME_H
#include "target_performance.h"
#include "rate.h"
/* Main submits under IRQ exclusion; the audio owner alone applies edits.
 * Local panel and mapped habitat ingress; no companion wire contract. */
#define ECO_PANEL_CAPACITY 8u
enum { EP_PRESET=1u, EP_KEY=2u, EP_PLAY=4u, EP_SEQ=8u, EP_HOME=16u, EP_ENV=32u };
typedef struct {
    /* EP_ENV alone uses these three slots as absolute values (0..255). */
    int32_t fertility_delta, pressure_delta, sharing_delta;
    uint8_t flags, pressure, memory; /* memory: 1/2 capture, 3/4 recall */
} EcoPanelEvent;
/* Local receipt state, not a wire format. One outstanding ticket per queue.
 * All producer operations require the same IRQ exclusion as panel submission.
 * A transport must admit fresh session identities and translate its sequence
 * into strictly increasing nonzero local tickets (no wrap within a session). */
typedef enum { ECO_RECEIPT_NONE, ECO_RECEIPT_PENDING, ECO_RECEIPT_APPLIED,
               ECO_RECEIPT_UNCHANGED, ECO_RECEIPT_REFUSED,
               ECO_RECEIPT_HOME, ECO_RECEIPT_RETIRED } EcoReceiptState;
typedef enum { ECO_MAP_SET, ECO_MAP_TAKEOVER } EcoMapIntent;
typedef struct { uint32_t session, ticket; EcoReceiptState state; } EcoMappedReceipt;
typedef struct {
    EcoPanelEvent event[ECO_PANEL_CAPACITY];
    uint8_t count, panic;
    uint8_t receipt_state, receipt_index, receipt_intent;
    uint32_t session, last_ticket, receipt_session;
} EcoPanelQueue;
typedef struct {
    EcoTargetPerformance target;
    VwRate rate;
    uint8_t initialized, preset;
} EcoPanelRuntime;
static inline int eco_panel_submit(EcoPanelQueue *q,const EcoPanelEvent *e) {
    if(e->flags&EP_ENV) {
        if(e->flags!=EP_ENV||e->memory||e->pressure||
           e->fertility_delta<0||e->fertility_delta>255||
           e->sharing_delta<0||e->sharing_delta>255||
           e->pressure_delta<0||e->pressure_delta>255)return 0;
    } else if(e->flags&~31u||e->memory>4u)return 0;
    if(e->flags&EP_HOME) {
        if(q->receipt_state==ECO_RECEIPT_PENDING)q->receipt_state=ECO_RECEIPT_HOME;
        q->count=0;q->panic=1;return 1;
    }
    if(q->panic||q->count==ECO_PANEL_CAPACITY)return 0;
    q->event[q->count++]=*e;return 1;
}
/* Producer holds the same IRQ exclusion as local panel submission. QUEUED
 * is not an audio-applied acknowledgement; HOME can discard queued edits.
 * Observe eco_target_view under exclusion after the audio boundary. A
 * transport must separately own session validity and correlated receipts. */
typedef enum { ECO_MAP_INVALID=-1, ECO_MAP_BUSY=0, ECO_MAP_QUEUED=1 } EcoMapAdmission;
static inline EcoMapAdmission eco_panel_submit_environment(EcoPanelQueue *q,
                                                            unsigned f,unsigned s,unsigned p) {
    if(f>255u||s>255u||p>255u)return ECO_MAP_INVALID;
    EcoPanelEvent e={.fertility_delta=(int32_t)f,.sharing_delta=(int32_t)s,
                     .pressure_delta=(int32_t)p,.flags=EP_ENV};
    return eco_panel_submit(q,&e)?ECO_MAP_QUEUED:ECO_MAP_BUSY;
}
/* No new session may overwrite an undelivered terminal receipt. Retirement
 * removes only the pending correlated event, preserving local FIFO order.
 * The caller owns freshness of session IDs, including across reboot. */
static inline int eco_panel_session_open(EcoPanelQueue *q,uint32_t session) {
    if(!session||q->session||q->receipt_state!=ECO_RECEIPT_NONE)return 0;
    q->session=session;q->last_ticket=0;return 1;
}
/* Audio may cancel a pending edit when the transport epoch is already stale.
 * Leave session ownership and terminal receipt consumption to foreground. */
static inline void eco_panel_cancel_pending(EcoPanelQueue *q) {
    if(q->receipt_state==ECO_RECEIPT_PENDING) {
        for(unsigned i=q->receipt_index+1u;i<q->count;++i)q->event[i-1u]=q->event[i];
        --q->count;q->receipt_state=ECO_RECEIPT_RETIRED;
    }
}
static inline int eco_panel_session_retire(EcoPanelQueue *q,uint32_t session) {
    if(!session||q->session!=session)return 0;
    eco_panel_cancel_pending(q);
    q->session=0;return 1;
}
static inline EcoMapAdmission eco_panel_submit_mapped(EcoPanelQueue *q,
        uint32_t session,uint32_t ticket,unsigned f,unsigned s,unsigned p,EcoMapIntent intent) {
    if(!session||session!=q->session||!ticket||ticket<=q->last_ticket||
       f>255u||s>255u||p>255u||(intent!=ECO_MAP_SET&&intent!=ECO_MAP_TAKEOVER))return ECO_MAP_INVALID;
    if(q->receipt_state!=ECO_RECEIPT_NONE)return ECO_MAP_BUSY;
    unsigned index=q->count;
    EcoMapAdmission a=eco_panel_submit_environment(q,f,s,p);
    if(a==ECO_MAP_QUEUED) {
        q->last_ticket=ticket;q->receipt_session=session;q->receipt_index=(uint8_t)index;
        q->receipt_intent=(uint8_t)intent;q->receipt_state=ECO_RECEIPT_PENDING;
    }
    return a;
}
/* Pending is observable but cannot be consumed. A terminal result describes
 * the event at its application point, not a prediction of later state. */
static inline EcoMappedReceipt eco_panel_receipt(const EcoPanelQueue *q) {
    EcoMappedReceipt r={0};
    if(q->receipt_state!=ECO_RECEIPT_NONE) {
        r.session=q->receipt_session;r.ticket=q->last_ticket;r.state=(EcoReceiptState)q->receipt_state;
    }
    return r;
}
static inline int eco_panel_receipt_consume(EcoPanelQueue *q,uint32_t session,uint32_t ticket) {
    if(q->receipt_state<=ECO_RECEIPT_PENDING||session!=q->receipt_session||ticket!=q->last_ticket)return 0;
    q->receipt_state=ECO_RECEIPT_NONE;return 1;
}
static inline void eco_panel_reset_target(EcoPanelRuntime *r,unsigned preset) {
    if(eco_target_reset(&r->target,42,preset)) {
        r->initialized=1;r->preset=(uint8_t)preset;vw_rate_clear(&r->rate);
    }
}
static inline void eco_panel_event_apply(EcoPanelRuntime *r,const EcoPanelEvent *e) {
    EcoTargetPerformance *t=&r->target;
    if(e->flags==EP_ENV) {
        (void)eco_target_apply(t,(unsigned)e->fertility_delta,
                              (unsigned)e->sharing_delta,(unsigned)e->pressure_delta);
        return;
    }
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
    else for(unsigned i=0;i<q->count;++i) {
        const EcoPanelEvent *e=&q->event[i];
        if(q->receipt_state==ECO_RECEIPT_PENDING&&i==q->receipt_index) {
            EcoEdit edit=eco_target_apply(&r->target,(unsigned)e->fertility_delta,
                                          (unsigned)e->sharing_delta,(unsigned)e->pressure_delta);
            if(edit==ECO_EDIT_UNCHANGED&&q->receipt_intent==ECO_MAP_TAKEOVER)
                edit=eco_target_automation(&r->target,ECO_AUTO_HOLD,0);
            q->receipt_state=edit==ECO_EDIT_CHANGED?ECO_RECEIPT_APPLIED:
                edit==ECO_EDIT_UNCHANGED?ECO_RECEIPT_UNCHANGED:ECO_RECEIPT_REFUSED;
        } else eco_panel_event_apply(r,e);
    }
    q->count=0;q->panic=0;
    if(!r->target.playing)return;
    for(uint32_t i=0;i<n;++i) {
        int32_t v=vw_rate_step(&r->rate,eco_target_next,&r->target);
        out[2u*i]+=v;out[2u*i+1u]+=v;
    }
}
#endif
