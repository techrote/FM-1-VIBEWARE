/* Ecophon: standalone adaptive tending audition. Local host semantics only. */
#include "ecophon.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#define BLOCK 2400u
#define BLOCKS 480u

typedef struct { unsigned f,s,p,target; } Scene;
static const Scene scenes[]={{95,65,130,5},{30,25,210,3},{145,150,85,7},{180,90,115,4}};
typedef struct { int f,s,p; } Tending;
static int clamp(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
static int slew(int old,int target){return old+clamp(target-old,-8,8);}
static unsigned population(const Eco *e){unsigned n=0;for(unsigned i=0;i<ECO_AGENTS;++i)n+=e->a[i].alive!=0;return n;}
static unsigned resources(const Eco *e){unsigned n=0;for(unsigned i=0;i<ECO_PATCHES;++i)n+=e->resource[i];return n;}
/* Feedback reads the completed prior block, never future state. Strength 0
 * applies the authored scene exactly. No RNG, allocation or engine mutation. */
static void tend(Tending *t,const Eco *e,Scene q,unsigned strength,unsigned contraction){
    int deficit=(int)q.target-(int)population(e);
    int scarcity=clamp((1800-(int)(resources(e)/ECO_PATCHES))/16,-80,100);
    /* Scarcity during a contraction can be caused by surplus consumers.
     * Do not counteract the requested contraction with extra resources.
     * Scale the corrective bias with strength; the zero path stays exact. */
    int surplus=contraction && deficit<0;
    if(surplus)scarcity=0;
    int f=clamp((int)q.f+(deficit*22+scarcity-(surplus?85:0))*(int)strength/100,0,255);
    int s=clamp((int)q.s+(deficit*12+scarcity/2-(surplus?30:0))*(int)strength/100,0,255);
    int p=clamp((int)q.p+(-deficit*24-scarcity/2+(surplus?70:0))*(int)strength/100,0,255);
    t->f=strength?slew(t->f,f):f;
    t->s=strength?slew(t->s,s):s;
    t->p=strength?slew(t->p,p):p;
}
static int putle(FILE *f,uint32_t v,unsigned n){while(n--){if(fputc((int)(v&255u),f)==EOF)return 0;v>>=8;}return 1;}
static int tag(FILE *f,const char *s){return fwrite(s,1,4,f)==4;}
static int wav_header(FILE *f){uint32_t bytes=(BLOCKS+1)*BLOCK*2;
    return tag(f,"RIFF")&&putle(f,36+bytes,4)&&tag(f,"WAVE")&&tag(f,"fmt ")&&putle(f,16,4)&&putle(f,1,2)&&putle(f,1,2)&&putle(f,ECO_RATE,4)&&putle(f,ECO_RATE*2,4)&&putle(f,2,2)&&putle(f,16,2)&&tag(f,"data")&&putle(f,bytes,4);}
static int number(const char *s,unsigned max,unsigned *out){unsigned x=0;if(!*s)return 0;for(;*s;++s){if(*s<'0'||*s>'9')return 0;unsigned d=(unsigned)(*s-'0');if(d>max||x>(max-d)/10)return 0;x=x*10+d;}*out=x;return 1;}
static int render(FILE *f,unsigned strength,unsigned chunk,unsigned seed,unsigned preset,unsigned direct){
    Eco e;eco_reset(&e,seed,preset);Tending t={(int)scenes[0].f,(int)scenes[0].s,(int)scenes[0].p};
    if(!wav_header(f))return 0;
    puts("block,scene,target,prior_live,prior_resources,fertility,sharing,pressure,live,resources,births,deaths,gifts,moves,peak");
    for(unsigned b=0;b<=BLOCKS;++b){
        unsigned prior=population(&e),res=resources(&e),si=b/120;if(si>3)si=3;
        Scene q=scenes[si];
        if(b==BLOCKS)eco_mute(&e,1);
        else if(direct){t=(Tending){(int)q.f,(int)q.s,(int)q.p};}
        else tend(&t,&e,q,strength,si==3);
        eco_controls(&e,(unsigned)t.f,(unsigned)t.s,(unsigned)t.p,0);
        int16_t pcm[BLOCK];for(unsigned i=0;i<BLOCK;){unsigned n=BLOCK-i;if(n>chunk)n=chunk;eco_render(&e,pcm+i,n);i+=n;}
        unsigned peak=0;for(unsigned i=0;i<BLOCK;++i){int v=pcm[i];unsigned a=(unsigned)(v<0?-v:v);if(a>peak)peak=a;if(!putle(f,(uint16_t)v,2))return 0;}
        if((b==BLOCKS&&peak)||population(&e)>ECO_AGENTS||resources(&e)>ECO_PATCHES*ECO_CAP)return 0;
        if(printf("%u,%u,%u,%u,%u,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u\n",b,si,q.target,prior,res,t.f,t.s,t.p,population(&e),resources(&e),e.births,e.deaths,e.gifts,e.moves,peak)<0)return 0;
    }return fflush(stdout)==0;
}
int main(int argc,char **argv){
    unsigned strength,chunk,seed,preset,direct;
    if(argc!=7||!number(argv[2],100,&strength)||!number(argv[3],BLOCK,&chunk)||!chunk||!number(argv[4],UINT32_MAX,&seed)||!number(argv[5],2,&preset)||!number(argv[6],1,&direct)||(direct&&strength)){
        fprintf(stderr,"usage: adaptive_tending fresh.wav strength(0..100) chunk(1..2400) seed preset(0..2) direct_baseline(0..1)\n");return 2;}
    FILE *f=fopen(argv[1],"wbx");if(!f)return 2;
    int ok=render(f,strength,chunk,seed,preset,direct);if(fclose(f)!=0)ok=0;if(!ok)remove(argv[1]);return ok?0:1;
}
