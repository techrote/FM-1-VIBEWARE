#include "reservoir.h"
#include <string.h>
/* Original conservative artificial-fluid instrument. Transfer subtracts exactly
 * what the destination receives; only accepted input, leaks and panic drain alter
 * total stored quantity. No queue, allocation or unbounded reaction cascade. */
typedef struct {uint8_t a,b,mode;} Edge;
/* mode 1 bidirectional pressure flow, 2 check valve, 3 hysteretic siphon. */
static const Edge graphs[RESERVOIR_SCENES][6]={
    {{0,1,2},{1,2,2},{2,3,2},{3,0,3},{0,0,0},{0,0,0}},
    {{0,1,1},{1,2,1},{2,3,1},{3,0,1},{0,0,0},{0,0,0}},
    {{0,1,3},{1,2,3},{2,3,3},{3,0,3},{0,0,0},{0,0,0}},
    {{0,2,1},{1,3,1},{0,1,2},{2,3,2},{3,0,3},{0,0,0}},
    {{0,1,3},{1,2,2},{2,3,3},{3,0,2},{0,0,0},{0,0,0}},
    {{0,1,1},{0,2,1},{0,3,1},{1,2,1},{2,3,1},{3,1,1}}
};
static const uint8_t volumes[RESERVOIR_SCENES][4]={
    {1,2,3,4},{3,1,4,2},{1,1,1,1},{1,4,2,3},{1,3,1,3},{1,2,2,4}
};
static const uint8_t notes[RESERVOIR_SCENES][4]={
    {0,7,12,19},{0,5,9,14},{0,12,19,28},{0,2,13,19},{0,7,10,17},{0,4,7,11}
};
static const uint32_t base[12]={
    11704930u,12400941u,13138339u,13919586u,14747287u,15624207u,
    16553270u,17537579u,18580418u,19685267u,20855814u,22095965u
};
static const int16_t quarter[65]={
    0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,
    12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,
    21403,22005,22594,23170,23731,24279,24811,25329,25832,26319,26790,27245,
    27683,28105,28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,
    31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767
};
static unsigned clip7(unsigned n){return n>127u?127u:n;}
static uint32_t minimum(uint32_t a,uint32_t b){return a<b?a:b;}
static int32_t approach(int32_t a,int32_t b,int32_t divisor){
    int32_t d=b-a;return a+(d>0?(d+divisor-1)/divisor:d<0?(d-divisor+1)/divisor:0);
}
static int32_t sinq(uint32_t phase){
    unsigned p=phase>>16,q=p>>14,t=p&16383u;if(q&1u)t=16384u-t;
    unsigned i=t>>8,f=t&255u;int32_t v=quarter[i];
    if(i<64u)v+=(quarter[i+1]-v)*(int32_t)f/256;
    return q>=2u?-v:v;
}
static void tune(Reservoir *s){
    for(unsigned i=0;i<RESERVOIR_CELLS;++i){
        unsigned n=s->note+notes[s->scene][i];if(n>96u)n=96u;n-=36u;
        s->increment[i]=base[n%12u]<<(n/12u);
    }
}
uint32_t reservoir_contained(const Reservoir *s){
    uint32_t sum=0;for(unsigned i=0;i<RESERVOIR_CELLS;++i)sum+=s->energy[i];return sum;
}
void reservoir_controls(Reservoir *s,unsigned pressure,unsigned valves,unsigned memory){
    s->target[0]=(uint8_t)clip7(pressure);s->target[1]=(uint8_t)clip7(valves);s->target[2]=(uint8_t)clip7(memory);
}
void reservoir_scene(Reservoir *s,unsigned scene){
    if(scene>=RESERVOIR_SCENES)return;
    s->scene=(uint8_t)scene;memset(s->siphon,0,sizeof s->siphon);tune(s);
}
void reservoir_reset(Reservoir *s,uint32_t seed,unsigned scene){
    memset(s,0,sizeof *s);s->seed=seed?seed:1u;s->note=48;s->muted=1;
    reservoir_controls(s,72,72,75);for(unsigned i=0;i<3u;++i)s->macro[i]=s->target[i]*256;
    uint32_t rng=s->seed;
    for(unsigned i=0;i<RESERVOIR_CELLS;++i){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;s->phase[i]=rng;}
    reservoir_scene(s,scene%RESERVOIR_SCENES);
}
static void inject(Reservoir *s,unsigned cell,uint32_t amount){
    uint32_t accepted=minimum(amount,RESERVOIR_CAPACITY-s->energy[cell]);
    s->energy[cell]+=accepted;s->injected+=accepted;s->rejected+=amount-accepted;
    s->voice[cell]=minimum(32767u,s->voice[cell]+accepted*2u);
}
void reservoir_perturb(Reservoir *s,unsigned strength){
    unsigned v=clip7(strength);if(!v)return;s->muted=0;
    inject(s,s->inlet,v*180u);
}
void reservoir_note_on(Reservoir *s,unsigned note,unsigned velocity){
    if(!velocity){reservoir_note_off(s,note);return;}
    s->note=(uint8_t)(note<36u?36u:note>72u?72u:note);s->velocity=(uint8_t)clip7(velocity);
    s->inlet=(uint8_t)((s->note-36u)%RESERVOIR_CELLS);s->held=1;s->frozen=0;
    tune(s);reservoir_perturb(s,velocity);
}
void reservoir_note_off(Reservoir *s,unsigned note){
    unsigned n=note<36u?36u:note>72u?72u:note;if(n==s->note)s->held=0;
}
void reservoir_freeze(Reservoir *s,unsigned frozen){s->frozen=(uint8_t)(frozen!=0u);}
void reservoir_panic(Reservoir *s){
    s->drained+=reservoir_contained(s);
    memset(s->energy,0,sizeof s->energy);memset(s->flow,0,sizeof s->flow);
    memset(s->voice,0,sizeof s->voice);memset(s->amplitude,0,sizeof s->amplitude);
    memset(s->siphon,0,sizeof s->siphon);
    memset(s->colour_q8,0,sizeof s->colour_q8);
    s->held=0;s->frozen=0;s->muted=1;s->dc_in=0;s->dc_out=0;s->countdown=0;
}
static void transfer(Reservoir *s,unsigned a,unsigned b,uint32_t amount){
    uint32_t moved=minimum(amount,minimum(s->energy[a],RESERVOIR_CAPACITY-s->energy[b]));
    if(!moved)return;
    s->energy[a]-=moved;s->energy[b]+=moved;
    s->flow[a]+=moved;s->flow[b]+=moved;++s->transfers;
}
static void tick(Reservoir *s){
    ++s->ticks;for(unsigned i=0;i<3u;++i)s->macro[i]=approach(s->macro[i],s->target[i]*256,8);
    if(s->frozen)return;
    unsigned pressure=(unsigned)s->macro[0]/256u,valves=(unsigned)s->macro[1]/256u,memory=(unsigned)s->macro[2]/256u;
    memset(s->flow,0,sizeof s->flow);
    if(s->held && pressure)inject(s,s->inlet,(pressure*pressure/32u+1u)*s->velocity/127u);
    for(unsigned i=0;i<RESERVOIR_CELLS;++i){
        uint32_t high=18000u+memory*180u+i*1300u,low=4000u+memory*30u;
        if(!s->siphon[i] && s->energy[i]>=high){s->siphon[i]=1;++s->siphon_events;}
        if(s->siphon[i] && s->energy[i]<=low)s->siphon[i]=0;
    }
    /* Six bounded edge evaluations. Sequential transfers remain conservative
     * with multiple open valves sharing a full or empty compartment. */
    if(valves)for(unsigned k=0;k<6u;++k){
        Edge edge=graphs[s->scene][k];if(!edge.mode)continue;
        unsigned a=edge.a,b=edge.b;
        if(edge.mode==3u){
            if(s->siphon[a])transfer(s,a,b,s->energy[a]*(4u+valves)/2048u);
        }else{
            int32_t d=(int32_t)(s->energy[a]/volumes[s->scene][a])-(int32_t)(s->energy[b]/volumes[s->scene][b]);
            if(d<0){if(edge.mode!=1u)continue;unsigned swap=a;a=b;b=swap;d=-d;}
            transfer(s,a,b,(uint32_t)d*(2u+valves*valves/64u)/2048u);
        }
    }
    for(unsigned i=0;i<RESERVOIR_CELLS;++i){
        uint32_t leak=s->energy[i]?(1u+s->energy[i]/(512u+memory*64u)):0u;
        /* Outlet prevents a pumped closed network simply filling to capacity. */
        if(i==3u)leak+=s->energy[i]/(64u+memory*4u);
        leak=minimum(leak,s->energy[i]);s->energy[i]-=leak;s->leaked+=leak;
        uint32_t target=minimum(32767u,s->flow[i]*16u+leak*24u);
        if(target>s->voice[i])s->voice[i]=target;
    }
}
void reservoir_render(Reservoir *s,int16_t *out,size_t frames){
    for(size_t n=0;n<frames;++n){
        if(s->muted){out[n]=0;continue;}
        if(!s->countdown){tick(s);s->countdown=RESERVOIR_TICK;}--s->countdown;
        int32_t mix=0;
        for(unsigned i=0;i<RESERVOIR_CELLS;++i){
            uint32_t e=s->voice[i],loss=e?1u+e/8192u:0u;s->voice[i]=e>loss?e-loss:0u;
            s->amplitude[i]=(uint32_t)approach((int32_t)s->amplitude[i],(int32_t)e,64);
            s->phase[i]+=s->increment[i];
            int32_t colour_target=(int32_t)minimum(192u,s->flow[i]/8u+(s->siphon[i]?64u:0u));
            s->colour_q8[i]=approach(s->colour_q8[i],colour_target*256,128);
            int32_t colour=s->colour_q8[i]/256;
            int32_t wave=(sinq(s->phase[i])*(256-colour)+sinq(s->phase[i]*2u)*colour)/256;
            mix+=wave*(int32_t)(s->amplitude[i]/4u)/32768;
        }
        mix/=2;int32_t y=mix-s->dc_in+s->dc_out*32640/32768;s->dc_in=mix;s->dc_out=y;
        if(y>30000){y=30000;++s->clipped;}if(y< -30000){y=-30000;++s->clipped;}
        out[n]=(int16_t)y;
    }
}
