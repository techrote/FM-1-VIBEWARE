#include "grimoire_panel_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void send(GrPanelQueue *q, unsigned flags,unsigned x,int delta) {
    assert(gr_panel_submit(q,(GrPanelEvent){(uint8_t)flags,(uint8_t)x,(int8_t)delta}));
}
int main(void){
    unsigned cases=0,frames=0;
    for(unsigned preset=0;preset<3;preset++)for(unsigned shape=0;shape<3;shape++){
        GrPanelRuntime r={0};GrPanelQueue q={0};GrTargetPerformance ref={0};VwRate rate={0};
        int32_t out[514];
        for(unsigned p=0;p<preset;p++)send(&q,GRP_PRESET,0,0);
        send(&q,GRP_KEY|GRP_PLAY,63,0);for(unsigned s=0;s<=shape;s++)send(&q,GRP_SEQ,0,0);
        assert(grp_reset(&ref.performance,&ref.orbit,preset));orbit_xy(&ref.orbit,63,70);orbit_gate(&ref.orbit,1);
        assert(grp_start(&ref.performance,shape,4,1,1));
        for(unsigned b=0;b<600;b++){
            if(b==7){send(&q,0,0,10);assert(grp_edit_delta(&ref.performance,&ref.orbit,1,10)>=0);}
            if(b==11){send(&q,GRP_KEY,100,0);assert(grt_axis(&ref,0,100)>=0);}
            if(b==19){send(&q,GRP_RESUME,0,0);grp_resume(&ref.performance,&ref.orbit);}
            if(b==80){send(&q,GRP_PLAY,0,0);orbit_gate(&ref.orbit,0);}
            if(b==90){send(&q,GRP_PLAY,0,0);orbit_gate(&ref.orbit,1);}
            memset(out,0,sizeof out);gr_panel_boundary(&q,&r,out,257);
            for(unsigned i=0;i<257;i++){int32_t v=vw_rate_step(&rate,grt_next,&ref);assert(out[2*i]==v&&out[2*i+1]==v);frames++;}
            assert(!memcmp(&r.target.orbit,&ref.orbit,sizeof(Orbit)));cases++;
        }
        assert(!r.target.performance.left);
        for(unsigned i=0;i<8;i++)send(&q,GRP_PLAY,0,0);
        assert(!gr_panel_submit(&q,(GrPanelEvent){GRP_SEQ,0,0}));send(&q,GRP_HOME,0,0);
        memset(out,0,sizeof out);gr_panel_boundary(&q,&r,out,257);
        for(unsigned i=0;i<514;i++)assert(!out[i]);
        assert(r.muted&&!r.target.orbit.gate&&!r.target.performance.left&&!r.rate.valid);
    }
    printf("Grimoire panel runtime PASS: %u exact blocks, %u stereo frames, nine HOME/full-queue barriers\n",cases,frames);
}
