/* SPDX-License-Identifier: MIT
 * Grimoire CY1 target. Private raw-XIP emulator experiment only. The common
 * endpoint handles framing and lease; main publishes commands, ISR owns DSP. */
#define APP_NAME "ORBIT GATE CYD"
#define CYD_ENDPOINT_SERVICE 1
#include "platform.c"
#include "grimoire_ordered.h"
#if BOARD_SMK37 || FS != 44100u || ORBIT_RATE != 24000u
#error Wrong target audio contract
#endif
static GrCydQueue queue;
static GrCydRuntime runtime;
static CydEndpoint endpoint;
static volatile uint32_t target_audio_blocks,target_audio_max_ticks,target_reply_deferrals;
static uint8_t queued_reply[CYD_ENDPOINT_MAX_FRAME];
static size_t queued_size;
static uint8_t session_cleanup;
static int apply(void *ctx,uint8_t op,const uint8_t *payload) {
    (void)ctx;GrCydEvent e={0};
    e.kind=session_cleanup?GCO_LOSS:op;
    if(e.kind==CYD_SET_PARAMETER||e.kind==CYD_NOTE){e.a=payload[0];e.b=payload[1];}
    else if(e.kind==CYD_SET_PRESET)e.a=payload[0];
    uint32_t lock=irq_save();
    int accepted=gr_cyd_submit(&queue,e);
    irq_restore(lock);return accepted;
}
static int read_state(void *ctx,CydState *out) {
    (void)ctx;uint32_t lock=irq_save();
    int ready=gr_cyd_read(&queue,&runtime,out);
    irq_restore(lock);return ready;
}
static void app_audio(int32_t *out,uint32_t n) {
    uint32_t started=fm1_ticks();
    gr_cyd_boundary(&queue,&runtime,out,n);
    uint32_t elapsed=fm1_ticks()-started;
    if(elapsed>target_audio_max_ticks)target_audio_max_ticks=elapsed;
    target_audio_blocks++;
}
/* Same pinned Dinghy USB queue contract as the Xenoresonator target. Bounded
 * whole-message enqueue, one deferred reply, no USB work in the audio ISR. */
static int try_reply(const uint8_t *data,size_t length) {
    uint32_t packets=(uint32_t)((length+2u)/3u),at=0;
    uint32_t epoch=*(volatile uint32_t *)&usb.resets;
    uint32_t lock=irq_save();
    if(!usb.config||*(volatile uint32_t *)&usb.resets!=epoch||sx_open||so_w-so_r+packets>SXQ){
        irq_restore(lock);return 0;
    }
    uint32_t write=so_w;
    sx_busy=1;
    while(at<length) {
        uint32_t k=(uint32_t)length-at;if(k>3u)k=3u;
        uint32_t cin=k==3u&&at+3u<length?4u:k==3u?7u:4u+k;
        sx_out_q[write%SXQ]=cin|((uint32_t)data[at]<<8)|
            (k>1u?(uint32_t)data[at+1]<<16:0u)|(k>2u?(uint32_t)data[at+2]<<24:0u);
        write++;at+=k;
    }
    RING_PUBLISH();so_w=write;
    sx_busy=0;irq_restore(lock);return 1;
}
static void companion_service(void) {
    const uint8_t *body;uint32_t length,session=endpoint.session;
    session_cleanup=1;
    if(!usb.config){cyd_endpoint_disconnect(&endpoint);session_cleanup=0;queued_size=0;return;}
    cyd_endpoint_tick(&endpoint,fm1_ms);
    session_cleanup=0;
    if(session&&!endpoint.session)queued_size=0;
    if(queued_size) {
        if(!try_reply(queued_reply,queued_size)){target_reply_deferrals++;return;}
        queued_size=0;
    }
    if(ota_frame_get(&body,&length)&&length>=3&&body[0]==0x7d&&body[1]=='C'&&body[2]=='Y') {
        if(length<=CYD_ENDPOINT_MAX_FRAME-2u) {
            uint8_t message[CYD_ENDPOINT_MAX_FRAME];message[0]=0xf0;
            for(uint32_t i=0;i<length;i++)message[i+1]=body[i];
            message[length+1]=0xf7;
            cyd_endpoint_receive(&endpoint,message,length+2u,fm1_ms,queued_reply,&queued_size);
        } else endpoint.rejected++;
        ota_frame_done();
    }
    if(!queued_size)queued_size=cyd_endpoint_reply(&endpoint,queued_reply);
    if(queued_size&&try_reply(queued_reply,queued_size))queued_size=0;
    else if(queued_size)target_reply_deferrals++;
}
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned overflow=0;
    static const char *const materials[]={"AMBER","IRON","ABYSS"};
    static const char *const shapes[]={"RIBBON","CROWN","PENDULUM"};
    (void)cyd_endpoint_init_profile(&endpoint,CYD_GRIMOIRE,2,0,apply,read_state);
    for(;;) {
        companion_service();platform_poll();
        uint32_t released,buttons=fm1_input_edges(&released);
        uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();
        prior=keys;
        GrPanelEvent e={0};
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){e.flags|=GRP_KEY;e.x=(uint8_t)(k*127u/26u);}
        int32_t d=fm1_enc_take(ENC_KNOB1);
        if(d>127)d=127;
        if(d< -127)d= -127;
        e.delta=(int8_t)d;
        if(buttons&(1u<<BTN_SEL))e.flags|=GRP_PRESET;
        if(buttons&(1u<<BTN_PLAY))e.flags|=GRP_PLAY;
        if(buttons&(1u<<BTN_SEQ))e.flags|=GRP_SEQ;
        if(buttons&(1u<<BTN_EDIT))e.flags|=GRP_RESUME;
        if(buttons&(1u<<BTN_HOME))e.flags|=GRP_HOME;
        uint32_t lock=irq_save();
        if(e.flags||e.delta) {
            if(!gr_cyd_submit(&queue,(GrCydEvent){GCO_PANEL,0,0,e})) {
                (void)gr_cyd_submit(&queue,(GrCydEvent){GCO_PANEL,0,0,{GRP_HOME,0,0}});overflow=1;
            } else overflow=0;
        }
        GrTargetSnapshot s=grt_snapshot(&runtime.panel.target);
        unsigned shape=runtime.panel.shape;
        irq_restore(lock);
        uint32_t status=s.preset|((uint32_t)s.gate<<2)|((uint32_t)(s.left!=0)<<3)|((uint32_t)s.manual<<4)|((uint32_t)shape<<5)|((uint32_t)overflow<<7);
        if(status!=shown) {
            draw_text_box(0,10,240,&FONT_L,"ORBIT GATE",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,materials[s.preset],C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,overflow?"INPUT FULL / MUTED":s.gate?"PLAYING":"STOPPED",C_WHITE,1);
            draw_text_box(0,144,240,&FONT_S,s.left?(s.manual?"MANUAL TAKEOVER":shapes[shape]):"KEY PITCH / K1 MATERIAL",C_WHITE,1);
            draw_text_box(0,180,240,&FONT_S,"SEQ GESTURE / EDIT RESUME",C_WHITE,1);
            draw_text_box(0,210,240,&FONT_S,"SEL / PLAY / HOME / USB",C_WHITE,1);
            shown=status;
        }
    }
}
