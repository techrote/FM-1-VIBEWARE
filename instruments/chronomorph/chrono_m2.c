#include "chrono_m2.h"
#include <string.h>
/* Side-by-side successor of #56 chrono.c f02f04f6ec61ab98ec100dcde30a5bfcbc17ba9c.
 * Scales and bounded clocks retained. Rate attraction, clock inertia, collision
 * migration and continuous envelopes are original Renaissance additions. */
static const uint8_t lengths[3][3]={{7,5,11},{5,9,7},{9,7,13}};
static const uint16_t masks[3][3]={{0x49,0x15,0x529},{0x15,0x129,0x55},{0x125,0x49,0x1255}};
static const uint8_t scales[3][5]={{0,3,7,10,12},{0,2,5,7,9},{0,1,5,7,10}};
static const uint32_t pitch[12]={11704930,12401080,13138695,13920052,14747643,15624500,16553750,17538185,18581238,19685995,20856515,22096842};
static uint32_t next(uint32_t *x){uint32_t v=*x;v^=v<<13;v^=v>>17;v^=v<<5;return *x=v;}
static uint32_t note(unsigned n){return pitch[n%12u]<<(n/12u);}
static int32_t advance(int32_t old,int32_t target,unsigned divisor){
    int32_t d=target-old;if(!d)return old;
    int32_t step=d/(int32_t)divisor;
    return old+(step?step:(d>0?1:-1));
}
static int32_t phase_error(uint32_t to,uint32_t from){
    int32_t d=(int32_t)to-(int32_t)from;
    if(d>(int32_t)(CM2_CYCLE/2u))d-=(int32_t)CM2_CYCLE;
    if(d<-(int32_t)(CM2_CYCLE/2u))d+=(int32_t)CM2_CYCLE;
    return d;
}
int cm2_controls(Chrono2 *s,unsigned bpm,int warp,unsigned variation){
    if(bpm<40||bpm>220||warp< -60||warp>60||variation>100)return 0;
    s->bpm=(uint16_t)bpm;s->warp=(int8_t)warp;s->variation=(uint8_t)variation;return 1;
}
int cm2_relationship(Chrono2 *s,int gravity,unsigned inertia,unsigned migration){
    if(gravity< -100||gravity>100||inertia>100||migration>100)return 0;
    s->gravity=(int8_t)gravity;s->inertia=(uint8_t)inertia;s->migration=(uint8_t)migration;return 1;
}
int cm2_pattern(Chrono2 *s,unsigned i,unsigned length,unsigned mask){
    if(i>=CM2_LANES||length<1||length>16||mask>=(1u<<length))return 0;
    CM2Lane *l=&s->lane[i];l->length=(uint8_t)length;l->mask=(uint16_t)mask;
    l->step=(uint8_t)(l->ticks?l->step%length:length-1u);return 1;
}
int cm2_scene(Chrono2 *s,unsigned scene){
    static const uint16_t bpm[6]={112,102,138,82,154,94};
    static const int8_t warp[6]={32,12,-38,55,46,-22};
    static const int8_t gravity[6]={28,92,-92,68,-34,0};
    static const uint8_t memory[6]={25,74,15,100,42,85};
    static const uint8_t migration[6]={12,58,24,8,88,100};
    if(scene>=CM2_SCENES)return 0;
    s->scene=(uint8_t)scene;s->preset=(uint8_t)(scene%3u);
    (void)cm2_controls(s,bpm[scene],warp[scene],12u+scene*7u);
    (void)cm2_relationship(s,gravity[scene],memory[scene],migration[scene]);
    return 1;
}
void cm2_reset(Chrono2 *s,uint32_t seed,unsigned scene){
    memset(s,0,sizeof *s);(void)cm2_scene(s,scene%CM2_SCENES);s->noise=seed?seed:1u;
    for(unsigned i=0;i<CM2_LANES;i++){
        CM2Lane *l=&s->lane[i];l->length=lengths[s->preset][i];l->mask=masks[s->preset][i];
        l->step=(uint8_t)(l->length-1u);l->clock=CM2_CYCLE-1u;
        l->rng=next(&s->noise);l->increment=note(i*12u);l->target_increment=l->increment;
        s->rate_q8[i]=25600u;
    }
    s->tempo_q8=(uint32_t)s->bpm*256u;s->master=CM2_CYCLE-1u;s->beat=7;
}
void cm2_start(Chrono2 *s){s->playing=1;}
void cm2_stop(Chrono2 *s){s->playing=0;for(unsigned i=0;i<CM2_LANES;i++){s->lane[i].env=0;s->lane[i].target_env=0;}}
void cm2_panic(Chrono2 *s){cm2_stop(s);s->owner=0;s->frozen=0;}
void cm2_freeze(Chrono2 *s,unsigned freeze){s->frozen=(uint8_t)(freeze!=0);}
int cm2_perturb(Chrono2 *s,unsigned lane,int amount){
    if(lane>=CM2_LANES||amount< -100||amount>100)return 0;
    int64_t phase=(int64_t)s->lane[lane].clock+(int64_t)amount*(CM2_CYCLE/400u);
    if(phase<0)phase+=CM2_CYCLE;
    if(phase>=CM2_CYCLE)phase-=CM2_CYCLE;
    s->lane[lane].clock=(uint32_t)phase;return 1;
}
unsigned cm2_transport(Chrono2 *s,unsigned origin,unsigned op){
    if(origin>2u||op>2u||(origin==2u&&op!=1u))return 0;
    if(origin==2u&&s->owner!=2u)return 3;
    if(origin==1u&&s->owner==1u&&(op==1u||(op==0u&&s->playing)))return 3;
    if(op==0u){if(origin==0u||!s->playing)s->owner=(uint8_t)(origin+1u);cm2_start(s);return 1;}
    cm2_panic(s);return 2;
}
static void relationships(Chrono2 *s){
    s->tempo_q8=(uint32_t)advance((int32_t)s->tempo_q8,(int32_t)s->bpm*256,1u+s->inertia/3u);
    int w=s->beat<4u?s->warp:-s->warp;
    const int raw[3]={100,100+w,100-w/2};
    for(unsigned i=0;i<CM2_LANES;i++){
        unsigned other=(i+1u)%CM2_LANES;
        int32_t error=phase_error(s->lane[other].clock,s->lane[i].clock);
        /* Positive gravity pulls phases together; negative gravity repels. */
        int32_t torque=(error/(int32_t)(CM2_CYCLE/1000u))*s->gravity/1000;
        int32_t target=raw[i]+torque;
        if(target<20)target=20;
        if(target>220)target=220;
        s->rate_q8[i]=(uint16_t)advance(s->rate_q8[i],target*256,1u+s->inertia/8u);
    }
}
static void tick(Chrono2 *s,unsigned i){
    CM2Lane *l=&s->lane[i];uint32_t r=next(&l->rng);l->ticks++;
    l->step=(uint8_t)((l->step+1u)%l->length);
    if(!l->step)l->cycle=(uint8_t)((l->cycle+1u)%4u);
    unsigned hit=(l->mask>>l->step)&1u;
    if(!hit&&l->mask&&((r>>8)%100u)<s->variation/3u)hit=1;
    if(hit){
        unsigned degree=(l->step+l->cycle+s->beat/4u)%5u;
        if(r%100u<s->variation)degree=(degree+1u)%5u;
        l->target_increment=note(scales[s->preset][degree]+i*12u);
        l->target_env=(uint16_t)(l->step==0u?24000u:16000u+r%4000u);l->hits++;
        /* A collision migrates a future event in the receiving pattern.
         * Empty patterns stay empty; no event queue is allocated. */
        unsigned j=(i+1u)%CM2_LANES;CM2Lane *b=&s->lane[j];
        int32_t error=phase_error(b->clock,l->clock);if(error<0)error=-error;
        if(error<(int32_t)(CM2_CYCLE/20u)){
            s->collisions++;
            if(b->mask&&r%100u<s->migration){
                unsigned last=(b->mask>>(b->length-1u))&1u;
                b->mask=(uint16_t)(((unsigned)b->mask*2u+last)&((1u<<b->length)-1u));
                s->migrations++;
            }
        }
    }
}
static int32_t tri(uint32_t p){uint32_t q=p>>16;return (int32_t)(q<32768u?q:65535u-q)*2-32767;}
void cm2_render(Chrono2 *s,int16_t *out,unsigned count){
    for(unsigned n=0;n<count;n++){
        if(!s->playing){out[n]=0;continue;}
        if(!s->countdown){relationships(s);s->countdown=128;}--s->countdown;
        uint32_t base=s->tempo_q8/64u;
        if(!s->frozen){
            s->master+=base*100u;
            if(s->master>=CM2_CYCLE){s->master-=CM2_CYCLE;s->beat=(uint8_t)((s->beat+1u)%8u);}
        }
        int32_t mix=0;
        for(unsigned i=0;i<CM2_LANES;i++){
            CM2Lane *l=&s->lane[i];
            if(!s->frozen){l->clock+=base*s->rate_q8[i]/256u;if(l->clock>=CM2_CYCLE){l->clock-=CM2_CYCLE;tick(s,i);}}
            l->increment=(uint32_t)advance((int32_t)l->increment,(int32_t)l->target_increment,128u);
            l->env=(uint16_t)advance(l->env,l->target_env,l->env<l->target_env?32u:16u);
            unsigned decay=i==0u?3u:i==1u?5u:17u;
            l->target_env=(uint16_t)(l->target_env>decay?l->target_env-decay:0u);
            int32_t v=tri(l->phase);l->phase+=l->increment;
            if(i==1u)v=(v+tri(l->phase*3u))/2;
            if(i==2u)v=(v+(int32_t)(next(&s->noise)>>16)-32768)/2;
            mix+=v*(int32_t)l->env/131072;
        }
        out[n]=(int16_t)mix;
    }
}
