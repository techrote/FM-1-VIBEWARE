/* SPDX-License-Identifier: MIT */
/* Actual shared CY1 decoder and native generation helper; no USB or PCM claim. */
#include "cyd_endpoint.h"
#include "population_origin.h"
#include <assert.h>
#include <stdio.h>
typedef struct { PopOrigin origin; uint32_t wire; unsigned opens,closes,panics,mutations; } Fixture;
static int opened(void *opaque,uint32_t wire){
    Fixture *f=opaque;
    if(!pop_origin_begin(&f->origin))return 0;
    f->wire=wire;f->opens++;return 1;
}
static void closed(void *opaque,uint32_t wire){
    Fixture *f=opaque;assert(f->wire==wire&&pop_origin_end(&f->origin,f->origin.live));
    f->wire=0;f->closes++;
}
static int apply(void *opaque,uint8_t op,const uint8_t *payload){
    Fixture *f=opaque;(void)payload;
    if(op==CYD_PANIC)f->panics++;else f->mutations++;
    return 1;
}
static int read_state(void *opaque,CydState *state){
    (void)opaque;*state=(CydState){0};state->note=48;return 1;
}
static unsigned send(CydEndpoint *s,unsigned op,uint32_t wire,unsigned seq,uint32_t now,unsigned instrument){
    unsigned bytes=op==CYD_DISCOVER?1:op==CYD_SET_PARAMETER?2:0;
    uint8_t data[CYD_ENDPOINT_MAX_FRAME]={0xf0,0x7d,'C','Y',1,0},reply[CYD_ENDPOINT_MAX_FRAME];
    size_t n=0;data[6]=(uint8_t)op;
    for(unsigned i=0;i<4;i++)data[7+i]=(uint8_t)((wire>>(7u*i))&127u);
    data[11]=(uint8_t)(seq&127u);data[12]=(uint8_t)((seq>>7)&127u);data[13]=(uint8_t)bytes;
    if(op==CYD_DISCOVER)data[14]=(uint8_t)instrument;
    if(op==CYD_SET_PARAMETER)data[15]=64;
    data[14+bytes]=0xf7;
    assert(cyd_endpoint_receive(s,data,15+bytes,now,reply,&n));
    if(!n)return 0;
    assert(n==15u+reply[13]);return reply[6]==CYD_ERROR?100u+reply[14]:reply[6];
}
/* A caller may drain incoming frames before its next foreground tick. An
 * opted-in lease must nevertheless expire at its deadline, not at the next
 * conveniently scheduled tick. Legacy adapters retain their existing order. */
static void receive_deadline(unsigned p,uint32_t start){
    Fixture f={0};CydEndpoint s;uint8_t reply[CYD_ENDPOINT_MAX_FRAME];size_t n;
    const uint8_t foreign[]={0xf0,0x7d,'X','Y',0xf7};
    const uint8_t malformed[]={0xf0,0x7d,'C','Y',0xf7};
    assert(cyd_endpoint_init_lifecycle(&s,p,1,&f,apply,read_state,opened,closed));
    assert(send(&s,CYD_DISCOVER,21,0,start,p)==CYD_IDENTITY);
    assert(send(&s,CYD_SET_PARAMETER,21,1,start+CYD_ENDPOINT_LEASE_MS-1u,p)==0);
    const uint32_t deadline=s.last_ms+CYD_ENDPOINT_LEASE_MS;
    assert(s.reply_pending&&f.mutations==1&&f.origin.live==1);
    assert(send(&s,CYD_DISCOVER,21,0,deadline-1u,p)==CYD_IDENTITY);
    assert(s.last_ms==deadline-CYD_ENDPOINT_LEASE_MS&&f.opens==1);
    assert(send(&s,CYD_PANIC,21,2,deadline,p)==103);
    assert(!s.session&&!s.reply_pending&&!f.origin.live&&f.closes==1&&!f.panics&&s.expired==1);
    assert(!cyd_endpoint_reply(&s,reply));
    cyd_endpoint_tick(&s,deadline);assert(f.closes==1&&s.expired==1);
    assert(send(&s,CYD_DISCOVER,22,0,deadline,p)==CYD_IDENTITY&&f.origin.live==2);
    assert(send(&s,CYD_SET_PARAMETER,21,3,deadline+1u,p)==103&&f.mutations==1);
    assert(send(&s,CYD_GET_STATE,22,1,deadline+1u,p)==0&&s.reply_pending);
    assert(send(&s,CYD_DISCOVER,23,0,deadline+1u+CYD_ENDPOINT_LEASE_MS,p)==CYD_IDENTITY);
    assert(s.session==23&&!s.reply_pending&&f.closes==2&&f.opens==3&&s.expired==2&&f.origin.live==3);
    assert(!cyd_endpoint_receive(&s,foreign,sizeof foreign,s.last_ms+CYD_ENDPOINT_LEASE_MS,reply,&n)&&!n);
    assert(!s.session&&f.closes==3&&s.expired==3);
    assert(send(&s,CYD_DISCOVER,24,0,deadline+4000u,p)==CYD_IDENTITY);
    assert(cyd_endpoint_receive(&s,malformed,sizeof malformed,s.last_ms+CYD_ENDPOINT_LEASE_MS,reply,&n)&&!n);
    assert(!s.session&&!f.origin.live&&f.closes==4&&s.expired==4&&!f.panics&&f.mutations==1);
    assert(cyd_endpoint_init_profile(&s,p,1,&f,apply,read_state));
    assert(send(&s,CYD_DISCOVER,25,0,start,p)==CYD_IDENTITY);
    assert(send(&s,CYD_SET_PARAMETER,25,1,start+CYD_ENDPOINT_LEASE_MS,p)==0);
    assert(s.session==25&&!s.expired&&f.mutations==2&&!f.panics);
    cyd_endpoint_tick(&s,s.last_ms+CYD_ENDPOINT_LEASE_MS);
    assert(!s.session&&s.expired==1&&f.panics==1&&f.closes==4);
}
int main(void){
    const unsigned profiles[]={CYD_XENORESONATOR,CYD_GRIMOIRE,CYD_VOXFORM,CYD_GLOSSOLALIA};
    for(unsigned i=0;i<sizeof profiles/sizeof profiles[0];i++){
        unsigned p=profiles[i];Fixture f={0};CydEndpoint s;uint8_t reply[CYD_ENDPOINT_MAX_FRAME];
        receive_deadline(p,100u);receive_deadline(p,UINT32_MAX-700u);
        assert(!cyd_endpoint_init_lifecycle(&s,p,1,&f,apply,read_state,opened,0)&&!s.instrument);
        assert(!cyd_endpoint_init_lifecycle(&s,p,1,&f,apply,read_state,0,closed)&&!s.instrument);
        assert(cyd_endpoint_init_lifecycle(&s,p,1,&f,apply,read_state,opened,closed));
        assert(send(&s,CYD_DISCOVER,11,0,1,99)==104&&!f.opens);
        assert(send(&s,CYD_SET_PARAMETER,11,1,2,p)==103&&!f.mutations);
        f.origin.last=UINT32_MAX;assert(send(&s,CYD_DISCOVER,11,0,3,p)==103);
        assert(!s.session&&!s.accepted&&!s.reply_pending&&!f.opens&&!f.origin.live);
        f.origin.last=0;
        assert(send(&s,CYD_DISCOVER,11,0,4,p)==CYD_IDENTITY&&f.opens==1&&f.origin.live==1);
        assert(send(&s,CYD_SET_PARAMETER,11,1,5,p)==0&&s.reply_pending&&f.mutations==1);
        assert(send(&s,CYD_DISCOVER,11,0,6,p)==CYD_IDENTITY&&f.opens==1&&s.last_ms==5&&s.sequence==1&&s.reply_pending);
        assert(send(&s,CYD_DISCOVER,12,0,7,p)==103&&f.opens==1&&f.origin.live==1);
        assert(send(&s,CYD_PANIC,11,2,8,p)==0&&f.panics==1&&f.origin.live==1&&!f.closes);
        assert(cyd_endpoint_reply(&s,reply)==38);
        assert(send(&s,CYD_GET_STATE,11,3,9,p)==0&&s.reply_pending);
        cyd_endpoint_disconnect(&s);cyd_endpoint_disconnect(&s);
        assert(!s.session&&!s.reply_pending&&!f.origin.live&&f.closes==1&&f.panics==1);
        assert(!cyd_endpoint_reply(&s,reply));
        assert(send(&s,CYD_DISCOVER,12,0,UINT32_MAX-10u,p)==CYD_IDENTITY&&f.opens==2&&f.origin.live==2);
        assert(send(&s,CYD_PANIC,11,4,UINT32_MAX-9u,p)==103&&f.panics==1);
        cyd_endpoint_tick(&s,1488);assert(s.session==12&&f.closes==1);
        cyd_endpoint_tick(&s,1489);assert(!s.session&&s.expired==1&&f.closes==2&&f.panics==1);
        assert(cyd_endpoint_init_profile(&s,p,1,&f,apply,read_state));
        assert(send(&s,CYD_DISCOVER,13,0,0,p)==CYD_IDENTITY);
        cyd_endpoint_tick(&s,1500);assert(!s.session&&f.panics==2&&f.closes==2);
        assert(!cyd_endpoint_init_lifecycle(&s,99,1,&f,apply,read_state,opened,closed)&&!s.instrument);
    }
    puts("CY1_LIFECYCLE_PASS profiles=4 acquisition/refusal/retry/expiry/reconnect/legacy receive-deadline=8");
}
