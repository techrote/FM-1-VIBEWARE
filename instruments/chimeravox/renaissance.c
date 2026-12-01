/* Original two-mouth phrase organism. Shared phonetic clock, two pitch/tract
 * trajectories, four finite interaction laws and a leaky syllabic memory.
 * No planning or allocation in the sample path. Donor source stays intact. */
#include "renaissance.h"
static unsigned clamp8(int v){return v<0?0u:v>255?255u:(unsigned)v;}
static unsigned pitch(int v){return v<36?36u:v>84?84u:(unsigned)v;}
static uint16_t slew(uint16_t v,unsigned t){return v<t?(uint16_t)(v+1u):v>t?(uint16_t)(v-1u):v;}
const char *cvr_scene_name(unsigned scene){
    static const char *const names[CVR_SCENES]={"DUET","ANTIPHON","MOLT","CHOIR"};
    return scene<CVR_SCENES?names[scene]:"?";
}
void cvr_init(CvRenaissance *v,uint32_t seed){
    if(!v)return;
    unsigned char *b=(unsigned char *)v;for(size_t i=0;i<sizeof *v;++i)b[i]=0;
    vm_init(&v->lead,seed);vm_init(&v->shadow,seed^0x9e3779b9u);
    v->controls=(CvrControls){57,100,128,128,128,12,190};
    v->observed_segment=UINT16_MAX;v->remembered_vowel=VF_PH_AA;v->previous_vowel=VF_PH_UW;
    v->posture=128;v->blend=128;
    (void)vm_mode(&v->lead,0);(void)vm_mode(&v->shadow,1);
}
int cvr_controls(CvRenaissance *v,CvrControls c){
    if(!v||c.pitch<36u||c.pitch>84u||c.rate<50u||c.rate>200u)return 0;
    v->controls=c;v->control_clock=0;return 1;
}
int cvr_scene(CvRenaissance *v,unsigned s){
    if(!v||s>=CVR_SCENES)return 0;
    v->scene=(uint8_t)s;v->control_clock=0;return 1;
}
int cvr_freeze(CvRenaissance *v,unsigned e){if(!v||e>1u)return 0;v->frozen=(uint8_t)e;return 1;}
void cvr_perturb(CvRenaissance *v){
    if(!v)return;
    v->role^=1u;v->posture=(uint8_t)(255u-v->posture);++v->gestures;v->control_clock=0;
}
int cvr_busy(const CvRenaissance *v){return v&&(vm_busy(&v->lead)||vm_busy(&v->shadow));}
int cvr_repeat(CvRenaissance *v,unsigned e){
    if(!v||e>1u)return 0;
    return vm_repeat(&v->lead,e)&&vm_repeat(&v->shadow,e);
}
void cvr_panic(CvRenaissance *v){
    if(!v)return;
    vm_panic(&v->lead);vm_panic(&v->shadow);
    v->gain=0;v->dc_q8=0;v->control_clock=0;v->observed_segment=UINT16_MAX;
}
static void update_voices(CvRenaissance *v){
    CvrControls c=v->controls;unsigned coupling=c.coupling;
    int interval=0,divergence=0;
    unsigned lead_breath=c.breath,shadow_breath=c.breath;
    unsigned lead_tilt=190u,shadow_tilt=140u,legato=96u+coupling/2u;
    switch(v->scene){
    case CVR_DUET:
        interval=coupling<64u?0:coupling<160u?7:12;
        divergence=((int)v->posture-128)*(int)coupling/512;break;
    case CVR_ANTIPHON:
        interval=v->role?-5:7;
        divergence=((int)v->previous_vowel-(int)VF_PH_AA)*12-54;
        shadow_breath=clamp8((int)c.breath+(v->role?0:(int)coupling/3));break;
    case CVR_MOLT:
        interval=v->role?-7:5;divergence=v->role?(int)coupling/2:-(int)coupling/2;
        lead_tilt=v->role?100u:230u;shadow_tilt=330u-lead_tilt;break;
    case CVR_CHOIR:{
        static const int8_t voices[8]={0,7,12,4,7,9,5,12};
        interval=voices[v->syllable&7u];
        divergence=((int)v->remembered_vowel-(int)VF_PH_AA)*8-36;
        legato=220u;shadow_breath=clamp8((int)c.breath+24);break;
    }
    default:break;
    }
    interval=interval*(int)coupling/255;
    VmControls a={(uint8_t)c.pitch,c.rate,(uint8_t)clamp8((int)c.mouth+divergence),
        (uint8_t)lead_breath,(uint8_t)lead_tilt,(uint8_t)legato};
    VmControls b={(uint8_t)pitch((int)c.pitch+interval),c.rate,(uint8_t)clamp8((int)c.mouth-divergence),
        (uint8_t)shadow_breath,(uint8_t)shadow_tilt,(uint8_t)legato};
    (void)vm_controls(&v->lead,a);(void)vm_controls(&v->shadow,b);
}
int cvr_start(CvRenaissance *v,const vf_plan *p){
    if(!v||!vf_plan_valid(p)||p->truncated||cvr_busy(v))return 0;
    v->gain=0;v->dc_q8=0;v->observed_segment=UINT16_MAX;update_voices(v);
    if(!vm_start(&v->lead,p))return 0;
    if(!vm_start(&v->shadow,p)){cvr_panic(v);return 0;}return 1;
}
static void boundary(CvRenaissance *v){
    vf_synth *s=&v->lead.voice;unsigned ph=s->plan.segments[s->segment_index].phoneme;
    if(!v->frozen&&ph>=VF_PH_AA&&ph<=VF_PH_OW){
        v->previous_vowel=v->remembered_vowel;v->remembered_vowel=(uint8_t)ph;
        v->syllable=(uint8_t)((v->syllable+1u)&7u);
        /* Actual performed vowels drive the leaky memory, never a random seed. */
        unsigned target=(ph-VF_PH_AA)*255u/(VF_PH_OW-VF_PH_AA);
        v->posture=(uint8_t)(((unsigned)v->posture*7u+target)/8u);
        uint8_t old=v->role;
        if(v->scene==CVR_ANTIPHON)v->role^=1u;
        else if(v->scene==CVR_MOLT){
            int drive=(int)v->controls.mouth+(int)v->posture-128;
            if(drive>160)v->role=1u;else if(drive<96)v->role=0u;
        }
        if(old!=v->role)++v->exchange_count;
    }
    update_voices(v);v->observed_segment=s->segment_index;
}
int16_t cvr_next(CvRenaissance *v){
    if(!cvr_busy(v))return 0;
    if(v->lead.voice.segment_index!=v->observed_segment||!v->lead.voice.segment_pos)boundary(v);
    if(!v->control_clock){update_voices(v);v->control_clock=64u;}--v->control_clock;
    unsigned target=v->controls.identity;
    if(v->scene==CVR_ANTIPHON||v->scene==CVR_MOLT){
        int offset=(int)v->controls.coupling/2;
        target=clamp8((int)target+(v->role?offset:-offset));
    }
    v->blend=slew(v->blend,target);v->gain=slew(v->gain,v->controls.effort);
    int32_t a=vm_next(&v->lead),b=vm_next(&v->shadow);
    int32_t mixed=(a*(int32_t)(255u-v->blend)+b*(int32_t)v->blend)/255;
    mixed=mixed*(int32_t)v->gain/255;
    if(!a&&!b){v->dc_q8=0;return 0;}
    v->dc_q8+=(mixed*256-v->dc_q8)/512;mixed-=v->dc_q8/256;
    if(mixed>16000)mixed=16000;
    if(mixed< -16000)mixed= -16000;
    return (int16_t)mixed;
}
void cvr_render(CvRenaissance *v,int16_t *out,unsigned frames){
    if(!out)return;
    for(unsigned i=0;i<frames;++i)out[i]=cvr_next(v);
}
