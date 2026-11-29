/* Consumer regression: idle journey completion must not depend on callback
 * partition; real FM-1 audio boundary at 44100 Hz, exact instrument engine. */
#include "xeno_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define IDLE 50000u
#define SOUND 44100u
static int32_t pcm[3][2*IDLE];
static unsigned long long comparisons, differences;
static uint32_t trace=2166136261u;
static void event(XenoPanelQueue *q,XenoPanelEvent e){assert(xeno_panel_submit(q,&e));}
static void render(XenoPanelQueue *q,XenoPanelRuntime *r,unsigned arm,unsigned n){
    memset(pcm[arm],0,sizeof pcm[arm]);
    for(unsigned i=0;i<n;){unsigned block=arm==0?n:arm==1?128u:256u;
        if(block>n-i)block=n-i;
        xeno_panel_boundary(q,r,pcm[arm]+2*i,block);i+=block;}
}
static void compare(unsigned n){
    for(unsigned a=1;a<3;++a)for(unsigned i=0;i<n;++i){
        differences+=(pcm[0][2*i]!=pcm[a][2*i]||pcm[0][2*i+1]!=pcm[a][2*i+1]);++comparisons;}
    for(unsigned i=0;i<2*n;++i){trace^=(uint32_t)pcm[0][i];trace*=16777619u;}
}
int main(void){
    XenoPanelRuntime r[3]={0};XenoPanelQueue q[3]={0};
    static const unsigned material[]={0,0,1,2,2,3},excitation[]={54,115,48,105,127,118};
    for(unsigned k=0;k<6;++k){
        for(unsigned a=0;a<3;++a){event(&q[a],(XenoPanelEvent){.flags=XP_SEQ});render(&q[a],&r[a],a,IDLE);
            assert(!r[a].playing&&!r[a].target.perf.morph.active);
            assert(r[a].target.core.material==material[k]&&r[a].target.core.excitation==excitation[k]);
            for(unsigned i=0;i<2*IDLE;++i)assert(!pcm[a][i]);}
        compare(IDLE);
        printf("journey %u idle phase/valid %u/%u %u/%u %u/%u\n",k,r[0].rate.phase,r[0].rate.valid,r[1].rate.phase,r[1].rate.valid,r[2].rate.phase,r[2].rate.valid);
        for(unsigned a=0;a<3;++a){event(&q[a],(XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=(uint8_t)(48+k)});render(&q[a],&r[a],a,SOUND);assert(r[a].playing);}
        compare(SOUND);
        for(unsigned a=0;a<3;++a){event(&q[a],(XenoPanelEvent){.flags=XP_HOME});render(&q[a],&r[a],a,256);assert(!r[a].playing&&!r[a].rate.valid&&!r[a].rate.phase);
            for(unsigned i=0;i<512;++i)assert(!pcm[a][i]);}
        compare(256);
    }
    printf("idle journeys: %llu comparisons, %llu different, trace %08x\n",comparisons,differences,trace);
    return differences?1:0;
}
