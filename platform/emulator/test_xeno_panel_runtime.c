#include "xeno_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 44100u
static int32_t a[2*N],b[2*N];
static void submit(XenoPanelQueue *q,XenoPanelEvent e){assert(xeno_panel_submit(q,&e));}
static void render(XenoPanelQueue *q,XenoPanelRuntime *r,unsigned n){memset(a,0,sizeof a);xeno_panel_boundary(q,r,a,n);}
static int16_t next_old(void *ctx){int16_t v;xeno_render(ctx,&v,1);return v;}
int main(void){
    XenoPanelQueue q={0},otherq={0};XenoPanelRuntime r={0},other={0};
    Xeno old;VwRate oldrate={0};xeno_reset(&old,XENO_PANEL_SEED,0);
    xeno_strike(&old,51,110);
    submit(&q,(XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=51});
    submit(&otherq,(XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=51});
    render(&q,&r,N);
    unsigned sounding=0;
    for(unsigned i=0;i<N;++i){int16_t v=vw_rate_step(&oldrate,next_old,&old);assert(a[2*i]==v&&a[2*i+1]==v);sounding+=v!=0;}
    assert(sounding>100);
    for(unsigned off=0;off<N;){unsigned n=N-off<113?N-off:113;xeno_panel_boundary(&otherq,&other,b+2*off,n);off+=n;}
    assert(!memcmp(a,b,sizeof a));
    submit(&q,(XenoPanelEvent){.flags=XP_SEQ});render(&q,&r,0);
    assert(r.target.perf.morph.active&&r.rate.phase==other.rate.phase);
    render(&q,&r,N);assert(!r.target.perf.morph.active);
    XenoTargetView v=xeno_target_view(&r.target);
    assert(v.applied.excitation==54&&v.applied.damping==0&&v.applied.coupling==100);
    memset(b,0,sizeof b);xeno_panel_boundary(&otherq,&other,b,N);
    submit(&q,(XenoPanelEvent){.flags=XP_KEY,.note=51});submit(&otherq,(XenoPanelEvent){.flags=XP_KEY,.note=51});
    render(&q,&r,N);memset(b,0,sizeof b);xeno_panel_boundary(&otherq,&other,b,N);
    assert(memcmp(a,b,sizeof a));
    submit(&q,(XenoPanelEvent){.flags=XP_SEQ});render(&q,&r,113);
    assert(r.target.perf.morph.active);
    unsigned damp=r.target.core.damping;
    submit(&q,(XenoPanelEvent){.damping=1});render(&q,&r,0);
    assert(!r.target.perf.morph.active&&r.target.core.damping==damp+1);
    for(unsigned i=0;i<XENO_PANEL_CAPACITY;++i)submit(&q,(XenoPanelEvent){.flags=XP_SEQ});
    assert(!xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_PLAY}));
    submit(&q,(XenoPanelEvent){.flags=XP_HOME});assert(!xeno_panel_submit(&q,&(XenoPanelEvent){.flags=XP_PLAY}));
    render(&q,&r,N);assert(!r.playing&&!r.target.core.held&&!r.target.perf.morph.active&&!r.rate.valid&&!r.rate.phase);
    for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    submit(&q,(XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=53});render(&q,&r,N);
    assert(r.playing&&r.target.core.held&&r.target.core.note==53);
    /* Idle audition: all six destinations are reachable without a note or
     * extra user-memory mutation; the next SEQ wraps to the first. */
    XenoPanelRuntime idle={0};XenoPanelQueue iq={0};
    static const unsigned mat[]={0,0,1,2,2,3},exc[]={54,115,48,105,127,118};
    for(unsigned k=0;k<6;++k){
        submit(&iq,(XenoPanelEvent){.flags=XP_SEQ});render(&iq,&idle,N);
        assert(!idle.target.perf.morph.active&&idle.target.core.material==mat[k]&&idle.target.core.excitation==exc[k]);
        assert(!idle.target.perf.bank.valid&&!idle.playing);
        for(unsigned i=0;i<2*N;++i)assert(!a[i]);
    }
    assert(idle.next_factory==0);
    puts("Xeno panel PASS: 44100 legacy stereo frames, 44100 partition frames, six factory journeys, restrike contrast, takeover and HOME barrier");
    return 0;
}
