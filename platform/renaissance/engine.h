#ifndef VIBEWARE_RENAISSANCE_ENGINE_H
#define VIBEWARE_RENAISSANCE_ENGINE_H
#include <stdint.h>
#include <stddef.h>
#ifndef REN_KIND
#error Define REN_KIND 0..7
#endif
#if REN_KIND==0
#include "../../instruments/xenoresonator/xeno_m2.h"
typedef Xeno2 RenCore;
#define REN_NAME "XENO MATTER"
#define REN_LABELS "K1 ENERGY K2 DECAY K3 BOND"
#define REN_EXTRA "GLO BOW / EDIT STRIKE"
#define REN_SCENES 6u
#elif REN_KIND==1
#include "../../instruments/chronomorph/chrono_m2.h"
typedef Chrono2 RenCore;
#define REN_NAME "CHRONO GRAVITY"
#define REN_LABELS "K1 TEMPO K2 GRAVITY K3 MIGRATE"
#define REN_EXTRA "GLO FREEZE / EDIT PERTURB"
#define REN_SCENES 6u
#elif REN_KIND==2
#include "../../instruments/ecophon/eco_m2.h"
typedef Eco2 RenCore;
#define REN_NAME "ECOPHON HABITAT"
#define REN_LABELS "K1 FERTILE K2 SHARE K3 PRESS"
#define REN_EXTRA "GLO PAUSE / EDIT INTERVENE"
#define REN_SCENES 6u
#elif REN_KIND==3
#include "../../instruments/grimoire/orbit_m2.h"
typedef Orbit2 RenCore;
#define REN_NAME "GRIMOIRE ORBIT2"
#define REN_LABELS "K1 GRAVITY K2 ECCEN K3 MEMORY"
#define REN_EXTRA "GLO FREEZE / REC / SEQ RECALL"
#define REN_SCENES 6u
#elif REN_KIND==4
#include "../../instruments/ferrophase/ferrophase.h"
typedef Ferro RenCore;
#define REN_NAME "FERROPHASE"
#define REN_LABELS "K1 FIELD K2 MEMORY K3 DISORDER"
#define REN_EXTRA "GLO FREEZE / EDIT PERTURB"
#define REN_SCENES 6u
#elif REN_KIND==5
#include "../../instruments/reservoir/reservoir.h"
typedef Reservoir RenCore;
#define REN_NAME "RESERVOIR"
#define REN_LABELS "K1 PRESS K2 VALVES K3 MEMORY"
#define REN_EXTRA "GLO FREEZE / EDIT INJECT"
#define REN_SCENES 6u
#elif REN_KIND==6
#include "../../instruments/voxform/mouth.h"
typedef VfMouth RenCore;
#define REN_NAME "VOXFORM MOUTH"
#define REN_LABELS "K1 MOUTH K2 BREATH K3 LEGATO"
#define REN_EXTRA "GLO REPEAT / EDIT REPHRASE"
#define REN_SCENES 4u
#elif REN_KIND==7
#include "../../instruments/chimeravox/renaissance.h"
typedef CvRenaissance RenCore;
#define REN_NAME "CHIMERAVOX R"
#define REN_LABELS "K1 IDENTITY K2 MOUTH K3 LINK"
#define REN_EXTRA "GLO FREEZE / EDIT EXCHANGE"
#define REN_SCENES 4u
#else
#error Invalid REN_KIND
#endif
typedef struct {RenCore core;uint8_t macro[3],scene,note,velocity,gate,frozen,recalling;} RenEngine;
static inline unsigned ren_clip7(unsigned v){return v>127u?127u:v;}
static inline unsigned ren_note_value(unsigned n){
 unsigned high=REN_KIND==4||REN_KIND==5?72u:84u;
 return n<36u?36u:n>high?high:n;
}
#if REN_KIND>=6
/* Statically planned original phrases: no parsing or planning in audio. */
static const vf_plan ren_phrases[4]={
 {.segments={{VF_PH_M,0,0,80},{VF_PH_AA,2,0,180},{VF_PH_IY,1,0,160},{VF_PH_UW,1,0,180},
 {VF_PH_OW,2,0,160},{VF_PH_SIL,0,0,100},{VF_PH_SH,0,0,70},{VF_PH_EH,1,0,140},
 {VF_PH_L,0,0,70},{VF_PH_OW,2,0,190}},.count=10},
 {.segments={{VF_PH_AA,1,0,1000},{VF_PH_IY,1,7,1000},{VF_PH_UW,1,0,1000},{VF_PH_SIL,0,0,120}},.count=4},
 {.segments={{VF_PH_S,0,0,120},{VF_PH_IH,1,0,160},{VF_PH_SH,0,0,130},{VF_PH_AO,2,5,180},
 {VF_PH_HH,0,0,140},{VF_PH_UW,1,0,170},{VF_PH_SIL,0,0,120}},.count=7},
 {.segments={{VF_PH_M,0,0,100},{VF_PH_OW,1,0,180},{VF_PH_N,0,0,80},{VF_PH_IY,2,7,180},
 {VF_PH_L,0,0,100},{VF_PH_AA,1,4,220},{VF_PH_R,0,0,100},{VF_PH_UW,2,0,240}},.count=8}
};
#endif

static inline void ren_controls(RenEngine*s){
 unsigned a=s->macro[0],b=s->macro[1],c=s->macro[2];
#if REN_KIND==0
 xeno2_controls(&s->core,a,b,c);
#elif REN_KIND==1
 (void)cm2_controls(&s->core,40u+a*180u/127u,s->core.warp,s->core.variation);
 (void)cm2_relationship(&s->core,(int)(b*200u/127u)-100,s->core.inertia,c*100u/127u);
#elif REN_KIND==2
 eco2_controls(&s->core,a*255u/127u,b*255u/127u,c*255u/127u);
#elif REN_KIND==3
 orbit2_controls(&s->core,a,b,c);
#elif REN_KIND==4
 ferro_controls(&s->core,a,b,c);
#elif REN_KIND==5
 reservoir_controls(&s->core,a,b,c);
#elif REN_KIND==6
 VmControls v={s->note,100,(uint8_t)(a*255u/127u),(uint8_t)(b*255u/127u),170,(uint8_t)(c*255u/127u)};
 (void)vm_controls(&s->core,v);
#elif REN_KIND==7
 CvrControls v={s->note,100,(uint8_t)(b*255u/127u),(uint8_t)(a*255u/127u),
 (uint8_t)(c*255u/127u),12,(uint8_t)(s->velocity*255u/127u)};
 (void)cvr_controls(&s->core,v);
#endif
}
/* Preserve untouched native-resolution scene controls when one macro moves. */
static inline void ren_macro_changed(RenEngine*s,unsigned index){
#if REN_KIND==1
 if(index==0u)(void)cm2_controls(&s->core,40u+s->macro[0]*180u/127u,s->core.warp,s->core.variation);
 else (void)cm2_relationship(&s->core,index==1u?(int)(s->macro[1]*200u/127u)-100:s->core.gravity,
     s->core.inertia,index==2u?s->macro[2]*100u/127u:s->core.migration);
#elif REN_KIND==2
 eco2_controls(&s->core,index==0u?s->macro[0]*255u/127u:s->core.fertility,
     index==1u?s->macro[1]*255u/127u:s->core.sharing,
     index==2u?s->macro[2]*255u/127u:s->core.pressure);
#else
 (void)index;ren_controls(s);
#endif
}

static inline void ren_read_macros(RenEngine*s){
#if REN_KIND==0
 s->macro[0]=s->core.energy_target;s->macro[1]=(uint8_t)(127u-s->core.damping_target);s->macro[2]=s->core.coupling_target;
#elif REN_KIND==1
 s->macro[0]=(uint8_t)((s->core.bpm-40u)*127u/180u);
 s->macro[1]=(uint8_t)(((int)s->core.gravity+100)*127/200);s->macro[2]=(uint8_t)(s->core.migration*127u/100u);
#elif REN_KIND==2
 s->macro[0]=(uint8_t)(s->core.fertility*127u/255u);s->macro[1]=(uint8_t)(s->core.sharing*127u/255u);s->macro[2]=(uint8_t)(s->core.pressure*127u/255u);
#elif REN_KIND==3
 for(unsigned i=0;i<3u;++i)s->macro[i]=s->core.controls[i];
#elif REN_KIND==4 || REN_KIND==5
 for(unsigned i=0;i<3u;++i)s->macro[i]=s->core.target[i];
#elif REN_KIND==6
 s->macro[0]=64;s->macro[1]=6;s->macro[2]=80;
#elif REN_KIND==7
 s->macro[0]=64;s->macro[1]=64;s->macro[2]=64;
#endif
}
static inline void ren_init(RenEngine*s){
 s->scene=0;s->note=48;s->velocity=100;s->gate=s->frozen=s->recalling=0;
#if REN_KIND==0
 xeno2_reset(&s->core,0x13579bdu,0);
#elif REN_KIND==1
 cm2_reset(&s->core,0x13579bdu,0);
#elif REN_KIND==2
 eco2_reset(&s->core,0x13579bdu,0);eco2_panic(&s->core);
#elif REN_KIND==3
 orbit2_reset(&s->core,0);
#elif REN_KIND==4
 ferro_reset(&s->core,0x13579bdu,0);
#elif REN_KIND==5
 reservoir_reset(&s->core,0x13579bdu,0);
#elif REN_KIND==6
 vm_init(&s->core,0x13579bdu);
#elif REN_KIND==7
 cvr_init(&s->core,0x13579bdu);
#endif
 ren_read_macros(s);
}
static inline void ren_panic(RenEngine*s){
 s->gate=0;s->recalling=0;
#if REN_KIND==0
 xeno2_panic(&s->core);
#elif REN_KIND==1
 cm2_panic(&s->core);s->frozen=0;
#elif REN_KIND==2
 eco2_panic(&s->core);
#elif REN_KIND==3
 orbit2_panic(&s->core);
#elif REN_KIND==4
 ferro_panic(&s->core);s->frozen=0;
#elif REN_KIND==5
 reservoir_panic(&s->core);s->frozen=0;
#elif REN_KIND==6
 vm_panic(&s->core);
#elif REN_KIND==7
 cvr_panic(&s->core);
#endif
}
static inline void ren_scene(RenEngine*s,unsigned scene){
 s->scene=(uint8_t)(scene%REN_SCENES);
#if REN_KIND==0
 (void)xeno2_scene(&s->core,s->scene);
 s->frozen=(uint8_t)(s->core.bow_target!=0u);
#elif REN_KIND==1
 (void)cm2_scene(&s->core,s->scene);
#elif REN_KIND==2
 (void)eco2_scene(&s->core,s->scene);
#elif REN_KIND==3
 orbit2_scene(&s->core,s->scene);
#elif REN_KIND==4
 ferro_scene(&s->core,s->scene);
#elif REN_KIND==5
 reservoir_scene(&s->core,s->scene);
#elif REN_KIND==6
 (void)vm_mode(&s->core,s->scene==2u?0u:1u);
#elif REN_KIND==7
 (void)cvr_scene(&s->core,s->scene);
#endif
#if REN_KIND<6
 ren_read_macros(s);
#endif
}
static inline void ren_release(RenEngine*s,unsigned note){
 if(ren_note_value(note)!=s->note)return;
#if REN_KIND==0
 xeno2_release(&s->core);s->gate=0;
#elif REN_KIND==3
 orbit2_release(&s->core);s->gate=0;
#elif REN_KIND==4
 ferro_note_off(&s->core,s->note);s->gate=0;
#elif REN_KIND==5
 reservoir_note_off(&s->core,s->note);s->gate=0;
#else
 /* Generative clocks/ecology and one-shot phrases require explicit STOP. */
 (void)s;
#endif
}

static inline int ren_note(RenEngine*s,unsigned note,unsigned velocity,unsigned remote){
 if(!velocity){ren_release(s,note);return 0;}
#if REN_KIND==1
 unsigned admitted=cm2_transport(&s->core,remote?1u:0u,0);
 if(admitted!=1u)return 0;
#endif
 s->note=(uint8_t)ren_note_value(note);s->velocity=(uint8_t)ren_clip7(velocity);
#if REN_KIND==0
 xeno2_strike(&s->core,s->note,s->velocity);
#elif REN_KIND==1
 (void)cm2_perturb(&s->core,s->note%3u,(int)s->velocity*100/127-50);
#elif REN_KIND==2
 if(!s->frozen)eco2_mute(&s->core,0);
 (void)eco2_intervene(&s->core,s->note%4u,256u+s->velocity*24u);
#elif REN_KIND==3
 orbit2_note(&s->core,s->note,s->velocity);
#elif REN_KIND==4
 ferro_note_on(&s->core,s->note,s->velocity);s->frozen=0;
#elif REN_KIND==5
 reservoir_note_on(&s->core,s->note,s->velocity);s->frozen=0;
#elif REN_KIND==6
 vm_panic(&s->core);ren_controls(s);(void)vm_start(&s->core,&ren_phrases[s->scene]);
#elif REN_KIND==7
 cvr_panic(&s->core);ren_controls(s);(void)cvr_start(&s->core,&ren_phrases[s->scene]);
#endif
 (void)remote;s->gate=1;return 1;
}
static inline void ren_freeze(RenEngine*s,unsigned on){
 s->frozen=(uint8_t)(on!=0);
#if REN_KIND==0
 xeno2_object(&s->core,s->core.position_target,s->core.preparation_target,on?100u:0u,s->core.morph_target);
#elif REN_KIND==1
 cm2_freeze(&s->core,on);
#elif REN_KIND==2
 eco2_mute(&s->core,on||!s->gate);
#elif REN_KIND==3
 orbit2_freeze(&s->core,on);
#elif REN_KIND==4
 ferro_freeze(&s->core,on);
#elif REN_KIND==5
 reservoir_freeze(&s->core,on);
#elif REN_KIND==6
 (void)vm_repeat(&s->core,on);
#elif REN_KIND==7
 (void)cvr_freeze(&s->core,on);
#endif
}
static inline void ren_perturb(RenEngine*s){
#if REN_KIND==0
 xeno2_strike(&s->core,s->note,90);s->gate=1;
#elif REN_KIND==1
 (void)cm2_perturb(&s->core,s->note%3u,60);
#elif REN_KIND==2
 (void)eco2_intervene(&s->core,s->note%4u,2500u);
#elif REN_KIND==3
 orbit2_perturb(&s->core,85);
#elif REN_KIND==4
 ferro_perturb(&s->core,100);s->gate=1;
#elif REN_KIND==5
 reservoir_perturb(&s->core,100);s->gate=1;
#elif REN_KIND==6
 ren_note(s,s->note,s->velocity,0);
#elif REN_KIND==7
 cvr_perturb(&s->core);
#endif
}
static inline unsigned ren_active(const RenEngine*s){
#if REN_KIND==6
 return (unsigned)vm_busy(&s->core);
#elif REN_KIND==7
 return (unsigned)cvr_busy(&s->core);
#else
 return s->gate;
#endif
}
static inline int16_t ren_next(void*ctx){
 RenEngine*s=(RenEngine*)ctx;int16_t v=0;
#if REN_KIND==0
 xeno2_render(&s->core,&v,1);
#elif REN_KIND==1
 cm2_render(&s->core,&v,1);
#elif REN_KIND==2
 eco2_render(&s->core,&v,1);
#elif REN_KIND==3
 orbit2_render(&s->core,&v,1);
#elif REN_KIND==4
 ferro_render(&s->core,&v,1);
#elif REN_KIND==5
 reservoir_render(&s->core,&v,1);
#elif REN_KIND==6
 v=(int16_t)((int32_t)vm_next(&s->core)*s->velocity/127);
#elif REN_KIND==7
 v=cvr_next(&s->core);
#endif
 return v;
}
#endif
