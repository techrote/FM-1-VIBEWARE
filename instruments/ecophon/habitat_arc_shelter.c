/* Experimental host-only Shelter Arc comparison. Original score/core unchanged.
 * cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c habitat_arc_shelter.c -o shelter
 * shelter [seed preset output-prefix]; no args: development + holdout scan.
 */
#include "habitat_arc.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { unsigned peak, quiet, longest, empty, minimum, final, recovery; uint64_t energy; } Stat;
static void shelter_controls(Eco *e,const EcoArc *a,unsigned n) {
    const uint8_t base[]={180,200,40}, shelter[]={48,32,195}, recovery[]={255,220,0};
    const uint8_t *from,*to; unsigned step;
    if(n<=40u){from=a->origin;to=base;step=n;}
    else if(n<=80u){from=base;to=shelter;step=n-40u;}
    else if(n<=120u){from=to=shelter;step=40u;}
    else if(n<=160u){from=shelter;to=recovery;step=n-120u;}
    else {from=to=recovery;step=40u;}
    eco_controls(e,eco_arc_mix(from[0],to[0],step),eco_arc_mix(from[1],to[1],step),eco_arc_mix(from[2],to[2],step),0);
}
static void die(const char *s){fprintf(stderr,"%s\n",s);exit(1);}
static void le(FILE *f,uint32_t v,unsigned n){while(n--){if(fputc((int)(v&255u),f)==EOF)die("write failed");v>>=8;}}
static FILE *wav(const char *prefix,const char *arm){
    if(!prefix)return NULL;
    char path[4096];int n=snprintf(path,sizeof path,"%s-%s.wav",prefix,arm);
    if(n<0||(size_t)n>=sizeof path)die("path too long");
    FILE *f=fopen(path,"wb");if(!f)die("open failed");
    const uint32_t bytes=2u*ECO_ARC_FRAMES*ECO_ARC_BLOCKS;
    if(fwrite("RIFF",1,4,f)!=4)die("write failed");
    le(f,36u+bytes,4);
    if(fwrite("WAVEfmt ",1,8,f)!=8)die("write failed");
    le(f,16,4);le(f,1,2);le(f,1,2);le(f,ECO_RATE,4);le(f,ECO_RATE*2u,4);le(f,2,2);le(f,16,2);
    if(fwrite("data",1,4,f)!=4)die("write failed");
    le(f,bytes,4);return f;
}
static void stats(Stat *s,const Eco *e,const int16_t *pcm,unsigned n,FILE *f){
    unsigned living=0;uint64_t en=0;
    for(unsigned i=0;i<ECO_AGENTS;i++){living+=e->a[i].alive;assert(e->a[i].energy<=ECO_CAP&&e->a[i].envelope<=3000);}
    for(unsigned i=0;i<ECO_PATCHES;i++)assert(e->resource[i]<=ECO_CAP);
    assert(living==5u+e->births-e->deaths&&living<=ECO_AGENTS&&e->ticks==n*10u);
    for(unsigned i=0;i<ECO_ARC_FRAMES;i++){int32_t v=pcm[i];unsigned a=(unsigned)(v<0?-v:v);assert(a<=24000);if(a>s->peak)s->peak=a;en+=(uint64_t)(v*v);if(f)le(f,(uint16_t)v,2);}
    s->energy+=en;s->quiet=en<=UINT64_C(1024)*ECO_ARC_FRAMES?s->quiet+1u:0u;
    if(s->quiet>s->longest)s->longest=s->quiet;
    s->empty+=living==0;s->final=living;if(n>40u&&n<=160u&&living<s->minimum)s->minimum=living;
    if(n>120u&&living>=3u&&!s->recovery)s->recovery=n;
}
static void pair(uint32_t seed,unsigned preset,const char *prefix,unsigned holdout){
    Eco e[3];EcoArc a[2]={{0}};Stat s[2]={{0}};int16_t pcm[3][ECO_ARC_FRAMES];unsigned diff=0;
    FILE *f[2]={wav(prefix,"original"),wav(prefix,"shelter")};s[0].minimum=s[1].minimum=ECO_AGENTS;
    for(unsigned i=0;i<3;i++)eco_reset(&e[i],seed,preset);
    for(unsigned i=0;i<2;i++)assert(eco_arc_arm(&a[i],&e[i]));
    for(unsigned n=1;n<=ECO_ARC_BLOCKS;n++){
        eco_arc_render(&a[0],&e[0],pcm[0],ECO_ARC_FRAMES);
        shelter_controls(&e[1],&a[1],n);shelter_controls(&e[2],&a[1],n);
        eco_render(&e[1],pcm[1],ECO_ARC_FRAMES);
        for(unsigned off=0;off<ECO_ARC_FRAMES;){unsigned count=1u+(off+n*17u)%317u;if(count>ECO_ARC_FRAMES-off)count=ECO_ARC_FRAMES-off;eco_render(&e[2],pcm[2]+off,count);off+=count;}
        assert(!memcmp(pcm[1],pcm[2],sizeof pcm[1])&&!memcmp(&e[1],&e[2],sizeof(Eco)));
        if(n<=40u)assert(!memcmp(pcm[0],pcm[1],sizeof pcm[0])&&!memcmp(&e[0],&e[1],sizeof(Eco)));
        else for(unsigned k=0;k<ECO_ARC_FRAMES;k++)diff+=pcm[0][k]!=pcm[1][k];
        for(unsigned i=0;i<2;i++)stats(&s[i],&e[i],pcm[i],n,f[i]);
    }
    assert(diff&&s[0].energy&&s[1].energy&&!a[0].active&&a[0].completed==240u);
    for(unsigned i=0;i<3;i++){assert(e[i].fertility==255&&e[i].sharing==220&&e[i].pressure==0);eco_mute(&e[i],1);eco_render(&e[i],pcm[i],ECO_ARC_FRAMES);for(unsigned k=0;k<ECO_ARC_FRAMES;k++)assert(!pcm[i][k]);}
    for(unsigned i=0;i<2;i++)if(f[i]&&fclose(f[i]))die("close failed");
    printf("%u,%lu,%u,%u",holdout,(unsigned long)seed,preset,diff);
    for(unsigned i=0;i<2;i++)printf(",%u,%u,%u,%u,%u,%u",s[i].longest,s[i].empty,s[i].minimum,s[i].final,s[i].recovery,s[i].peak);
    putchar('\n');
}
static uint32_t number(const char *s,uint32_t max){char *end;errno=0;if(!*s||strspn(s,"0123456789")!=strlen(s))die("invalid decimal");unsigned long v=strtoul(s,&end,10);if(errno||*end||v>max)die("argument out of range");return (uint32_t)v;}
int main(int argc,char **argv){
    const uint32_t development[]={1,2,3,17,42,99,255,65535,UINT32_MAX},holdout[]={4,7,11,23,57,101,257,1009,8191,65536,123456789,4000000001u};
    if(argc!=1&&argc!=4)die("usage: shelter [seed preset output-prefix]");
    puts("holdout,seed,preset,different_frames,original_quiet,original_empty,original_min,original_final,original_recovery,original_peak,shelter_quiet,shelter_empty,shelter_min,shelter_final,shelter_recovery,shelter_peak");
    if(argc==4)pair(number(argv[1],UINT32_MAX),number(argv[2],2),argv[3],0);
    else for(unsigned p=0;p<3;p++){for(unsigned i=0;i<sizeof development/sizeof *development;i++)pair(development[i],p,NULL,0);for(unsigned i=0;i<sizeof holdout/sizeof *holdout;i++)pair(holdout[i],p,NULL,1);}
    return 0;
}
