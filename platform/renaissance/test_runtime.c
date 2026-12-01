/* Independent observable contracts for each actual Renaissance core adapter. */
#include "runtime.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#ifdef NDEBUG
#error Runtime witnesses require assertions
#endif
static uint32_t trace=2166136261u;
static uint64_t checked_frames;
static unsigned observed_peak,sounding_frames;
static RenEvent event(unsigned kind,unsigned a,unsigned b){
 RenEvent e;memset(&e,0,sizeof e);e.kind=(uint8_t)kind;e.a=(uint8_t)a;e.b=(uint8_t)b;return e;
}
static void submit(RenRuntime*r,unsigned kind,unsigned a,unsigned b){assert(ren_submit(r,event(kind,a,b)));}
static void render(RenRuntime*r,int32_t*out,unsigned frames){
 memset(out,0,(size_t)frames*2u*sizeof *out);ren_audio(r,out,frames);
 for(unsigned i=0;i<frames;i++){
  int32_t v=out[2u*i];assert(v==out[2u*i+1u]);assert(v>=-32768&&v<=32767);
  unsigned mag=(unsigned)(v<0?-v:v);if(mag>observed_peak)observed_peak=mag;
  sounding_frames+=v!=0;trace=(trace^(uint16_t)v)*16777619u;
 }checked_frames+=frames;
}
static unsigned sound(const int32_t*p,unsigned n){unsigned a=0;for(unsigned i=0;i<n;i++)a+=p[2u*i]!=0;return a;}
static void silent(const int32_t*p,unsigned n){for(unsigned i=0;i<n*2u;i++)assert(!p[i]);}
static void play(RenRuntime*r){
 memset(r,0,sizeof *r);submit(r,REN_NOTE,48,100);
 int32_t p[8192];render(r,p,4096);assert(sound(p,4096)>0);
}
static void partition_and_mix(void){
 RenRuntime a,b;memset(&a,0,sizeof a);memset(&b,0,sizeof b);int32_t x[8192],y[8192];
 render(&a,x,257);silent(x,257);render(&b,y,257);silent(y,257);
 for(unsigned epoch=0;epoch<80;epoch++){
  if(epoch%13u==0){submit(&a,REN_NOTE,36u+epoch%37u,70u+epoch%58u);submit(&b,REN_NOTE,36u+epoch%37u,70u+epoch%58u);}
  if(epoch%7u==0){submit(&a,REN_SCENE,epoch%REN_SCENES,0);submit(&b,REN_SCENE,epoch%REN_SCENES,0);}
  for(unsigned p=0;p<3;p++){submit(&a,REN_PARAMETER,p,(epoch*31u+p*47u)%128u);submit(&b,REN_PARAMETER,p,(epoch*31u+p*47u)%128u);}
  render(&a,x,4096);unsigned offset=0;
  while(offset<4096u){unsigned n=1u+(offset*17u+epoch*29u)%251u;if(n>4096u-offset)n=4096u-offset;render(&b,y+offset*2u,n);offset+=n;}
  assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a.engine,&b.engine,sizeof a.engine));assert(!memcmp(&a.rate,&b.rate,sizeof a.rate));
 }
 RenRuntime additive=a;render(&a,x,257);
 for(unsigned i=0;i<257;i++){y[2u*i]=12345;y[2u*i+1u]=-6789;}
 ren_audio(&additive,y,257);
 for(unsigned i=0;i<257;i++){assert(y[2u*i]-12345==x[2u*i]);assert(y[2u*i+1u]+6789==x[2u*i+1u]);}
}
static void rejected_inputs(void){
 RenRuntime a,b;play(&a);b=a;
 RenEvent invalid[]={{250,0,0,0,0},{REN_NOTE,255,80,0,0},{REN_NOTE,48,255,0,0},
 {REN_NOTE,48,100,2,0},{REN_RELEASE,255,0,0,0},{REN_SCENE,255,0,0,0},
 {REN_PARAMETER,3,64,0,0},{REN_PARAMETER,0,255,0,0},{REN_DELTA,0,0,0,INT16_MAX},{REN_FREEZE,3,0,0,0}};
 for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];i++)assert(!ren_submit(&a,invalid[i]));
 int32_t x[4096],y[4096];render(&a,x,2048);render(&b,y,2048);
 assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a.engine,&b.engine,sizeof a.engine));
 assert(a.rejected==b.rejected+sizeof invalid/sizeof invalid[0]);
 /* A different note's release cannot affect a held voice or its rate phase. */
 submit(&a,REN_RELEASE,70,0);render(&a,x,2048);render(&b,y,2048);assert(!memcmp(x,y,sizeof x));
#if REN_KIND==1
 /* Ignored remote starts preserve actual panel PCM, including rational cache. */
 for(unsigned i=0;i<37;i++){
  RenEvent remote=event(REN_NOTE,48,100);remote.origin=1;assert(ren_submit(&a,remote));
  render(&a,x,113);render(&b,y,113);assert(!memcmp(x,y,113u*2u*sizeof *x));
  assert(!memcmp(&a.engine,&b.engine,sizeof a.engine));assert(!memcmp(&a.rate,&b.rate,sizeof a.rate));
 }
#endif
}
static void panic_priority(void){
 int32_t p[8192];
 for(unsigned overflow=0;overflow<2;overflow++){
  RenRuntime r;play(&r);
  for(unsigned i=0;i<REN_CAPACITY;i++)submit(&r,REN_NOTE,40u+i,100);
  if(overflow){assert(!ren_submit(&r,event(REN_PARAMETER,0,127)));assert(r.overflows==1);}
  else assert(ren_submit(&r,event(REN_PANIC,0,0)));
  /* Non-performance edits after the cutoff cannot resurrect stale notes. */
  submit(&r,REN_SCENE,REN_SCENES-1u,0);submit(&r,REN_PARAMETER,0,127);submit(&r,REN_PARAMETER,1,127);submit(&r,REN_FREEZE,0,0);
  render(&r,p,4096);silent(p,4096);assert(!ren_active(&r.engine));
  for(unsigned i=0;i<12;i++){render(&r,p,257);silent(p,257);}
  submit(&r,REN_NOTE,48,100);render(&r,p,4096);assert(sound(p,4096)>0);
  submit(&r,REN_PANIC,0,0);render(&r,p,1);silent(p,1);render(&r,p,4096);silent(p,4096);
 }
}
static void scenes_notes_bursts(void){
 int32_t p[4096];RenRuntime r;memset(&r,0,sizeof r);
 for(unsigned scene=0;scene<REN_SCENES;scene++){
  submit(&r,REN_RESET,0,0);submit(&r,REN_SCENE,scene,0);submit(&r,REN_NOTE,48,100);render(&r,p,2048);
  submit(&r,REN_NOTE,48,80);render(&r,p,2048);assert(sound(p,2048)>0);
  submit(&r,REN_NOTE,48,0);render(&r,p,2048);
#if REN_KIND==0 || REN_KIND==3 || REN_KIND==4 || REN_KIND==5
  assert(!r.engine.gate);
#endif
  submit(&r,REN_PANIC,0,0);render(&r,p,2048);silent(p,2048);
  submit(&r,REN_NEXT_SCENE,0,0);render(&r,p,127);silent(p,127);assert(r.engine.scene==(scene+1u)%REN_SCENES);
 }
 for(unsigned batch=0;batch<1000;batch++){
  for(unsigned c=0;c<3;c++)submit(&r,REN_PARAMETER,c,(batch*73u+c*31u)%128u);
  RenEvent delta=event(REN_DELTA,batch%3u,0);delta.delta=(int16_t)(batch%2u?127:-127);assert(ren_submit(&r,delta));
  if(batch%23u==0)submit(&r,REN_SCENE,batch%REN_SCENES,0);
  if(batch%31u==0)submit(&r,REN_NOTE,36u+batch%49u,1u+batch%127u);
  if(batch%37u==0)submit(&r,REN_RELEASE,36u+batch%49u,0);
  render(&r,p,97);for(unsigned c=0;c<3;c++)assert(r.engine.macro[c]<=127u);
 }
 assert(!r.overflows);submit(&r,REN_RESET,0,0);render(&r,p,2048);silent(p,2048);
}
static void counter_wrap(void){
 RenRuntime a,b;play(&a);b=a;a.read=a.write=0;b.read=b.write=UINT32_MAX-7u;
 int32_t x[514],y[514];
 for(unsigned batch=0;batch<5;batch++){
  for(unsigned i=0;i<12;i++){
   RenEvent e=i%4u==0?event(REN_NOTE,44u+i,80):event(REN_PARAMETER,i%3u,(i*23u+batch)%128u);
   assert(ren_submit(&a,e));assert(ren_submit(&b,e));
  }
  render(&a,x,257);render(&b,y,257);assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a.engine,&b.engine,sizeof a.engine));
 }
 assert(!a.overflows&&!b.overflows);
}
static void fresh_after_panic_barrier(void){
 int32_t p[8192];
 for(unsigned overflow=0;overflow<2;overflow++){
  RenRuntime r;play(&r);
  if(overflow){
   for(unsigned i=0;i<REN_CAPACITY;i++)submit(&r,REN_NOTE,40u+i,100);
   assert(!ren_submit(&r,event(REN_PARAMETER,0,127)));
  }else submit(&r,REN_PANIC,0,0);
  /* Fresh intent survives, but cannot erase the audible stop observation. */
  submit(&r,REN_NOTE,50,100);
  render(&r,p,0);
  render(&r,p,4096);silent(p,4096);assert(!ren_active(&r.engine));
  render(&r,p,4096);assert(sound(p,4096)>0);
 }
}
static void macro_isolation(void){
#if REN_KIND==1 || REN_KIND==2
 int32_t p[2];RenRuntime r;
 for(unsigned scene=0;scene<REN_SCENES;scene++)for(unsigned index=0;index<3u;index++){
  memset(&r,0,sizeof r);submit(&r,REN_SCENE,scene,0);render(&r,p,1);
#if REN_KIND==1
  unsigned bpm=r.engine.core.bpm,migration=r.engine.core.migration;int gravity=r.engine.core.gravity;
  submit(&r,REN_PARAMETER,index,127);render(&r,p,1);
  if(index!=0u)assert(r.engine.core.bpm==bpm);
  if(index!=1u)assert(r.engine.core.gravity==gravity);
  if(index!=2u)assert(r.engine.core.migration==migration);
#else
  unsigned fertility=r.engine.core.fertility,sharing=r.engine.core.sharing,pressure=r.engine.core.pressure;
  submit(&r,REN_PARAMETER,index,127);render(&r,p,1);
  if(index!=0u)assert(r.engine.core.fertility==fertility);
  if(index!=1u)assert(r.engine.core.sharing==sharing);
  if(index!=2u)assert(r.engine.core.pressure==pressure);
#endif
 }
#endif
}
static void foundry_freeze_parity(void){
#if REN_KIND==4 || REN_KIND==5
 RenRuntime r;play(&r);int32_t p[8192];
 submit(&r,REN_FREEZE,1,0);render(&r,p,1);assert(r.engine.frozen&&r.engine.core.frozen);
 submit(&r,REN_NOTE,55,100);render(&r,p,4096);
 assert(!r.engine.frozen&&!r.engine.core.frozen);assert(sound(p,4096)>0);
 /* A first GLO toggle after retrigger must actually freeze the core. */
 submit(&r,REN_FREEZE,2,0);render(&r,p,1);assert(r.engine.frozen&&r.engine.core.frozen);
 submit(&r,REN_PANIC,0,0);render(&r,p,257);silent(p,257);
 assert(!r.engine.frozen&&!r.engine.core.frozen);
 submit(&r,REN_FREEZE,2,0);render(&r,p,257);silent(p,257);
 assert(r.engine.frozen&&r.engine.core.frozen);
#endif
}
static void xeno_scene_mode_parity(void){
#if REN_KIND==0
 RenRuntime r;play(&r);int32_t p[8192];
 for(unsigned scene=0;scene<REN_SCENES;scene++){
  submit(&r,REN_SCENE,scene,0);render(&r,p,1);
  unsigned scene_bow=r.engine.core.bow_target;
  assert(r.engine.frozen==(scene_bow!=0u));
  /* The first GLO toggle acts on the scene's actual configured contact. */
  submit(&r,REN_FREEZE,2,0);render(&r,p,1);
  assert(r.engine.frozen==(scene_bow==0u));
  assert(r.engine.core.bow_target==(scene_bow?0u:100u));
  unsigned bow=r.engine.core.bow_target,mode=r.engine.frozen;
  submit(&r,REN_PANIC,0,0);render(&r,p,257);silent(p,257);
  assert(!r.engine.core.held&&!r.engine.core.contact);
  assert(r.engine.core.bow_target==bow&&r.engine.frozen==mode);
  submit(&r,REN_NOTE,48,100);render(&r,p,4096);
  assert(sound(p,4096)>0);
  assert(r.engine.core.bow_target==bow&&r.engine.frozen==mode);
 }
#endif
}
int main(void){
 partition_and_mix();rejected_inputs();panic_priority();scenes_notes_bursts();counter_wrap();fresh_after_panic_barrier();macro_isolation();foundry_freeze_parity();xeno_scene_mode_parity();assert(sounding_frames>10000);
 printf("runtime PASS kind=%d name=%s bytes=%zu frames=%llu sounding=%u peak=%u hash=%08x\n",REN_KIND,REN_NAME,sizeof(RenRuntime),(unsigned long long)checked_frames,sounding_frames,observed_peak,trace);
 return 0;
}
