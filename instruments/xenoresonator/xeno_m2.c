#include "xeno_m2.h"
#include <string.h>
/* Derived from corrected #49 at 133b82661662ab8f21452349065d0e8ae0549638.
 * Donor files remain unchanged. New object behaviour is Renaissance work.
 * 24 kHz, Q15 complex rotations. Linear interpolation on quarter-wave LUT.
 * Each mode is a damped 2-D rotation; paired body coupling is a convex mix.
 * State is explicitly bounded; all products fit signed 64-bit. */
static const int16_t sine[65] = {
    0,804,1608,2410,3212,4011,4808,5602,6393,7180,7962,8740,9512,10279,11039,11793,
    12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,
    23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,
    30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767
};
/* Q16 cycles/sample at MIDI 36..47, octave shifted for higher notes. */
static const uint16_t base[12]={179,189,200,212,225,238,252,267,283,300,318,337};
/* Q8 ratios of the six resonances: body A then body B. */
static const uint16_t ratios[4][6]={{256,512,768,263,538,801},{256,381,689,271,403,731},{256,707,1114,294,769,1241},{256,333,467,251,347,489}};
static const uint16_t loss[4][6]={{30,51,83,36,62,97},{14,26,54,19,32,62},{8,14,29,11,18,35},{66,98,137,77,110,160}};
static unsigned clip7(unsigned v){return v>127u?127u:v;}
static uint8_t slew(uint8_t v,uint8_t target){return v<target?(uint8_t)(v+1u):v>target?(uint8_t)(v-1u):v;}
static int32_t bounded(int64_t x){return x>65535?65535:x< -65535?-65535:(int32_t)x;}
static int16_t sinq(uint32_t phase){
    unsigned p=phase&65535u, q=p>>14, t=p&16383u;
    if(q&1u)t=16384u-t;
    unsigned i=t>>8, f=t&255u;
    int32_t v=sine[i];
    if(i<64u)v+=(int32_t)(sine[i+1]-v)*(int32_t)f/256;
    return (int16_t)(q>=2u?-v:v);
}
static void tune(Xeno2 *s){
    unsigned n=s->note-36u, oct=n/12u;
    uint32_t f=(uint32_t)base[n%12u]<<oct;
    for(unsigned m=0;m<XENO2_MODES;m++){
        unsigned next=(s->material+1u)%4u;
        uint32_t ratio=(ratios[s->material][m]*(127u-s->morph)+ratios[next][m]*s->morph)/127u;
        ratio=ratio*(32768u+(uint32_t)s->memory*s->preparation/4096u)/32768u;
        uint32_t p=f*ratio/256u;
        if(p>29491u)p=29491u; /* keep every resonance below 0.45 Fs */
        s->sn[m]=sinq(p);s->cs[m]=sinq(p+16384u);
    }
}
void xeno2_controls(Xeno2 *s,unsigned e,unsigned decay,unsigned c){
    s->energy_target=(uint8_t)clip7(e);s->damping_target=(uint8_t)(127u-clip7(decay));s->coupling_target=(uint8_t)clip7(c);
}
void xeno2_object(Xeno2 *s,unsigned pos,unsigned prep,unsigned bow,unsigned morph){
    s->position_target=(uint8_t)clip7(pos);s->preparation_target=(uint8_t)clip7(prep);
    s->bow_target=(uint8_t)clip7(bow);s->morph_target=(uint8_t)clip7(morph);
}
int xeno2_scene(Xeno2 *s,unsigned scene){
    static const uint8_t settings[XENO2_SCENES][8]={
        {0,72,124,30,18,8,0,16}, {2,92,125,82,38,28,0,32},
        {1,48,116,46,77,40,92,18}, {3,114,86,96,107,118,0,62},
        {2,36,127,112,62,72,70,97}, {0,104,120,58,95,86,38,112}
    };
    if(scene>=XENO2_SCENES)return 0;
    const uint8_t *p=settings[scene];s->scene=(uint8_t)scene;s->material=p[0];
    xeno2_controls(s,p[1],p[2],p[3]);xeno2_object(s,p[4],p[5],p[6],p[7]);
    return 1;
}
void xeno2_reset(Xeno2 *s,uint32_t seed,unsigned scene){
    memset(s,0,sizeof *s);s->rng=seed?seed:1u;s->note=48;
    (void)xeno2_scene(s,scene%XENO2_SCENES);
    s->excitation=s->energy_target;s->damping=s->damping_target;s->coupling=s->coupling_target;
    s->position=s->position_target;s->preparation=s->preparation_target;s->bow=s->bow_target;s->morph=s->morph_target;
    tune(s);
}
void xeno2_strike(Xeno2 *s,unsigned note,unsigned velocity){
    if(!velocity){xeno2_release(s);return;}
    s->note=(uint8_t)(note<36u?36u:note>84u?84u:note);s->velocity=(uint8_t)clip7(velocity);
    tune(s);s->burst=(uint16_t)(32u+2u*s->excitation);s->held=1;
    /* Strike nodes distribute impact across modes and between the objects. */
    for(unsigned m=0;m<XENO2_MODES;m++){
        unsigned mode=m%3u;
        int32_t weight=sinq((uint32_t)(s->position+10u)*(mode+1u)*117u);
        unsigned body=m<3u?127u-s->position:s->position;
        int64_t impulse=(int64_t)s->velocity*(90-(int)mode*18)*weight*body/(32768*127);
        int64_t v=(int64_t)s->re[m]+impulse;
        s->re[m]=bounded(v);
        if(v>=65535||v<=-65535)s->re_frac[m]=0;
    }
}
void xeno2_release(Xeno2 *s){s->held=0;s->burst=0;}
void xeno2_panic(Xeno2 *s){memset(s->re,0,sizeof s->re);memset(s->im,0,sizeof s->im);memset(s->re_frac,0,sizeof s->re_frac);memset(s->im_frac,0,sizeof s->im_frac);s->burst=0;s->held=0;s->contact=0;s->memory=0;s->dc_q8=0;}
uint32_t xeno2_mode_level(const Xeno2 *s,unsigned m){if(m>=XENO2_MODES)return 0;int32_t a=s->re[m],b=s->im[m];return (uint32_t)(a<0?-a:a)+(uint32_t)(b<0?-b:b);}
/* Experimental successor: retain the old integer path for short materials.
 * Long materials carry eight fractional bits and taper modal/coupling loss
 * back to the old law at damping 24. Note-off retains the old release loss.
 * Whole state and public magnitude units remain unchanged. */
#ifndef XENO2_DECAY_LOSS_DIV
#define XENO2_DECAY_LOSS_DIV 8
#endif
#ifndef XENO2_DECAY_COUPLING_DIV
#define XENO2_DECAY_COUPLING_DIV 32
#endif
static int32_t q8(int32_t whole,int16_t frac){return whole*256+frac;}
static void split(int32_t *whole,int16_t *frac,int64_t value){
    const int32_t limit=65535*256;
    int32_t v=value>limit?limit:value< -limit?-limit:(int32_t)value;
    *whole=v/256; *frac=(int16_t)(v%256);
}
static int32_t taper(int32_t v,unsigned d,int32_t div){
    int32_t low=(v+div-1)/div;
    return low+(v-low)*(int32_t)d/24;
}
static int32_t modal_loss(const Xeno2 *s,unsigned m){
    unsigned next=(s->material+1u)%4u;
    int32_t v=(int32_t)((loss[s->material][m]*(127u-s->morph)+loss[next][m]*s->morph)/127u);
    int32_t a=s->re[m];if(a<0)a=-a;
    return v+(int32_t)((uint32_t)a*s->preparation/(m%3u==1u?32768u:131072u));
}
static void control_tick(Xeno2 *s){
    s->excitation=slew(s->excitation,s->energy_target);s->damping=slew(s->damping,s->damping_target);
    s->coupling=slew(s->coupling,s->coupling_target);s->position=slew(s->position,s->position_target);
    s->preparation=slew(s->preparation,s->preparation_target);s->bow=slew(s->bow,s->bow_target);s->morph=slew(s->morph,s->morph_target);
    uint32_t energy=xeno2_mode_level(s,0)/32u;if(energy>4095u)energy=4095u;
    if(s->memory<energy)s->memory+=(uint16_t)((energy-s->memory+15u)/16u);
    else if(s->memory)s->memory-=(uint16_t)((s->memory-energy+255u)/256u);
    tune(s);
}
void xeno2_render(Xeno2 *s,int16_t *out,size_t frames){
    if(!frames)return;
    for(size_t i=0;i<frames;i++){
        if(!s->countdown){control_tick(s);s->countdown=64;}--s->countdown;
    int longer=(s->material==0u||s->material==2u)&&s->damping<24u;
    if(!longer){memset(s->re_frac,0,sizeof s->re_frac);memset(s->im_frac,0,sizeof s->im_frac);}
    int32_t k=(int32_t)s->coupling*6;
    if(longer&&s->material==2u)k=taper(k,s->damping,XENO2_DECAY_COUPLING_DIV);
        int32_t ex=0;
        if(s->burst){
            s->rng^=s->rng<<13;s->rng^=s->rng>>17;s->rng^=s->rng<<5;
            int32_t n=(int32_t)(s->rng&65535u)-32768;
            /* bounded nonlinear contact: harder impacts increase roughness and duration */
            int32_t shape=n*(int32_t)(n<0?-n:n)/32768;
            n=(n*(127-(int32_t)s->excitation)+shape*s->excitation)/127;
            ex=n*(int32_t)s->velocity*(int32_t)s->burst/ (32768*128);
            --s->burst;
        }
        /* Bounded velocity-dependent stick/slip contact, no extra oscillator. */
        int32_t force=0;
        if(s->held&&s->bow){
            int32_t relative=(int32_t)s->bow*18-s->im[0]/8;
            int32_t mag=relative<0?-relative:relative;
            force=relative*(int32_t)s->bow/(768+mag/8);
            /* Grain is a deterministic surface irregularity in the contact.
             * It sustains rubbing even when the friction settles at rest. */
            s->rng^=s->rng<<13;s->rng^=s->rng>>17;s->rng^=s->rng<<5;
            int32_t grain=(int32_t)(s->rng>>24)-128;
            force+=grain*(int32_t)s->bow/127;
            if(force>320)force=320;
            if(force< -320)force=-320;
        }
        int32_t delta=force-s->contact;if(delta>4)delta=4;if(delta< -4)delta=-4;
        s->contact=(int16_t)(s->contact+delta);ex+=s->contact;
        if(longer){
            int32_t rr[XENO2_MODES],ii[XENO2_MODES];
            for(unsigned m=0;m<XENO2_MODES;m++){
                int32_t a=q8(s->re[m],s->re_frac[m]),b=q8(s->im[m],s->im_frac[m]);
                int32_t damp=32767-taper(modal_loss(s,m),s->damping,XENO2_DECAY_LOSS_DIV)-4*(int32_t)s->damping-(s->held?0:210);
                int64_t r=(int64_t)a*s->cs[m]-(int64_t)b*s->sn[m];
                int64_t j=(int64_t)a*s->sn[m]+(int64_t)b*s->cs[m];
                split(&s->re[m],&s->re_frac[m],r*damp/1073741824+(m<3u?ex*256/(int32_t)(m+1u):0));
                split(&s->im[m],&s->im_frac[m],j*damp/1073741824);
                rr[m]=q8(s->re[m],s->re_frac[m]);ii[m]=q8(s->im[m],s->im_frac[m]);
            }
            for(unsigned m=0;m<3;m++){
                unsigned b=m+3;
                int32_t dr=(int32_t)((int64_t)(rr[b]-rr[m])*k/32768),di=(int32_t)((int64_t)(ii[b]-ii[m])*k/32768);
                split(&s->re[m],&s->re_frac[m],rr[m]+dr);split(&s->re[b],&s->re_frac[b],rr[b]-dr);
                split(&s->im[m],&s->im_frac[m],ii[m]+di);split(&s->im[b],&s->im_frac[b],ii[b]-di);
            }
        }else{
        for(unsigned m=0;m<XENO2_MODES;m++){
            int32_t a=s->re[m],b=s->im[m];
            int32_t damp=32767-modal_loss(s,m)-4*(int32_t)s->damping-(s->held?0:210);
            int64_t r=(int64_t)a*s->cs[m]-(int64_t)b*s->sn[m];
            int64_t j=(int64_t)a*s->sn[m]+(int64_t)b*s->cs[m];
            s->re[m]=bounded((r/32768)*damp/32768+(m<3u?ex/(int32_t)(m+1u):0));
            s->im[m]=bounded((j/32768)*damp/32768);
        }
        /* Symmetric energy-sharing mix (Q15), zero is uncoupled ablation. */
        for(unsigned m=0;m<3;m++){
            unsigned b=m+3;int32_t dr=(s->re[b]-s->re[m])*k/32768,di=(s->im[b]-s->im[m])*k/32768;
            s->re[m]+=dr;s->re[b]-=dr;s->im[m]+=di;s->im[b]-=di;
        }
        }
        int32_t sum=0;for(unsigned m=0;m<XENO2_MODES;m++)sum+=s->re[m];
        sum/=3; /* soft saturation with hard bound; signed operations stay in range */
        int32_t sample=(int32_t)((int64_t)sum*24000/(24000+(sum<0?-sum:sum)));
        int32_t dc_error=sample*256-s->dc_q8, dc_step=dc_error/1024;
        if(!dc_step&&dc_error)dc_step=dc_error>0?1:-1;
        s->dc_q8+=dc_step;
        sample-=s->dc_q8/256;
        if(sample>30000)sample=30000;
        if(sample< -30000)sample=-30000;
        out[i]=(int16_t)sample;
    }
}
