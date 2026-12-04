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
int main(void){test_ring_reset();fm1_ms=UINT32_MAX-100u;if(!setjmp(done))app_main();return 0;}
