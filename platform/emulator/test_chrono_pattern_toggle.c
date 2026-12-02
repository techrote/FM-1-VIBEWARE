#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "chrono_pattern_toggle.h"
static unsigned cases,changed,unchanged;
static uint32_t trace=2166136261u;
int main(void) {
    for(unsigned preset=0;preset<3;preset++)for(unsigned lane=0;lane<CM_LANES;lane++)
    for(unsigned len=1;len<=16;len++)for(unsigned k=0;k<18;k++) {
        cm_state a,b;cm_sample_score sa={0},sb={0};cm_scene v;cm_scene_bank bank={0};
        cm_reset(&a,42,preset);assert(cm_pattern(&a,lane,len,((1u<<len)-1u)&0x5555u));
        cm_start(&a);cm_scene_capture(&v,&a);assert(cm_scene_put(&bank,0,&v));
        assert(cm_sample_score_begin(&sa,&a,&bank,4));
        int16_t warm[37],x[257],y[257];cm_sample_score_render(&sa,&a,warm,37);
        b=a;sb=sa;
        uint16_t bits=(uint16_t)(k<16?1u<<k:k==16?0xffffu:0u);
        unsigned target=a.lane[lane].mask^(bits&((1u<<len)-1u));
        int effective=target!=a.lane[lane].mask;
        assert(cm_panel_pattern_toggle(&sa,&a,lane,bits)==(effective?CM_KNOB_CHANGED:CM_KNOB_UNCHANGED));
        if(effective){assert(cm_pattern(&b,lane,len,target));cm_sample_score_cancel(&sb);changed++;}
        else unchanged++;
        assert(!memcmp(&a,&b,sizeof a));assert(sa.offset==sb.offset&&sa.cursor.remaining==sb.cursor.remaining);
        cm_sample_score_render(&sa,&a,x,257);cm_sample_score_render(&sb,&b,y,257);
        assert(!memcmp(x,y,sizeof x)&&!memcmp(&a,&b,sizeof a));
        for(unsigned i=0;i<257;i++)trace=(trace^(uint16_t)x[i])*16777619u;
        cases++;
    }
    cm_state a;cm_sample_score score={0};cm_reset(&a,42,0);cm_state before=a;
    assert(cm_panel_pattern_toggle(&score,&a,CM_LANES,1)==CM_KNOB_REJECT);
    assert(!memcmp(&a,&before,sizeof a));
    for(unsigned lane=0;lane<CM_LANES;lane++)for(unsigned k=0;k<27;k++){
        uint8_t selected=(uint8_t)lane;
        assert(cm_pattern_panel_keys(&selected,1u<<k)==(k<16?1u<<k:0u));
        assert(selected==(k>=24?k-24:lane));
    }
    uint8_t lane=0;assert(cm_pattern_panel_keys(&lane,(7u<<24)|0x8001u)==0x8001u&&lane==2);
    printf("Chronomorph panel pattern PASS: %u cases (%u changed, %u unchanged), %u PCM samples, 82 mapping cases, trace %08x\n",cases,changed,unchanged,cases*257u,trace);
}
