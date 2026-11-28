/* TTS-INSTRUMENTS-001: GLOSSOLALIA standalone FM-1 emulator adapter.
 * Stacked on PLATFORM #13. Uses authored pseudo-language plans; the seeded
 * grammar itself is qualified natively outside the audio callback. */
#define APP_NAME "GLOSSOLALIA"
#include "platform.c"
#include "../voxform/voxform.h"
#include "rate.h"
#if BOARD_SMK37 || FS != 44100u || VF_RATE != 24000u
#error Wrong target audio contract
#endif

static vf_synth voice;
static VwRate rate_state;
static volatile uint32_t cmd=(16u|(64u<<7)|(1u<<30));
static unsigned initialized,seen_epoch;

static const vf_plan plans[3]={
    {.segments={{VF_PH_M,0,0,50},{VF_PH_AA,2,0,125},{VF_PH_N,0,0,50},{VF_PH_SH,0,5,50},{VF_PH_IY,1,5,125},{VF_PH_L,0,5,50},{VF_PH_AO,1,10,125},{VF_PH_K,0,10,50}},.count=8},
    {.segments={{VF_PH_R,0,0,50},{VF_PH_EH,1,0,125},{VF_PH_T,0,0,50},{VF_PH_V,0,7,50},{VF_PH_UW,2,7,250},{VF_PH_NG,0,7,50},{VF_PH_S,0,12,50},{VF_PH_AE,1,12,125}},.count=8},
    {.segments={{VF_PH_CH,0,0,50},{VF_PH_AH,1,0,125},{VF_PH_M,0,0,50},{VF_PH_L,0,5,50},{VF_PH_OW,2,5,250},{VF_PH_Z,0,5,50},{VF_PH_W,0,10,50},{VF_PH_IH,1,10,125}},.count=8}
};

static int16_t next_sample(void *ctx){int16_t v;vf_render((vf_synth *)ctx,&v,1);return v;}
static void app_audio(int32_t *out,uint32_t n){
    uint32_t c=cmd;unsigned preset=c&3u,root=36u+((c>>2)&63u),morph=((c>>8)&127u)*2u,whisper=((c>>15)&3u)*85u,rate=50u+((c>>17)&127u),epoch=(c>>29)&1u;
    if(!initialized){vf_init(&voice,VF_RATE,0x2468aceu);vw_rate_clear(&rate_state);initialized=1;seen_epoch=epoch;}
    if(c&(1u<<30)){vf_cancel(&voice);vw_rate_clear(&rate_state);return;}
    vf_set_controls(&voice,root,rate,whisper,morph,190,220);
    if(epoch!=seen_epoch){vf_cancel(&voice);vf_start(&voice,&plans[preset%3u]);vw_rate_clear(&rate_state);seen_epoch=epoch;}
    for(uint32_t i=0;i<n;i++){int32_t v=vw_rate_step(&rate_state,next_sample,&voice);out[2u*i]+=v;out[2u*i+1u]+=v;}
}
static void app_main(void){
    unsigned preset=0,root=52,morph=128,whisper=0,rate=100,epoch=0,panic=1;uint32_t prior=0,shown=~0u;
    for(;;){
        platform_poll();uint32_t released,buttons=fm1_input_edges(&released);uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();prior=keys;
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){root=42u+k;epoch^=1u;panic=0;}
        uint8_t mst,md1,md2;
        while(midi_get(&mst,&md1,&md2)){
            unsigned type=mst&0xf0u;
            if(type==0x90u&&md2){
                root=md1<36u?36u:md1>84u?84u:md1;
                epoch^=1u;panic=0;
            }else if(type==0xb0u&&(md1==120u||md1==123u)) panic=1;
        }
        int32_t d=fm1_enc_take(ENC_KNOB1);if(d>127)d=127;if(d< -127)d= -127;int32_t x=(int32_t)morph+d*2;morph=x<0?0u:x>254?254u:(unsigned)x;
        d=fm1_enc_take(ENC_KNOB2);if(d>127)d=127;if(d< -127)d= -127;x=(int32_t)whisper+d*2;whisper=x<0?0u:x>255?255u:(unsigned)x;
        d=fm1_enc_take(ENC_KNOB3);if(d>127)d=127;if(d< -127)d= -127;x=(int32_t)rate+d;rate=x<50?50u:x>177?177u:(unsigned)x;
        if(buttons&(1u<<BTN_SEL)){preset=(preset+1u)%3u;epoch^=1u;panic=0;}
        if(buttons&(1u<<BTN_PLAY)){epoch^=1u;panic=0;}
        if(buttons&(1u<<BTN_HOME))panic=1;
        uint32_t c=(preset&3u)|((root-36u)<<2)|((morph>>1)<<8)|((whisper>>6)<<15)|((rate-50u)<<17)|(epoch<<29)|(panic<<30);cmd=c;
        if(c!=shown){draw_text_box(0,10,240,&FONT_L,"GLOSSOLALIA",C_WHITE,1);draw_text_box(0,58,240,&FONT_S,preset==0?"MASHILO":preset==1?"RETVU": "CHAMLOZWI",C_WHITE,1);draw_text_box(0,100,240,&FONT_S,panic?"MUTED":"UTTERING",C_WHITE,1);draw_text_box(0,144,240,&FONT_S,"KEYS/MIDI ROOT+RETRIGGER",C_WHITE,1);draw_text_box(0,178,240,&FONT_S,"K1 MORPH / K2 WHISPER",C_WHITE,1);draw_text_box(0,204,240,&FONT_S,"K3 RATE / SEL PHRASE / HOME",C_WHITE,1);shown=c;}
    }
}
