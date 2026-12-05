#include "ecophon_cyd_candidate.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Deliberately fixture-only sentinel. Public init refuses it; no target
 * registers it. Exercise the unmodified CY1 receive/tick/close parser. */
enum { TEST_PROFILE=127, N=4410 };
static EcoPanelQueue q;
static EcoPanelRuntime r;
static EcoCydCandidate c={.panel=&q};
static CydEndpoint e;
static uint8_t reply[CYD_ENDPOINT_MAX_FRAME];
static int32_t pcm[2*N],reference[2*N];
static uint32_t now;
static size_t response_n;
static unsigned calls;
static void boundary(unsigned n){memset(pcm,0,sizeof pcm);eco_panel_boundary(&q,&r,pcm,n);}
static void local(unsigned flags){assert(eco_panel_submit(&q,&(EcoPanelEvent){.flags=flags}));}
static unsigned send(uint32_t peer,unsigned seq,unsigned op,const uint8_t *p,unsigned n){
    uint8_t b[CYD_ENDPOINT_MAX_FRAME]={0xf0,0x7d,'C','Y',1,0,0};
    b[6]=(uint8_t)op;for(unsigned i=0;i<4;i++)b[7+i]=(uint8_t)((peer>>(7u*i))&127u);
    b[11]=(uint8_t)(seq&127u);b[12]=(uint8_t)((seq>>7)&127u);b[13]=(uint8_t)n;
    memcpy(b+14,p,n);b[14+n]=0xf7;
    assert(cyd_endpoint_receive(&e,b,15+n,now++,reply,&response_n));++calls;
    assert(response_n>=15&&reply[14+reply[13]]==0xf7&&response_n==15u+reply[13]);
    assert(!memcmp(b+7,reply+7,6));return reply[6];
}
static void error(uint32_t peer,unsigned seq,unsigned op,const uint8_t *p,unsigned n,unsigned code){
    assert(send(peer,seq,op,p,n)==CYD_ERROR&&reply[13]==1&&reply[14]==code);
}
static void result(uint32_t peer,unsigned seq,unsigned op,const uint8_t *p,unsigned n,unsigned rop,unsigned status,uint32_t ticket){
    assert(send(peer,seq,op,p,n)==rop&&reply[13]==6&&eco_cyd_get_ticket(reply+14)==ticket&&reply[19]==status);
}
static void discovery(uint32_t peer,unsigned seq){uint8_t p=TEST_PROFILE;assert(send(peer,seq,CYD_DISCOVER,&p,1)==CYD_IDENTITY&&reply[14]==TEST_PROFILE);}
static void edit(uint8_t *p,uint32_t ticket,unsigned intent,unsigned f,unsigned s,unsigned pressure){
    eco_cyd_put_ticket(p,ticket);p[5]=(uint8_t)intent;
    p[6]=(uint8_t)(f&127u);p[7]=(uint8_t)(f>>7);p[8]=(uint8_t)(s&127u);p[9]=(uint8_t)(s>>7);p[10]=(uint8_t)(pressure&127u);p[11]=(uint8_t)(pressure>>7);
}
int main(void){
    uint8_t p[12],other[12],identity=TEST_PROFILE;
    assert(!cyd_endpoint_init_typed_candidate(&e,TEST_PROFILE,1,&c,eco_cyd_open,eco_cyd_close,eco_cyd_dispatch));
    e=(CydEndpoint){.instrument=TEST_PROFILE,.source=1,.context=&c,.open=eco_cyd_open,.close=eco_cyd_close,.typed=eco_cyd_dispatch};
    local(EP_PLAY);boundary(0);discovery(501,16381);
    assert(c.peer==501&&c.tx.live==1);discovery(501,16381);assert(c.used.count==1);
    for(unsigned i=0;i<8;i++)local(EP_KEY);
    edit(p,1,1,0,0,255);edit(other,2,1,255,220,0);
    result(501,16382,ECO_CYD_SUBMIT,p,12,ECO_CYD_SUBMIT_REPLY,ECO_CYD_BUSY,1);
    error(501,16382,ECO_CYD_SUBMIT,p,12,6);
    error(501,16383,ECO_CYD_SUBMIT,other,12,4);
    other[0]=1;error(501,0,ECO_CYD_SUBMIT,other,12,4);
    error(501,1,ECO_CYD_ACK,p,5,4);boundary(0);
    result(501,2,ECO_CYD_SUBMIT,p,12,ECO_CYD_SUBMIT_REPLY,ECO_CYD_QUEUED,1);
    result(501,3,ECO_CYD_POLL,p,5,ECO_CYD_POLL_REPLY,ECO_CYD_QUEUED,1);
    assert(q.count==1);boundary(0);
    result(501,4,ECO_CYD_POLL,p,5,ECO_CYD_POLL_REPLY,ECO_CYD_APPLIED,1);
    assert(eco_target_view(&r.target).pressure==255);
    /* Replay a lost terminal observation after independent local automation. */
    assert(eco_target_automation(&r.target,ECO_AUTO_ARC,0)==ECO_EDIT_CHANGED);
    EcoPanelRuntime rr=r;EcoPanelQueue rq={0};
    for(unsigned i=5;i<105;i++)result(501,i,ECO_CYD_POLL,p,5,ECO_CYD_POLL_REPLY,ECO_CYD_APPLIED,1);
    boundary(N);eco_panel_boundary(&rq,&rr,reference,N);assert(!memcmp(pcm,reference,sizeof pcm));
    unsigned nz=0;for(unsigned i=0;i<2*N;i++)nz+=pcm[i]!=0;assert(nz);
    result(501,105,ECO_CYD_ACK,p,5,ECO_CYD_ACK_REPLY,1,1);
    result(501,106,ECO_CYD_ACK,p,5,ECO_CYD_ACK_REPLY,1,1);
    error(501,107,ECO_CYD_SUBMIT,p,12,4);
    edit(p,UINT32_MAX,1,255,220,0);other[0]=0;
    memcpy(other,p,12);other[4]=16;error(501,108,ECO_CYD_SUBMIT,other,12,1);
    memcpy(other,p,12);other[11]=2;error(501,109,ECO_CYD_SUBMIT,other,12,1);
    result(501,110,ECO_CYD_SUBMIT,p,12,ECO_CYD_SUBMIT_REPLY,ECO_CYD_QUEUED,UINT32_MAX);
    local(EP_HOME);boundary(N);for(unsigned i=0;i<2*N;i++)assert(!pcm[i]);
    result(501,111,ECO_CYD_POLL,p,5,ECO_CYD_POLL_REPLY,ECO_CYD_HOME,UINT32_MAX);
    result(501,112,ECO_CYD_ACK,p,5,ECO_CYD_ACK_REPLY,1,UINT32_MAX);
    edit(p,1,1,0,0,255);error(501,113,ECO_CYD_SUBMIT,p,12,4);
    now+=CYD_ENDPOINT_LEASE_MS;error(501,114,CYD_DISCOVER,&identity,1,3);
    assert(!e.session&&!c.peer&&!c.tx.live&&e.expired==1);
    discovery(502,0);assert(c.tx.live==2&&c.used.count==1);
    error(501,115,ECO_CYD_SUBMIT,p,12,3);
    result(502,1,ECO_CYD_SUBMIT,p,12,ECO_CYD_SUBMIT_REPLY,ECO_CYD_QUEUED,1);
    boundary(N);result(502,2,ECO_CYD_POLL,p,5,ECO_CYD_POLL_REPLY,ECO_CYD_REFUSED,1);
    for(unsigned i=0;i<2*N;i++)assert(!pcm[i]);
    result(502,3,ECO_CYD_ACK,p,5,ECO_CYD_ACK_REPLY,1,1);
    local(EP_PRESET);local(EP_PLAY);boundary(0);
    edit(p,2,1,255,220,0);local(EP_KEY);
    result(502,4,ECO_CYD_SUBMIT,p,12,ECO_CYD_SUBMIT_REPLY,ECO_CYD_QUEUED,2);
    local(EP_KEY);cyd_endpoint_disconnect(&e);assert(q.count==2&&!c.peer&&!c.tx.live);
    boundary(N);assert(eco_target_view(&r.target).playing);
    /* Consecutive reconnects compress and previously used peers never reopen. */
    for(uint32_t peer=503;peer<543;peer++){discovery(peer,0);cyd_endpoint_disconnect(&e);}
    assert(c.used.count==1);error(501,0,CYD_DISCOVER,&identity,1,3);error(542,0,CYD_DISCOVER,&identity,1,3);
    printf("PASS %u framed exchanges, wrap + immutable BUSY, lost terminal/ACK, %u exact PCM values (%u nonzero), HOME/refusal silence, 42 sessions/one history range, stale peer refusal; candidate %zu bytes\n",calls,2*N,nz,sizeof c);
}
