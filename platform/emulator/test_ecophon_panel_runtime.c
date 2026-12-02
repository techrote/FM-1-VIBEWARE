#include "ecophon_panel_runtime.h"
#include "ecophon_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 44100u
static int32_t a[2*N],b[2*N];
static void submit(EcoPanelQueue *q,EcoPanelEvent e) { assert(eco_panel_submit(q,&e)); }
static void step(EcoPanelQueue *q,EcoPanelRuntime *r,unsigned n) {
    memset(a,0,sizeof a);eco_panel_boundary(q,r,a,n);
}
int main(void) {
    EcoPanelRuntime r={0},other={0};EcoPanelQueue q={0},oq={0};
    EcoRuntime old={0};EcoPanel p={0};
    eco_panel_preset(&p,0);p.pressure=29;p.playing=1;
    submit(&q,(EcoPanelEvent){.flags=EP_KEY|EP_PLAY,.pressure=29});
    submit(&oq,(EcoPanelEvent){.flags=EP_KEY|EP_PLAY,.pressure=29});
    step(&q,&r,N);eco_runtime_render(&old,eco_panel_cmd(&p),b,N);
    assert(!memcmp(a,b,sizeof a));
    memset(b,0,sizeof b);
    for(unsigned off=0;off<N;) {
        unsigned n=N-off<113?N-off:113;eco_panel_boundary(&oq,&other,b+2*off,n);off+=n;
    }
    assert(!memcmp(a,b,sizeof a));
    unsigned nonzero=0;for(unsigned i=0;i<N;++i)nonzero+=a[2*i]!=0;
    assert(nonzero>40000);
    /* New population feedback starts from actual applied state and keeps rate phase. */
    submit(&q,(EcoPanelEvent){.flags=EP_SEQ});
    step(&q,&r,0);
    assert(eco_target_mode(&r.target)==ECO_AUTO_LIVE);
    assert(r.rate.phase==other.rate.phase&&r.rate.valid==other.rate.valid);
    step(&q,&r,N);
    memset(b,0,sizeof b);eco_panel_boundary(&oq,&other,b,N);
    assert(memcmp(a,b,sizeof a));
    EcoTargetView v=eco_target_view(&r.target);
    assert(v.mode==ECO_AUTO_LIVE&&v.goal==3u&&v.ticks==200u);
    submit(&q,(EcoPanelEvent){.memory=1});step(&q,&r,0);
    assert(eco_target_memory_view(&r.target).valid==1);
    unsigned saved=eco_target_memory_view(&r.target).slots[0].p;
    submit(&q,(EcoPanelEvent){.flags=EP_KEY,.pressure=(uint8_t)(saved==255?0:255)});
    step(&q,&r,0);assert(eco_target_mode(&r.target)==ECO_AUTO_HOLD);
    submit(&q,(EcoPanelEvent){.memory=3});step(&q,&r,0);
    assert(eco_target_mode(&r.target)==ECO_AUTO_MEMORY);
    step(&q,&r,N);
    v=eco_target_view(&r.target);
    submit(&q,(EcoPanelEvent){.flags=EP_PLAY});step(&q,&r,N);
    assert(!r.rate.valid&&!r.rate.phase&&!r.target.playing);
    assert(eco_target_view(&r.target).ticks==v.ticks);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    submit(&q,(EcoPanelEvent){.flags=EP_PLAY});step(&q,&r,N);
    assert(eco_target_view(&r.target).ticks==v.ticks+100);
    /* A full queue cannot delay HOME; fresh play requires explicit reset. */
    for(unsigned i=0;i<ECO_PANEL_CAPACITY;++i)submit(&q,(EcoPanelEvent){.pressure_delta=1});
    assert(!eco_panel_submit(&q,&(EcoPanelEvent){.flags=EP_PLAY}));
    submit(&q,(EcoPanelEvent){.flags=EP_HOME});
    assert(!eco_panel_submit(&q,&(EcoPanelEvent){.flags=EP_PLAY}));
    step(&q,&r,N);assert(!r.rate.valid&&!r.target.playing&&!r.target.tide.perf.memory.running);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    submit(&q,(EcoPanelEvent){.flags=EP_PLAY});step(&q,&r,N);assert(!r.target.playing);
    submit(&q,(EcoPanelEvent){.flags=EP_PRESET|EP_PLAY});step(&q,&r,N);
    assert(r.target.playing&&r.preset==1u&&eco_target_memory_view(&r.target).valid==1);
    assert(eco_target_view(&r.target).ticks==100u);
    puts("Ecophon panel PASS: legacy exact PCM, partition, population feedback, capture/recall, pause, HOME barrier and explicit reset");
    return 0;
}
