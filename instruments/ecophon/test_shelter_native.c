/* Native audition score selector regression; no target or device claim. */
#include "ecophon.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void ecof_reset(uint32_t,unsigned);
void ecof_panic(void);
int ecof_step(unsigned,unsigned,unsigned,unsigned,int16_t *,uint32_t *);
int ecof_arc_start(void);
int ecof_arc_start_score(unsigned);
int ecof_arc_step(int16_t *,uint32_t *);
int ecof_memory_capture(unsigned);
int ecof_memory_recall(unsigned);
int ecof_memory_step(int16_t *,uint32_t *);
int ecof_memory_get(unsigned,uint8_t *);
#define N 2400u
#define W 56u
static int16_t pcm[N], expected[N];
static uint32_t snap[W], want[W];
static uint32_t digest=2166136261u;
static unsigned blocks;
static unsigned blend(unsigned a,unsigned b,unsigned n){return (a*(40u-n)+b*n)/40u;}
static void schedule(unsigned score,const unsigned *origin,unsigned n,unsigned *out){
    const unsigned base[]={180,200,40}, recovery[]={255,220,0};
    const unsigned drought[]={score?48u:0u,score?32u:0u,score?195u:255u};
    for(unsigned i=0;i<3;i++)out[i]=n<=40?blend(origin[i],base[i],n):n<=80?blend(base[i],drought[i],n-40):n<=120?drought[i]:n<=160?blend(drought[i],recovery[i],n-120):recovery[i];
}
static void check(void){
    assert(!memcmp(pcm,expected,sizeof pcm)&&!memcmp(snap,want,sizeof snap));
    for(unsigned i=0;i<N;i++){digest^=(uint16_t)pcm[i];digest*=16777619u;}
    blocks++;
}
static void direct(const unsigned *v,unsigned frozen){assert(ecof_step(v[0],v[1],v[2],frozen,pcm,snap)==W);}
static void scenario(unsigned preset,uint32_t seed,unsigned score,unsigned cut,unsigned switch_score){
    const unsigned origin[]={117,202,93}, manual[]={150,240,70};
    unsigned controls[481][3]; static int16_t audio[481][N]; static uint32_t states[481][W];
    unsigned k=0, current[3];
    ecof_reset(seed,preset);direct(origin,0);
    assert(score?ecof_arc_start_score(1):ecof_arc_start());
    for(unsigned arm=0;arm<1+switch_score;arm++){
        unsigned selected=arm?1u-score:score, limit=arm?240u:cut;
        memcpy(current,arm?controls[k-1]:origin,sizeof current);
        if(arm)assert(ecof_arc_start_score(selected));
        for(unsigned n=1;n<=limit;n++){
            if(n==12){assert(!ecof_arc_start_score(2));assert(!ecof_arc_step(NULL,snap));assert(!ecof_memory_step(pcm,snap));assert(ecof_memory_capture(0));uint8_t v[3];assert(ecof_memory_get(0,v));for(unsigned i=0;i<3;i++)assert(v[i]==controls[k-1][i]);}
            schedule(selected,current,n,controls[k]);
            assert(ecof_arc_step(pcm,snap)==(int)n);
            memcpy(audio[k],pcm,sizeof pcm);memcpy(states[k],snap,sizeof snap);k++;
        }
        if(limit==240)assert(!ecof_arc_step(pcm,snap));
    }
    direct(manual,0);assert(!ecof_arc_step(pcm,snap));
    memcpy(controls[k],manual,sizeof manual);memcpy(audio[k],pcm,sizeof pcm);memcpy(states[k],snap,sizeof snap);k++;
    ecof_reset(seed,preset);direct(origin,0);
    for(unsigned i=0;i<k;i++){direct(controls[i],0);memcpy(expected,audio[i],sizeof expected);memcpy(want,states[i],sizeof want);check();}
    assert(ecof_memory_capture(1));assert(ecof_arc_start_score(1));assert(ecof_arc_step(pcm,snap)==1);
    assert(ecof_memory_recall(1));assert(!ecof_arc_step(pcm,snap));assert(ecof_memory_step(pcm,snap)==W);
    assert(ecof_arc_start_score(1));direct(manual,1);assert(!ecof_arc_start_score(1));assert(!ecof_arc_step(pcm,snap));
    direct(manual,0);assert(ecof_arc_start_score(1));ecof_panic();assert(!ecof_arc_step(pcm,snap));assert(!ecof_arc_start_score(1));direct(manual,0);for(unsigned i=0;i<N;i++)assert(!pcm[i]);
    ecof_reset(seed,preset);assert(!ecof_arc_step(pcm,snap));assert(ecof_arc_start_score(1));ecof_reset(seed,3);assert(!ecof_arc_start_score(1));assert(!ecof_arc_step(pcm,snap));
}
int main(void){
    for(unsigned p=0;p<3;p++)for(unsigned i=0;i<2;i++)for(unsigned s=0;s<2;s++){
        uint32_t seed=i?991u:42u;scenario(p,seed,s,240,0);scenario(p,seed,s,73,1);
    }
    assert(blocks==6660u);printf("PASS native score selector: %u exact PCM/state blocks, trace %08x\n",blocks,digest);return 0;
}
