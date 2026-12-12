/* Native regression of the same C ABI used by the actual virtual target harness. */
#define VIBEWARE_ECOPHON_CYD_CANDIDATE 1
#include "ecophon_app.c"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
extern int pair_open(uint32_t,uint32_t,uint32_t);
extern void pair_close(void);
extern int pair_begin(unsigned,unsigned,unsigned,unsigned,uint32_t);
extern int pair_pump(uint32_t,uint8_t*,size_t);
extern int pair_receive(uint32_t,const uint8_t*,size_t,uint32_t);
extern unsigned pair_flags(void),pair_outcome(void);
extern uint32_t pair_ticket(void);
static jmp_buf done;
static unsigned polls,exchanges;
static uint8_t request[63],reply[63];
static size_t request_n,reply_n;
static int32_t pcm[8820],ref[8820];
static void exchange(uint32_t gen,unsigned op,unsigned result) {
    fm1_ms+=20;
    int n=pair_pump(fm1_ms,request,sizeof request);assert(n>=15&&request[6]==op);
    request_n=(size_t)n;mock_body=request+1;mock_length=(uint32_t)n-2u;
    mock_rx_reset_epoch=usb.resets;mock_rx_config_epoch=cyd_config_epoch;
    eco_usb_service(&companion,fm1_ms);assert(!mock_body&&!irq_depth);
    reply_n=0;while(so_r!=so_w){uint32_t w=sx_out_q[so_r++%SXQ];unsigned cin=w&15u,k=cin==4?3:cin-4;
        assert(k>=1&&k<=3&&reply_n+k<=sizeof reply);
        for(unsigned i=0;i<k;++i)reply[reply_n++]=(uint8_t)(w>>(8u*(i+1u)));
        if(cin!=4){assert(so_r==so_w);break;}}
    assert(reply_n>=15&&reply_n==15u+reply[13]);assert(reply[6]==(op==1?2u:op==5?13u:op+1u));
    if(op!=1)assert(reply[19]==result);
    assert(pair_receive(gen,reply,reply_n,fm1_ms));exchanges++;
}
static void platform_poll(void) {
    if(polls++==0){usb.config=1;mock_buttons=1u<<BTN_PLAY;return;}
    mock_buttons=0;app_audio(pcm,0);assert(runtime.target.playing);
    assert(pair_open(1,81,fm1_ms));exchange(1,1,0);assert(pair_flags()==7);
    for(unsigned i=0;i<8;++i)assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=EP_KEY}));
    assert(pair_begin(255,220,0,1,fm1_ms));exchange(1,5,1);assert(!pair_ticket()&&panel.count==8);
    uint8_t busy[63];memcpy(busy,request,request_n);size_t busy_n=request_n;
    app_audio(pcm,0);exchange(1,5,2);assert(request_n==busy_n&&!memcmp(busy+14,request+14,request_n-15));
    exchange(1,14,2);assert(!pair_ticket());
    EcoPanelRuntime expected=runtime;EcoPanelQueue q={0};assert(eco_panel_submit_environment(&q,255,220,0));
    app_audio(pcm,4410);eco_panel_boundary(&q,&expected,ref,4410);assert(!memcmp(pcm,ref,sizeof pcm));
    unsigned nonzero=0;for(unsigned i=0;i<8820;++i)nonzero+=pcm[i]!=0;assert(nonzero);
    exchange(1,14,3);assert(pair_ticket()==1&&pair_outcome()==3&&!(pair_flags()&8));
    assert(!pair_begin(0,0,255,1,fm1_ms));exchange(1,16,1);assert(pair_flags()==15);
    fm1_ms+=751;assert(!pair_receive(1,reply,reply_n,fm1_ms)&&pair_flags()==15);
    pair_close();fm1_ms+=1600;eco_usb_service(&companion,fm1_ms);assert(!companion.endpoint.session);
    assert(pair_open(2,82,fm1_ms));exchange(2,1,0);assert(pair_flags()==7);
    assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=EP_HOME}));memset(pcm,0,sizeof pcm);app_audio(pcm,4410);
    for(unsigned i=0;i<8820;++i)assert(!pcm[i]);
    printf("PASS full framed link + native target service: %u exchanges, actual FIFO BUSY, immutable retry, terminal/ACK distinction, 8820 exact PCM (%u nonzero), stale ACK, reconnect, HOME silence\n",exchanges,nonzero);
    longjmp(done,1);
}
static void test_ring_reset(void) {
    const uint8_t frame[]={0xf0,0x7d,'C','Y',1,2,3,4,0xf7};
    usb.config=1;so_w=so_r=UINT32_MAX-1u;
    reset_on_publish=1;
    assert(eco_usb_try_reply(frame,sizeof frame));
    assert(reset_count==1&&!usb.config&&!irq_depth&&!sx_busy);
    printf("reset interleave: unread packets=%u\n",(unsigned)(so_w-so_r));fflush(stdout);
    assert(so_w==so_r); /* no retired transport bytes may remain after reset */
    usb.config=1;
    assert(eco_usb_try_reply(frame,sizeof frame));
    assert(so_w-so_r==3u);
    assert(sx_out_q[so_r%SXQ]==(4u|0xf0u<<8|0x7du<<16|'C'<<24));
    assert(sx_out_q[(so_r+2u)%SXQ]==(7u|3u<<8|4u<<16|0xf7u<<24));
    so_r=so_w;
    so_w=so_r+SXQ-2u;
    uint32_t prior=so_w;
    assert(!eco_usb_try_reply(frame,sizeof frame)&&so_w==prior);
    so_r=so_w=0;usb.config=0;
    puts("PASS reset-safe whole-frame publication, wrap and insufficient space");
}
static void stage(const uint8_t *frame,size_t n) {
    assert(!mock_body);mock_body=frame+1;mock_length=(uint32_t)n-2u;
    mock_rx_reset_epoch=usb.resets;mock_rx_config_epoch=cyd_config_epoch;
}
static void test_first_before_sync(void) {
    for(unsigned kind=0;kind<3;++kind) {
        EcoUsbService s={0};EcoPanelQueue q={0};
        uint8_t discover[]={0xf0,0x7d,'C','Y',1,0,1,91,0,0,0,0,0,1,8,0xf7};
        usb.config=1;usb.resets=UINT32_MAX;cyd_config_epoch=UINT32_MAX;
        eco_usb_init(&s,&q);
        stage(discover,sizeof discover);eco_usb_service(&s,10);
        assert(s.endpoint.session==91);so_r=so_w;
        if(kind!=1)mock_usb_reset();
        if(kind!=0){++cyd_config_epoch;so_r=so_w;}
        usb.config=1;discover[7]=92;stage(discover,sizeof discover);
        eco_usb_service(&s,20);
        assert(!mock_body&&s.endpoint.session==92&&so_w!=so_r);
        assert(q.count==0);
        uint8_t identity[63];size_t n=0;int ended=0;
        while(so_r!=so_w) {
            uint32_t w=sx_out_q[so_r++%SXQ];unsigned cin=w&15u,k=cin==4?3:cin-4;
            assert(k>=1&&k<=3&&n+k<=sizeof identity&&!ended);
            for(unsigned i=0;i<k;++i)identity[n++]=(uint8_t)(w>>(8u*(i+1u)));
            if(cin!=4){assert(so_r==so_w);ended=1;}
        }
        assert(ended&&n>=15&&n==15u+identity[13]&&identity[n-1]==0xf7);
        assert(identity[0]==0xf0&&identity[1]==0x7d&&identity[2]=='C'&&identity[3]=='Y');
        assert(identity[6]==2&&!memcmp(identity+7,discover+7,6));
    }
    usb.config=0;so_r=so_w=0;
    puts("PASS fresh first discovery before foreground sync: reset/config/combined");
}
static void test_reset_epoch(void) {
    EcoUsbService s={0};EcoPanelQueue q={0};
    uint8_t discover[]={0xf0,0x7d,'C','Y',1,0,1,91,0,0,0,0,0,1,8,0xf7};
    usb.config=1;usb.resets=UINT32_MAX;eco_usb_init(&s,&q);
    stage(discover,sizeof discover);eco_usb_service(&s,10);assert(s.endpoint.session==91);
    so_r=so_w;
    /* A valid pending mutation survives the pinned upstream reset: sx_ready is not cleared. */
    uint8_t submit[]={0xf0,0x7d,'C','Y',1,0,5,91,0,0,0,1,0,12,1,0,0,0,0,1,127,1,0,0,0,0,0xf7};
    assert(eco_panel_submit(&q,&(EcoPanelEvent){.flags=EP_KEY}));
    stage(submit,sizeof submit);mock_usb_reset();usb.config=1;
    eco_usb_service(&s,20);
    printf("missed reset: session=%u local+remote=%u unread=%u\n",(unsigned)s.endpoint.session,(unsigned)q.count,(unsigned)(so_w-so_r));fflush(stdout);
    assert(!s.endpoint.session&&!mock_body&&q.count==1&&so_w==so_r);
    discover[7]=92;stage(discover,sizeof discover);eco_usb_service(&s,30);assert(s.endpoint.session==92);so_r=so_w;
    submit[7]=92;stage(submit,sizeof submit);reset_on_get=1;eco_usb_service(&s,40);
    assert(!usb.config&&q.count==1&&so_w==so_r);
    usb.config=1;eco_usb_service(&s,41);assert(!s.endpoint.session&&!mock_body&&q.count==1);
    discover[7]=93;stage(discover,sizeof discover);eco_usb_service(&s,50);assert(s.endpoint.session==93);so_r=so_w;
    submit[7]=93;stage(submit,sizeof submit);eco_usb_service(&s,60);assert(q.count==2);so_r=so_w;
    mock_usb_reset();usb.config=1;eco_usb_service(&s,70);assert(!s.endpoint.session&&q.count==1);
    discover[7]=94;stage(discover,sizeof discover);eco_usb_service(&s,80);assert(s.endpoint.session==94);so_r=so_w;
    submit[7]=94;stage(submit,sizeof submit);reset_on_restore=1;eco_usb_service(&s,90);
    assert(!usb.config&&!s.endpoint.session&&!s.reply_size&&q.count==1&&so_w==so_r);
    /* Deferred identity must not be retried on a different bus generation. */
    usb.config=1;discover[7]=95;stage(discover,sizeof discover);sx_open=1;
    eco_usb_service(&s,100);assert(s.endpoint.session==95&&s.reply_size);
    mock_usb_reset();usb.config=1;sx_open=0;eco_usb_service(&s,110);
    assert(!s.endpoint.session&&!s.reply_size&&q.count==1&&so_w==so_r);
    /* The candidate must not swallow the unrelated recovery namespace. */
    const uint8_t other[]={0xf0,0x7d,'O','T',0xf7};stage(other,sizeof other);
    mock_usb_reset();usb.config=1;eco_usb_service(&s,120);assert(mock_body==other+1);ota_frame_done();
    puts("PASS reset generation wrap, stale ingress, in-flight dispatch and reply fences, deferred reply retirement, pending cancellation, local FIFO and fresh session, unrelated OTA retained");
    usb.config=0;so_r=so_w=0;
}
/* Reset/deconfigure after queue admission but before foreground observes it.
 * Audio must reject the retired mapped edit without dropping local events. */
static void test_audio_transport_fence(void) {
    const uint8_t discover[]={0xf0,0x7d,'C','Y',1,0,1,91,0,0,0,0,0,1,8,0xf7};
    const uint8_t submit[]={0xf0,0x7d,'C','Y',1,0,5,91,0,0,0,1,0,12,1,0,0,0,0,1,127,1,0,0,0,0,0xf7};
    for(unsigned mode=0;mode<3;++mode) {
        memset(&panel,0,sizeof panel);memset(&runtime,0,sizeof runtime);
        memset(&companion,0,sizeof companion);usb.config=1;usb.resets=UINT32_MAX;
        eco_usb_init(&companion,&panel);
        assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=EP_PLAY}));app_audio(pcm,0);
        stage(discover,sizeof discover);eco_usb_service(&companion,10);so_r=so_w;
        assert(companion.endpoint.session==91);
        EcoPanelQueue local={0};EcoPanelRuntime expected=runtime;
        EcoPanelEvent first={.flags=EP_KEY,.pressure=81},last={.sharing_delta=7};
        assert(eco_panel_submit(&panel,&first));assert(eco_panel_submit(&local,&first));
        stage(submit,sizeof submit);eco_usb_service(&companion,20);so_r=so_w;
        assert(panel.receipt_state==ECO_RECEIPT_PENDING&&panel.count==2);
        for(unsigned i=0;i<6;++i){assert(eco_panel_submit(&panel,&last));assert(eco_panel_submit(&local,&last));}
        if(mode==0){mock_usb_reset();usb.config=1;} /* missed deconfiguration, epoch wraps */
        if(mode==1)usb.config=0; /* explicit deconfiguration without reset */
        if(mode==2){assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=EP_HOME}));
                    assert(eco_panel_submit(&local,&(EcoPanelEvent){.flags=EP_HOME}));mock_usb_reset();}
        memset(pcm,0,sizeof pcm);memset(ref,0,sizeof ref);
        app_audio(pcm,4410);eco_panel_boundary(&local,&expected,ref,4410);
        printf("audio transport fence mode=%u receipt=%u exact_pcm=%d\n",mode,(unsigned)panel.receipt_state,!memcmp(pcm,ref,sizeof pcm));fflush(stdout);
        assert(panel.receipt_state==(mode==2?ECO_RECEIPT_HOME:ECO_RECEIPT_RETIRED));
        assert(!memcmp(pcm,ref,sizeof pcm)&&!panel.count);
        /* Audio cancellation leaves session ownership to foreground close. */
        eco_usb_service(&companion,30);assert(!companion.endpoint.session&&!panel.session&&!companion.candidate.fault);
        assert(panel.receipt_state==ECO_RECEIPT_NONE);
        usb.config=1;uint8_t fresh[sizeof discover];memcpy(fresh,discover,sizeof fresh);fresh[7]=92;
        stage(fresh,sizeof fresh);eco_usb_service(&companion,40);assert(companion.endpoint.session==92);so_r=so_w;
    }
    memset(&panel,0,sizeof panel);memset(&runtime,0,sizeof runtime);memset(&companion,0,sizeof companion);
    memset(pcm,0,sizeof pcm);memset(ref,0,sizeof ref);usb.config=0;so_r=so_w=0;
    puts("PASS audio boundary cancellation, full local order, wrap/deconfigure/HOME, foreground close and fresh negotiation");
}
int main(void){test_ring_reset();test_first_before_sync();test_reset_epoch();test_audio_transport_fence();fm1_ms=UINT32_MAX-100u;if(!setjmp(done))app_main();return 0;}
