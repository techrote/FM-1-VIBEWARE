#ifndef CM_PATTERN_TRANSFORM_H
#define CM_PATTERN_TRANSFORM_H
#include "score_control.h"

/* Instrument-local performance commands; apply only at the audio boundary.
 * Rotate relative to the current mask; spread replaces its rhythm with evenly
 * spaced hits, anchored at an explicitly selected step. No transport or wire ABI. */
enum { CM_PATTERN_ROTATE, CM_PATTERN_SPREAD };
typedef struct { unsigned kind, lane; int amount; unsigned anchor; } cm_pattern_transform;

static inline cm_knob_result cm_transform_apply(cm_sample_score *score,
        cm_state *core, const cm_pattern_transform *cmd, uint16_t *applied) {
    if(cmd->lane>=CM_LANES)return CM_KNOB_REJECT;
    unsigned n=core->lane[cmd->lane].length, mask=core->lane[cmd->lane].mask;
    if(n<1u||n>16u||mask>=(UINT32_C(1)<<n))return CM_KNOB_REJECT;
    unsigned next=0;
    if(cmd->kind==CM_PATTERN_ROTATE) {
        if(cmd->amount< -15||cmd->amount>15||cmd->anchor)return CM_KNOB_REJECT;
        unsigned shift=(unsigned)((cmd->amount+(int)n*16)%(int)n);
        next=(unsigned)(((uint32_t)mask<<shift)|((uint32_t)mask>>(n-shift)))&((UINT32_C(1)<<n)-1u);
    } else if(cmd->kind==CM_PATTERN_SPREAD) {
        if(cmd->amount<0||cmd->amount>(int)n||cmd->anchor>=n)return CM_KNOB_REJECT;
        unsigned hits=(unsigned)cmd->amount;
        for(unsigned i=0;i<hits;i++)next|=(unsigned)(UINT32_C(1)<<((cmd->anchor+i*n/hits)%n));
    } else return CM_KNOB_REJECT;
    cm_knob_result result=cm_score_pattern_edit(score,core,cmd->lane,n,next);
    if(result!=CM_KNOB_REJECT&&applied)*applied=core->lane[cmd->lane].mask;
    return result;
}
#endif
