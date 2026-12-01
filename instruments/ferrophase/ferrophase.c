#include "ferrophase.h"
#include <string.h>
/* Original fixed-point hysteretic domain model. Every update is synchronous:
 * six old domains -> six new domains; a cascade cannot recurse within a tick.
 * Domain coercivity retains state after the driving field is removed. */
static const int16_t quarter[65] = {
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,
    12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,
    21403,22005,22594,23170,23731,24279,24811,25329,25832,26319,26790,27245,
    27683,28105,28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,
    31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767
};
/* Rounded Q32 phase increments, MIDI 36..47 at 24 kHz. */
static const uint32_t base[12] = {
    11704930u,12400941u,13138339u,13919586u,14747287u,15624207u,
    16553270u,17537579u,18580418u,19685267u,20855814u,22095965u
};
static const uint8_t intervals[FERRO_SCENES][FERRO_DOMAINS] = {
    {0,7,12,19,24,28}, {0,3,7,10,14,19}, {0,12,19,24,31,36},
    {0,1,7,13,18,25}, {0,5,11,17,22,29}, {0,7,9,14,16,21}
};
static const int16_t links[FERRO_SCENES] = {10000,18000,5000,-13000,-21000,8000};
static const uint16_t speed[FERRO_SCENES] = {137,53,211,97,337,79};
static const uint8_t decay[FERRO_SCENES] = {8,3,5,11,18,6};
static unsigned clip7(unsigned n) { return n > 127u ? 127u : n; }
static uint32_t random32(uint32_t *p) {
    uint32_t x=*p; x^=x<<13; x^=x>>17; x^=x<<5; return *p=x;
}
static int32_t abs32(int32_t n) { return n<0 ? -n : n; }
static int32_t approach(int32_t from, int32_t to, int32_t divisor) {
    int32_t d=to-from;
    return from+(d>0 ? (d+divisor-1)/divisor : d<0 ? (d-divisor+1)/divisor : 0);
}
static int32_t sinq(uint32_t phase) {
    unsigned p=phase>>16, q=p>>14, t=p&16383u;
    if(q&1u)t=16384u-t;
    unsigned i=t>>8,f=t&255u;
    int32_t v=quarter[i];
    if(i<64u)v+=(quarter[i+1]-v)*(int32_t)f/256;
    return q>=2u?-v:v;
}
static void tune(Ferro *s) {
    for(unsigned i=0;i<FERRO_DOMAINS;++i) {
        unsigned n=(unsigned)s->note+intervals[s->scene][i];
        if(n>96u)n=96u;
        n-=36u;
        s->increment[i]=base[n%12u]<<(n/12u);
    }
}
void ferro_controls(Ferro *s,unsigned field,unsigned memory,unsigned disorder) {
    s->target[0]=(uint8_t)clip7(field);s->target[1]=(uint8_t)clip7(memory);
    s->target[2]=(uint8_t)clip7(disorder);
}
void ferro_scene(Ferro *s,unsigned scene) {
    if(scene>=FERRO_SCENES)return;
    s->scene=(uint8_t)scene;tune(s);
}
void ferro_reset(Ferro *s,uint32_t seed,unsigned scene) {
    memset(s,0,sizeof *s);s->seed=seed?seed:1u;s->note=48;s->muted=1;
    ferro_controls(s,64,68,35);
    for(unsigned k=0;k<3;++k)s->macro[k]=(int32_t)s->target[k]*256;
    uint32_t rng=s->seed;
    for(unsigned i=0;i<FERRO_DOMAINS;++i) {
        s->bias[i]=(int32_t)(random32(&rng)&16383u)-8192;
        s->polarity[i]=(i&1u)?-1:1;s->magnet[i]=s->polarity[i]*16000;
        s->phase[i]=random32(&rng);
    }
    ferro_scene(s,scene%FERRO_SCENES);
}
void ferro_note_on(Ferro *s,unsigned note,unsigned velocity) {
    if(!velocity){ferro_note_off(s,note);return;}
    s->note=(uint8_t)(note<36u?36u:note>72u?72u:note);
    s->velocity=(uint8_t)clip7(velocity);s->held=1;s->frozen=0;
    tune(s);ferro_perturb(s,velocity);
}
void ferro_note_off(Ferro *s,unsigned note) {
    unsigned n=note<36u?36u:note>72u?72u:note;
    if(n==s->note)s->held=0;
}
void ferro_perturb(Ferro *s,unsigned strength) {
    unsigned v=clip7(strength);
    if(!v)return;
    s->muted=0;
    /* Alternate pulse polarity; domain state determines the response. */
    s->kick=(s->driver&32768u)?-(int32_t)v*240:(int32_t)v*240;
    for(unsigned i=0;i<FERRO_DOMAINS;++i) {
        uint32_t e=s->energy[i]+v*(96u+i*13u);
        s->energy[i]=e>32767u?32767u:e;
    }
}
void ferro_freeze(Ferro *s,unsigned frozen) { s->frozen=(uint8_t)(frozen!=0u); }
void ferro_panic(Ferro *s) {
    memset(s->energy,0,sizeof s->energy);memset(s->amplitude,0,sizeof s->amplitude);
    s->held=0;s->frozen=0;s->muted=1;s->kick=0;s->dc_in=0;s->dc_out=0;
    /* Remanence is retained; reset is the separate factory erase. */
}
int32_t ferro_alignment(const Ferro *s) {
    int32_t sum=0;for(unsigned i=0;i<FERRO_DOMAINS;++i)sum+=s->magnet[i];
    return sum/(int32_t)FERRO_DOMAINS;
}
static void tick(Ferro *s) {
    ++s->ticks;
    for(unsigned k=0;k<3;++k)
        s->macro[k]=approach(s->macro[k],(int32_t)s->target[k]*256,8);
    if(s->frozen)return;
    unsigned memory=(unsigned)s->macro[1]/256u,disorder=(unsigned)s->macro[2]/256u;
    int32_t external=(s->macro[0]-64*256)*2;
    if(s->held)s->driver=(s->driver+speed[s->scene]+s->velocity/2u)&65535u;
    int32_t next[FERRO_DOMAINS];
    for(unsigned i=0;i<FERRO_DOMAINS;++i) {
        unsigned p=(s->driver+(s->scene==5u?i*10923u:i*701u))&65535u;
        int32_t tri=(p<32768u?(int32_t)p:65535-(int32_t)p)*2-32767;
        int32_t drive=s->held?tri*(int32_t)(96u+s->velocity)/256:0;
        int32_t neighbours=(s->magnet[(i+5u)%6u]+s->magnet[(i+1u)%6u])/2;
        int32_t field=external+drive+neighbours*links[s->scene]/32768+
            s->bias[i]*(int32_t)disorder/127+s->kick;
        int32_t threshold=2800+(int32_t)memory*130+(int32_t)i*211;
        int8_t polarity=s->polarity[i];
        if(field>threshold)polarity=1;
        if(field< -threshold)polarity=-1;
        if(polarity!=s->polarity[i]) {
            ++s->flips;s->polarity[i]=polarity;
            uint32_t e=s->energy[i]+6000u+s->velocity*110u;
            s->energy[i]=e>32767u?32767u:e;
        }
        next[i]=approach(s->magnet[i],polarity*30000,3+(int32_t)memory/14);
    }
    for(unsigned i=0;i<FERRO_DOMAINS;++i)s->magnet[i]=next[i];
    s->kick=approach(s->kick,0,12);
}
void ferro_render(Ferro *s,int16_t *out,size_t frames) {
    for(size_t n=0;n<frames;++n) {
        if(s->muted){out[n]=0;continue;}
        if(!s->countdown){tick(s);s->countdown=FERRO_TICK;}--s->countdown;
        int32_t mix=0;
        for(unsigned i=0;i<FERRO_DOMAINS;++i) {
            uint32_t e=s->energy[i];
            uint32_t loss=e?1u+(e*decay[s->scene])/32768u:0u;
            if(!s->held)loss+=e?1u:0u;
            s->energy[i]=e>loss?e-loss:0u;
            s->amplitude[i]=(uint32_t)approach((int32_t)s->amplitude[i],(int32_t)e,96);
            s->phase[i]+=s->increment[i];
            int32_t fundamental=sinq(s->phase[i]);
            /* Third partial stays below Nyquist at the clamped top note. */
            int32_t rough=sinq(s->phase[i]*3u);
            int32_t colour=(int32_t)((unsigned)s->macro[2]/256u);
            int32_t wave=(fundamental*(256-colour)+rough*colour)/256;
            int32_t emphasis=192+abs32(s->magnet[i])/469;
            mix+=(wave*(int32_t)(s->amplitude[i]/4u)/32768)*emphasis/256;
        }
        mix/=3;
        int32_t y=mix-s->dc_in+s->dc_out*32640/32768;
        s->dc_in=mix;s->dc_out=y;
        if(y>30000){y=30000;++s->clipped;}if(y< -30000){y=-30000;++s->clipped;}
        out[n]=(int16_t)y;
    }
}
