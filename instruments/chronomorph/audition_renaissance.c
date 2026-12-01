/* Actual-core matched performance renders for three Renaissance successors.
 * Builds against the preserved #56 cores and side-by-side M2 sources.
 * No audio normalisation, unrelated synthesizer or hardware claim. */
#include "../xenoresonator/xeno.h"
#include "../xenoresonator/xeno_m2.h"
#include "chrono.h"
#include "chrono_m2.h"
#include "../ecophon/ecophon.h"
#include "../ecophon/eco_m2.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BLOCK 240u
#define BLOCKS 1200u
#define FRAMES (BLOCK*BLOCKS)
static int le16(FILE *f,unsigned v){return fputc((int)(v&255u),f)!=EOF&&fputc((int)((v>>8)&255u),f)!=EOF;}
static int le32(FILE *f,uint32_t v){return le16(f,v&65535u)&&le16(f,v>>16);}
static int header(FILE *f){
 return fwrite("RIFF",1,4,f)==4&&le32(f,36u+FRAMES*2u)&&fwrite("WAVEfmt ",1,8,f)==8&&le32(f,16)&&le16(f,1)&&le16(f,1)&&le32(f,24000)&&le32(f,48000)&&le16(f,2)&&le16(f,16)&&fwrite("data",1,4,f)==4&&le32(f,FRAMES*2u);
}
static void old_drought(Eco *s,unsigned depth){
 /* Match the successor's integer removal exactly, including rounding. */
 for(unsigned p=0;p<ECO_PATCHES;p++){
  unsigned removed=s->resource[p]*depth/255u;
  s->resource[p]=(uint16_t)(s->resource[p]-removed);
 }
 for(unsigned i=0;i<ECO_AGENTS;i++)s->a[i].energy=(uint16_t)(s->a[i].energy*(255u-depth)/255u);
}
int main(int argc,char **argv){
 if(argc!=5){fprintf(stderr,"usage: audition_renaissance xeno|chrono|eco scene0..5 before|after output.wav\n");return 2;}
 int kind=!strcmp(argv[1],"xeno")?0:!strcmp(argv[1],"chrono")?1:!strcmp(argv[1],"eco")?2:-1;
 errno=0;char *end=NULL;unsigned long scene=strtoul(argv[2],&end,10);
 int after=!strcmp(argv[3],"after");
 if(kind<0||errno||!argv[2][0]||*end||scene>=6u||(!after&&strcmp(argv[3],"before"))){fprintf(stderr,"invalid instrument, scene or arm\n");return 2;}
 FILE *f=fopen(argv[4],"wb");if(!f){perror(argv[4]);return 1;}
 if(!header(f)){fclose(f);return 1;}
 Xeno old_x;Xeno2 new_x;cm_state old_c;Chrono2 new_c;Eco old_e;Eco2 new_e;
 static const unsigned material[6]={0,2,1,3,2,0};
 if(kind==0){
  xeno2_reset(&new_x,42,(unsigned)scene);xeno_reset(&old_x,42,material[scene]);
  xeno_controls(&old_x,new_x.excitation,new_x.damping,new_x.coupling);
 }else if(kind==1){
  cm2_reset(&new_c,42,(unsigned)scene);cm_reset(&old_c,42,(unsigned)scene%3u);
  (void)cm_controls(&old_c,new_c.bpm,new_c.warp,new_c.variation);cm_start(&old_c);cm2_start(&new_c);
 }else{
  eco2_reset(&new_e,42,(unsigned)scene);eco_reset(&old_e,42,(unsigned)scene%3u);
  eco_controls(&old_e,new_e.fertility,new_e.sharing,new_e.pressure,0);
 }
 int16_t pcm[BLOCK];int64_t sum=0,square=0;uint32_t hash=2166136261u;unsigned peak=0,nonzero=0,panic_nonzero=0;
 for(unsigned b=0;b<BLOCKS;b++){
  if(kind==0){
   if(b==0u||b==200u||b==400u||b==600u){
    const unsigned notes[4]={48,55,43,60},velocities[4]={100,64,127,90};unsigned k=b/200u;
    xeno_strike(&old_x,notes[k],velocities[k]);xeno2_strike(&new_x,notes[k],velocities[k]);
   }
   if(b==300u){xeno_controls(&old_x,80,7,80);xeno2_controls(&new_x,80,120,80);}
   if(b==800u){xeno_release(&old_x);xeno2_release(&new_x);}
   if(b==1100u){xeno_panic(&old_x);xeno2_panic(&new_x);}
   if(after)xeno2_render(&new_x,pcm,BLOCK);else xeno_render(&old_x,pcm,BLOCK);
  }else if(kind==1){
   if(b==400u){(void)cm_controls(&old_c,160,-38,28);(void)cm2_controls(&new_c,160,-38,28);}
   if(b==800u){(void)cm_controls(&old_c,88,40,16);(void)cm2_controls(&new_c,88,40,16);}
   if(b==1100u){cm_stop(&old_c);cm2_panic(&new_c);}
   if(after)cm2_render(&new_c,pcm,BLOCK);else cm_render(&old_c,pcm,BLOCK);
  }else{
   if(b==400u){old_drought(&old_e,180);eco2_catastrophe(&new_e,180);}
   if(b==700u){unsigned n=old_e.resource[2]+2000u;old_e.resource[2]=(uint16_t)(n>ECO_CAP?ECO_CAP:n);(void)eco2_intervene(&new_e,2,2000);}
   if(b==900u){eco_controls(&old_e,240,220,40,0);eco2_controls(&new_e,240,220,40);}
   if(b==1100u){eco_mute(&old_e,1);eco2_panic(&new_e);}
   if(after)eco2_render(&new_e,pcm,BLOCK);else eco_render(&old_e,pcm,BLOCK);
  }
  for(unsigned i=0;i<BLOCK;i++){
   int v=pcm[i];unsigned magnitude=(unsigned)(v<0?-v:v);if(magnitude>peak)peak=magnitude;
   nonzero+=v!=0;if(b>=1100u)panic_nonzero+=v!=0;sum+=v;square+=(int64_t)v*v;hash=(hash^(uint16_t)v)*16777619u;
   if(!le16(f,(uint16_t)v)){fclose(f);return 1;}
  }
 }
 if(fclose(f)){perror("close WAV");return 1;}
 printf("{\"instrument\":\"%s\",\"scene\":%lu,\"arm\":\"%s\",\"seed\":42,\"frames\":%u,\"rate\":24000,\"peak\":%u,\"rms\":%.6f,\"mean\":%.6f,\"nonzero\":%u,\"panic_nonzero\":%u,\"fnv\":\"%08x\"}\n",argv[1],scene,argv[3],FRAMES,peak,sqrt((double)square/FRAMES),(double)sum/FRAMES,nonzero,panic_nonzero,hash);
 return panic_nonzero?3:0;
}
