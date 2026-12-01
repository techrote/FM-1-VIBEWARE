#include "orbit_m2.h"
#include <string.h>
static unsigned clamp7(unsigned v){return v>127u?127u:v;}
static int32_t limit(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
static unsigned magnitude(int32_t v){return (unsigned)(v<0?-v:v);}
static void count_event(uint32_t *v){if(*v!=UINT32_MAX)++*v;}
static int32_t triangle(uint32_t p){uint32_t q=p>>16;return (int32_t)(q<32768u?q:65535u-q)*2-32767;}
static int32_t distance(uint16_t to,uint16_t from){uint32_t d=((uint32_t)to-from)&65535u;return d>32767u?(int32_t)d-65536:(int32_t)d;}
static uint32_t pitch(unsigned note){
    static const uint32_t oct[12]={11704839u,12400858u,13138248u,13919321u,14747295u,15624121u,16553262u,17537478u,18580344u,19685241u,20855441u,22095721u};
    note=note<36u?36u:note>95u?95u:note;return oct[(note-36u)%12u]<<((note-36u)/12u);
}
static void tune(Orbit2 *s){
    static const uint8_t intervals[6][4]={{0,7,12,19},{0,5,9,16},{0,1,7,13},{0,12,24,31},{0,3,10,17},{0,6,13,20}};
    for(unsigned i=0;i<4u;++i)s->increment[i]=pitch(s->note+intervals[s->scene][i]);
}
void orbit2_controls(Orbit2 *s,unsigned gravity,unsigned eccentricity,unsigned memory){s->controls[0]=(uint8_t)clamp7(gravity);s->controls[1]=(uint8_t)clamp7(eccentricity);s->controls[2]=(uint8_t)clamp7(memory);}
void orbit2_scene(Orbit2 *s,unsigned scene){
    static const uint8_t macros[6][3]={{94,38,45},{119,20,90},{18,80,28},{76,108,20},{100,47,119},{2,112,88}};
    s->scene=(uint8_t)(scene<6u?scene:0u);orbit2_controls(s,macros[s->scene][0],macros[s->scene][1],macros[s->scene][2]);tune(s);
}
void orbit2_reset(Orbit2 *s,unsigned scene){
    memset(s,0,sizeof(*s));s->note=48u;s->velocity7=100u;
    for(unsigned i=0;i<4u;++i){s->orbit[i]=(uint16_t)(i*14671u);s->phase[i]=i*0x31415927u;s->velocity[i]=(int16_t)(61u+i*37u);}
    orbit2_scene(s,scene);for(unsigned i=0;i<3u;++i)s->controls_q8[i]=(uint16_t)(s->controls[i]*256u);
}
void orbit2_note(Orbit2 *s,unsigned note,unsigned velocity){
    if(!velocity){orbit2_release(s);return;}s->note=(uint8_t)(note<36u?36u:note>84u?84u:note);s->velocity7=(uint8_t)clamp7(velocity);s->gate=1u;tune(s);
    for(unsigned i=0;i<4u;++i)s->envelope[i]=(uint16_t)(s->velocity7*(64u+8u*i));
}
void orbit2_release(Orbit2 *s){s->gate=0u;}
void orbit2_perturb(Orbit2 *s,unsigned amount){
    unsigned a=clamp7(amount);for(unsigned i=0;i<4u;++i){s->orbit[i]=(uint16_t)(s->orbit[i]+a*(97u+41u*i));s->velocity[i]=(int16_t)limit(s->velocity[i]+(i&1u?-(int32_t)a:(int32_t)a),-768,768);}s->capture_mask=s->near_mask=0u;
}
void orbit2_freeze(Orbit2 *s,unsigned on){s->frozen=(uint8_t)(on!=0u);}
void orbit2_record(Orbit2 *s){s->recording=1u;s->recalling=s->memory_count=s->memory_cursor=s->memory_clock=0u;}
int orbit2_recall(Orbit2 *s,unsigned on){if(on&&s->memory_count!=32u)return 0;s->recalling=(uint8_t)(on!=0u);s->memory_cursor=s->memory_clock=0u;return 1;}
void orbit2_panic(Orbit2 *s){s->gate=0u;s->recording=s->recalling=0u;s->energy=0u;s->low=s->dc=0;memset(s->envelope,0,sizeof(s->envelope));}
static void excite(Orbit2 *s,unsigned i,unsigned strength){if(s->gate)s->envelope[i]=(uint16_t)limit(s->envelope[i]+(int32_t)strength,0,16384);}
static void advance(Orbit2 *s){
    for(unsigned i=0;i<3u;++i){
        int32_t delta=(int32_t)s->controls[i]*256-s->controls_q8[i],step=delta/12;
        if(!step&&delta)step=delta>0?1:-1;
        s->controls_q8[i]=(uint16_t)((int32_t)s->controls_q8[i]+step);
    }
    if(s->frozen)return;
    int32_t gravity=((int32_t)s->controls_q8[0]>>8)-64;
    unsigned eccentricity=s->controls_q8[1]>>8,memory=s->controls_q8[2]>>8;
    uint8_t near=0u,capture=0u;int16_t next_velocity[4];
    for(unsigned i=0;i<4u;++i){
        unsigned j=(i+1u)&3u;int32_t d=distance(s->orbit[j],s->orbit[i]);unsigned a=magnitude(d);
        int32_t shape=(int32_t)(a<16384u?a:32768u-a);if(d<0)shape=-shape;
        int32_t coupling=shape*gravity/32768,base=(int32_t)(30u+eccentricity*(i+2u)+i*21u);
        if((s->scene==2u||s->scene==5u)&&(i&1u))base=-base;
        int32_t speed=s->velocity[i]+(base-s->velocity[i])/24+coupling;
        /* Capture has distinct entry/release thresholds, so proximity does
         * not chatter at the geometry update frequency. */
        if(gravity>12&&a<((s->capture_mask&(1u<<i))?2600u:900u)&&magnitude(s->velocity[i]-s->velocity[j])<220u){
            capture|=(uint8_t)(1u<<i);speed=(speed*3+s->velocity[j])/4;
            if(!(s->capture_mask&(1u<<i)))count_event(&s->captures);
        }
        if(a<1200u){near|=(uint8_t)(1u<<i);if(!(s->near_mask&(1u<<i))){count_event(&s->collisions);excite(s,i,2400u+memory*48u);excite(s,j,1400u+memory*32u);}}
        next_velocity[i]=(int16_t)limit(speed,-768,768);
    }
    s->near_mask=near;s->capture_mask=capture;
    for(unsigned i=0;i<4u;++i){
        uint16_t before=s->orbit[i];s->velocity[i]=next_velocity[i];s->orbit[i]=(uint16_t)(s->orbit[i]+s->velocity[i]);
        if((s->velocity[i]>0&&s->orbit[i]<before)||(s->velocity[i]<0&&s->orbit[i]>before)){count_event(&s->revolutions);excite(s,i,3200u+memory*48u);}
    }
    if(++s->memory_clock==4u){
        s->memory_clock=0u;
        if(s->recording){s->memory[s->memory_count++]=s->orbit[0];if(s->memory_count==32u)s->recording=0u;}
        if(s->recalling)s->memory_cursor=(uint8_t)((s->memory_cursor+1u)%32u);
    }
    if(s->recalling){int32_t d=distance(s->memory[s->memory_cursor],s->orbit[0]);s->orbit[0]=(uint16_t)(s->orbit[0]+d*(int32_t)(memory+1u)/2048);}
    ++s->ticks;
}
void orbit2_render(Orbit2 *s,int16_t *out,size_t count){
    for(size_t n=0;n<count;++n){
        if(!s->countdown){advance(s);s->countdown=120u;}--s->countdown;
        int32_t mixed=0;unsigned memory=s->controls_q8[2]>>8,eccentricity=s->controls_q8[1]>>8;
        for(unsigned i=0;i<4u;++i){
            unsigned floor=s->gate?(500u+memory*8u)*s->velocity7/127u:0u,decay=3u+(127u-memory)/24u;
            if(s->envelope[i]>floor)s->envelope[i]=(uint16_t)(s->envelope[i]>floor+decay?s->envelope[i]-decay:floor);
            else if(s->envelope[i]<floor)s->envelope[i]=(uint16_t)(s->envelope[i]+1u);
            uint32_t geometry=(uint32_t)s->orbit[(i+1u)&3u]<<16;
            int32_t modulation=triangle(s->phase[(i+1u)&3u]+geometry);
            uint32_t offset=(uint32_t)(modulation*(int32_t)(eccentricity+1u))*128u;
            mixed+=triangle(s->phase[i]+offset)*(int32_t)s->envelope[i]/32768;
            int32_t detune=distance(s->orbit[(i+1u)&3u],s->orbit[i])/512;
            s->phase[i]+=s->increment[i]+(uint32_t)(detune*(int32_t)(s->increment[i]/16384u));
        }
        mixed/=3;s->low+=(mixed-s->low)/4;
        int32_t delta=s->low-s->dc,step=delta/4096;if(!step&&delta)step=delta>0?1:-1;s->dc+=step;
        int32_t sample=s->low-s->dc;
        if(!s->gate&&!(s->envelope[0]|s->envelope[1]|s->envelope[2]|s->envelope[3]))s->low=s->dc=sample=0;
        sample=limit(sample,-24000,24000);out[n]=(int16_t)sample;s->energy=(uint16_t)((s->energy*31u+magnitude(sample))/32u);
    }
}
