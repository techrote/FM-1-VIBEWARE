/* Original VIBEWARE standalone adapter; emulator experiment only. */
#define APP_NAME "CHRONOMORPH"
#include "platform.c"
#include "chrono_panel_events.h"
#if BOARD_SMK37 || FS != 44100u || CM_RATE != 24000u
#error Wrong target audio contract
#endif
static CmRuntime runtime;
static CmPanelQueue panel;
/* No external producer is connected in this standalone target. */
static CmIngress ingress;
static volatile uint32_t audio_status;
static void app_audio(int32_t *out,uint32_t n) {
    cm_panel_boundary(&panel,&ingress,&runtime,out,n);
    audio_status=(runtime.core.playing||runtime.retiring?1u:0u)|
                 (cm_score_peek(&runtime.score.cursor)?2u:0u)|
                 ((uint32_t)runtime.core.preset<<2);
}
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned overflow=0;
    static const char *const names[]={"GLASS LATTICE","BROKEN MERIDIAN","SLOW ECLIPSE"};
    for(;;) {
        platform_poll();
        uint32_t released,buttons=fm1_input_edges(&released);
        uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();
        prior=keys;
        CmPanelEvent e={0};
        if(buttons&(1u<<BTN_SEL)) e.flags|=CM_PANEL_PRESET;
        for(unsigned k=0;k<27;k++) if(down&(1u<<k)) {
            e.flags|=CM_PANEL_KEY;e.key_warp=(int8_t)((int)(k*120u/26u)-60);
        }
        e.tempo_delta=fm1_enc_take(ENC_KNOB1);
        e.warp_delta=fm1_enc_take(ENC_KNOB2);
        e.variation_delta=fm1_enc_take(ENC_KNOB3);
        if(buttons&(1u<<BTN_PLAY))e.flags|=CM_PANEL_PLAY;
        if(buttons&(1u<<BTN_SEQ))e.flags|=CM_PANEL_SEQ;
        if(buttons&(1u<<BTN_HOME))e.flags|=CM_PANEL_HOME;
        /* Single-core main/ISR exclusion, no rendering or input I/O while
         * interrupts are disabled. Queue failure is visible and fails muted;
         * HOME remains admissible even at capacity. */
        uint32_t lock=irq_save();
        if(e.flags||e.tempo_delta||e.warp_delta||e.variation_delta) {
            if(!cm_panel_event_submit(&panel,&ingress,&e)) {
                CmPanelEvent home={.flags=CM_PANEL_HOME};
                (void)cm_panel_event_submit(&panel,&ingress,&home);
                overflow=1;
            } else overflow=0;
        }
        uint32_t status=audio_status;
        irq_restore(lock);
        if(overflow)status|=16u;
        if(status!=shown) {
            draw_text_box(0,10,240,&FONT_L,"CHRONOMORPH",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,names[(status>>2)&3u],C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,overflow?"INPUT FULL / MUTED":(status&1u)?(status&2u?"SCORE RUNNING":"RUNNING"):"PAUSED",C_WHITE,1);
            draw_text_box(0,144,240,&FONT_S,"K1 TEMPO / K2 WARP / K3 VAR",C_WHITE,1);
            draw_text_box(0,180,240,&FONT_S,"KEY WARP / SCL PRESET RESET",C_WHITE,1);
            draw_text_box(0,210,240,&FONT_S,"SEQ SCORE / PLAY / HOME",C_WHITE,1);
            shown=status;
        }
    }
}
