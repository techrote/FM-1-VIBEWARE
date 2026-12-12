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
static int apply(void *ctx,uint8_t op,const uint8_t *payload) {
    (void)ctx;GrCydEvent e={0};
    e.kind=op;
    if(e.kind==CYD_SET_PARAMETER||e.kind==CYD_NOTE){e.a=payload[0];e.b=payload[1];}
    else if(e.kind==CYD_SET_PRESET)e.a=payload[0];
    return gr_cyd_submit(&queue,e); /* shared foreground service holds IRQ exclusion */
}
static int read_state(void *ctx,CydState *out) {
    (void)ctx;return gr_cyd_read(&queue,&runtime,out); /* shared service holds IRQ exclusion */
}
static void app_audio(int32_t *out,uint32_t n) {
    uint32_t started=fm1_ticks();
    gr_cyd_boundary(&queue,&runtime,out,n);
    uint32_t elapsed=fm1_ticks()-started;
    if(elapsed>target_audio_max_ticks)target_audio_max_ticks=elapsed;
    target_audio_blocks++;
}
static int session_open(void *ctx,uint32_t session) {(void)ctx;(void)session;return 1;}
static void session_close(void *ctx,uint32_t session) {
    (void)ctx;(void)session;gr_cyd_retire(&queue);
}
#include "legacy_usb_service.h"
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned overflow=0;
    static const char *const materials[]={"AMBER","IRON","ABYSS"};
    static const char *const shapes[]={"RIBBON","CROWN","PENDULUM"};
    (void)cyd_endpoint_init_lifecycle(&endpoint,CYD_GRIMOIRE,2,0,apply,read_state,session_open,session_close);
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
