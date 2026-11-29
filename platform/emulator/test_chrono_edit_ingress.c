#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "chrono_panel_events.h"
static unsigned comparisons,sounding,silent;
static uint32_t trace=2166136261u;
static const CmIngressEvent stop={.kind=CM_INGRESS_STOP},panic={.kind=CM_INGRESS_PANIC};
static const cm_scene scene={.bpm=112,.warp=24,.variation=12,.length={7,5,11},.mask={0x49,0x15,0x529}};
static void compare(CmPanelQueue *p,CmIngress *q,CmRuntime *r,CmRuntime *o,unsigned n) {
    int32_t a[514]={0},b[514]={0};assert(n<=257);
    cm_panel_boundary(p,q,r,a,n);cm_runtime_audio(o,b,n);
    assert(!memcmp(a,b,sizeof a));assert(!memcmp(&r->core,&o->core,sizeof r->core));
    assert(r->owner==o->owner&&r->retiring==o->retiring);
    assert(r->rate.phase==o->rate.phase&&r->rate.sample==o->rate.sample&&r->rate.valid==o->rate.valid);
    assert(r->score.offset==o->score.offset&&r->score.cursor.remaining==o->score.cursor.remaining&&r->score.cursor.slot==o->score.cursor.slot);
    unsigned nz=0;for(unsigned i=0;i<2*n;i++){nz|=a[i]!=0;trace=(trace^(uint32_t)a[i])*16777619u;}
    comparisons++;sounding+=nz;silent+=!nz;
}
static CmIngressEditReceipt take(CmIngress *q,uint32_t g,uint32_t request,unsigned kind,unsigned index,unsigned result) {
    CmIngressEditReceipt a={0};assert(cm_ingress_take_edit(q,g,&a));
    assert(a.generation==g&&a.request==request&&a.kind==kind&&a.index==index&&a.result==result);
    return a;
}
static void run(unsigned preset,unsigned phase) {
    CmRuntime r={0},o={0};CmIngress q={0};CmPanelQueue p={0};cm_scene_bank bank={0};
    assert(cm_scene_put(&bank,0,&scene));
    assert(cm_runtime_reset(&r,preset,42)==3&&cm_runtime_reset(&o,preset,42)==3);
    assert(cm_runtime_transport(&r,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_score_begin(&r,&bank,4)&&cm_runtime_score_begin(&o,&bank,4));
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
    compare(&p,&q,&r,&o,phase+1);
    cm_knob_readback k={0};assert(cm_knob_read(&r.core,CM_KNOB_VARIATION,&k));
    CmIngressEvent e={.kind=CM_INGRESS_KNOB,.index=CM_KNOB_VARIATION,.code=k.canonical,.request=1};
    CmIngressEditReceipt a={0};assert(cm_ingress_submit(&q,g,&e));
    assert(!cm_ingress_submit(&q,g,&e));assert(!cm_ingress_take_edit(&q,g,&a));
    CmIngressEvent bad=e;bad.request=2;bad.code=128;assert(!cm_ingress_submit(&q,g,&bad));
    bad.code=0;bad.index=99;assert(!cm_ingress_submit(&q,g,&bad));
    bad=e;bad.request=0;assert(!cm_ingress_submit(&q,g,&bad));
    bad=(CmIngressEvent){.kind=CM_INGRESS_PATTERN,.index=3,.length=16,.mask=1,.request=2};
    assert(!cm_ingress_submit(&q,g,&bad));bad.index=1;bad.length=0;assert(!cm_ingress_submit(&q,g,&bad));
    bad.length=17;assert(!cm_ingress_submit(&q,g,&bad));bad.length=4;bad.mask=16;assert(!cm_ingress_submit(&q,g,&bad));
    CmIngressEvent identical={.kind=CM_INGRESS_PATTERN,.index=0,.length=r.core.lane[0].length,
        .mask=r.core.lane[0].mask,.request=4};
    assert(cm_ingress_submit(&q,g,&identical));
    compare(&p,&q,&r,&o,13);assert(cm_score_peek(&r.score.cursor));
    a=take(&q,g,1,CM_INGRESS_KNOB,CM_KNOB_VARIATION,CM_KNOB_UNCHANGED);
    assert(a.applied==k.applied&&a.canonical==k.canonical);
    a=take(&q,g,4,CM_INGRESS_PATTERN,0,CM_KNOB_UNCHANGED);
    assert(a.length==identical.length&&a.mask==identical.mask);
    /* Apply an exact endpoint and then a local relative edit, in one
     * boundary. The receipt reflects the remote edit, not the later panel. */
    e=(CmIngressEvent){.kind=CM_INGRESS_KNOB,.index=CM_KNOB_WARP,.code=0,.request=2};
    assert(r.core.warp!=-60);assert(cm_ingress_submit(&q,g,&e));e.code=127;
    CmIngressEvent pattern={.kind=CM_INGRESS_PATTERN,.index=1,.length=16,.mask=0x8421,.request=3};
    assert(cm_ingress_submit(&q,g,&pattern));pattern.mask=1;
    CmPanelEvent panel={.warp_delta=7};assert(cm_panel_event_submit(&p,&q,&panel));
    assert(cm_controls(&o.core,o.core.bpm,-60,o.core.variation));cm_sample_score_cancel(&o.score);
    assert(cm_pattern(&o.core,1,16,0x8421));cm_sample_score_cancel(&o.score);
    assert(cm_controls(&o.core,o.core.bpm,-53,o.core.variation));cm_sample_score_cancel(&o.score);
    compare(&p,&q,&r,&o,257);
    a=take(&q,g,2,CM_INGRESS_KNOB,CM_KNOB_WARP,CM_KNOB_CHANGED);assert(a.applied==-60&&a.canonical==0&&r.core.warp==-53);
    a=take(&q,g,3,CM_INGRESS_PATTERN,1,CM_KNOB_CHANGED);assert(a.length==16&&a.mask==0x8421);
    assert(!cm_score_peek(&r.score.cursor)&&r.owner==CM_OWNER_PANEL);
    e=(CmIngressEvent){.kind=CM_INGRESS_KNOB,.index=CM_KNOB_BPM,.code=127,.request=5};
    assert(r.core.bpm!=220&&cm_ingress_submit(&q,g,&e));
    e.index=CM_KNOB_VARIATION;e.code=127;e.request=6;
    assert(r.core.variation!=100&&cm_ingress_submit(&q,g,&e));
    assert(cm_controls(&o.core,220,o.core.warp,o.core.variation));
    assert(cm_controls(&o.core,o.core.bpm,o.core.warp,100));
    compare(&p,&q,&r,&o,257);
    a=take(&q,g,5,CM_INGRESS_KNOB,CM_KNOB_BPM,CM_KNOB_CHANGED);assert(a.applied==220&&a.canonical==127);
    a=take(&q,g,6,CM_INGRESS_KNOB,CM_KNOB_VARIATION,CM_KNOB_CHANGED);assert(a.applied==100&&a.canonical==127);
    /* A bounded result queue reserves space before accepting edits. */
    e=(CmIngressEvent){.kind=CM_INGRESS_PATTERN,.index=1,.length=16,.mask=0x8421};
    for(unsigned i=0;i<CM_INGRESS_CAPACITY;i++){e.request=10+i;assert(cm_ingress_submit(&q,g,&e));}
    e.request=30;assert(!cm_ingress_submit(&q,g,&e));compare(&p,&q,&r,&o,31);
    assert(!cm_ingress_submit(&q,g,&e));assert(!cm_ingress_take_edit(&q,g+1,&a));
    a=take(&q,g,10,CM_INGRESS_PATTERN,1,CM_KNOB_UNCHANGED);assert(a.length==16&&a.mask==0x8421);
    assert(cm_ingress_submit(&q,g,&e));
    assert(cm_ingress_submit(&q,g,&stop));compare(&p,&q,&r,&o,17);
    for(unsigned i=1;i<CM_INGRESS_CAPACITY;i++)(void)take(&q,g,10+i,CM_INGRESS_PATTERN,1,CM_KNOB_UNCHANGED);
    assert(!cm_ingress_take_edit(&q,g,&a)); /* STOP cancelled request 30. */
    assert(cm_ingress_submit(&q,g,&e));compare(&p,&q,&r,&o,9);
    e.request=31;assert(cm_ingress_submit(&q,g,&e));
    assert(cm_ingress_close(&q,g));uint32_t next=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);
    assert(next&&next!=g&&!cm_ingress_take_edit(&q,g,&a)&&!cm_ingress_take_edit(&q,next,&a));
    assert(!cm_ingress_submit(&q,g,&e));compare(&p,&q,&r,&o,11);
    assert(cm_ingress_submit(&q,next,&e));compare(&p,&q,&r,&o,5);
    assert(cm_ingress_submit(&q,next,&panic));assert(!cm_ingress_take_edit(&q,next,&a));
    assert(cm_runtime_transport(&o,CM_ORIGIN_COMPANION,CM_TRANSPORT_PANIC)==3);
    compare(&p,&q,&r,&o,257);assert(!r.rate.valid&&!r.core.playing);
    assert(cm_ingress_submit(&q,next,&e));cm_ingress_panel_panic(&q);
    compare(&p,&q,&r,&o,17);assert(!cm_ingress_take_edit(&q,next,&a));
}
int main(void) {
    for(unsigned p=0;p<3;p++)for(unsigned ph=0;ph<147;ph++)run(p,ph);
    assert(sounding&&silent);
    printf("Chronomorph edit ingress PASS: %u exact PCM/state blocks (%u sounding/%u silent), trace %08x, ingress %zu bytes, capacity %u\n",comparisons,sounding,silent,trace,sizeof(CmIngress),CM_INGRESS_CAPACITY);
    return 0;
}
