#ifndef CM_SCORE_EVENT_H
#define CM_SCORE_EVENT_H
#include "score_control.h"

/* Detached, instrument-local semantic event. Not a wire struct, queue,
 * acknowledgement, or transport operation. Validate before admission, then
 * apply only at the serialized audio boundary. Caller owns session, safety
 * barriers, and rate history; normal edits never clear the cached sample. */
enum { CM_SCORE_EDIT_KNOB, CM_SCORE_EDIT_PATTERN };
typedef struct { uint32_t kind, index, value, mask; } cm_score_edit;
typedef struct {
    int applied;             /* physical knob value or actual lane length */
    uint16_t mask;           /* actual pattern mask; zero for knob */
    uint8_t canonical;       /* normalized knob readback; zero for pattern */
} cm_score_edit_readback;

static inline int cm_score_edit_valid(const cm_score_edit *e) {
    if(e->kind==CM_SCORE_EDIT_KNOB)
        return e->index<=CM_KNOB_VARIATION&&e->value<=127u&&!e->mask;
    if(e->kind==CM_SCORE_EDIT_PATTERN)
        return e->index<CM_LANES&&e->value>=1u&&e->value<=16u&&
               e->mask<(UINT32_C(1)<<e->value);
    return 0;
}
static inline cm_knob_result cm_score_edit_apply(cm_sample_score *score,
        cm_state *core,const cm_score_edit *e,cm_score_edit_readback *out) {
    if(!cm_score_edit_valid(e))return CM_KNOB_REJECT;
    cm_score_edit_readback v={0};
    cm_knob_result result;
    if(e->kind==CM_SCORE_EDIT_KNOB) {
        /* Successful edits always populate this via cm_knob_read: the
         * core accepts only in-range values. Initialize for strict GCC. */
        cm_knob_readback k={0};
        result=cm_score_knob_edit(score,core,(cm_knob)e->index,e->value,&k);
        if(result==CM_KNOB_REJECT)return result;
        v.applied=k.applied;v.canonical=k.canonical;
    } else {
        result=cm_score_pattern_edit(score,core,e->index,e->value,e->mask);
        if(result==CM_KNOB_REJECT)return result;
        v.applied=core->lane[e->index].length;
        v.mask=core->lane[e->index].mask;
    }
    if(out)*out=v;
    return result;
}
#endif
