#ifndef VW_CHRONO_PATTERN_TOGGLE_H
#define VW_CHRONO_PATTERN_TOGGLE_H
#include "score_control.h"
/* Panel edits are relative to the lane at the audio boundary, never a
 * producer-side pattern snapshot. Keys outside its actual length are inert. */
static inline cm_knob_result cm_panel_pattern_toggle(cm_sample_score *score,
        cm_state *core,unsigned lane,uint16_t toggles) {
    if(lane>=CM_LANES)return CM_KNOB_REJECT;
    unsigned length=core->lane[lane].length;
    if(length<1u||length>16u)return CM_KNOB_REJECT;
    unsigned mask=core->lane[lane].mask;
    unsigned valid=(UINT32_C(1)<<length)-1u;
    return cm_score_pattern_edit(score,core,lane,length,mask^(toggles&valid));
}
/* In EDIT mode, keys 24..26 select a lane; keys 0..15 toggle steps.
 * If multiple lane keys arrive together, the highest selects the lane.
 * Intermediate keys deliberately have no action. */
static inline uint16_t cm_pattern_panel_keys(uint8_t *lane,uint32_t down) {
    for(unsigned i=0;i<CM_LANES;i++)if(down&(UINT32_C(1)<<(24u+i))) *lane=(uint8_t)i;
    return (uint16_t)(down&UINT32_C(0xffff));
}
#endif
