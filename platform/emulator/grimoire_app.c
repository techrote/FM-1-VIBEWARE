/* Original VIBEWARE standalone adapter; emulator experiment only. */
#define APP_NAME "ORBIT GATE"
#include "platform.c"
#include "grimoire_panel_runtime.h"
#if BOARD_SMK37 || FS != 44100u || ORBIT_RATE != 24000u
#error Wrong target audio contract
#endif
static GrPanelRuntime runtime;
static GrPanelQueue queue;
static void app_audio(int32_t *out,uint32_t n) {
    gr_panel_boundary(&queue,&runtime,out,n);
}
static void app_main(void) {
    uint32_t prior=0,shown=~0u;
    unsigned overflow=0;
    static const char *const materials[]={"AMBER","IRON","ABYSS"};
    static const char *const shapes[]={"RIBBON","CROWN","PENDULUM"};
    for(;;) {
        platform_poll();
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
            if(!gr_panel_submit(&queue,e)){(void)gr_panel_submit(&queue,(GrPanelEvent){GRP_HOME,0,0});overflow=1;}
            else overflow=0;
        }
        GrTargetSnapshot s=grt_snapshot(&runtime.target);
        unsigned shape=runtime.shape;
        irq_restore(lock);
        uint32_t status=s.preset|((uint32_t)s.gate<<2)|((uint32_t)(s.left!=0)<<3)|((uint32_t)s.manual<<4)|((uint32_t)shape<<5)|((uint32_t)overflow<<7);
        if(status!=shown){
            draw_text_box(0,10,240,&FONT_L,"ORBIT GATE",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,materials[s.preset],C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,overflow?"INPUT FULL / MUTED":s.gate?"PLAYING":"STOPPED",C_WHITE,1);
            draw_text_box(0,144,240,&FONT_S,s.left?(s.manual?"MANUAL TAKEOVER":shapes[shape]):"KEY PITCH / K1 MATERIAL",C_WHITE,1);
            draw_text_box(0,180,240,&FONT_S,"SEQ GESTURE / EDIT RESUME",C_WHITE,1);
            draw_text_box(0,210,240,&FONT_S,"SCL PRESET / PLAY / HOME",C_WHITE,1);
            shown=status;
        }
    }
}
