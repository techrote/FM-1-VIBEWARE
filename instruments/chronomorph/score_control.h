#ifndef CM_SCORE_CONTROL_H
#define CM_SCORE_CONTROL_H
#include "control7.h"
#include "sample_score.h"

/* Instrument-local audio-owner edits. Call only after ingress admission at
 * the serialized boundary, never from the producer. Result is an applied
 * semantic result, not a queue receipt or wire ACK. No transport/owner change,
 * rate-cache flush, or automatic echo of a readback code. */
static inline cm_knob_result cm_score_knob_edit(cm_sample_score *score,
        cm_state *core, cm_knob knob, unsigned code, cm_knob_readback *applied) {
    cm_knob_result result=cm_knob_apply(core,knob,code);
    if(result==CM_KNOB_REJECT)return result;
    if(result==CM_KNOB_CHANGED)cm_sample_score_cancel(score);
    if(applied)(void)cm_knob_read(core,knob,applied);
    return result;
}

/* A detached edit of one lane, not a stale whole-scene replacement. Preserve
 * other lanes and clocks; invalid and identical edits leave the score alive.
 * The underlying core defines step folding when a lane changes length. */
static inline cm_knob_result cm_score_pattern_edit(cm_sample_score *score,
        cm_state *core, unsigned lane, unsigned length, unsigned mask) {
    if(lane>=CM_LANES||length<1u||length>16u||mask>=(UINT32_C(1)<<length))
        return CM_KNOB_REJECT;
    if(core->lane[lane].length==length&&core->lane[lane].mask==mask)
        return CM_KNOB_UNCHANGED;
    if(!cm_pattern(core,lane,length,mask))return CM_KNOB_REJECT;
    cm_sample_score_cancel(score);
    return CM_KNOB_CHANGED;
}
#endif
