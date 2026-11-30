#include "xeno_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 50000u
static int32_t a[2*N],b[2*N];
static XenoPanelRuntime r[2];static XenoPanelQueue q[2];
static unsigned long comparisons,sounding;
static void both(XenoPanelEvent e){for(unsigned i=0;i<2;i++)assert(xeno_panel_submit(&q[i],&e));}
static void render(unsigned n,int audible){
    memset(a,0,sizeof a);memset(b,0,sizeof b);
    xeno_panel_boundary(&q[0],&r[0],a,n);
    if(!n)xeno_panel_boundary(&q[1],&r[1],b,0);
    for(unsigned off=0;off<n;){unsigned k=n-off<113?n-off:113;xeno_panel_boundary(&q[1],&r[1],b+2*off,k);off+=k;}
    assert(!memcmp(a,b,sizeof a));
    unsigned nz=0;for(unsigned i=0;i<n;i++){assert(a[2*i]==a[2*i+1]);nz+=a[2*i]!=0;}
    assert(audible?nz>100:nz==0);comparisons+=n;sounding+=nz;
    XenoTargetView x=xeno_target_view(&r[0].target),y=xeno_target_view(&r[1].target);
    assert(!memcmp(&x.applied,&y.applied,sizeof x.applied));
    assert(x.active==y.active&&x.elapsed==y.elapsed&&x.position==y.position&&x.memory_valid==y.memory_valid);
    assert(!memcmp(x.mode,y.mode,sizeof x.mode));
}
static void applied(unsigned slot){for(unsigned i=0;i<2;i++){XenoMaterialPatch x=xeno_performance_applied(&r[i].target.core);assert(!memcmp(&x,&r[i].target.perf.bank.slot[slot],sizeof x));}}
int main(void){
    for(unsigned i=0;i<2;i++){
        assert(!xeno_panel_submit(&q[i],&(XenoPanelEvent){.flags=XP_CAPTURE,.slot=2}));
        assert(!xeno_panel_submit(&q[i],&(XenoPanelEvent){.flags=XP_CAPTURE|XP_RECALL}));
        assert(!xeno_panel_submit(&q[i],&(XenoPanelEvent){.flags=XP_CAPTURE|XP_KEY,.note=51}));
    }
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=1});render(0,0);assert(!r[0].target.perf.morph.active);
    both((XenoPanelEvent){.flags=XP_CAPTURE,.slot=0,.excitation=17,.damping=-12});render(0,0);applied(0);
    both((XenoPanelEvent){.flags=XP_SEQ});render(11000,0);assert(r[0].target.perf.morph.active);
    both((XenoPanelEvent){.flags=XP_CAPTURE,.slot=1});render(0,0);applied(1);assert(r[0].target.perf.morph.active);
    render(N,0);assert(!r[0].target.perf.morph.active);
    both((XenoPanelEvent){.flags=XP_PRESET});render(0,0);assert(r[0].target.perf.bank.valid==3);
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=0});render(N,0);applied(0);assert(!r[0].rate.valid&&!r[0].rate.phase);
    both((XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=53});render(10000,1);
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=1});both((XenoPanelEvent){.flags=XP_KEY,.note=55});render(N,1);applied(1);assert(r[0].playing&&r[0].target.core.held);
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=0});both((XenoPanelEvent){.flags=XP_KEY,.note=53});render(10000,1);assert(r[0].target.perf.morph.active);
    both((XenoPanelEvent){.damping=1});render(0,0);assert(!r[0].target.perf.morph.active);
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=0});both((XenoPanelEvent){.flags=XP_KEY,.note=53});render(10000,1);
    for(unsigned i=0;i<XENO_PANEL_CAPACITY;i++)both((XenoPanelEvent){.flags=XP_CAPTURE,.slot=0});
    both((XenoPanelEvent){.flags=XP_HOME});render(N,0);assert(!r[0].target.perf.morph.active&&!r[0].playing&&r[0].target.perf.bank.valid==3);
    both((XenoPanelEvent){.flags=XP_RECALL,.slot=0});render(N,0);applied(0);
    both((XenoPanelEvent){.flags=XP_KEY|XP_PLAY,.note=53});render(N,1);
    printf("Xeno memory panel PASS: %lu exact stereo frames, %lu sounding frames, capture during journey, two slots, reset persistence, idle/active recall, takeover, HOME queue barrier and restart\n",comparisons,sounding);
}
