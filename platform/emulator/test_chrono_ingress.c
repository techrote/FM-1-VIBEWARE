#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "chrono_ingress.h"
static unsigned comparisons,sounding,silent;
static uint32_t trace=2166136261u;
static const CmIngressEvent start={.kind=CM_INGRESS_START},stop={.kind=CM_INGRESS_STOP},panic={.kind=CM_INGRESS_PANIC};
static const CmIngressEvent edit={.kind=CM_INGRESS_SCENE,.scene={.bpm=90,.warp=-40,.variation=21,.length={5,7,9},.mask={17,65,257}}};
static void same(CmRuntime *a,CmRuntime *b,unsigned frames) {
    int32_t x[514]={0},y[514]={0};assert(frames<=257);
    cm_runtime_audio(a,x,frames);cm_runtime_audio(b,y,frames);
    assert(!memcmp(x,y,sizeof x));assert(!memcmp(&a->core,&b->core,sizeof a->core));
    assert(a->owner==b->owner&&a->retiring==b->retiring);
    assert(a->rate.phase==b->rate.phase&&a->rate.sample==b->rate.sample&&a->rate.valid==b->rate.valid);
    unsigned nz=0;for(unsigned i=0;i<2*frames;i++){nz|=x[i]!=0;trace=(trace^(uint32_t)x[i])*16777619u;}
    if(nz)sounding++;else silent++;comparisons++;
}
static void trial(unsigned preset,unsigned seed,unsigned offset) {
    CmRuntime a={0},b={0};CmIngress q={0};
    assert(cm_runtime_reset(&a,preset,seed)==3);assert(cm_runtime_reset(&b,preset,seed)==3);
    assert(!cm_ingress_open(&q,CM_PERFORMANCE_VERSION+1));
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g==1);
    assert(!cm_ingress_open(&q,CM_PERFORMANCE_VERSION));
    assert(!cm_ingress_submit(&q,g+1,&start));
    assert(cm_runtime_transport(&a,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_transport(&b,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    same(&a,&b,offset+1);
    /* Ignore remote start/stop and loss with local sounding cache intact. */
    assert(cm_ingress_submit(&q,g,&start));assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,5);
    for(unsigned i=0;i<CM_INGRESS_CAPACITY;i++)assert(cm_ingress_submit(&q,g,&edit));
    assert(!cm_ingress_submit(&q,g,&edit));assert(cm_ingress_submit(&q,g,&stop));
    assert(!cm_ingress_submit(&q,g,&start));assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,17);
    assert(cm_ingress_submit(&q,g,&edit));assert(cm_ingress_close(&q,g));
    uint32_t next=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(next==2);
    assert(!cm_ingress_submit(&q,g,&panic));assert(!cm_ingress_close(&q,g));
    assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,31);
    /* Whole-scene edits are detached, validated before enqueue, and ordered. */
    CmIngressEvent bad=edit;bad.scene.mask[2]=512;assert(!cm_ingress_submit(&q,next,&bad));
    bad=edit;bad.kind=255;assert(!cm_ingress_submit(&q,next,&bad));
    bad.kind=CM_INGRESS_RESET;bad.preset=3;assert(!cm_ingress_submit(&q,next,&bad));
    CmIngressEvent mutable=edit;assert(cm_ingress_submit(&q,next,&mutable));mutable.scene.bpm=220;
    assert(cm_ingress_drain(&q,&a)==1);assert(cm_runtime_scene(&b,&edit.scene));same(&a,&b,127);
    /* Explicit panic stays global even across loss and new admission. */
    for(unsigned i=0;i<CM_INGRESS_CAPACITY;i++)assert(cm_ingress_submit(&q,next,&start));
    assert(cm_ingress_submit(&q,next,&panic));assert(cm_ingress_submit(&q,next,&stop));
    assert(cm_ingress_close(&q,next));g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);
    assert(!cm_ingress_submit(&q,g,&start));assert(cm_ingress_drain(&q,&a)==2);
    assert(cm_runtime_transport(&b,CM_ORIGIN_COMPANION,CM_TRANSPORT_PANIC)==3);same(&a,&b,257);
    assert(!a.rate.valid&&!a.core.playing);
    /* Ordered reset/start/edit drives real audio. Fresh start is not replay. */
    CmIngressEvent reset={.kind=CM_INGRESS_RESET,.preset=(uint8_t)((preset+1)%3),.seed=seed+3};
    assert(cm_ingress_submit(&q,g,&reset));assert(cm_ingress_submit(&q,g,&start));
    assert(cm_ingress_submit(&q,g,&edit));assert(cm_ingress_drain(&q,&a)==3);
    assert(cm_runtime_reset(&b,reset.preset,reset.seed)==3);
    assert(cm_runtime_transport(&b,CM_ORIGIN_COMPANION,CM_TRANSPORT_START)==1);
    assert(cm_runtime_scene(&b,&edit.scene));same(&a,&b,129);assert(a.owner==CM_OWNER_COMPANION);
    /* Loss must apply before a new generation's start, clearing cached audio. */
    assert(cm_ingress_submit(&q,g,&edit));assert(cm_ingress_close(&q,g));
    next=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(cm_ingress_submit(&q,next,&start));
    assert(cm_ingress_drain(&q,&a)==2);
    assert(cm_runtime_transport(&b,CM_ORIGIN_SESSION_LOST,CM_TRANSPORT_STOP)==3);
    assert(cm_runtime_transport(&b,CM_ORIGIN_COMPANION,CM_TRANSPORT_START)==1);same(&a,&b,127);
    assert(cm_ingress_close(&q,next));assert(cm_ingress_drain(&q,&a)==1);
    assert(cm_runtime_transport(&b,CM_ORIGIN_SESSION_LOST,CM_TRANSPORT_STOP)==3);same(&a,&b,257);
    assert(!a.rate.valid&&!a.core.playing);
    g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(cm_ingress_submit(&q,g,&start));
    cm_ingress_panel_panic(&q);assert(cm_ingress_drain(&q,&a)==1);
    assert(cm_runtime_transport(&b,CM_ORIGIN_PANEL,CM_TRANSPORT_PANIC)==3);same(&a,&b,129);
    assert(!cm_ingress_drain(&q,&a));
}
static void score(void) {
    CmRuntime a={0},b={0};CmIngress q={0};cm_scene_bank bank={0};
    assert(cm_scene_put(&bank,0,&edit.scene));
    assert(cm_runtime_reset(&a,0,42)==3&&cm_runtime_reset(&b,0,42)==3);
    assert(cm_runtime_transport(&a,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_transport(&b,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_score_begin(&a,&bank,1)&&cm_runtime_score_begin(&b,&bank,1));
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);
    assert(cm_ingress_submit(&q,g,&start));assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,127);
    assert(cm_ingress_submit(&q,g,&stop));assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,127);
    assert(cm_ingress_close(&q,g));assert(cm_ingress_drain(&q,&a)==1);same(&a,&b,127);
    assert(cm_score_peek(&a.score.cursor)&&a.score.offset==b.score.offset);
    g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);
    for(unsigned i=0;i<CM_INGRESS_CAPACITY;i++) {
        CmIngressEvent e=edit;e.scene.bpm=(uint16_t)(80+i);
        assert(cm_ingress_submit(&q,g,&e));assert(cm_runtime_scene(&b,&e.scene));
    }
    assert(cm_ingress_drain(&q,&a)==CM_INGRESS_CAPACITY);same(&a,&b,127);
    assert(!cm_score_peek(&a.score.cursor)&&a.core.bpm==87);
}
int main(void) {
    for(unsigned p=0;p<3;p++)for(unsigned s=1;s<=3;s++)for(unsigned off=0;off<147;off++)trial(p,s,off);
    score();
    CmIngress q={.generation=UINT32_MAX};assert(!cm_ingress_open(&q,CM_PERFORMANCE_VERSION));
    assert(sounding&&silent);
    printf("Chronomorph local ingress PASS: %u PCM/state blocks (%u sounding, %u silent), trace %08x, queue %zu bytes, capacity %u\n",comparisons,sounding,silent,trace,sizeof(CmIngress),CM_INGRESS_CAPACITY);
    return 0;
}
