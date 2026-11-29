#include "chrono_panel_events.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned cases,frames,sounding;
static uint32_t trace=2166136261u;
static unsigned oracle(unsigned mask,unsigned n,int32_t rot,int32_t density){
    unsigned hits=0;for(unsigned i=0;i<n;i++)hits+=(mask>>i)&1u;
    int64_t h=(int64_t)hits+density;
    unsigned want=h<0?0:h>(int64_t)n?n:(unsigned)h;
    if(want!=hits){mask=0;for(unsigned i=0;i<want;i++)mask|=1u<<(i*n/want);}
    unsigned out=0;for(unsigned i=0;i<n;i++)if(mask&(1u<<i)){
        int64_t j=((int64_t)i+rot)%n;if(j<0)j+=n;out|=1u<<(unsigned)j;}
    return out;
}
static void submit(CmPanelQueue *p,CmIngress *q,CmPanelEvent e){assert(cm_panel_event_submit(p,q,&e));}
static void compare(CmPanelQueue *p,CmIngress *q,CmRuntime *a,CmRuntime *b,unsigned n){
    int32_t x[514]={0},y[514]={0};assert(n<=257);
    cm_panel_boundary(p,q,a,x,n);cm_runtime_audio(b,y,n);
    assert(!memcmp(x,y,2u*n*sizeof(*x)));assert(!memcmp(&a->core,&b->core,sizeof a->core));
    assert(a->rate.phase==b->rate.phase&&a->rate.sample==b->rate.sample&&a->rate.valid==b->rate.valid);
    assert(a->owner==b->owner&&a->retiring==b->retiring);
    assert(!memcmp(&a->score,&b->score,sizeof a->score));
    for(unsigned i=0;i<n;i++){assert(x[2*i]==x[2*i+1]);sounding+=x[2*i]!=0;trace=(trace^(uint16_t)x[2*i])*16777619u;frames++;}
}
static void ordered(void){
    static const int32_t d[]={0,1,-1,INT32_MIN,INT32_MAX};
    for(unsigned preset=0;preset<3;preset++)for(unsigned lane=0;lane<3;lane++)for(unsigned n=1;n<=16;n++)for(unsigned i=0;i<5;i++){
        CmRuntime a={0};CmPanelQueue p={0};CmIngress q={0};
        assert(cm_runtime_reset(&a,preset,42)&CM_PERF_FLUSH);
        submit(&p,&q,(CmPanelEvent){.flags=CM_PANEL_PLAY});int32_t pre[514]={0};cm_panel_boundary(&p,&q,&a,pre,257);
        CmRuntime b=a;uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
        unsigned mask=((1u<<(n-1))|1u),toggle=1u<<((n-1)/2u);
        CmIngressEvent re={.kind=CM_INGRESS_PATTERN,.index=(uint8_t)lane,.length=(uint8_t)n,.mask=(uint16_t)mask,.request=77};
        assert(cm_ingress_submit(&q,g,&re));
        CmPanelEvent e={.pattern_lane=(uint8_t)lane,.pattern_toggle=(uint16_t)toggle,.rotation_delta=d[i],.density_delta=d[4-i]};
        submit(&p,&q,e);memset(&e,0,sizeof e); /* detached producer event */
        assert(cm_score_pattern_edit(&b.score,&b.core,lane,n,mask)!=CM_KNOB_REJECT);
        assert(cm_score_pattern_edit(&b.score,&b.core,lane,n,mask^toggle)!=CM_KNOB_REJECT);
        unsigned want=oracle(mask^toggle,n,d[i],d[4-i]);
        assert(cm_score_pattern_edit(&b.score,&b.core,lane,n,want)!=CM_KNOB_REJECT);
        compare(&p,&q,&a,&b,0);assert(a.core.lane[lane].mask==want&&a.owner==CM_OWNER_PANEL);
        CmIngressEditReceipt receipt;assert(cm_ingress_take_edit(&q,g,&receipt));assert(receipt.request==77&&receipt.mask==mask&&receipt.length==n);
        for(unsigned k=0;k<20;k++)compare(&p,&q,&a,&b,257);
        assert(cm_ingress_close(&q,g));compare(&p,&q,&a,&b,257);assert(a.core.playing);
        cases++;
    }
}
static void lifecycle(void){
    CmRuntime a={0};CmPanelQueue p={0};CmIngress q={0};int32_t out[514]={0};
    submit(&p,&q,(CmPanelEvent){.flags=CM_PANEL_SEQ});cm_panel_boundary(&p,&q,&a,out,257);
    assert(cm_score_peek(&a.score.cursor));CmRuntime b=a;
    submit(&p,&q,(CmPanelEvent){.pattern_lane=0,.rotation_delta=a.core.lane[0].length,.density_delta=0});compare(&p,&q,&a,&b,257);assert(cm_score_peek(&a.score.cursor));
    assert(!cm_panel_event_submit(&p,&q,&(CmPanelEvent){.pattern_lane=3,.density_delta=1}));
    submit(&p,&q,(CmPanelEvent){.pattern_lane=0,.rotation_delta=1});
    assert(cm_score_pattern_edit(&b.score,&b.core,0,b.core.lane[0].length,oracle(b.core.lane[0].mask,b.core.lane[0].length,1,0))==CM_KNOB_CHANGED);
    compare(&p,&q,&a,&b,257);assert(!cm_score_peek(&a.score.cursor));
    for(unsigned i=0;i<CM_PANEL_CAPACITY;i++)submit(&p,&q,(CmPanelEvent){.pattern_lane=1,.rotation_delta=1});
    assert(!cm_panel_event_submit(&p,&q,&(CmPanelEvent){.pattern_lane=1,.rotation_delta=1}));
    uint32_t g=cm_ingress_open(&q,CM_PERFORMANCE_VERSION);assert(g);
    assert(cm_ingress_submit(&q,g,&(CmIngressEvent){.kind=CM_INGRESS_PATTERN,.index=1,.length=5,.mask=31,.request=1}));
    submit(&p,&q,(CmPanelEvent){.flags=CM_PANEL_HOME});
    assert(!cm_panel_event_submit(&p,&q,&(CmPanelEvent){.pattern_lane=0,.rotation_delta=1}));
    assert(!cm_ingress_submit(&q,g,&(CmIngressEvent){.kind=CM_INGRESS_START}));
    memset(out,0,sizeof out);cm_panel_boundary(&p,&q,&a,out,257);
    assert(!a.core.playing&&!a.rate.valid&&!a.retiring&&!p.count&&!q.count&&!q.receipt_count);
    for(unsigned i=0;i<514;i++)assert(out[i]==0);
    submit(&p,&q,(CmPanelEvent){.flags=CM_PANEL_PLAY});cm_panel_boundary(&p,&q,&a,out,257);assert(a.core.playing&&a.owner==CM_OWNER_PANEL);
}
int main(void){ordered();lifecycle();assert(sounding);printf("PASS %u ordered cases, %u exact stereo frames, %u sounding, trace %08x; score/no-op, queue/HOME and restart PASS\n",cases,frames,sounding,trace);return 0;}
