#include "ecophon_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 4410u
static int32_t a[2*N],b[2*N];
static void submit(EcoPanelQueue *q,EcoPanelEvent e){assert(eco_panel_submit(q,&e));}
static void step(EcoPanelQueue *q,EcoPanelRuntime *r,int32_t *out,unsigned n){
    memset(out,0,2u*n*sizeof *out);eco_panel_boundary(q,r,out,n);
}
static void receipt(EcoPanelQueue *q,uint32_t session,uint32_t ticket,EcoReceiptState state){
    EcoMappedReceipt v=eco_panel_receipt(q);
    assert(v.session==session&&v.ticket==ticket&&v.state==state);
}
static void consume(EcoPanelQueue *q,uint32_t session,uint32_t ticket,EcoReceiptState state){
    receipt(q,session,ticket,state);assert(eco_panel_receipt_consume(q,session,ticket));
    receipt(q,0,0,ECO_RECEIPT_NONE);
}
int main(void){
    EcoPanelRuntime r={0},ref={0};EcoPanelQueue q={0},rq={0};
    submit(&q,(EcoPanelEvent){.flags=EP_PLAY});submit(&rq,(EcoPanelEvent){.flags=EP_PLAY});
    step(&q,&r,a,0);step(&rq,&ref,b,0);
    assert(!eco_panel_session_open(&q,0));assert(eco_panel_session_open(&q,7));
    assert(!eco_panel_session_open(&q,8));
    for(unsigned i=0;i<8;++i)submit(&q,(EcoPanelEvent){.flags=EP_KEY,.pressure=40});
    assert(eco_panel_submit_mapped(&q,7,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_MAP_BUSY);
    receipt(&q,0,0,ECO_RECEIPT_NONE);assert(!q.last_ticket);
    step(&q,&r,a,0);
    assert(eco_panel_submit_mapped(&q,7,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_MAP_QUEUED);
    receipt(&q,7,1,ECO_RECEIPT_PENDING);assert(!eco_panel_receipt_consume(&q,7,1));
    assert(eco_target_view(&r.target).fertility==180);
    assert(eco_panel_submit_mapped(&q,7,2,1,2,3,ECO_MAP_SET)==ECO_MAP_BUSY);
    assert(eco_panel_submit_mapped(&q,7,1,1,2,3,ECO_MAP_SET)==ECO_MAP_INVALID);
    step(&q,&r,a,0);receipt(&q,7,1,ECO_RECEIPT_APPLIED);
    assert(!eco_panel_receipt_consume(&q,8,1));assert(!eco_panel_receipt_consume(&q,7,2));
    assert(eco_panel_submit_mapped(&q,7,2,1,2,3,ECO_MAP_SET)==ECO_MAP_BUSY);
    consume(&q,7,1,ECO_RECEIPT_APPLIED);
    assert(eco_panel_submit_mapped(&q,7,1,0,0,255,ECO_MAP_TAKEOVER)==ECO_MAP_INVALID);
    assert(eco_target_apply(&ref.target,0,0,255)==ECO_EDIT_CHANGED);
    assert(eco_target_automation(&r.target,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED);
    assert(eco_panel_submit_mapped(&q,7,2,0,0,255,ECO_MAP_SET)==ECO_MAP_QUEUED);
    step(&q,&r,a,0);consume(&q,7,2,ECO_RECEIPT_UNCHANGED);
    assert(eco_target_mode(&r.target)==ECO_AUTO_ARC);
    assert(eco_panel_submit_mapped(&q,7,3,0,0,255,ECO_MAP_TAKEOVER)==ECO_MAP_QUEUED);
    step(&q,&r,a,0);consume(&q,7,3,ECO_RECEIPT_APPLIED);
    assert(eco_target_mode(&r.target)==ECO_AUTO_HOLD);
    step(&q,&r,a,N);step(&rq,&ref,b,N);assert(!memcmp(a,b,sizeof a));
    unsigned nz=0;for(unsigned i=0;i<2*N;++i)nz+=a[i]!=0;assert(nz);
    /* Retire removes only the correlated event, local edits survive in order. */
    submit(&q,(EcoPanelEvent){.pressure_delta=-10});
    assert(eco_panel_submit_mapped(&q,7,4,255,220,0,ECO_MAP_SET)==ECO_MAP_QUEUED);
    submit(&q,(EcoPanelEvent){.pressure_delta=7});
    assert(!eco_panel_session_retire(&q,8));assert(eco_panel_session_retire(&q,7));
    assert(q.count==2&&!eco_panel_session_open(&q,8));
    step(&q,&r,a,0);assert(eco_target_view(&r.target).pressure==252);
    assert(eco_target_view(&r.target).fertility==0);
    consume(&q,7,4,ECO_RECEIPT_RETIRED);assert(eco_panel_session_open(&q,8));
    assert(eco_panel_submit_mapped(&q,7,5,1,2,3,ECO_MAP_SET)==ECO_MAP_INVALID);
    assert(eco_panel_submit_mapped(&q,8,1,1,2,3,ECO_MAP_SET)==ECO_MAP_QUEUED);
    submit(&q,(EcoPanelEvent){.flags=EP_HOME});
    step(&q,&r,a,N);consume(&q,8,1,ECO_RECEIPT_HOME);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    assert(eco_panel_submit_mapped(&q,8,2,1,2,3,ECO_MAP_TAKEOVER)==ECO_MAP_QUEUED);
    step(&q,&r,a,N);consume(&q,8,2,ECO_RECEIPT_REFUSED);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    submit(&q,(EcoPanelEvent){.flags=EP_PRESET|EP_PLAY});
    assert(eco_panel_submit_mapped(&q,8,UINT32_MAX,255,220,0,ECO_MAP_TAKEOVER)==ECO_MAP_QUEUED);
    step(&q,&r,a,N);receipt(&q,8,UINT32_MAX,ECO_RECEIPT_APPLIED);
    assert(eco_panel_session_retire(&q,8));consume(&q,8,UINT32_MAX,ECO_RECEIPT_APPLIED);
    assert(eco_panel_session_open(&q,9));
    assert(eco_panel_submit_mapped(&q,9,1,255,220,0,ECO_MAP_SET)==ECO_MAP_QUEUED);
    step(&q,&r,a,0);consume(&q,9,1,ECO_RECEIPT_UNCHANGED);
    printf("PASS correlated retry, SET/TAKEOVER, exact %u PCM values (%u nonzero), retirement, HOME, refusal, session rollover; event %zu queue %zu bytes\n",2*N,nz,sizeof(EcoPanelEvent),sizeof(EcoPanelQueue));
    return 0;
}
