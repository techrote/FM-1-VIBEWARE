#include "ecophon_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 44100u
static int32_t a[2*N],b[2*N];
static void submit(EcoPanelQueue *q,EcoPanelEvent e){assert(eco_panel_submit(q,&e));}
static void step(EcoPanelQueue *q,EcoPanelRuntime *r,int32_t *out,unsigned n){
    memset(out,0,2u*n*sizeof *out);eco_panel_boundary(q,r,out,n);
}
static void triple(EcoPanelRuntime *r,unsigned f,unsigned s,unsigned p){
    EcoTargetView v=eco_target_view(&r->target);
    assert(v.fertility==f&&v.sharing==s&&v.pressure==p);
}
int main(void){
    EcoPanelRuntime r={0},ref={0};EcoPanelQueue q={0},rq={0};
    submit(&q,(EcoPanelEvent){.flags=EP_PLAY});submit(&rq,(EcoPanelEvent){.flags=EP_PLAY});
    step(&q,&r,a,137);step(&rq,&ref,b,137);assert(!memcmp(a,b,274*sizeof *a));
    triple(&r,180,200,40);
    /* A mapped no-op preserves active arc, and an invalid value is never queued. */
    for(unsigned i=0;i<3;++i)submit(&q,(EcoPanelEvent){.flags=EP_SEQ});
    step(&q,&r,a,0);assert(eco_target_mode(&r.target)==ECO_AUTO_ARC);
    assert(eco_panel_submit_environment(&q,256,0,0)==ECO_MAP_INVALID&&!q.count);
    assert(!eco_panel_submit(&q,&(EcoPanelEvent){.flags=EP_ENV|EP_HOME}));
    assert(!eco_panel_submit(&q,&(EcoPanelEvent){.flags=EP_ENV,.pressure_delta=-1}));
    assert(eco_panel_submit_environment(&q,180,200,40)==ECO_MAP_QUEUED);
    step(&q,&r,a,0);assert(eco_target_mode(&r.target)==ECO_AUTO_ARC);
    for(unsigned i=0;i<ECO_PANEL_CAPACITY;++i)submit(&q,(EcoPanelEvent){.flags=EP_KEY,.pressure=40});
    assert(eco_panel_submit_environment(&q,0,0,255)==ECO_MAP_BUSY);
    assert(q.count==ECO_PANEL_CAPACITY);triple(&r,180,200,40);
    step(&q,&r,a,0);assert(eco_target_mode(&r.target)==ECO_AUTO_ARC);
    assert(eco_panel_submit_environment(&q,0,0,255)==ECO_MAP_QUEUED);
    triple(&r,180,200,40); /* Producer receipt is not applied state. */
    VwRate before=r.rate;
    step(&q,&r,a,0);triple(&r,0,0,255);
    assert(eco_target_mode(&r.target)==ECO_AUTO_HOLD);
    assert(r.rate.phase==before.phase&&r.rate.sample==before.sample&&r.rate.valid==before.valid);
    assert(eco_target_apply(&ref.target,0,0,255)==ECO_EDIT_CHANGED);
    step(&q,&r,a,N);step(&rq,&ref,b,N);assert(!memcmp(a,b,sizeof a));
    unsigned nz=0;for(unsigned i=0;i<2*N;++i)nz+=a[i]!=0;assert(nz);
    /* Local and mapped controls share the same order; final relative edit uses mapped state. */
    submit(&q,(EcoPanelEvent){.pressure_delta=-10});
    assert(eco_panel_submit_environment(&q,255,220,0)==ECO_MAP_QUEUED);
    submit(&q,(EcoPanelEvent){.pressure_delta=7});
    step(&q,&r,a,0);triple(&r,255,220,7);
    assert(eco_target_apply(&ref.target,255,220,7)==ECO_EDIT_CHANGED);
    step(&q,&r,a,N);step(&rq,&ref,b,N);assert(!memcmp(a,b,sizeof a));
    unsigned recovery=0;for(unsigned i=0;i<2*N;++i)recovery+=a[i]!=0;assert(recovery);
    /* Full queue cannot outrank HOME, and discarded mapping never becomes applied. */
    for(unsigned i=0;i<ECO_PANEL_CAPACITY;++i)assert(eco_panel_submit_environment(&q,1,2,3)==ECO_MAP_QUEUED);
    submit(&q,(EcoPanelEvent){.flags=EP_HOME});
    assert(eco_panel_submit_environment(&q,4,5,6)==ECO_MAP_BUSY);
    step(&q,&r,a,N);triple(&r,255,220,7);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    assert(!r.rate.valid&&!r.target.playing&&!r.target.tide.perf.memory.running);
    submit(&q,(EcoPanelEvent){.flags=EP_PRESET|EP_PLAY});
    assert(eco_panel_submit_environment(&q,180,200,40)==ECO_MAP_QUEUED);
    step(&q,&r,a,N);triple(&r,180,200,40);assert(r.target.playing);
    printf("PASS mapped FIFO retry, atomic triple, arc takeover, mixed ordering, HOME, reset; 176400 exact PCM values; drought %u and recovery %u nonzero; event %zu queue %zu bytes\n",nz,recovery,sizeof(EcoPanelEvent),sizeof(EcoPanelQueue));
    return 0;
}
