/* TTS-INSTRUMENTS-001: VOXFORM standalone FM-1 emulator adapter.
 * Stacked on PLATFORM #13. Emulator-only; not an installable firmware image. */
#define APP_NAME "VOXFORM"
#include "platform.c"
#include "voxform.h"
#include "rate.h"
#if BOARD_SMK37 || FS != 44100u || VF_RATE != 24000u
#error Wrong target audio contract
#endif

static vf_synth vox;
static VwRate rate_state;
static volatile uint32_t cmd=(21u|(21u<<6)|(50u<<12)|(64u<<19)|(1u<<30));
static unsigned initialized;
static unsigned seen_trigger;
static unsigned seen_phrase;

static const vf_plan phrase = {
    .segments = {
        {.phoneme=VF_PH_HH,.stress=0,.pitch_semitones=0,.duration_ms=70},
        {.phoneme=VF_PH_EH,.stress=1,.pitch_semitones=0,.duration_ms=100},
        {.phoneme=VF_PH_L,.stress=0,.pitch_semitones=0,.duration_ms=80},
        {.phoneme=VF_PH_OW,.stress=2,.pitch_semitones=0,.duration_ms=110},
        {.phoneme=VF_PH_SIL,.stress=0,.pitch_semitones=0,.duration_ms=70},
        {.phoneme=VF_PH_M,.stress=0,.pitch_semitones=0,.duration_ms=85},
        {.phoneme=VF_PH_AH,.stress=1,.pitch_semitones=0,.duration_ms=100},
        {.phoneme=VF_PH_SH,.stress=0,.pitch_semitones=0,.duration_ms=95},
        {.phoneme=VF_PH_IY,.stress=2,.pitch_semitones=0,.duration_ms=105},
        {.phoneme=VF_PH_N,.stress=0,.pitch_semitones=0,.duration_ms=80},
        {.phoneme=VF_PH_SIL,.stress=0,.pitch_semitones=0,.duration_ms=65},
        {.phoneme=VF_PH_V,.stress=0,.pitch_semitones=0,.duration_ms=80},
        {.phoneme=VF_PH_AO,.stress=1,.pitch_semitones=0,.duration_ms=110},
        {.phoneme=VF_PH_S,.stress=0,.pitch_semitones=0,.duration_ms=85}
    },
    .count = 14,
    .truncated = 0
};

static int16_t next_sample(void *ctx){int16_t v;vf_render((vf_synth *)ctx,&v,1);return v;}

static void app_audio(int32_t *out,uint32_t n){
    uint32_t c=cmd;
    unsigned phoneme=c&63u;
    unsigned midi=36u+((c>>6)&63u);
    unsigned rate=50u+((c>>12)&127u);
    unsigned morph=((c>>19)&127u)*2u;
    unsigned whisper=((c>>26)&3u)*85u;
    unsigned trigger=(c>>28)&1u,phrase_epoch=(c>>29)&1u;
    if(!initialized){vf_init(&vox,VF_RATE,0x13579bdu);vw_rate_clear(&rate_state);initialized=1;seen_trigger=trigger;seen_phrase=phrase_epoch;}
    if(c&(1u<<30)){vf_cancel(&vox);vw_rate_clear(&rate_state);return;}
    vf_set_controls(&vox,midi,rate,whisper,morph,170,190);
    if(phrase_epoch!=seen_phrase){vf_cancel(&vox);vf_start(&vox,&phrase);vw_rate_clear(&rate_state);seen_phrase=phrase_epoch;}
    if(trigger!=seen_trigger){vf_cancel(&vox);if(phoneme<VF_PH_COUNT)vf_trigger_phoneme(&vox,(vf_phoneme)phoneme,1);vw_rate_clear(&rate_state);seen_trigger=trigger;}
    for(uint32_t i=0;i<n;i++){int32_t v=vw_rate_step(&rate_state,next_sample,&vox);out[2u*i]+=v;out[2u*i+1u]+=v;}
}

static void app_main(void){
    static const uint8_t key_phoneme[27]={VF_PH_AA,VF_PH_AE,VF_PH_AH,VF_PH_EH,VF_PH_IH,VF_PH_IY,VF_PH_AO,VF_PH_UH,VF_PH_UW,VF_PH_OW,VF_PH_M,VF_PH_N,VF_PH_L,VF_PH_R,VF_PH_W,VF_PH_Y,VF_PH_V,VF_PH_Z,VF_PH_B,VF_PH_D,VF_PH_G,VF_PH_J,VF_PH_S,VF_PH_SH,VF_PH_F,VF_PH_TH,VF_PH_CH};
    unsigned phoneme=VF_PH_AA,midi=57,rate=100,morph=128,whisper=0,trigger=0,phrase_epoch=0,panic=1;
    uint32_t prior=0,shown=~0u;
    for(;;){
        platform_poll();
        uint32_t released,buttons=fm1_input_edges(&released);
        uint32_t keys=fm1_in.notes,down=(keys&~prior)|fm1_input_note_edges();prior=keys;
        for(unsigned k=0;k<27;k++)if(down&(1u<<k)){phoneme=key_phoneme[k];midi=48u+k;trigger^=1u;panic=0;}
        uint8_t mst,md1,md2;
        while(midi_get(&mst,&md1,&md2)){
            unsigned type=mst&0xf0u;
            if(type==0x90u&&md2){
                unsigned mk=((md1>=36u?md1-36u:md1)%27u);
                phoneme=key_phoneme[mk];
                midi=md1<36u?36u:md1>84u?84u:md1;
                trigger^=1u;panic=0;
            }else if(type==0xb0u&&(md1==120u||md1==123u)) panic=1;
        }
        int32_t d=fm1_enc_take(ENC_KNOB1);if(d>127)d=127;if(d< -127)d= -127;int32_t x=(int32_t)morph+d*2;morph=x<0?0u:x>254?254u:(unsigned)x;
        d=fm1_enc_take(ENC_KNOB2);if(d>127)d=127;if(d< -127)d= -127;x=(int32_t)whisper+d*2;whisper=x<0?0u:x>255?255u:(unsigned)x;
        d=fm1_enc_take(ENC_KNOB3);if(d>127)d=127;if(d< -127)d= -127;x=(int32_t)rate+d;rate=x<50?50u:x>177?177u:(unsigned)x;
        if(buttons&(1u<<BTN_PLAY)){phrase_epoch^=1u;panic=0;}
        if(buttons&(1u<<BTN_HOME)){panic=1;}
        uint32_t c=(phoneme&63u)|((midi-36u)<<6)|((rate-50u)<<12)|((morph>>1)<<19)|((whisper>>6)<<26)|(trigger<<28)|(phrase_epoch<<29)|(panic<<30);cmd=c;
        if(c!=shown){
            draw_text_box(0,10,240,&FONT_L,"VOXFORM",C_WHITE,1);
            draw_text_box(0,58,240,&FONT_S,vf_phoneme_name((vf_phoneme)phoneme),C_WHITE,1);
            draw_text_box(0,100,240,&FONT_S,panic?"MUTED":"VOICE ACTIVE",C_WHITE,1);
            draw_text_box(0,144,240,&FONT_S,"KEYS/MIDI: PHONEME+PITCH",C_WHITE,1);
            draw_text_box(0,178,240,&FONT_S,"K1 MORPH / K2 WHISPER",C_WHITE,1);
            draw_text_box(0,204,240,&FONT_S,"K3 RATE / PLAY PHRASE / HOME",C_WHITE,1);
            shown=c;
        }
    }
}
