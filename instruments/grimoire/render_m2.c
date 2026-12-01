#include "orbit.h"
#include "orbit_m2.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
/* Host-only actual-core audition. Raw gain; no normalization. */
enum{N=12u*ORBIT2_RATE};
static void le(FILE*f,uint32_t v,unsigned n){while(n--){fputc((int)(v&255u),f);v>>=8;}}
static FILE*wav(const char*d,const char*n){
 char p[1024];int z=snprintf(p,sizeof p,"%s/%s",d,n);assert(z>0&&(unsigned)z<sizeof p);
 FILE*f=fopen(p,"wb");assert(f);fwrite("RIFF",1,4,f);le(f,36u+N*2u,4);
 fwrite("WAVEfmt ",1,8,f);le(f,16,4);le(f,1,2);le(f,1,2);le(f,24000,4);
 le(f,48000,4);le(f,2,2);le(f,16,2);fwrite("data",1,4,f);le(f,N*2u,4);return f;
}
static void render(const char*d,unsigned kind,unsigned scene){
 char name[96];if(kind==0)snprintf(name,sizeof name,"grimoire-donor-matched-gsharp2.wav");
 else if(kind==1)snprintf(name,sizeof name,"grimoire-m2-matched-gsharp2.wav");
 else snprintf(name,sizeof name,"grimoire-m2-scene-%u.wav",scene);
 FILE*f=wav(d,name);Orbit old;Orbit2 s;orbit_reset(&old,0);orbit_xy(&old,48,70);
 orbit2_reset(&s,scene);unsigned g=s.controls[0],e=s.controls[1],m=s.controls[2];
 unsigned peak=0,rail=0,active=0,delta=0;int previous=0;int64_t sum=0;
 /* Donor x48 selects lattice index8, G#2; Orbit2 receives MIDI44. */
 assert(48u*23u/127u==8u);
 for(unsigned i=0;i<N;++i){
  if(i==0||(kind<2&&i==5u*24000u)){orbit_gate(&old,1);orbit2_note(&s,44,127);}
  if(kind<2&&(i==4u*24000u||i==9u*24000u)){orbit_gate(&old,0);orbit2_release(&s);}
  if(kind==2){
   if(i==2u*24000u)orbit2_perturb(&s,85);
   if(i==3u*24000u)orbit2_record(&s);
   if(i==5u*24000u){assert(s.memory_count==32u);assert(orbit2_recall(&s,1));}
   if(i==6u*24000u)orbit2_freeze(&s,1);
   if(i==7u*24000u)orbit2_perturb(&s,40);
   if(i==8u*24000u)orbit2_freeze(&s,0);
   if(i==9u*24000u){assert(orbit2_recall(&s,0));orbit2_controls(&s,g,e+32u,m);}
   if(i==10u*24000u)orbit2_release(&s);
  }
  if(i==276000u){orbit_panic(&old);orbit2_panic(&s);}
  int16_t v=0;if(kind)orbit2_render(&s,&v,1);else orbit_render(&old,&v,1);
  unsigned a=(unsigned)(v<0?-v:v);int diff=(int)v-previous;unsigned step=(unsigned)(diff<0?-diff:diff);
  previous=v;sum+=v;active+=v!=0;if(a>peak)peak=a;if(step>delta)delta=step;
  rail+=a==(kind?24000u:28000u);assert(a<=(kind?24000u:28000u));
  if(i>=276000u)assert(!v);
  le(f,(uint16_t)v,2);
 }
 assert(active>24000u&&peak>100u);assert(!ferror(f));assert(fclose(f)==0);
 printf("%s,frames=%u,peak=%u,mean=%.6f,max_delta=%u,limiter_samples=%u,collisions=%u,captures=%u,revolutions=%u,memory=%u\n",
 name,(unsigned)N,peak,(double)sum/N,delta,rail,s.collisions,s.captures,s.revolutions,(unsigned)s.memory_count);
}
int main(int argc,char**argv){
 if(argc!=2){fputs("usage: render_m2 EXISTING_OUTPUT_DIRECTORY\n",stderr);return 2;}
 render(argv[1],0,0);render(argv[1],1,0);
 for(unsigned s=0;s<6;++s)render(argv[1],2,s);
 puts("GRIMOIRE_AUDITION_PASS 8x12s raw gain; G#2; exact0.5s panic tails. Native only.");return 0;
}
