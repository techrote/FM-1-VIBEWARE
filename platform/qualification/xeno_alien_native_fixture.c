#include "xeno_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RATE 44100u
static int16_t pcm[RATE*45/10];
static void until(XenoPanelRuntime *r,XenoPanelQueue *q,unsigned *at,unsigned ms,unsigned block){
    unsigned end=ms*RATE/1000;
    while(*at<end){int32_t out[514]={0};unsigned n=end-*at;if(n>block)n=block;
        xeno_panel_boundary(q,r,out,n);
        for(unsigned i=0;i<n;i++){assert(out[2*i]==out[2*i+1]);assert(out[2*i]>=-32768&&out[2*i]<=32767);pcm[(*at)++]=(int16_t)out[2*i];}
    }
}
int main(int argc,char **argv){assert(argc==3);unsigned block=(unsigned)atoi(argv[1]);assert(block==1||block==257);unsigned c=(unsigned)atoi(argv[2]);assert(c<4);
    const unsigned notes[]={51,48,64,68},damps[]={0,0,6,6},coups[]={100,127,100,127};
    XenoPanelRuntime r={0};XenoPanelQueue q={0};unsigned at=0;
    until(&r,&q,&at,600,block);
    assert(xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_KEY,.note=(uint8_t)notes[c]}));
    for(unsigned t=800;t<=1400;t+=200){until(&r,&q,&at,t,block);assert(xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_SEQ}));}
    until(&r,&q,&at,2450,block);
    assert(r.target.core.material==2&&r.target.core.excitation==105&&r.target.core.damping==0&&r.target.core.coupling==100&&!r.target.perf.morph.active);
    assert(xeno_panel_submit(&q,&(XenoPanelEvent){.damping=(int32_t)damps[c],.coupling=(int32_t)coups[c]-100}));
    until(&r,&q,&at,2600,block);
    assert(r.target.core.material==2&&r.target.core.excitation==105&&r.target.core.damping==damps[c]&&r.target.core.coupling==coups[c]&&r.note==notes[c]);
    assert(xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_PLAY}));
    until(&r,&q,&at,3700,block);assert(r.playing&&r.target.core.note==notes[c]&&r.target.core.velocity==110);
    assert(xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_HOME}));
    until(&r,&q,&at,4500,block);assert(!r.playing);
    for(unsigned i=0;i<2600*RATE/1000;i++)assert(pcm[i]==0);
    for(unsigned i=3700*RATE/1000;i<at;i++)assert(pcm[i]==0);
    assert(fwrite(pcm,sizeof *pcm,at,stdout)==at);return 0;
}
