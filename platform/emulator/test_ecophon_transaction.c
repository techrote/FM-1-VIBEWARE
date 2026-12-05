#include "ecophon_transaction.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 4410u
static int32_t a[2*N], b[2*N];
static void put(EcoPanelQueue *q,EcoPanelEvent e){assert(eco_panel_submit(q,&e));}
static void step(EcoPanelQueue *q,EcoPanelRuntime *r,int32_t *out,unsigned n){memset(out,0,2u*n*sizeof *out);eco_panel_boundary(q,r,out,n);}
int main(void){
    EcoTransaction t={0};EcoPanelQueue q={0},refq={0};EcoPanelRuntime r={0},ref={0};
    put(&q,(EcoPanelEvent){.flags=EP_PLAY});put(&refq,(EcoPanelEvent){.flags=EP_PLAY});
    step(&q,&r,a,0);step(&refq,&ref,b,0);
    uint32_t g=eco_tx_open(&t,&q);assert(g==1&&!eco_tx_open(&t,&q));
    for(unsigned i=0;i<8;i++)put(&q,(EcoPanelEvent){.flags=EP_KEY,.pressure=40});
    assert(eco_tx_submit(&t,&q,g,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_TX_BUSY);
    assert(eco_tx_submit(&t,&q,g,1,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_INVALID);
    assert(eco_tx_submit(&t,&q,g,2,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_BUSY);
    assert(!eco_tx_ack(&t,&q,g,1));step(&q,&r,a,0);
    assert(eco_tx_submit(&t,&q,g,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_TX_PENDING);
    assert(eco_tx_submit(&t,&q,g,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_TX_PENDING&&q.count==1);
    assert(!eco_tx_ack(&t,&q,g,1));step(&q,&r,a,0);
    assert(eco_tx_poll(&t,&q,g,1)==ECO_TX_APPLIED);
    assert(eco_target_apply(&ref.target,0,0,255)==ECO_EDIT_CHANGED);
    /* Delayed duplicate after a subsequent local automation gesture must not
       cancel it a second time. Compare actual PCM with a direct reference. */
    assert(eco_target_automation(&r.target,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED);
    assert(eco_target_automation(&ref.target,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED);
    for(unsigned i=0;i<100;i++)assert(eco_tx_submit(&t,&q,g,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_TX_APPLIED);
    assert(!q.count);step(&q,&r,a,N);step(&refq,&ref,b,N);assert(!memcmp(a,b,sizeof a));
    unsigned nz=0;for(unsigned i=0;i<2*N;i++)nz+=a[i]!=0;assert(nz);
    assert(eco_tx_ack(&t,&q,g,1)&&eco_tx_ack(&t,&q,g,1));
    assert(eco_tx_submit(&t,&q,g,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_TX_INVALID);
    put(&q,(EcoPanelEvent){.pressure_delta=-1});
    assert(eco_tx_submit(&t,&q,g,2,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_PENDING);
    put(&q,(EcoPanelEvent){.pressure_delta=1});assert(eco_tx_close(&t,&q,g)&&q.count==2);
    assert(eco_panel_receipt(&q).state==ECO_RECEIPT_NONE);
    uint32_t h=eco_tx_open(&t,&q);assert(h==2&&!eco_tx_close(&t,&q,g));
    assert(eco_tx_submit(&t,&q,g,2,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_INVALID);
    assert(eco_tx_submit(&t,&q,h,1,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_PENDING);
    put(&q,(EcoPanelEvent){.flags=EP_HOME});step(&q,&r,a,N);
    assert(eco_tx_poll(&t,&q,h,1)==ECO_TX_HOME);for(unsigned i=0;i<2*N;i++)assert(!a[i]);
    assert(eco_tx_close(&t,&q,h));h=eco_tx_open(&t,&q);assert(h==3);
    assert(eco_tx_submit(&t,&q,h,1,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_PENDING);
    step(&q,&r,a,N);assert(eco_tx_poll(&t,&q,h,1)==ECO_TX_REFUSED);assert(eco_tx_ack(&t,&q,h,1));
    for(unsigned i=0;i<8;i++)put(&q,(EcoPanelEvent){.flags=EP_KEY,.pressure=40});
    assert(eco_tx_submit(&t,&q,h,2,255,220,0,ECO_MAP_TAKEOVER)==ECO_TX_BUSY);
    assert(eco_tx_close(&t,&q,h)&&q.count==8);step(&q,&r,a,0);
    t.generation=UINT32_MAX;assert(!eco_tx_open(&t,&q));
    printf("PASS retry identity, lost terminal reply, 100 duplicate submissions, %u exact PCM values (%u nonzero), HOME and disconnect drain, stale generation, exhaustion; transaction %zu bytes\n",2*N,nz,sizeof t);
}
