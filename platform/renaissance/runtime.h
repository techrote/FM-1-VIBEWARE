#ifndef VIBEWARE_RENAISSANCE_RUNTIME_H
#define VIBEWARE_RENAISSANCE_RUNTIME_H
#include "engine.h"
#include "../emulator/rate.h"
enum {REN_CAPACITY=16,REN_NOTE=1,REN_RELEASE,REN_PANIC,REN_SCENE,REN_PARAMETER,
      REN_DELTA,REN_PLAY,REN_NEXT_SCENE,REN_FREEZE,REN_PERTURB,REN_RECORD,REN_RECALL,REN_RESET};
typedef struct {uint8_t kind,a,b,origin;int16_t delta;} RenEvent;
typedef struct {
 RenEngine engine;VwRate rate;RenEvent events[REN_CAPACITY];
 volatile uint32_t read,write,panic_pending;
 uint32_t overflows,rejected,processed,peak;
 uint8_t ready;
} RenRuntime;
/* Main-side submit runs inside the target's bounded irq_save/irq_restore
 * exclusion. Audio is sole engine owner. No rendering occurs in that lock. */
static inline int ren_valid(RenEvent e){
 switch(e.kind){
 case REN_NOTE:return e.a<=127u&&e.b<=127u&&e.origin<=1u;
 case REN_RELEASE:return e.a<=127u;
 case REN_SCENE:return e.a<REN_SCENES;
 case REN_PARAMETER:return e.a<3u&&e.b<=127u;
 case REN_DELTA:return e.a<3u&&e.delta>=-127&&e.delta<=127;
 case REN_FREEZE:return e.a<=2u;
 case REN_RECALL:return REN_KIND==3&&e.a<=2u;
 case REN_RECORD:return REN_KIND==3;
 case REN_PANIC:case REN_PLAY:case REN_NEXT_SCENE:case REN_PERTURB:case REN_RESET:return 1;
 default:return 0;
 }
}
static inline int ren_submit(RenRuntime*r,RenEvent e){
 if(!ren_valid(e)){++r->rejected;return 0;}
 if(e.kind==REN_PANIC){
  r->read=r->write;r->panic_pending=1;return 1;
 }
 uint32_t w=r->write;
 if(w-r->read>=REN_CAPACITY){
  ++r->overflows;r->read=w;r->panic_pending=1;return 0;
 }
 r->events[w%REN_CAPACITY]=e;
 r->write=w+1u;return 1;
}
static inline void ren_prepare(RenRuntime*r){
 if(!r->ready){ren_init(&r->engine);vw_rate_clear(&r->rate);r->ready=1;}
}
static inline void ren_apply(RenRuntime*r,RenEvent e){
 RenEngine*s=&r->engine;
 switch(e.kind){
 case REN_NOTE:if(ren_note(s,e.a,e.b,e.origin))vw_rate_clear(&r->rate);break;
 case REN_RELEASE:ren_release(s,e.a);break;
 case REN_SCENE:ren_scene(s,e.a);break;
 case REN_NEXT_SCENE:ren_scene(s,s->scene+1u);break;
 case REN_PARAMETER:s->macro[e.a]=e.b;ren_macro_changed(s,e.a);break;
 case REN_DELTA:{
  int value=(int)s->macro[e.a]+e.delta;
  s->macro[e.a]=(uint8_t)(value<0?0:value>127?127:value);ren_macro_changed(s,e.a);break;
 }
 case REN_PLAY:if(ren_note(s,s->note,s->velocity,0))vw_rate_clear(&r->rate);break;
 case REN_FREEZE:ren_freeze(s,e.a==2u?!s->frozen:e.a);break;
 case REN_PERTURB:ren_perturb(s);break;
 case REN_RESET:ren_init(s);vw_rate_clear(&r->rate);break;
#if REN_KIND==3
 case REN_RECORD:orbit2_record(&s->core);s->recalling=0;break;
 case REN_RECALL:{
  unsigned on=e.a==2u?!s->recalling:e.a;
  if(orbit2_recall(&s->core,on))s->recalling=(uint8_t)on;else ++r->rejected;
  break;
 }
#endif
 default:++r->rejected;break;
 }
 ++r->processed;
}
static inline void ren_boundary(RenRuntime*r){
 ren_prepare(r);
 if(r->panic_pending){
  ren_panic(&r->engine);vw_rate_clear(&r->rate);r->panic_pending=0;
  /* Preserve an observable muted callback. Newer admitted notes wait for the
   * next callback; pre-panic commands were already discarded at submission. */
  return;
 }
 /* Each callback admits at most the fixed queue capacity, even if producers
  * become more numerous in a later adapter. Current target is single-core. */
 for(unsigned n=0;n<REN_CAPACITY&&r->read!=r->write;++n){
  uint32_t at=r->read;RenEvent e=r->events[at%REN_CAPACITY];r->read=at+1u;ren_apply(r,e);
 }
}
static inline void ren_audio(RenRuntime*r,int32_t*out,uint32_t frames){
 if(!frames)return; /* A zero-length call cannot consume the panic barrier. */
 ren_boundary(r);r->peak=0;
 for(uint32_t i=0;i<frames;++i){
  int32_t v=vw_rate_step(&r->rate,ren_next,&r->engine);
  unsigned a=(unsigned)(v<0?-v:v);if(a>r->peak)r->peak=a;
  out[2u*i]+=v;out[2u*i+1u]+=v;
 }
}
#endif
