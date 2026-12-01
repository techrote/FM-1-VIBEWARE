#include "chrono_m2.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static uint64_t separation(const Chrono2 *s){
 uint64_t sum=0;for(unsigned i=0;i<CM2_LANES;i++){
  int32_t d=(int32_t)s->lane[i].clock-(int32_t)s->lane[(i+1u)%CM2_LANES].clock;
  if(d<0)d=-d;
  if(d>(int32_t)(CM2_CYCLE/2u))d=(int32_t)CM2_CYCLE-d;
  sum+=(uint32_t)d;
 }return sum;
}
static void bounds(const Chrono2 *s){
 assert(s->master<CM2_CYCLE&&s->countdown<128u);
 assert(s->tempo_q8>=40u*256u&&s->tempo_q8<=220u*256u);
 for(unsigned i=0;i<CM2_LANES;i++){
  const CM2Lane *l=&s->lane[i];assert(l->clock<CM2_CYCLE);
  assert(l->length>=1u&&l->length<=16u&&l->step<l->length);
  assert(l->mask<(1u<<l->length)&&l->env<=24000u&&l->target_env<=24000u);
  assert(s->rate_q8[i]>=20u*256u&&s->rate_q8[i]<=220u*256u);
 }
}
int main(void){
 uint32_t hash=2166136261u;unsigned sounding=0,peak=0,migrations=0;int16_t x[257],y[257];
 for(unsigned scene=0;scene<CM2_SCENES;scene++){
  Chrono2 a,b;cm2_reset(&a,42,scene);b=a;Chrono2 saved=a;
  assert(!cm2_controls(&a,UINT_MAX,0,1));assert(!cm2_relationship(&a,INT_MIN,0,0));
  assert(!cm2_scene(&a,UINT_MAX));assert(!cm2_perturb(&a,0,INT_MAX));assert(!memcmp(&a,&saved,sizeof a));
  assert(cm2_transport(&a,0,0)==1);assert(cm2_transport(&b,0,0)==1);
  saved=a;assert(cm2_transport(&a,1,0)==3);assert(cm2_transport(&a,1,1)==3);assert(cm2_transport(&a,2,1)==3);assert(!memcmp(&a,&saved,sizeof a));
  for(unsigned block=0;block<1800;block++){
   if(block%71u==0){int amt=(int)(block%201u)-100;assert(cm2_perturb(&a,block%3u,amt));assert(cm2_perturb(&b,block%3u,amt));}
   if(block%109u==0){
    unsigned tempo=40u+block%181u;int g=(int)(block%201u)-100;
    assert(cm2_controls(&a,tempo,(int)(block%121u)-60,block%101u));assert(cm2_controls(&b,tempo,(int)(block%121u)-60,block%101u));
    assert(cm2_relationship(&a,g,block%101u,100));assert(cm2_relationship(&b,g,block%101u,100));
   }
   if(block%137u==0){cm2_freeze(&a,1);cm2_freeze(&b,1);}
   if(block%137u==7){cm2_freeze(&a,0);cm2_freeze(&b,0);}
   cm2_render(&a,x,257);cm2_render(&b,y,7);cm2_render(&b,y+7,113);cm2_render(&b,y+120,137);
   assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a,&b,sizeof a));bounds(&a);
   for(unsigned i=0;i<257;i++){unsigned mag=(unsigned)(x[i]<0?-x[i]:x[i]);if(mag>peak)peak=mag;sounding+=x[i]!=0;hash=(hash^(uint16_t)x[i])*16777619u;}
  }
  migrations+=a.migrations;cm2_panic(&a);cm2_render(&a,x,257);for(unsigned i=0;i<257;i++)assert(!x[i]);assert(!a.owner&&!a.playing);
 }
 Chrono2 attract,repel;cm2_reset(&attract,1,0);(void)cm2_controls(&attract,120,0,0);(void)cm2_relationship(&attract,100,0,0);cm2_start(&attract);
 for(unsigned i=0;i<3;i++)attract.lane[i].clock=CM2_CYCLE*i/5u;
 repel=attract;(void)cm2_relationship(&repel,-100,0,0);
 for(unsigned i=0;i<1200;i++){cm2_render(&attract,x,257);cm2_render(&repel,y,257);}
 uint64_t close=separation(&attract),far=separation(&repel);assert(close<far/2u);
 cm2_freeze(&attract,1);Chrono2 frozen=attract;cm2_render(&attract,x,257);
 assert(attract.master==frozen.master);for(unsigned i=0;i<3;i++)assert(attract.lane[i].clock==frozen.lane[i].clock);
 assert(sounding>100000&&peak<24000&&migrations>0);
 printf("chrono2 PASS state=%zu frames=%u peak=%u nonzero=%u migrations=%u attraction=%llu repulsion=%llu hash=%08x\n",sizeof attract,6u*1800u*257u,peak,sounding,migrations,(unsigned long long)close,(unsigned long long)far,hash);
 return 0;
}
