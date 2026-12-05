/* Original VIBEWARE standalone adapter; emulator experiment only. */
#ifdef VIBEWARE_ECOPHON_CYD_CANDIDATE
#define APP_NAME "ECOPHON CYD"
#define CYD_ENDPOINT_SERVICE 1
#else
#define APP_NAME "ECOPHON"
#endif
#include "platform.c"
#include "ecophon_panel_runtime.h"
#if BOARD_SMK37 || FS != 44100u || ECO_RATE != 24000u
#error Wrong target audio contract
#endif
static EcoPanelRuntime runtime;
static EcoPanelQueue panel;
#ifdef VIBEWARE_ECOPHON_CYD_CANDIDATE
#include "ecophon_usb_service.h"
static EcoUsbService companion;
#endif
static void app_audio(int32_t *out,uint32_t n) {
#ifdef VIBEWARE_ECOPHON_CYD_CANDIDATE
    /* Reject an admitted remote edit if reset/deconfiguration is visible at
     * audio entry, even if foreground has not yet retired the session. */
    if(panel.receipt_state==ECO_RECEIPT_PENDING&&!eco_usb_current(&companion))
        eco_panel_cancel_pending(&panel);
#endif
    eco_panel_boundary(&panel,&runtime,out,n);
}
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned editor=0,overflow=0;
    static const char *const names[]={"MUTUALISM","SCARCITY","SEASONAL BLOOM","FROZEN"};
    static const char *const modes[]={"HABITAT HOLD","POPULATION TIDE","POPULATION SCORE","HABITAT ARC","MEMORY RECALL"};
    static const char *const memories[]={"SLOTS EMPTY","SLOT 1 SET","SLOT 2 SET","BOTH SLOTS SET"};
#ifdef VIBEWARE_ECOPHON_CYD_CANDIDATE
    eco_usb_init(&companion,&panel);
#endif
    for(;;) {
#ifdef VIBEWARE_ECOPHON_CYD_CANDIDATE
        eco_usb_service(&companion,fm1_ms);
#endif
        platform_poll();
        uint32_t released,buttons=fm1_input_edges(&released);
        uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();
        prior=keys;
        EcoPanelEvent e={0};
        if(buttons&(1u<<BTN_SEL))e.flags|=EP_PRESET;
        if(buttons&(1u<<BTN_EDIT))editor^=1u;
        if(editor) {
            uint32_t active=keys|down;
            if(active && !(active&(active-1u))) {
                for(unsigned k=0;k<4;++k)if(down&(1u<<k))e.memory=(uint8_t)(k+1u);
            }
        } else for(unsigned k=0;k<27;++k)if(down&(1u<<k)) {
            e.flags|=EP_KEY;e.pressure=(uint8_t)(k*255u/26u);
        }
        e.fertility_delta=fm1_enc_take(ENC_KNOB1);
        e.pressure_delta=fm1_enc_take(ENC_KNOB2);
        e.sharing_delta=fm1_enc_take(ENC_KNOB3);
        if(buttons&(1u<<BTN_PLAY))e.flags|=EP_PLAY;
        if(buttons&(1u<<BTN_SEQ))e.flags|=EP_SEQ;
        if(buttons&(1u<<BTN_HOME))e.flags|=EP_HOME;
        uint32_t lock=irq_save();
        if(e.flags||e.memory||e.fertility_delta||e.pressure_delta||e.sharing_delta) {
            if(!eco_panel_submit(&panel,&e)) {
                EcoPanelEvent home={.flags=EP_HOME};
                (void)eco_panel_submit(&panel,&home);overflow=1;
            } else overflow=0;
        }
        EcoTargetView v=eco_target_view(&runtime.target);
        unsigned valid=eco_target_memory_view(&runtime.target).valid&3u;
        uint32_t status=runtime.preset|((uint32_t)v.playing<<2)|((uint32_t)v.running<<3)|
            ((uint32_t)v.mode<<4)|(editor<<7)|(overflow<<8)|(valid<<9);
        irq_restore(lock);
        if(status!=shown) {
            draw_text_box(0,10,240,&FONT_L,"ECOPHON",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,names[status&3u],C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,overflow?"INPUT FULL / MUTED":!(status&8u)?"SEL TO RESET":(status&4u)?modes[(status>>4)&7u]:"PAUSED",C_WHITE,1);
            draw_text_box(0,144,240,&FONT_S,editor?"KEY 1-2 CAPTURE / 3-4 RECALL":"K1 FERTILITY / K2 PRESSURE",C_WHITE,1);
            draw_text_box(0,180,240,&FONT_S,editor?memories[valid]:"K3 SHARING / SEQ AUTO",C_WHITE,1);
            draw_text_box(0,210,240,&FONT_S,editor?"EDIT EXIT / HOME MUTE":"EDIT MEMORY / SEL RESET",C_WHITE,1);
            shown=status;
        }
    }
}
