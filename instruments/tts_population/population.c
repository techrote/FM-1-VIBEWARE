/* Original population successor. No third-party speech tables. */
#include "population.h"
static unsigned clamp8(int x) { return x<0?0u:x>255?255u:(unsigned)x; }
static uint16_t slew(uint16_t a, uint16_t b) {
    return a<b?(uint16_t)(a+1u):a>b?(uint16_t)(a-1u):a;
}
void cv_init(Chimera *v, uint32_t seed) {
    vf_init(&v->carrier,VF_RATE,seed);
    vf_init(&v->harmonic,VF_RATE,seed^0x9e3779b9u);
    (void)vf_set_synthesis_mode(&v->carrier,0);
    (void)vf_set_synthesis_mode(&v->harmonic,1);
    v->controls=(CvControls){57,100,128,128,0,180,0};
    v->blend=128; v->gain=180; v->rough_phase=0; v->dc=0;
    (void)cv_controls(v,v->controls);
}
int cv_controls(Chimera *v, CvControls c) {
    if(!v||c.pitch<36||c.pitch>84||c.rate<50||c.rate>200) return 0;
    /* Both voices use the same rate/plan clock; formant offsets are independent of pitch. */
    if(!vf_set_controls(&v->carrier,c.pitch,c.rate,clamp8(c.breath+35),
                        clamp8((int)c.formant-45),220,150)) return 0;
    if(!vf_set_controls(&v->harmonic,c.pitch,c.rate,c.breath,
                        clamp8((int)c.formant+45),115,150)) return 0;
    v->controls=c; return 1;
}
int cv_busy(const Chimera *v) { return vf_busy(&v->carrier)||vf_busy(&v->harmonic); }
void cv_panic(Chimera *v) {
    vf_cancel(&v->carrier); vf_cancel(&v->harmonic);
    v->dc=0; v->rough_phase=0; v->gain=0;
}
int cv_start(Chimera *v,const vf_plan *p) {
    if(!v||!vf_plan_valid(p)||p->truncated||cv_busy(v)) return 0;
    v->gain=0; v->dc=0;
    if(!vf_start(&v->carrier,p)) return 0;
    if(!vf_start(&v->harmonic,p)){cv_panic(v);return 0;}
    return 1;
}
int16_t cv_next(Chimera *v) {
    int16_t a=0,b=0;
    if(!cv_busy(v)){v->dc=0;return 0;}
    unsigned ph=v->carrier.plan.segments[v->carrier.segment_index].phoneme;
    vf_render(&v->carrier,&a,1); vf_render(&v->harmonic,&b,1);
    v->blend=slew(v->blend,v->controls.identity);
    v->gain=slew(v->gain,v->controls.effort);
    int32_t mix=((int32_t)a*(255-v->blend)+(int32_t)b*v->blend)/255;
    /* Bounded low-rate amplitude roughness; never modulate unvoiced consonants or silence. */
    if(ph>=VF_PH_AA&&ph<=VF_PH_OW){
        v->rough_phase+=0x00400000u+(uint32_t)v->controls.pitch*0x00010000u;
        unsigned triangle=(v->rough_phase>>23)&255u;
        if(v->rough_phase&0x80000000u) triangle=255u-triangle;
        mix=mix*(int32_t)(255u-(triangle*v->controls.roughness)/510u)/255;
    }
    mix=mix*(int32_t)v->gain/255;
    /* DC blocker with bounded fixed-point state; reset on exact silence/panic. */
    if(ph==VF_PH_SIL){v->dc=0;return 0;}
    v->dc+=(mix*256-v->dc)/256;
    mix-=v->dc/256;
    if(mix>16000)mix=16000;
    if(mix< -16000)mix= -16000;
    return (int16_t)mix;
}
void sh_init(ShContext *s) {
    for(unsigned i=0;i<SH_SOURCES;i++){
        s->last[i]=(ShEvent){0};s->active[i]=0;s->seen[i]=0;
    }
}
static int append(char *out,unsigned *n,const char *s) {
    for(unsigned j=0;s[j];j++){if(*n>=VF_TEXT_MAX)return 0;out[(*n)++]=s[j];}
    out[*n]=0;return 1;
}
static int expand(char *out,const char *rule,const ShEvent *e) {
    static const char *const source[]={"atlas","ember","echo","iris"};
    static const char *const kind[]={"reports signal","reports change","reports conflict","acknowledges","cancels"};
    static const char *const urgency[]={"urgency unknown","routine","priority","urgent"};
    static const char *const certainty[]={"certainty unknown","uncertain","probable","confirmed"};
    unsigned n=0;
    for(unsigned i=0; i<SH_RULE_MAX; ++i){
        char c=rule[i];
        if(!c)return n>0;
        if(c=='$'){
            if(++i>=SH_RULE_MAX)return 0;
            const char *s=0;
            switch(rule[i]){
            case 's':s=source[e->source];break;
            case 'e':s=kind[e->kind];break;
            case 'u':s=urgency[e->urgency];break;
            case 'c':s=certainty[e->certainty];break;
            default:return 0;
            }
            if(!append(out,&n,s))return 0;
        }else{
            if(n>=VF_TEXT_MAX||c<32||c>126)return 0;
            out[n++]=c;out[n]=0;
        }
    }
    return 0;
}
int sh_plan(ShContext *s,const ShEvent *e,const ShPolicy *policy,vf_plan *out,CvControls *controls) {
    if(!s||!e||!policy||!out||!controls||e->version!=SH_VERSION||e->source>=SH_SOURCES||
       e->kind>=SH_KIND_COUNT||e->urgency>3||e->certainty>3||!e->revision||
       policy->style>=SH_STYLE_COUNT||policy->pitch<36||policy->pitch>84||policy->rate<50||policy->rate>200)return SH_REFUSED;
    unsigned i=e->source; ShEvent prev=s->last[i];
    if(s->seen[i]&&e->revision<=prev.revision)return SH_REFUSED;
    if(e->kind==SH_ACK||e->kind==SH_CANCEL||e->kind==SH_CHANGE){
        if(!s->active[i]||e->reference!=prev.revision)return SH_REFUSED;
    }else if(e->reference)return SH_REFUSED;
    if(s->active[i]&&e->kind==SH_SIGNAL&&prev.kind==SH_SIGNAL&&e->urgency==prev.urgency&&e->certainty==prev.certainty){
        s->last[i]=*e;return SH_SUPPRESSED;
    }
    vf_plan plan; vf_plan_clear(&plan);
    CvControls c={policy->pitch,policy->rate,128,0,0,170,0};
    if(policy->style==SH_SUNG){c.identity=255;c.formant=170;}
    else if(policy->style==SH_RHYTHMIC){c.identity=90;c.roughness=80;}
    else if(policy->style==SH_WHISPER){c.breath=235;c.identity=20;}
    else if(policy->style==SH_ABSTRACT){c.identity=235;c.roughness=150;}
    if(policy->phonemes){
        if(vf_plan_phonemes(&plan,policy->phonemes)!=0)return SH_REFUSED;
    }else if(policy->style==SH_ABSTRACT){
        static const vf_phoneme signs[]={VF_PH_AA,VF_PH_IY,VF_PH_SH,VF_PH_M,VF_PH_HH};
        if(!vf_plan_append(&plan,signs[e->kind],160+(unsigned)e->urgency*45u,0,1)||
           !vf_plan_append(&plan,VF_PH_SIL,75,0,0)||
           !vf_plan_append(&plan,VF_PH_UW,150,(int)e->certainty*2-3,1))return SH_REFUSED;
    }else{
        char text[VF_TEXT_MAX+1];
        if(!expand(text,policy->rule?policy->rule:"$s $e. $u. $c.",e)||vf_plan_text(&plan,text)!=0)return SH_REFUSED;
    }
    if(!vf_plan_valid(&plan)||plan.truncated)return SH_REFUSED;
    if(policy->style==SH_SUNG||policy->style==SH_RHYTHMIC){
        for(unsigned j=0;j<plan.count;j++){
            if(plan.segments[j].phoneme==VF_PH_SIL)continue;
            if(policy->style==SH_SUNG)plan.segments[j].pitch_semitones=(int8_t)((j%5u)*2u);
            else plan.segments[j].duration_ms=(uint16_t)(90u+(j%2u)*45u);
        }
    }
    *out=plan;*controls=c;s->last[i]=*e;s->seen[i]=1;
    s->active[i]=(uint8_t)(e->kind!=SH_CANCEL);
    return SH_PLANNED;
}
