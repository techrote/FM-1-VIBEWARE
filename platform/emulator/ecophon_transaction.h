#ifndef VW_ECOPHON_TRANSACTION_H
#define VW_ECOPHON_TRANSACTION_H
#include "ecophon_panel_runtime.h"
/* Transport-facing local transaction, not a wire registry. Zero-init once.
 * Caller negotiates/validates the peer and holds panel IRQ exclusion for
 * EVERY call. The audio callback remains the sole engine owner. A generation
 * never repeats during this object's lifetime; no implicit retry on reopen. */
typedef enum { ECO_TX_INVALID=-1, ECO_TX_BUSY=0, ECO_TX_PENDING,
               ECO_TX_APPLIED, ECO_TX_UNCHANGED, ECO_TX_REFUSED,
               ECO_TX_HOME, ECO_TX_RETIRED } EcoTxResult;
typedef struct {
    uint32_t generation, live, ticket;
    uint8_t outstanding, admitted, f,s,p,intent;
} EcoTransaction;
static inline uint32_t eco_tx_open(EcoTransaction *t,EcoPanelQueue *q) {
    if(t->live||t->generation==UINT32_MAX)return 0;
    uint32_t next=t->generation+1u;
    if(!eco_panel_session_open(q,next))return 0;
    t->generation=t->live=next;t->ticket=0;t->outstanding=t->admitted=0;
    return next;
}
static inline EcoTxResult eco_tx_poll(const EcoTransaction *t,const EcoPanelQueue *q,
                                      uint32_t generation,uint32_t ticket) {
    if(!generation||generation!=t->live||!t->outstanding||ticket!=t->ticket)return ECO_TX_INVALID;
    if(!t->admitted)return ECO_TX_BUSY;
    EcoMappedReceipt r=eco_panel_receipt(q);
    if(r.session!=generation||r.ticket!=ticket)return ECO_TX_INVALID;
    switch(r.state){
        case ECO_RECEIPT_PENDING:return ECO_TX_PENDING;
        case ECO_RECEIPT_APPLIED:return ECO_TX_APPLIED;
        case ECO_RECEIPT_UNCHANGED:return ECO_TX_UNCHANGED;
        case ECO_RECEIPT_REFUSED:return ECO_TX_REFUSED;
        case ECO_RECEIPT_HOME:return ECO_TX_HOME;
        case ECO_RECEIPT_RETIRED:return ECO_TX_RETIRED;
        default:return ECO_TX_INVALID;
    }
}
static inline EcoTxResult eco_tx_submit(EcoTransaction *t,EcoPanelQueue *q,
        uint32_t generation,uint32_t ticket,unsigned f,unsigned s,unsigned p,EcoMapIntent intent){
    if(!generation||generation!=t->live||!ticket||f>255u||s>255u||p>255u||
       (intent!=ECO_MAP_SET&&intent!=ECO_MAP_TAKEOVER))return ECO_TX_INVALID;
    if(t->outstanding){
        if(ticket<t->ticket)return ECO_TX_INVALID;
        if(ticket>t->ticket)return ECO_TX_BUSY;
        if(f!=t->f||s!=t->s||p!=t->p||intent!=(EcoMapIntent)t->intent)return ECO_TX_INVALID;
        if(t->admitted)return eco_tx_poll(t,q,generation,ticket);
    }else{
        if(ticket<=t->ticket)return ECO_TX_INVALID;
        t->ticket=ticket;t->f=(uint8_t)f;t->s=(uint8_t)s;t->p=(uint8_t)p;
        t->intent=(uint8_t)intent;t->outstanding=1;
    }
    EcoMapAdmission a=eco_panel_submit_mapped(q,generation,ticket,f,s,p,intent);
    if(a==ECO_MAP_BUSY)return ECO_TX_BUSY;
    if(a!=ECO_MAP_QUEUED)return ECO_TX_INVALID;
    t->admitted=1;return ECO_TX_PENDING;
}
/* The caller acknowledges only after delivering the terminal outcome. A
 * lost reply can be polled/retried, with no second engine mutation. */
static inline int eco_tx_ack(EcoTransaction *t,EcoPanelQueue *q,uint32_t generation,uint32_t ticket){
    if(!generation||generation!=t->live||!ticket||ticket!=t->ticket)return 0;
    if(!t->outstanding)return 1; /* duplicate terminal ack */
    if(eco_tx_poll(t,q,generation,ticket)<ECO_TX_APPLIED)return 0;
    if(!eco_panel_receipt_consume(q,generation,ticket))return 0;
    t->outstanding=t->admitted=0;return 1;
}
/* Disconnect cancels only admitted pending work and drains its local receipt
 * even if the peer is gone. Already applied changes are not rolled back. */
static inline int eco_tx_close(EcoTransaction *t,EcoPanelQueue *q,uint32_t generation){
    if(!generation||generation!=t->live||!eco_panel_session_retire(q,generation))return 0;
    if(t->admitted&&!eco_panel_receipt_consume(q,generation,t->ticket))return 0;
    t->live=0;t->outstanding=t->admitted=0;return 1;
}
#endif
