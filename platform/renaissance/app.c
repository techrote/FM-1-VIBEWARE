/* Eight separate compile-time selected firmware evaluators. No install claim. */
#include "engine.h"
#define APP_NAME REN_NAME
#include "platform.c"
#include "runtime.h"
#if BOARD_SMK37 || FS != 44100u
#error Renaissance requires the pinned FM-1 44.1 kHz target
#endif
static RenRuntime runtime;
volatile uint32_t target_audio_blocks,target_audio_max_ticks,target_audio_max_ticks_frames,target_audio_max_frames;
volatile uint32_t target_event_overflows,target_input_rejected,target_events_processed,target_audio_peak;
/* No rendering or platform I/O inside this bounded single-core exclusion. */
static void submit(RenEvent event){
 uint32_t flags=irq_save();(void)ren_submit(&runtime,event);irq_restore(flags);
}
static void command(unsigned kind,unsigned a,unsigned b,unsigned origin){
 RenEvent event={(uint8_t)kind,(uint8_t)a,(uint8_t)b,(uint8_t)origin,0};submit(event);
}
static void app_audio(int32_t*out,uint32_t count){
 uint32_t started=fm1_ticks();ren_audio(&runtime,out,count);
 target_event_overflows=runtime.overflows;target_input_rejected=runtime.rejected;
 target_events_processed=runtime.processed;
 if(runtime.peak>target_audio_peak)target_audio_peak=runtime.peak;
 uint32_t elapsed=fm1_ticks()-started;
 if(elapsed>target_audio_max_ticks){target_audio_max_ticks=elapsed;target_audio_max_ticks_frames=count;}
 if(count>target_audio_max_frames)target_audio_max_frames=count;
 ++target_audio_blocks;
}
static void encoder(unsigned index,int32_t delta){
 if(!delta)return;
 if(delta>127)delta=127;
 if(delta< -127)delta= -127;
 RenEvent e={REN_DELTA,(uint8_t)index,0,0,(int16_t)delta};submit(e);
}
static void decimal3(char*out,unsigned value){
 out[0]=(char)('0'+value/100u%10u);out[1]=(char)('0'+value/10u%10u);out[2]=(char)('0'+value%10u);
}
static void app_main(void){
 uint32_t prior=0,shown=UINT32_MAX;
 for(;;){
  platform_poll();
  uint32_t released,buttons=fm1_input_edges(&released),keys=fm1_in.notes;
  uint32_t down=(keys&~prior)|fm1_input_note_edges(),up=prior&~keys;prior=keys;
  for(unsigned k=0;k<27u;++k){
   if(down&(1u<<k))command(REN_NOTE,48u+k,100,0);
   if(up&(1u<<k))command(REN_RELEASE,48u+k,0,0);
  }
  uint8_t status,d1,d2;
  for(unsigned budget=0;budget<32u&&midi_get(&status,&d1,&d2);++budget){
   if(d1>127u||d2>127u)continue;
   unsigned type=status&0xf0u;
   if(type==0x90u)command(d2?REN_NOTE:REN_RELEASE,d1,d2,1);
   else if(type==0x80u)command(REN_RELEASE,d1,0,1);
   else if(type==0xc0u)command(REN_SCENE,d1%REN_SCENES,0,1);
   else if(type==0xb0u){
    if(d1>=16u&&d1<=18u)command(REN_PARAMETER,d1-16u,d2,1);
    else if(d1==64u)command(REN_FREEZE,d2>=64u,0,1);
    else if(d1==69u&&d2)command(REN_PERTURB,0,0,1);
    else if(d1==120u||d1==123u)command(REN_PANIC,0,0,1);
    else if(d1==121u)command(REN_RESET,0,0,1);
   }
  }

  encoder(0,fm1_enc_take(ENC_KNOB1));encoder(1,fm1_enc_take(ENC_KNOB2));encoder(2,fm1_enc_take(ENC_KNOB3));
  if(buttons&(1u<<BTN_SEL))command(REN_NEXT_SCENE,0,0,0);
  if(buttons&(1u<<BTN_GLO))command(REN_FREEZE,2,0,0);
  if(buttons&(1u<<BTN_EDIT))command(REN_PERTURB,0,0,0);
  if(buttons&(1u<<BTN_SEQ))command(REN_KIND==3?REN_RECALL:REN_PERTURB,2,0,0);
#if REN_KIND==3
  if(buttons&(1u<<BTN_REC))command(REN_RECORD,0,0,0);
#endif
  if(buttons&(1u<<BTN_ENV))command(REN_RESET,0,0,0);
  if(buttons&(1u<<BTN_PLAY))command(REN_PLAY,0,0,0);
  /* HOME wins over all other events in this panel scan, including note edges. */
  if(buttons&(1u<<BTN_HOME))command(REN_PANIC,0,0,0);
  uint8_t macro[3],scene,active,frozen;uint32_t overflows,rejected;
  uint32_t lock=irq_save();
  for(unsigned k=0;k<3u;++k)macro[k]=runtime.engine.macro[k];
  scene=runtime.engine.scene;active=(uint8_t)(runtime.ready&&ren_active(&runtime.engine));
  frozen=runtime.engine.frozen;overflows=runtime.overflows;rejected=runtime.rejected;
  irq_restore(lock);
  uint32_t display=macro[0]|((uint32_t)macro[1]<<7)|((uint32_t)macro[2]<<14)|
    ((uint32_t)scene<<21)|((uint32_t)active<<25)|((uint32_t)frozen<<26)|
    ((uint32_t)(overflows!=0)<<27)|((uint32_t)(rejected!=0)<<28);
  if(display!=shown){
   char controls[]="SCENE 1  A000 B000 C000";
   controls[6]=(char)('1'+scene);decimal3(controls+10,macro[0]);decimal3(controls+15,macro[1]);decimal3(controls+20,macro[2]);
   draw_text_box(0,8,240,&FONT_L,REN_NAME,C_WHITE,1);
   draw_text_box(0,53,240,&FONT_S,controls,C_WHITE,1);
   draw_text_box(0,88,240,&FONT_S,overflows?"INPUT FULL SEEN":rejected?"INPUT REFUSED SEEN":active?"PLAYING":"READY / PLAY OR KEY",C_WHITE,1);
   draw_text_box(0,120,240,&FONT_S,REN_LABELS,C_WHITE,1);
   draw_text_box(0,154,240,&FONT_S,REN_EXTRA,C_WHITE,1);
   draw_text_box(0,187,240,&FONT_S,frozen?"GLO MODE ON":"GLO MODE OFF",C_WHITE,1);
   draw_text_box(0,216,240,&FONT_S,"ENV RESTORE / HOME PANIC",C_WHITE,1);
   shown=display;
  }
 }
}
