#include "xeno.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
static const unsigned patches[6][4]={{0,54,0,100},{0,115,92,12},{1,48,24,65},{2,105,0,100},{2,127,42,14},{3,118,9,80}};
static int16_t pcm[XENO_RATE];
static void setup(Xeno*s,unsigned p){xeno_reset(s,42,patches[p][0]);xeno_controls(s,patches[p][1],patches[p][2],patches[p][3]);}
static void segment(Xeno*s,FILE*f,unsigned frames){while(frames){unsigned n=frames>128?128:frames;xeno_render(s,pcm,n);assert(fwrite(pcm,sizeof *pcm,n,f)==n);frames-=n;}}
int main(int argc,char**argv){if(argc!=2)return 2; for(unsigned p=0;p<6;p++){
    char path[256];snprintf(path,sizeof path,"%s/patch%u.raw",argv[1],p);FILE*f=fopen(path,"wb");assert(f);Xeno s;setup(&s,p);
    const unsigned notes[]={48,55,60,67,36,72},vel[]={50,80,115,90,125,65};
    for(unsigned n=0;n<6;n++){xeno_strike(&s,notes[n],vel[n]);segment(&s,f,XENO_RATE*(n%2?2:3)/5);xeno_release(&s);segment(&s,f,XENO_RATE/10);}
    xeno_panic(&s);segment(&s,f,XENO_RATE/2);fclose(f);
    clock_t start=clock();unsigned long checksum=0;for(unsigned i=0;i<80;i++){setup(&s,p);xeno_strike(&s,60,100);xeno_render(&s,pcm,XENO_RATE);checksum+=(unsigned)(pcm[i]+32768);}
    printf("%u %.6f %lu\n",p,(double)(clock()-start)/CLOCKS_PER_SEC,checksum);
}return 0;}
