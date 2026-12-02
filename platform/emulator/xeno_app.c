/* Original VIBEWARE standalone adapter; emulator-only, no companion wire changes. */
#define APP_NAME "XENORESONATOR"
#include "platform.c"
#include "xeno_panel_runtime.h"
#if BOARD_SMK37 || FS != 44100u || XENO_RATE != 24000u
#error Wrong target audio contract
#endif
static XenoPanelRuntime runtime;
static XenoPanelQueue panel;
static void app_audio(int32_t *out,uint32_t n) {
    xeno_panel_boundary(&panel,&runtime,out,n);
}
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned editor=0,overflow=0;
    static const char *const materials[]={"CERAMIC","WOODGLASS","ALIEN METAL","MEMBRANE"};
    static const char *const journeys[]={"CERAMIC CHIME","CERAMIC CLICK","WOODGLASS PLUCK","ALIEN BELL","ALIEN SCRAPE","MEMBRANE PULSE"};
    static const char *const memories[]={"SLOTS EMPTY","SLOT 1 SET","SLOT 2 SET","BOTH SLOTS SET"};
    for(;;) {
        platform_poll();
        uint32_t released,buttons=fm1_input_edges(&released);
        uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();
        prior=keys;
        XenoPanelEvent e={0};
        if(buttons&(1u<<BTN_EDIT))editor^=1u;
        if(buttons&(1u<<BTN_HOME))editor=0;
        if(editor) {
            /* A single fresh key only; transport wins ambiguous chords. */
            if(!(buttons&((1u<<BTN_SEL)|(1u<<BTN_PLAY)|(1u<<BTN_SEQ))))
                for(unsigned k=0;k<4;++k)if(down==(1u<<k)) {
                    e.flags|=k<2u?XP_CAPTURE:XP_RECALL;e.slot=(uint8_t)(k&1u);
                }
        } else for(unsigned k=0;k<27;++k)if(down&(1u<<k)) {
            e.flags|=XP_KEY;e.note=(uint8_t)(48u+k);
        }
        e.damping=fm1_enc_take(ENC_KNOB1);
        e.excitation=fm1_enc_take(ENC_KNOB2);
        e.coupling=fm1_enc_take(ENC_KNOB3);
        if(buttons&(1u<<BTN_SEL))e.flags|=XP_PRESET;
        if(buttons&(1u<<BTN_PLAY))e.flags|=XP_PLAY;
        if(buttons&(1u<<BTN_SEQ))e.flags|=XP_SEQ;
        if(buttons&(1u<<BTN_HOME))e.flags|=XP_HOME;
        uint32_t lock=irq_save();
        if(e.flags||e.damping||e.excitation||e.coupling) {
            if(!xeno_panel_submit(&panel,&e)) {
                XenoPanelEvent home={.flags=XP_HOME};
                (void)xeno_panel_submit(&panel,&home);overflow=1;
            } else overflow=0;
        }
        uint32_t status=runtime.target.core.material|((uint32_t)runtime.playing<<2)|
            ((uint32_t)runtime.target.perf.morph.active<<3)|((uint32_t)runtime.next_factory<<4)|(overflow<<7)|(editor<<8)|
            ((uint32_t)(runtime.target.perf.bank.valid&3u)<<9);
        irq_restore(lock);
        if(status!=shown) {
            draw_text_box(0,10,240,&FONT_L,"XENORESONATOR",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,materials[status&3u],C_WHITE,1);
            draw_text_box(0,96,240,&FONT_S,overflow?"INPUT FULL / MUTED":editor?"KEY 1-2 SAVE / 3-4 RECALL":(status&4u)?"KEYS RESTRIKE / PLAY OFF":"KEY SELECT / PLAY STRIKE",C_WHITE,1);
            draw_text_box(0,134,240,&FONT_S,(status&8u)?"MATERIAL JOURNEY ACTIVE":"NEXT SEQ JOURNEY",C_WHITE,1);
            unsigned next=(status>>4)&7u;
            draw_text_box(0,158,240,&FONT_S,editor?memories[(status>>9)&3u]:journeys[next%6u],C_WHITE,1);
            draw_text_box(0,184,240,&FONT_S,"K1 DAMP / K2 EXC / K3 COUP",C_WHITE,1);
            draw_text_box(0,210,240,&FONT_S,editor?"EDIT EXIT / HOME MUTE":"EDIT MEMORY / HOME MUTE",C_WHITE,1);
            shown=status;
        }
    }
}
