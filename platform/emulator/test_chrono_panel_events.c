#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "chrono_panel_events.h"
static unsigned blocks, sounding, silent;
static uint32_t trace=2166136261u;
static void compare(CmPanelQueue *p,CmIngress *q,CmRuntime *r,CmRuntime *oracle,unsigned n) {
    int32_t a[514]={0},b[514]={0};
    assert(n<=257);
    cm_panel_boundary(p,q,r,a,n);cm_runtime_audio(oracle,b,n);
    assert(!memcmp(a,b,2*n*sizeof *a));
    assert(!memcmp(&r->core,&oracle->core,sizeof r->core));
    assert(r->owner==oracle->owner&&r->retiring==oracle->retiring);
    assert(r->rate.phase==oracle->rate.phase&&r->rate.sample==oracle->rate.sample&&r->rate.valid==oracle->rate.valid);
    assert(r->score.offset==oracle->score.offset&&r->score.cursor.remaining==oracle->score.cursor.remaining&&r->score.cursor.slot==oracle->score.cursor.slot);
    unsigned nz=0;for(unsigned i=0;i<2*n;i++){nz|=a[i]!=0;trace=(trace^(uint32_t)a[i])*16777619u;}
    blocks++;sounding+=nz;silent+=!nz;
}
static void submit(CmPanelQueue *p,CmIngress *q,unsigned flags,int32_t a,int32_t b,int32_t c,int key) {
    CmPanelEvent e={.tempo_delta=a,.warp_delta=b,.variation_delta=c,.key_warp=(int8_t)key,.flags=(uint8_t)flags};
    assert(cm_panel_event_submit(p,q,&e));
}
static void direct(CmRuntime *r,unsigned bpm,int warp,unsigned variation) {
    assert(cm_controls(&r->core,bpm,warp,variation));cm_sample_score_cancel(&r->score);
}
static void run(unsigned preset,unsigned seed,unsigned phase) {
    CmPanelQueue p={0};CmIngress q={0};CmRuntime r={0},o={0};
    assert(cm_runtime_reset(&r,preset,seed)==3&&cm_runtime_reset(&o,preset,seed)==3);
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
    CmIngressEvent start={.kind=CM_INGRESS_START},stop={.kind=CM_INGRESS_STOP},panic={.kind=CM_INGRESS_PANIC};
    assert(cm_ingress_submit(&q,g,&start));assert(cm_runtime_transport(&o,CM_ORIGIN_COMPANION,CM_TRANSPORT_START)==1);
    compare(&p,&q,&r,&o,phase);
    cm_scene s;cm_scene_capture(&s,&o.core);s.bpm=91;s.warp=-12;s.variation=33;s.mask[0]=1;
    CmIngressEvent edit={.kind=CM_INGRESS_SCENE,.scene=s};
    assert(cm_ingress_submit(&q,g,&edit));assert(cm_runtime_scene(&o,&s));
    submit(&p,&q,0,7,0,0,0);direct(&o,98,-12,33);
    compare(&p,&q,&r,&o,73);assert(r.owner==CM_OWNER_COMPANION&&r.core.lane[0].mask==1);
    /* Panel stop actually takes effect; session loss cannot restart it. */
    submit(&p,&q,CM_PANEL_PLAY,0,0,0,0);assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_STOP)==3);
    compare(&p,&q,&r,&o,17);assert(!r.core.playing&&!r.rate.valid);
    submit(&p,&q,CM_PANEL_PLAY,0,0,0,0);assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    compare(&p,&q,&r,&o,31);
    assert(cm_ingress_submit(&q,g,&stop));assert(cm_runtime_transport(&o,CM_ORIGIN_COMPANION,CM_TRANSPORT_STOP)==5);
    assert(cm_ingress_close(&q,g));assert(cm_runtime_transport(&o,CM_ORIGIN_SESSION_LOST,CM_TRANSPORT_STOP)==5);
    g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
    assert(cm_ingress_submit(&q,g,&start));assert(cm_runtime_transport(&o,CM_ORIGIN_COMPANION,CM_TRANSPORT_START)==5);
    compare(&p,&q,&r,&o,257);assert(r.owner==CM_OWNER_PANEL);
    /* Same factory score as old packed-panel adapter, from existing state. */
    CmScorePanel legacy={0};CmPanel old={.bpm=o.core.bpm,.warp=o.core.warp,.variation=o.core.variation,.preset=o.core.preset,.playing=1};
    o.identity=cm_panel_cmd(&old)&0xfec00000u;
    cm_runtime_score_panel(&o,&legacy,cm_panel_cmd(&old),1,0,0);
    submit(&p,&q,CM_PANEL_SEQ,0,0,0,0);
    compare(&p,&q,&r,&o,3);
    /* Invalid or zero/clamped no-op does not cancel a score. */
    CmPanelEvent bad={.flags=CM_PANEL_KEY,.key_warp=61};assert(!cm_panel_event_submit(&p,&q,&bad));
    submit(&p,&q,0,0,0,0,0);submit(&p,&q,CM_PANEL_KEY,0,0,0,r.core.warp);
    compare(&p,&q,&r,&o,100);assert(cm_score_peek(&r.score.cursor));
    submit(&p,&q,0,1,0,0,0);direct(&o,o.core.bpm+1u,o.core.warp,o.core.variation);
    compare(&p,&q,&r,&o,251);assert(!cm_score_peek(&r.score.cursor));
    /* Saturation, global remote panic and local HOME both discard both queues. */
    for(unsigned i=0;i<CM_PANEL_CAPACITY;i++)submit(&p,&q,0,1,0,0,0);
    CmPanelEvent toggle={.flags=CM_PANEL_PLAY};assert(!cm_panel_event_submit(&p,&q,&toggle));
    assert(cm_ingress_submit(&q,g,&panic));assert(!cm_panel_event_submit(&p,&q,&toggle));
    assert(cm_runtime_transport(&o,CM_ORIGIN_COMPANION,CM_TRANSPORT_PANIC)==3);
    compare(&p,&q,&r,&o,17);assert(!r.core.playing&&!r.rate.valid);
    submit(&p,&q,CM_PANEL_PLAY,0,0,0,0);assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    compare(&p,&q,&r,&o,257);
    for(unsigned i=0;i<CM_INGRESS_CAPACITY;i++)assert(cm_ingress_submit(&q,g,&edit));
    for(unsigned i=0;i<CM_PANEL_CAPACITY;i++)submit(&p,&q,0,1,0,0,0);
    submit(&p,&q,CM_PANEL_HOME,0,0,0,0);assert(!cm_ingress_submit(&q,g,&start));
    assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_PANIC)==3);
    compare(&p,&q,&r,&o,257);assert(!r.core.playing&&!r.rate.valid);
    /* Explicit new actions after panic can recover; extreme deltas saturate. */
    submit(&p,&q,CM_PANEL_PRESET|CM_PANEL_PLAY,INT32_MAX,INT32_MIN,INT32_MAX,0);
    assert(cm_runtime_reset(&o,(preset+1u)%3u,42)==3);direct(&o,220,-60,100);
    assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    compare(&p,&q,&r,&o,257);
}
static void natural(void) {
    CmPanelQueue p={0};CmIngress q={0};CmRuntime r={0},o={0};CmScorePanel legacy={0};
    CmPanel old={0};cm_panel_preset(&old,0);old.playing=1;
    cm_runtime_score_panel(&o,&legacy,cm_panel_cmd(&old),1,0,0);
    submit(&p,&q,CM_PANEL_SEQ,0,0,0,0);
    for(unsigned pos=0;pos<12*44100u+44100u;) {
        unsigned n=1+pos%257;if(n>13*44100u-pos)n=13*44100u-pos;
        compare(&p,&q,&r,&o,n);pos+=n;
    }
    assert(!r.core.playing&&!r.retiring&&!r.rate.valid&&r.owner==CM_OWNER_NONE);
}
static void pattern_boundary(void) {
    CmPanelQueue p={0};CmIngress q={0};CmRuntime r={0},o={0};
    assert(cm_runtime_reset(&r,0,42)==3&&cm_runtime_reset(&o,0,42)==3);
    assert(cm_runtime_transport(&r,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_START)==1);
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
    compare(&p,&q,&r,&o,37);
    CmIngressEvent edit={.kind=CM_INGRESS_PATTERN,.index=0,.length=5,.mask=0x15,.request=1};
    assert(cm_ingress_submit(&q,g,&edit));
    CmPanelEvent toggle={.pattern_lane=0,.pattern_toggle=0x8003};
    assert(cm_panel_event_submit(&p,&q,&toggle));
    assert(cm_pattern(&o.core,0,5,0x16));cm_sample_score_cancel(&o.score);
    compare(&p,&q,&r,&o,257);
    assert(r.owner==CM_OWNER_PANEL&&r.core.lane[0].mask==0x16);
    CmIngressEditReceipt receipt;
    assert(cm_ingress_take_edit(&q,g,&receipt)&&receipt.mask==0x15&&receipt.length==5);
    toggle.pattern_lane=CM_LANES;assert(!cm_panel_event_submit(&p,&q,&toggle));
    toggle.pattern_lane=0;assert(cm_panel_event_submit(&p,&q,&toggle));
    submit(&p,&q,CM_PANEL_HOME,0,0,0,0);
    assert(cm_runtime_transport(&o,CM_ORIGIN_PANEL,CM_TRANSPORT_PANIC)==3);
    compare(&p,&q,&r,&o,257);
    assert(r.core.lane[0].mask==0x16&&!r.rate.valid&&!r.core.playing);
}
int main(void) {
    for(unsigned p=0;p<3;p++)for(unsigned s=1;s<=3;s++)for(unsigned ph=0;ph<147;ph++)run(p,s,ph);
    natural();pattern_boundary();assert(sounding&&silent);
    printf("Chronomorph event boundary PASS: %u exact PCM/state blocks (%u sounding/%u silent), trace %08x, panel queue %zu bytes\n",blocks,sounding,silent,trace,sizeof(CmPanelQueue));
}
