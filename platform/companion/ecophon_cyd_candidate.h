#ifndef VW_ECOPHON_CYD_CANDIDATE_H
#define VW_ECOPHON_CYD_CANDIDATE_H
#include "cyd_endpoint.h"
#include "population_origin.h"
#include "ecophon_transaction.h"
/* Joint-review proposal only. No instrument/capability ID assigned, no default
 * registration, no target build opts in. All callbacks are foreground-only;
 * caller holds the same IRQ exclusion as local panel submission and expiry.
 * Existing CY1 framing/session/sequence validation precedes dispatch. */
enum { ECO_CYD_SUBMIT=CYD_SET_PARAMETER, ECO_CYD_POLL=14, ECO_CYD_ACK=16,
       ECO_CYD_SUBMIT_REPLY=13, ECO_CYD_POLL_REPLY=15, ECO_CYD_ACK_REPLY=17 };
enum { ECO_CYD_BUSY=1, ECO_CYD_QUEUED, ECO_CYD_APPLIED, ECO_CYD_UNCHANGED,
       ECO_CYD_REFUSED, ECO_CYD_HOME, ECO_CYD_RETIRED };
typedef struct {
    EcoPanelQueue *panel;
    EcoTransaction tx;
    PopSessionHistory used;
    uint32_t peer;
    uint8_t fault;
} EcoCydCandidate;
static inline int eco_cyd_open(void *context,uint32_t peer) {
    EcoCydCandidate *c=context;
    if(c->fault||c->peer||!pop_session_claim(&c->used,peer,0))return 0;
    if(!eco_tx_open(&c->tx,c->panel))return 0;
    (void)pop_session_claim(&c->used,peer,1);
    c->peer=peer;return 1;
}
static inline void eco_cyd_close(void *context,uint32_t peer) {
    EcoCydCandidate *c=context;
    if(!peer||peer!=c->peer)return;
    if(!eco_tx_close(&c->tx,c->panel,c->tx.live)){c->fault=1;return;}
    c->peer=0;
}
static inline void eco_cyd_put_ticket(uint8_t *p,uint32_t ticket) {
    for(unsigned i=0;i<5;i++)p[i]=(uint8_t)((ticket>>(7u*i))&127u);
}
static inline uint32_t eco_cyd_get_ticket(const uint8_t *p) {
    uint32_t ticket=0;
    if(p[4]>15u)return 0;
    for(unsigned i=0;i<5;i++){
        if(p[i]>127u)return 0;
        ticket|=(uint32_t)p[i]<<(7u*i);
    }
    return ticket;
}
static inline unsigned eco_cyd_status(EcoTxResult r) {
    switch(r){
    case ECO_TX_BUSY:return ECO_CYD_BUSY;
    case ECO_TX_PENDING:return ECO_CYD_QUEUED;
    case ECO_TX_APPLIED:return ECO_CYD_APPLIED;
    case ECO_TX_UNCHANGED:return ECO_CYD_UNCHANGED;
    case ECO_TX_REFUSED:return ECO_CYD_REFUSED;
    case ECO_TX_HOME:return ECO_CYD_HOME;
    case ECO_TX_RETIRED:return ECO_CYD_RETIRED;
    default:return 0;
    }
}
/* Submit: ticket[5], intent[1], three 8-bit controls as 7+1 pairs[6].
 * Poll/ACK: ticket[5]. Every successful reply echoes ticket[5] and one status.
 * ACK reply status 1 means ACK confirmed, NOT BUSY (different response op).
 * An explicit BUSY outcome is correlated to an immutable reserved ticket only.
 * Unlike envelope error 7 it is a valid exchange and renews the lease. */
static inline int eco_cyd_dispatch(void *context,uint8_t op,const uint8_t *p,size_t n,
                                   uint8_t *reply_op,uint8_t *out,size_t *out_n) {
    EcoCydCandidate *c=context;
    uint32_t ticket;
    unsigned result;
    *out_n=0;
    if(c->fault||!c->peer||!c->tx.live)return 3;
    if(op!=ECO_CYD_SUBMIT&&op!=ECO_CYD_POLL&&op!=ECO_CYD_ACK)return 4;
    if(n!=(op==ECO_CYD_SUBMIT?12u:5u)||!p||!(ticket=eco_cyd_get_ticket(p)))return 1;
    if(op==ECO_CYD_SUBMIT){
        if(p[5]>1u||p[6]>127u||p[7]>1u||p[8]>127u||p[9]>1u||p[10]>127u||p[11]>1u)return 1;
        if(c->tx.outstanding&&ticket!=c->tx.ticket)return 4;
        result=eco_cyd_status(eco_tx_submit(&c->tx,c->panel,c->tx.live,ticket,
            p[6]|((unsigned)p[7]<<7),p[8]|((unsigned)p[9]<<7),p[10]|((unsigned)p[11]<<7),
            p[5]?ECO_MAP_TAKEOVER:ECO_MAP_SET));
        *reply_op=ECO_CYD_SUBMIT_REPLY;
    }else if(op==ECO_CYD_POLL){
        result=eco_cyd_status(eco_tx_poll(&c->tx,c->panel,c->tx.live,ticket));
        *reply_op=ECO_CYD_POLL_REPLY;
    }else{
        result=(unsigned)eco_tx_ack(&c->tx,c->panel,c->tx.live,ticket);
        *reply_op=ECO_CYD_ACK_REPLY;
    }
    if(!result)return 4;
    eco_cyd_put_ticket(out,ticket);out[5]=(uint8_t)result;*out_n=6;return 0;
}
#endif
