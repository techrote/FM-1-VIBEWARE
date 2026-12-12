/* SPDX-License-Identifier: MIT */
/* Actual shared service and CY1 endpoint, modeled IRQ/ring/OTA and audio callbacks. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "cyd_endpoint.h"
#define SXQ 64u
static struct { uint8_t config; uint32_t resets; } usb;
static uint32_t cyd_config_epoch,so_w,so_r,sx_out_q[SXQ],fm1_ms;
static uint8_t sx_open,sx_busy,locked,ready,reset_at_lock,reset_at_publish,pending;
static uint8_t rx[63];static uint32_t rx_n;
static volatile uint32_t cyd_rx_reset_epoch, cyd_rx_config_epoch;
static int legacy_rx_current(void) {
    return usb.config && cyd_rx_reset_epoch==usb.resets &&
        cyd_rx_config_epoch==cyd_config_epoch;
}
static CydEndpoint endpoint;
static uint8_t queued_reply[CYD_ENDPOINT_MAX_FRAME];static size_t queued_size;
static uint32_t target_reply_deferrals;
static unsigned opens,closes,applies,notes,gate,local,read_ready;
static void reset_bus(unsigned config_only) {
    assert(!locked);if(config_only)cyd_config_epoch++;else usb.resets++;
    so_r=so_w;sx_open=0;usb.config=1; /* cycle not observed by foreground; RX remains ready */
}
static uint32_t irq_save(void) {
    assert(!locked);if(reset_at_lock&&!--reset_at_lock)reset_bus(0);
    locked=1;return 0;
}
static void irq_restore(uint32_t f) {
    assert(!f&&locked);locked=0;if(pending){pending=0;reset_bus(0);}
}
static void publish_hook(void) {assert(locked);if(reset_at_publish){reset_at_publish=0;pending=1;}}
#define RING_PUBLISH() publish_hook()
static int ota_frame_get(const uint8_t **body,uint32_t *n) {assert(locked);if(!ready)return 0;*body=rx;*n=rx_n;return 1;}
static void ota_frame_done(void) {assert(locked&&ready);ready=0;}
static int opened(void *p,uint32_t session) {(void)p;assert(locked&&session);opens++;return 1;}
static void closed(void *p,uint32_t session) {(void)p;assert(locked&&session);closes++;if(!local)gate=0;}
static int applied(void *p,uint8_t op,const uint8_t *v) {(void)p;assert(locked);applies++;if(op==CYD_NOTE){notes++;gate=v[1]!=0;local=0;}else if(op==CYD_PANIC)gate=0;return 1;}
static int read_state(void *p,CydState *out) {(void)p;assert(locked);if(!read_ready)return 0;*out=(CydState){0};out->note=48;out->gate=(uint8_t)gate;return 1;}
#include "legacy_usb_service.h"
static void init(unsigned profile,uint32_t epoch) {
    usb.config=1;usb.resets=epoch;cyd_config_epoch=epoch;so_w=so_r=UINT32_MAX-2u;
    legacy_reset_epoch=legacy_config_epoch=epoch;fm1_ms=100;queued_size=0;
    sx_open=sx_busy=locked=ready=reset_at_lock=reset_at_publish=pending=0;
    opens=closes=applies=notes=gate=local=target_reply_deferrals=0;read_ready=1;
    assert(cyd_endpoint_init_lifecycle(&endpoint,(uint8_t)profile,2,0,applied,read_state,opened,closed));
}
static void send_frame(unsigned op,unsigned session,unsigned seq,const uint8_t *data,unsigned n) {
    assert(!ready&&n<=48);rx[0]=0x7d;rx[1]='C';rx[2]='Y';rx[3]=1;rx[4]=0;rx[5]=(uint8_t)op;
    for(unsigned i=0;i<4;i++)rx[6+i]=(uint8_t)((session>>(7*i))&127);
    rx[10]=(uint8_t)(seq&127);rx[11]=(uint8_t)(seq>>7);rx[12]=(uint8_t)n;
    if(n)memcpy(rx+13,data,n);
    rx_n=13+n;cyd_rx_reset_epoch=usb.resets;cyd_rx_config_epoch=cyd_config_epoch;ready=1;
}
static void expect_reply(unsigned op,unsigned session,unsigned seq) {
    uint8_t out[63];unsigned n=0;assert(so_w-so_r<=SXQ);
    while(so_r!=so_w) {
        uint32_t w=sx_out_q[so_r++%SXQ];unsigned cin=w&15u,k=cin==4||cin==7?3:cin==6?2:1;
        assert(cin>=4&&cin<=7&&n+k<=63);for(unsigned i=0;i<k;i++)out[n++]=(uint8_t)(w>>(8*(i+1)));
    }
    assert(n>=15&&out[0]==0xf0&&out[n-1]==0xf7&&n==15u+out[13]&&out[6]==op);
    unsigned id=0;for(unsigned i=0;i<4;i++)id|=(unsigned)out[7+i]<<(7*i);
    assert(id==session&&((unsigned)out[11]|((unsigned)out[12]<<7))==seq);
    if(op==CYD_ERROR)assert(out[14]==3);
}
static void discover(unsigned p,unsigned session) {uint8_t v=(uint8_t)p;send_frame(CYD_DISCOVER,session,0,&v,1);companion_service();expect_reply(CYD_IDENTITY,session,0);}
static void note(unsigned session,unsigned seq) {const uint8_t v[2]={48,100};send_frame(CYD_NOTE,session,seq,v,2);companion_service();}
int main(void) {
    unsigned cases=0;
    for(unsigned p=2;p<=3;p++)for(unsigned kind=0;kind<2;kind++)for(unsigned wrap=0;wrap<2;wrap++) {
        uint32_t e=wrap?UINT32_MAX:10u;
        init(p,e);uint8_t v=(uint8_t)p;
        so_w=so_r+SXQ;send_frame(CYD_DISCOVER,41,0,&v,1);companion_service();assert(queued_size&&endpoint.session==41&&target_reply_deferrals==1);
        reset_bus(kind);companion_service();assert(!queued_size&&!endpoint.session&&closes==1&&so_r==so_w);
        discover(p,42);note(41,1);expect_reply(CYD_ERROR,41,1);assert(!notes);note(42,1);expect_reply(CYD_STATE,42,1);assert(notes==1&&gate);cases++;
        init(p,e);discover(p,41);read_ready=0;send_frame(CYD_GET_STATE,41,1,0,0);companion_service();assert(endpoint.reply_pending&&!queued_size);
        reset_bus(kind);read_ready=1;companion_service();assert(!endpoint.reply_pending&&!endpoint.session&&so_w==so_r&&closes==1);discover(p,42);cases++;
        init(p,e);discover(p,41);note(41,1);expect_reply(CYD_STATE,41,1);assert(gate);
        const uint8_t note_data[2]={48,100};send_frame(CYD_NOTE,41,2,note_data,2);reset_bus(kind);companion_service();assert(!ready&&!gate&&notes==1&&closes==1&&!endpoint.session);discover(p,42);cases++;
        /* A completed new-generation request can precede foreground sync.
         * Reject its stale wire session explicitly, rather than losing RX. */
        init(p,e);discover(p,41);note(41,1);expect_reply(CYD_STATE,41,1);
        reset_bus(kind);send_frame(CYD_GET_STATE,41,2,0,0);companion_service();
        expect_reply(CYD_ERROR,41,2);assert(!ready&&!endpoint.session&&!gate&&closes==1&&notes==1);
        discover(p,42);cases++;
        /* A genuinely new Discover before foreground sync must be admitted. */
        init(p,e);discover(p,41);reset_bus(kind);discover(p,42);
        assert(endpoint.session==42&&closes==1&&opens==2);cases++;
        /* An old Discover is not allowed to recreate a retired session. */
        init(p,e);discover(p,41);send_frame(CYD_DISCOVER,41,0,&v,1);
        reset_bus(kind);companion_service();
        assert(!ready&&!endpoint.session&&closes==1&&opens==1&&so_w==so_r);cases++;
        init(p,e);discover(p,41);gate=local=1;rx[0]=0x22;rx[1]=0x24;rx[2]=0x35;rx_n=3;ready=1;
        reset_bus(kind);companion_service();assert(ready&&gate&&closes==1&&!endpoint.session);ready=0;discover(p,42);cases++;
        init(p,e);discover(p,41);so_w=so_r+SXQ;send_frame(CYD_GET_STATE,41,1,0,0);companion_service();assert(queued_size);so_r=so_w;companion_service();expect_reply(CYD_STATE,41,1);assert(!queued_size&&closes==0);cases++;
        /* Reset exactly before second service lock (RX dispatch) or before TX
         * admission; no stale callback or unread packet may cross the fence. */
        init(p,e);discover(p,41);send_frame(CYD_NOTE,41,1,note_data,2);reset_at_lock=2;companion_service();assert(!notes&&!ready&&!endpoint.session);cases++;
        init(p,e);discover(p,41);send_frame(CYD_GET_STATE,41,1,0,0);reset_at_lock=3;companion_service();assert(queued_size&&so_w==so_r);companion_service();assert(!queued_size&&!endpoint.session);cases++;
        init(p,e);discover(p,41);send_frame(CYD_GET_STATE,41,1,0,0);reset_at_publish=1;companion_service();assert(so_w==so_r);companion_service();assert(!endpoint.session);cases++;
        init(p,e);discover(p,41);note(41,1);expect_reply(CYD_STATE,41,1);usb.config=0;companion_service();assert(!gate&&!endpoint.session&&closes==1);cases++;
        init(p,e);discover(p,41);gate=local=1;fm1_ms+=CYD_ENDPOINT_LEASE_MS;companion_service();assert(gate&&closes==1&&!endpoint.session);cases++;
    }
    printf("PASS: %u endpoint + service lifecycle cases; reset/config rollover, deferred and pending State, RX ownership, foreign OTA, full FIFO recovery, lock races and modeled gate ownership\n",cases);
}
