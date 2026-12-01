#include "eco_m2.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static void bounds(const Eco2 *s){
 unsigned pop[3]={0,0,0};
 for(unsigned p=0;p<ECO2_PATCHES;p++)assert(s->resource[p]<=ECO2_CAP&&s->detritus[p]<=ECO2_CAP&&s->memory[p]<=ECO2_CAP);
 for(unsigned i=0;i<ECO2_AGENTS;i++){
  const Eco2Agent *a=&s->a[i];
  assert(a->patch<ECO2_PATCHES&&a->species<3u&&a->trait<16u&&a->alive<=1u);
  assert(a->energy<=ECO2_CAP&&a->envelope<=3200u&&a->call<=4096u);
  if(a->alive)pop[a->species]++;
 }
 for(unsigned i=0;i<3u;i++)assert(pop[i]==s->population[i]);
 assert(s->countdown<ECO2_TICK&&s->harmony<4u);
}
int main(void){
 uint32_t hash=2166136261u;unsigned peak=0,nonzero=0,births=0,hunts=0,symbioses=0,deaths=0,moves=0;
 int16_t x[257],y[257];
 for(unsigned scene=0;scene<ECO2_SCENES;scene++){
  for(unsigned seed=1;seed<=3u;seed++){
   Eco2 a,b;eco2_reset(&a,seed,scene);b=a;
   Eco2 saved=a;assert(!eco2_scene(&a,UINT_MAX));assert(!eco2_intervene(&a,UINT_MAX,1));assert(!eco2_intervene(&a,0,UINT_MAX));assert(!eco2_seed(&a,3));assert(!memcmp(&a,&saved,sizeof a));
   for(unsigned block=0;block<2400u;block++){
    if(block==400u){eco2_catastrophe(&a,220);eco2_catastrophe(&b,220);}
    if(block==800u){assert(eco2_scene(&a,0));assert(eco2_scene(&b,0));}
    if(block%191u==0u){assert(eco2_intervene(&a,block%4u,1300));assert(eco2_intervene(&b,block%4u,1300));}
    if(block%347u==0u){int aa=eco2_seed(&a,block%3u),bb=eco2_seed(&b,block%3u);assert(aa==bb);}
    if(block==1600u){eco2_controls(&a,UINT_MAX,UINT_MAX,UINT_MAX);eco2_controls(&b,UINT_MAX,UINT_MAX,UINT_MAX);}
    eco2_render(&a,x,257);eco2_render(&b,y,3);eco2_render(&b,y+3,117);eco2_render(&b,y+120,137);
    assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a,&b,sizeof a));bounds(&a);
    for(unsigned i=0;i<257;i++){unsigned mag=(unsigned)(x[i]<0?-x[i]:x[i]);if(mag>peak)peak=mag;nonzero+=x[i]!=0;hash=(hash^(uint16_t)x[i])*16777619u;}
   }
   births+=a.births;hunts+=a.hunts;symbioses+=a.symbioses;deaths+=a.deaths;moves+=a.moves;
   eco2_panic(&a);saved=a;eco2_render(&a,x,257);assert(!memcmp(&a,&saved,sizeof a));for(unsigned i=0;i<257;i++)assert(!x[i]);
   eco2_mute(&a,0);eco2_render(&a,x,257);bounds(&a);
  }
 }
 /* Interactions have a causal effect on both populations and audio. */
 Eco2 coupled,ablated;eco2_reset(&coupled,42,1);ablated=coupled;ablated.predator=0;ablated.symbiosis=0;
 unsigned contrast=0;
 for(unsigned i=0;i<1200u;i++){eco2_render(&coupled,x,257);eco2_render(&ablated,y,257);contrast+=memcmp(x,y,sizeof x)!=0;}
 assert(coupled.hunts>0u&&ablated.hunts==0u&&contrast>100u);
 /* Full catastrophe may extinguish all voices, but funded recolonisation works. */
 Eco2 recovering;eco2_reset(&recovering,7,0);eco2_catastrophe(&recovering,UINT_MAX);
 for(unsigned i=0;i<600u;i++)eco2_render(&recovering,x,257);
 assert(recovering.births>0u);
 assert(nonzero>100000u&&peak<30000u&&births>0u&&hunts>0u&&symbioses>0u&&deaths>0u&&moves>0u);
 printf("eco2 PASS state=%zu frames=%u peak=%u nonzero=%u births=%u deaths=%u hunts=%u symbioses=%u moves=%u contrast=%u hash=%08x\n",sizeof coupled,18u*2400u*257u,peak,nonzero,births,deaths,hunts,symbioses,moves,contrast,hash);
 return 0;
}
