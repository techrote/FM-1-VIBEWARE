#include "xeno_m2.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static void bounds(const Xeno2 *s){
 for(unsigned m=0;m<XENO2_MODES;m++){
  assert(s->re[m]>=-65535&&s->re[m]<=65535);assert(s->im[m]>=-65535&&s->im[m]<=65535);
  assert(s->re_frac[m]>-256&&s->re_frac[m]<256);assert(s->im_frac[m]>-256&&s->im_frac[m]<256);
 }
 assert(s->memory<=4095&&s->countdown<64);assert(s->contact>=-320&&s->contact<=320);
}
int main(void){
 uint32_t hash=2166136261u;unsigned sounding=0,peak=0;
 for(unsigned scene=0;scene<XENO2_SCENES;scene++){
  Xeno2 a,b;xeno2_reset(&a,42,scene);b=a;int16_t x[257],y[257];
  Xeno2 unchanged=a;assert(!xeno2_scene(&a,XENO2_SCENES));assert(!memcmp(&a,&unchanged,sizeof a));
  for(unsigned block=0;block<1200;block++){
   if(block%97u==0){
    unsigned note=block%3u==0?UINT_MAX:36u+block%49u;
    xeno2_strike(&a,note,block%17u+90u);xeno2_strike(&b,note,block%17u+90u);
   }
   if(block%97u==70){xeno2_release(&a);xeno2_release(&b);}
   if(block%53u==0){
    unsigned e=block%2u?UINT_MAX:block%128u;
    xeno2_controls(&a,e,block%128u,127u);xeno2_controls(&b,e,block%128u,127u);
    xeno2_object(&a,block%128u,e,block%128u,block%128u);xeno2_object(&b,block%128u,e,block%128u,block%128u);
   }
   xeno2_render(&a,x,257);xeno2_render(&b,y,1);xeno2_render(&b,y+1,31);xeno2_render(&b,y+32,225);
   assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a,&b,sizeof a));bounds(&a);
   for(unsigned i=0;i<257;i++){unsigned mag=(unsigned)(x[i]<0?-x[i]:x[i]);if(mag>peak)peak=mag;sounding+=x[i]!=0;hash=(hash^(uint16_t)x[i])*16777619u;}
  }
  xeno2_panic(&a);xeno2_render(&a,x,257);for(unsigned i=0;i<257;i++)assert(x[i]==0);
 }
 Xeno2 a,b;xeno2_reset(&a,12,0);b=a;xeno2_object(&a,1,0,0,0);xeno2_object(&b,120,120,0,0);
 int16_t x[4096],y[4096];xeno2_render(&a,x,4096);xeno2_render(&b,y,4096);
 xeno2_strike(&a,51,110);xeno2_strike(&b,51,110);xeno2_render(&a,x,4096);xeno2_render(&b,y,4096);assert(memcmp(x,y,sizeof x));
 /* Sustained contact must remain audible after the initial strike decays. */
 for(unsigned scene=0;scene<XENO2_SCENES;scene++){
  Xeno2 tail;xeno2_reset(&tail,42,scene);xeno2_strike(&tail,48,100);
  int16_t samples[240];int64_t energy=0;
  for(unsigned block=0;block<1000u;block++){
   xeno2_render(&tail,samples,240);
   if(block>=800u)for(unsigned i=0;i<240;i++)energy+=(int64_t)samples[i]*samples[i];
  }
  if(tail.bow)assert(energy>48000LL*50*50);
  else assert(energy==0);
  xeno2_release(&tail);
  for(unsigned block=0;block<300u;block++)xeno2_render(&tail,samples,240);
  for(unsigned i=0;i<240;i++)assert(samples[i]==0);
 }
 assert(sounding>100000&&peak<30000);
 printf("xeno2 PASS state=%zu frames=%u peak=%u nonzero=%u hash=%08x\n",sizeof a,6u*1200u*257u,peak,sounding,hash);return 0;
}
