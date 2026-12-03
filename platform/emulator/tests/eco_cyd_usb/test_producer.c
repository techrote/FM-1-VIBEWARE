/* Actual candidate app + parser + audio engine + paired corrected decoded adapter.
 * Mock only Dinghy I/O/IRQ and envelope at host boundary; no virtual USB claim. */
#define VIBEWARE_ECOPHON_CYD_CANDIDATE 1
#include "ecophon_app.c"
#include "fm1/ecophon_candidate_session.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
static jmp_buf done;
static CydEcoLink link;
static unsigned polls,exchanges;
static uint8_t input[63];
static int32_t pcm[8820],ref[8820];
static uint32_t gen,wire=80;
static void put_frame(CydEcoLinkFrame f) {
    assert(!mock_body&&!irq_depth);
    input[0]=0x7d;input[1]='C';input[2]='Y';input[3]=f.major;input[4]=f.minor;input[5]=f.op;
    for(unsigned i=0;i<4;++i)input[6+i]=(uint8_t)((f.session>>(7u*i))&127u);
    input[10]=(uint8_t)(f.sequence&127u);input[11]=(uint8_t)(f.sequence>>7);input[12]=f.size;
    memcpy(input+13,f.payload,f.size);mock_body=input;mock_length=13u+f.size;
}
static CydEcoLinkFrame receive(void) {
    uint8_t b[63];unsigned n=0;assert(!sx_busy&&!irq_depth);
    while(so_r!=so_w){uint32_t w=sx_out_q[so_r++%SXQ];unsigned cin=w&15u,k=cin==4?3:cin-4;
        assert(k>=1&&k<=3&&n+k<=sizeof b);
        for(unsigned i=0;i<k;++i)b[n++]=(uint8_t)(w>>(8u*(i+1u)));
        if(cin!=4){assert(so_r==so_w);break;}}
    assert(n>=15&&n==15u+b[13]&&b[0]==0xf0&&b[n-1]==0xf7);
    CydEcoLinkFrame f={.major=b[4],.minor=b[5],.op=b[6],.size=b[13],.sequence=(uint16_t)(b[11]|((unsigned)b[12]<<7))};
    for(unsigned i=0;i<4;++i)f.session|=(uint32_t)b[7+i]<<(7u*i);
    assert(f.size<=sizeof f.payload);memcpy(f.payload,b+14,f.size);return f;
}
static CydEcoLinkFrame send(unsigned op) {
    CydEcoLinkFrame f;assert(cyd_eco_link_next(&link,&f,fm1_ms)&&f.op==op);put_frame(f);return f;
}
static CydEcoLinkFrame accept(void) {
    CydEcoLinkFrame f=receive();assert(cyd_eco_link_receive(&link,gen,7,&f,fm1_ms));exchanges++;return f;
}
static void service(void){eco_usb_service(&companion,fm1_ms);assert(!irq_depth);}
static void boundary(unsigned n){memset(pcm,0,sizeof pcm);app_audio(pcm,n);}
static void connect(void){assert(cyd_eco_link_open(&link,++gen,7,++wire,2,fm1_ms));send(1);service();assert(accept().op==2&&link.ready);}
static void local(unsigned flags){uint32_t lock=irq_save();assert(eco_panel_submit(&panel,&(EcoPanelEvent){.flags=flags}));irq_restore(lock);}
static void platform_poll(void) {
    /* Enter via real app_main so explicit opt-in initializer is executed. */
    if(polls++==0){assert(companion.endpoint.source==2&&companion.endpoint.instrument==8);usb.config=1;mock_buttons=1u<<BTN_PLAY;return;}
    mock_buttons=0;boundary(0);assert(runtime.target.playing);connect();
    for(unsigned i=0;i<8;++i)local(EP_KEY);
    assert(cyd_eco_link_begin(&link,255,220,0,CYD_ECO_TAKEOVER,fm1_ms));CydEcoLinkFrame req=send(5);
    /* Block USB ring: BUSY must be deferred as one whole response, not mutate again. */
    sx_open=1;service();assert(companion.reply_size&&so_w==so_r&&panel.count==8&&frames_done==2);
    unsigned accepted=companion.endpoint.accepted;service();assert(companion.endpoint.accepted==accepted&&companion.deferrals==2);
    sx_open=0;service();assert(accept().payload[5]==CYD_ECO_BUSY);boundary(0);
    CydEcoLinkFrame retry=send(5);assert(!memcmp(req.payload,retry.payload,12)&&retry.sequence!=req.sequence);service();assert(accept().payload[5]==CYD_ECO_QUEUED);
    assert(panel.receipt_state==ECO_RECEIPT_PENDING);send(14);service();assert(accept().payload[5]==CYD_ECO_QUEUED);
    boundary(0);send(14);service();assert(accept().payload[5]==CYD_ECO_APPLIED);send(16);service();CydEcoLinkFrame ack=accept();assert(link.edit.phase==CYD_ECO_IDLE);
    fm1_ms+=751;assert(!cyd_eco_link_receive(&link,gen,7,&ack,fm1_ms)&&link.ready);
    assert(cyd_eco_link_begin(&link,0,0,255,CYD_ECO_TAKEOVER,fm1_ms));local(EP_KEY);send(5);sx_open=1;service();local(EP_KEY);assert(panel.count==3&&companion.reply_size);
    /* USB disconnect drops deferred reply and pending remote mutation only. */
    usb.config=0;service();assert(!companion.reply_size&&!companion.endpoint.session&&panel.count==2&&!panel.session&&!companion.candidate.peer);
    cyd_eco_link_close(&link);EcoPanelQueue q=panel;EcoPanelRuntime r=runtime;
    usb.config=1;sx_open=0;connect();boundary(4410);eco_panel_boundary(&q,&r,ref,4410);assert(!memcmp(pcm,ref,sizeof pcm));
    unsigned nonzero=0;for(unsigned i=0;i<8820;++i)nonzero+=pcm[i]!=0;assert(nonzero);
    /* Expire a session while its reply is deferred; preserve local playback. */
    assert(cyd_eco_link_begin(&link,1,2,3,CYD_ECO_SET,fm1_ms));send(5);sx_open=1;service();assert(companion.reply_size&&panel.count==1);
    fm1_ms+=1500;service();assert(!companion.reply_size&&!companion.endpoint.session&&!panel.count);sx_open=0;service();assert(so_w==so_r);
    cyd_eco_link_close(&link);connect();assert(runtime.target.playing);local(EP_HOME);boundary(4410);for(unsigned i=0;i<8820;++i)assert(!pcm[i]);
    printf("PASS %u paired replies, %u consumed frames, %u bounded deferrals; 8820 exact PCM values (%u nonzero), disconnect/expiry cleanup, stale ACK, HOME silence; %u host IRQ entries\n",exchanges,frames_done,companion.deferrals,nonzero,irq_entries);
    longjmp(done,1);
}
int main(void){fm1_ms=UINT32_MAX-100u;if(!setjmp(done))app_main();return 0;}
