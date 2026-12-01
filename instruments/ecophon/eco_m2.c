#include "eco_m2.h"
#include <string.h>
/* Original Renaissance extension of #56 Ecophon, whose source blob is
 * b64a48903a0d7e6723e02ef1c360745292d9a84a. Existing core remains untouched.
 * Eight agents, four resource patches, three niches. All searches are bounded. */
static unsigned min_u(unsigned a,unsigned b){return a<b?a:b;}
static uint32_t rnd(Eco2 *s){uint32_t x=s->rng;x^=x<<13;x^=x>>17;x^=x<<5;return s->rng=x;}
static const uint32_t pitches[16]={19685267u,23409932u,26276691u,29495347u,35076406u,39370534u,46819864u,52553382u,58990694u,70152812u,78741068u,93639728u,105106764u,117981388u,140305624u,157482136u};
static void spawn(Eco2 *s,unsigned i,unsigned p,unsigned species,unsigned trait,unsigned energy){
    Eco2Agent *a=&s->a[i];memset(a,0,sizeof *a);a->alive=1;a->patch=(uint8_t)p;
    a->species=(uint8_t)species;a->trait=(uint8_t)trait;a->energy=(uint16_t)energy;
    a->phase=rnd(s);a->inc=pitches[trait];a->call=4096;
}
static void census(Eco2 *s){
    memset(s->population,0,sizeof s->population);
    for(unsigned i=0;i<ECO2_AGENTS;i++)if(s->a[i].alive)s->population[s->a[i].species]++;
    s->harmony=(uint8_t)((s->population[1]*2u+s->population[2]*3u+(s->ticks/500u)%4u)%4u);
}
void eco2_controls(Eco2 *s,unsigned fertility,unsigned sharing,unsigned pressure){
    s->fertility=(uint8_t)min_u(fertility,255);s->sharing=(uint8_t)min_u(sharing,255);s->pressure=(uint8_t)min_u(pressure,255);
}
int eco2_scene(Eco2 *s,unsigned scene){
    /* fertility, sharing, pressure, predation, symbiosis */
    static const uint8_t scenes[6][5]={{210,220,36,96,220},{172,36,110,240,48},{224,110,66,144,144},{72,88,200,200,64},{235,190,64,90,200},{144,150,96,160,150}};
    if(scene>=ECO2_SCENES)return 0;
    s->scene=(uint8_t)scene;const uint8_t *p=scenes[scene];
    eco2_controls(s,p[0],p[1],p[2]);s->predator=p[3];s->symbiosis=p[4];return 1;
}
void eco2_reset(Eco2 *s,uint32_t seed,unsigned scene){
    memset(s,0,sizeof *s);s->rng=seed?seed:1u;(void)eco2_scene(s,scene%ECO2_SCENES);
    for(unsigned p=0;p<ECO2_PATCHES;p++){s->resource[p]=2000;s->memory[p]=512;}
    for(unsigned i=0;i<6u;i++)spawn(s,i,i%4u,i==5u?2u:i%2u,(i*3u)%16u,1000u+i*120u);
    census(s);
}
void eco2_mute(Eco2 *s,unsigned mute){s->muted=(uint8_t)(mute!=0);}
void eco2_panic(Eco2 *s){
    s->muted=1;s->dc_q8=0;
    for(unsigned i=0;i<ECO2_AGENTS;i++){s->a[i].envelope=0;s->a[i].call=0;}
}
int eco2_intervene(Eco2 *s,unsigned patch,unsigned amount){
    if(patch>=ECO2_PATCHES||amount>ECO2_CAP)return 0;
    s->resource[patch]=(uint16_t)min_u(ECO2_CAP,s->resource[patch]+amount);
    s->memory[patch]=(uint16_t)min_u(ECO2_CAP,s->memory[patch]+amount/4u);
    for(unsigned i=0;i<ECO2_AGENTS;i++)if(s->a[i].alive&&s->a[i].patch==patch)s->a[i].call=(uint16_t)min_u(4096u,s->a[i].call+amount);
    return 1;
}
void eco2_catastrophe(Eco2 *s,unsigned depth){
    depth=min_u(depth,255u);
    for(unsigned p=0;p<ECO2_PATCHES;p++){
        unsigned removed=s->resource[p]*depth/255u;s->resource[p]=(uint16_t)(s->resource[p]-removed);
        s->detritus[p]=(uint16_t)min_u(ECO2_CAP,s->detritus[p]+removed/8u);
    }
    for(unsigned i=0;i<ECO2_AGENTS;i++){
        Eco2Agent *a=&s->a[i];a->energy=(uint16_t)(a->energy*(255u-depth)/255u);
        if(a->alive)a->call=(uint16_t)min_u(4096u,a->call+depth*8u);
    }
}
int eco2_seed(Eco2 *s,unsigned species){
    if(species>2u)return 0;
    unsigned p=0;for(unsigned q=1;q<ECO2_PATCHES;q++)if(s->resource[q]>s->resource[p])p=q;
    if(s->resource[p]<700u)return 0;
    for(unsigned i=0;i<ECO2_AGENTS;i++)if(!s->a[i].alive&&!s->a[i].envelope){
        s->resource[p]-=700u;spawn(s,i,p,species,rnd(s)%16u,700u);s->births++;census(s);return 1;
    }
    return 0;
}
static void kill(Eco2 *s,Eco2Agent *a){
    if(!a->alive)return;
    a->alive=0;a->call=0;s->deaths++;
    s->detritus[a->patch]=(uint16_t)min_u(ECO2_CAP,s->detritus[a->patch]+200u);
}
static unsigned prey_score(const Eco2 *s,unsigned patch){
    unsigned score=0;for(unsigned i=0;i<ECO2_AGENTS;i++)if(s->a[i].alive&&s->a[i].patch==patch&&s->a[i].species<2u)score+=s->a[i].energy;
    return score;
}
static void tick(Eco2 *s){
    s->ticks++;census(s);
    for(unsigned p=0;p<ECO2_PATCHES;p++){
        unsigned season=(s->ticks/250u+p+s->scene)%4u;
        unsigned sun=6u+s->fertility/5u;
        if(season==0u)sun*=2u;
        if(season==2u)sun/=2u;
        if(season==3u)sun=2u+s->fertility/32u;
        unsigned reclaimed=min_u(s->detritus[p],2u+s->memory[p]/512u);
        s->detritus[p]=(uint16_t)(s->detritus[p]-reclaimed);
        s->resource[p]=(uint16_t)min_u(ECO2_CAP,s->resource[p]+sun+reclaimed);
        if(s->memory[p])s->memory[p]--;
    }
    for(unsigned k=0;k<ECO2_AGENTS;k++){
        unsigned i=(k+s->ticks)%ECO2_AGENTS;Eco2Agent *a=&s->a[i];if(!a->alive)continue;
        if(!a->energy){kill(s,a);continue;}
        unsigned p=a->patch;
        if((s->ticks+i)%17u==0u){
            unsigned best=p;
            for(unsigned q=0;q<ECO2_PATCHES;q++){
                unsigned value=a->species==2u?prey_score(s,q):s->resource[q]+s->memory[q]/4u;
                unsigned current=a->species==2u?prey_score(s,best):s->resource[best]+s->memory[best]/4u;
                if(value>current+240u)best=q;
            }
            if(best!=p){a->patch=(uint8_t)best;p=best;a->call=3000;s->moves++;}
        }
        if(a->species<2u){
            unsigned appetite=a->species==0u?30u+a->trait:16u+a->trait/2u;
            unsigned take=min_u(s->resource[p],appetite);s->resource[p]=(uint16_t)(s->resource[p]-take);
            a->energy=(uint16_t)min_u(ECO2_CAP,a->energy+take);s->consumed+=take;
            if(take>20u&&(s->ticks+i*7u)%(15u+a->species*8u)==0u)a->call=(uint16_t)min_u(4096u,a->call+1200u);
        }else if((s->ticks+i)%9u==0u&&s->predator){
            unsigned victim=ECO2_AGENTS;
            for(unsigned j=0;j<ECO2_AGENTS;j++)if(s->a[j].alive&&s->a[j].patch==p&&s->a[j].species<2u&&s->a[j].energy>160u){
                if(victim==ECO2_AGENTS||s->a[j].energy>s->a[victim].energy)victim=j;
            }
            if(victim<ECO2_AGENTS){
                Eco2Agent *b=&s->a[victim];unsigned take=min_u(32u+s->predator,b->energy/4u);
                b->energy=(uint16_t)(b->energy-take);a->energy=(uint16_t)min_u(ECO2_CAP,a->energy+take*4u/5u);
                s->detritus[p]=(uint16_t)min_u(ECO2_CAP,s->detritus[p]+take/5u);
                a->call=4096;b->call=(uint16_t)min_u(4096u,b->call+1000u);s->hunts++;
            }
        }
        unsigned cost=(a->species==2u?9u:20u)+s->pressure/(a->species==2u?24u:10u);
        a->energy=(uint16_t)(a->energy>cost?a->energy-cost:0u);
        if(a->age<65535u)a->age++;
        if(!a->energy){kill(s,a);continue;}
        if(a->species==1u&&a->energy>300u&&s->symbiosis&&(s->ticks+i)%11u==0u){
            for(unsigned j=0;j<ECO2_AGENTS;j++){
                Eco2Agent *b=&s->a[j];
                if(b->alive&&b->species==0u&&b->patch==p){
                    unsigned gift=min_u(8u+s->symbiosis/8u,min_u(a->energy/10u,ECO2_CAP-b->energy));
                    if(gift){a->energy=(uint16_t)(a->energy-gift);b->energy=(uint16_t)(b->energy+gift);
                        s->resource[p]=(uint16_t)min_u(ECO2_CAP,s->resource[p]+gift);
                        s->memory[p]=(uint16_t)min_u(ECO2_CAP,s->memory[p]+gift);
                        a->call=1800;b->call=2200;s->symbioses++;}
                    break;
                }
            }
        }
        if(a->energy>900u&&(rnd(s)&255u)<s->sharing){
            for(unsigned j=0;j<ECO2_AGENTS;j++){
                Eco2Agent *b=&s->a[j];
                if(j!=i&&b->alive&&b->patch==p&&b->energy+250u<a->energy){
                    unsigned gift=min_u(60u,(a->energy-b->energy)/4u);a->energy=(uint16_t)(a->energy-gift);b->energy=(uint16_t)(b->energy+gift);
                    a->call=(uint16_t)min_u(4096u,a->call+180u);b->call=(uint16_t)min_u(4096u,b->call+360u);s->gifts++;break;
                }
            }
        }
        if(a->energy>2500u&&a->age>120u&&(s->ticks+i)%29u==0u){
            for(unsigned j=0;j<ECO2_AGENTS;j++)if(!s->a[j].alive&&!s->a[j].envelope){
                unsigned trait=(a->trait+15u+rnd(s)%3u)%16u;a->energy-=900u;
                spawn(s,j,p,a->species,trait,900u);s->births++;break;
            }
        }
        a->stress=(uint8_t)min_u(255u,s->pressure/2u+(ECO2_CAP-a->energy)/32u);
        unsigned index=(a->trait+s->harmony+(p==s->harmony?3u:0u))%16u;
        a->inc=pitches[index]>>(a->species==2u?1u:0u);
        a->call=(uint16_t)(a->call>120u?a->call-120u:0u);
    }
    census(s);
    if(!s->population[0]&&!s->population[1]&&!s->population[2])(void)eco2_seed(s,0);
}
static int32_t triangle(uint32_t phase){uint32_t q=phase>>16;return (int32_t)(q<32768u?q:65535u-q)*2-32767;}
void eco2_render(Eco2 *s,int16_t *out,size_t frames){
    for(size_t n=0;n<frames;n++){
        if(s->muted){out[n]=0;continue;}
        if(!s->countdown){tick(s);s->countdown=ECO2_TICK;}--s->countdown;
        int32_t mix=0;
        for(unsigned i=0;i<ECO2_AGENTS;i++){
            Eco2Agent *a=&s->a[i];
            unsigned target=a->alive?min_u(3200u,a->energy/4u+a->call*3u/4u):0u;
            unsigned env=a->envelope;
            if(env<target)env+=min_u(12u,target-env);else if(env>target)env-=min_u(12u,env-target);
            a->envelope=(uint16_t)env;a->phase+=a->inc;
            int32_t tri=triangle(a->phase),harm=triangle(a->phase*3u);
            int32_t wave=(tri*(255-(int32_t)a->stress)+harm*a->stress)/255;
            if(a->species==1u)wave=(wave+triangle(a->phase*2u))/2;
            if(a->species==2u)wave=(int32_t)((int64_t)wave*triangle(a->phase*5u)/32768);
            mix+=wave*(int32_t)env/32768;
        }
        s->dc_q8+=(mix*256-s->dc_q8)/2048;
        mix-=s->dc_q8/256;
        if(mix>30000)mix=30000;
        if(mix< -30000)mix=-30000;
        out[n]=(int16_t)mix;
    }
}
