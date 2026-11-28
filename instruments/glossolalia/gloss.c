#include "gloss.h"

static uint32_t next32(uint32_t *s){uint32_t x=*s?*s:1u;x^=x<<13;x^=x>>17;x^=x<<5;return *s=x;}

int gl_settings_valid(const gl_settings *s){return s && s->bpm>=40u&&s->bpm<=240u&&s->syllables>=1u&&s->syllables<=32u&&s->root_midi>=36u&&s->root_midi<=84u&&s->scale<=3u;}

static void quantize(vf_plan *plan,const gl_settings *s){
    static const int8_t scales[4][8]={
        {0,2,5,7,10,12,10,7},
        {0,2,3,5,7,8,10,12},
        {0,2,4,6,8,10,12,10},
        {0,1,2,3,4,5,6,7}
    };
    const int8_t *scale=scales[s->scale];
    uint32_t grid=60000u/(s->bpm*4u); if(grid<25u)grid=25u;
    unsigned syllable=0;
    for(unsigned i=0;i<plan->count;i++){
        vf_segment *seg=&plan->segments[i];
        vf_phoneme p=(vf_phoneme)seg->phoneme;
        int isv=p>=VF_PH_AA&&p<=VF_PH_OW;
        if(p==VF_PH_SIL){seg->duration_ms=(uint16_t)grid;continue;}
        seg->duration_ms=(uint16_t)(isv?grid*(1u+((i+s->density/64u)&1u)):grid/2u);
        if(seg->duration_ms<20u)seg->duration_ms=20u;
        seg->pitch_semitones=(int8_t)scale[syllable%8u];
        seg->stress=(uint8_t)(isv?(1u+((syllable+s->density/96u)%3u==0u)):0u);
        if(isv)++syllable;
    }
}

void gl_mutate(vf_plan *plan,uint32_t seed,unsigned amount){
    static const vf_phoneme vowels[]={VF_PH_AA,VF_PH_AE,VF_PH_AH,VF_PH_EH,VF_PH_IH,VF_PH_IY,VF_PH_AO,VF_PH_UH,VF_PH_UW,VF_PH_OW};
    static const vf_phoneme consonants[]={VF_PH_P,VF_PH_B,VF_PH_T,VF_PH_D,VF_PH_K,VF_PH_G,VF_PH_F,VF_PH_V,VF_PH_S,VF_PH_Z,VF_PH_SH,VF_PH_M,VF_PH_N,VF_PH_L,VF_PH_R,VF_PH_W,VF_PH_Y,VF_PH_CH,VF_PH_J};
    if(!plan) return;
    if(amount>255u) amount=255u;
    for(unsigned i=0;i<plan->count;i++){
        vf_segment *seg=&plan->segments[i]; vf_phoneme p=(vf_phoneme)seg->phoneme; uint32_t r=next32(&seed);
        if((r&255u)>=amount||p==VF_PH_SIL)continue;
        if(p>=VF_PH_AA&&p<=VF_PH_OW)seg->phoneme=(uint8_t)vowels[(r>>8)%(sizeof vowels/sizeof vowels[0])];
        else seg->phoneme=(uint8_t)consonants[(r>>8)%(sizeof consonants/sizeof consonants[0])];
        if((r>>24)&1u)seg->pitch_semitones=(int8_t)(seg->pitch_semitones+((r>>20)&1u?2:-2));
    }
}

int gl_generate(vf_plan *plan,const gl_settings *s){
    static const vf_phoneme onset[]={VF_PH_M,VF_PH_N,VF_PH_L,VF_PH_R,VF_PH_K,VF_PH_G,VF_PH_T,VF_PH_D,VF_PH_S,VF_PH_SH,VF_PH_F,VF_PH_V,VF_PH_W,VF_PH_Y,VF_PH_CH,VF_PH_J};
    static const vf_phoneme vowels[]={VF_PH_AA,VF_PH_AE,VF_PH_AH,VF_PH_EH,VF_PH_IH,VF_PH_IY,VF_PH_AO,VF_PH_UH,VF_PH_UW,VF_PH_OW};
    static const vf_phoneme coda[]={VF_PH_M,VF_PH_N,VF_PH_NG,VF_PH_L,VF_PH_R,VF_PH_S,VF_PH_T,VF_PH_K};
    uint32_t rng;
    if(!plan||!gl_settings_valid(s))return 0;
    vf_plan_clear(plan); rng=s->seed?s->seed:1u;
    for(unsigned sy=0;sy<s->syllables;sy++){
        uint32_t r=next32(&rng); unsigned complex=((r>>8)&255u)<s->complexity;
        if(!vf_plan_append(plan,onset[r%(sizeof onset/sizeof onset[0])],45u,0,0))break;
        if(((r>>16)&255u)<(unsigned)s->complexity/2u){r=next32(&rng);if(!vf_plan_append(plan,onset[r%(sizeof onset/sizeof onset[0])],35u,0,0))break;}
        r=next32(&rng); if(!vf_plan_append(plan,vowels[r%(sizeof vowels/sizeof vowels[0])],110u,0,1))break;
        if(complex){r=next32(&rng);if(!vf_plan_append(plan,coda[r%(sizeof coda/sizeof coda[0])],55u,0,0))break;}
        if((next32(&rng)&255u) > s->density && sy+1u<s->syllables) if(!vf_plan_append(plan,VF_PH_SIL,45u,0,0))break;
    }
    quantize(plan,s); gl_mutate(plan,rng^0x9e3779b9u,s->mutation); return plan->count>0;
}

int gl_from_text(vf_plan *plan,const char *text,const gl_settings *s){if(!gl_settings_valid(s))return 0;int r=vf_plan_text(plan,text);if(r<0||r==2)return 0;quantize(plan,s);gl_mutate(plan,s->seed^0xa5a5a5a5u,s->mutation);return 1;}
int gl_from_phonemes(vf_plan *plan,const char *symbols,const gl_settings *s){if(!gl_settings_valid(s))return 0;int r=vf_plan_phonemes(plan,symbols);if(r<0||r==2)return 0;quantize(plan,s);gl_mutate(plan,s->seed^0x5a5a5a5au,s->mutation);return 1;}
