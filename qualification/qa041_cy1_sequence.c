/* QA-041: independent exhaustive CY1 serial-window and lease composition.
 * Build from repository root:
 * cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined 
 *   -fno-sanitize-recover=all -Iplatform/companion platform/companion/cyd_endpoint.c
 *   qualification/qa041_cy1_sequence.c -o /tmp/qa041 && /tmp/qa041
 * Actual decoder and PopOrigin, synthetic callbacks; not PCM or USB evidence.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cyd_endpoint.h"
#include "population_origin.h"

typedef struct { PopOrigin origin; unsigned opens, closes, calls, result, ready; } Witness;
static int acquire(void *p, uint32_t session){
    Witness *w=p; assert(session); if(!pop_origin_begin(&w->origin))return 0; ++w->opens; return 1;
}
static void retire(void *p,uint32_t session){
    Witness *w=p; assert(session); assert(pop_origin_end(&w->origin,w->origin.live)); ++w->closes;
}
static int apply(void *p,uint8_t op,const uint8_t *payload){
    Witness *w=p; assert(op==CYD_PANIC); assert(payload); assert(w->origin.live); ++w->calls; return (int)w->result;
}
static int read_state(void *p,CydState *s){
    Witness *w=p; if(!w->ready)return 0; *s=(CydState){0}; s->note=48; return 1;
}
static size_t send(CydEndpoint *e, unsigned op, uint32_t session,unsigned seq,uint32_t now,unsigned payload,uint8_t *out){
    uint8_t msg[16]={0xf0,0x7d,'C','Y',1,0,0,0,0,0,0,0,0,0,0xf7,0};
    msg[6]=(uint8_t)op;
    for(unsigned i=0;i<4;i++)msg[7+i]=(uint8_t)((session>>(7*i))&127);
    msg[11]=(uint8_t)(seq&127);msg[12]=(uint8_t)((seq>>7)&127);
    size_t n=15;
    if(op==CYD_DISCOVER){msg[13]=1;msg[14]=(uint8_t)payload;msg[15]=0xf7;n++;}
    size_t count=99; assert(cyd_endpoint_receive(e,msg,n,now,out,&count)==1); return count;
}
static void err(size_t n,const uint8_t *out,unsigned code){assert(n==16&&out[6]==CYD_ERROR&&out[14]==code);}
int main(void){
    const unsigned starts[]={0,16383};
    const uint32_t clocks[]={100,UINT32_MAX-100};
    unsigned accepted=0, rejected=0, expired=0, busy=0, terminal=0;
    for(unsigned profile=2;profile<=5;profile++)for(unsigned s=0;s<2;s++)for(unsigned t=0;t<2;t++){
        const unsigned start=starts[s];const uint32_t now=clocks[t];
        for(unsigned delta=0;delta<16384;delta++){
            CydEndpoint e; Witness w={0}; uint8_t out[63]; w.result=1;w.ready=1;
            assert(cyd_endpoint_init_lifecycle(&e,(uint8_t)profile,1,&w,apply,read_state,acquire,retire));
            assert(send(&e,CYD_DISCOVER,1,start,now,profile,out)==21);assert(w.opens==1&&w.origin.live==1);
            unsigned seq=(start+delta)%16384;
            size_t n=send(&e,CYD_PANIC,1,seq,now+1499,0,out);
            if(delta>=1&&delta<=8191){
                assert(n==0&&w.calls==1&&e.sequence==seq&&e.last_ms==now+1499&&e.reply_pending);accepted++;
                assert(cyd_endpoint_reply(&e,out)==38);assert(out[11]+128u*out[12]==seq);
                err(send(&e,CYD_PANIC,1,seq,now+1499,0,out),out,6);assert(w.calls==1);
                cyd_endpoint_tick(&e,now+2998);assert(w.closes==0);
                cyd_endpoint_tick(&e,now+2999);assert(w.closes==1);
            }else{
                err(n,out,6);assert(w.calls==0&&e.sequence==start&&e.last_ms==now&&!e.reply_pending);rejected++;
                err(send(&e,CYD_PANIC,1,(start+1)%16384,now+1500,0,out),out,3);
                assert(w.calls==0&&w.closes==1&&!e.session&&!w.origin.live);expired++;
            }
            assert(e.expired==1&&w.closes==1&&!e.session&&!e.reply_pending);
            cyd_endpoint_disconnect(&e); assert(w.closes==1);
        }
        /* Callback BUSY consumes the serial but neither renews the lease nor
         * publishes a pending state; changing callback readiness cannot replay it. */
        CydEndpoint e; Witness w={0}; uint8_t out[63];w.result=1;
        assert(cyd_endpoint_init_lifecycle(&e,(uint8_t)profile,1,&w,apply,read_state,acquire,retire));
        assert(send(&e,CYD_DISCOVER,1,start,now,profile,out)==21);
        unsigned first=(start+1)%16384,second=(start+2)%16384;
        assert(send(&e,CYD_GET_STATE,1,first,now+1,0,out)==0&&e.reply_pending);
        assert(cyd_endpoint_reply(&e,out)==0&&e.reply_pending);
        w.result=2;
        err(send(&e,CYD_PANIC,1,second,now+1500,0,out),out,7);
        assert(w.calls==1&&e.last_ms==now+1&&e.sequence==second&&!e.reply_pending);
        w.result=1;w.ready=1;
        err(send(&e,CYD_PANIC,1,second,now+1500,0,out),out,6);
        assert(w.calls==1&&cyd_endpoint_reply(&e,out)==0);
        err(send(&e,CYD_PANIC,1,(second+1)%16384,now+1501,0,out),out,3);
        assert(w.calls==1&&w.closes==1&&!w.origin.live);busy++;
        /* Last native generation may be acquired once, never wrap or alias zero. */
        w.origin.last=UINT32_MAX-1;
        assert(send(&e,CYD_DISCOVER,2,start,now+1502,profile,out)==21&&w.origin.live==UINT32_MAX);
        cyd_endpoint_disconnect(&e);assert(!w.origin.live&&w.closes==2);
        err(send(&e,CYD_DISCOVER,3,start,now+1503,profile,out),out,3);
        assert(!w.origin.live&&!e.session&&w.opens==2);terminal++;
    }
    printf("accepted=%u rejected=%u expired_replay=%u busy=%u terminal=%u\n",accepted,rejected,expired,busy,terminal);
    return 0;
}
