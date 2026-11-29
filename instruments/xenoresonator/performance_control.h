#ifndef XENO_PERFORMANCE_CONTROL_H
#define XENO_PERFORMANCE_CONTROL_H
#include "sample_performance.h"

/* Local audio-owner semantics only; these are NOT transport parameter IDs.
 * An event changes only the selected field(s) of the actual applied patch.
 * Return 0 rejected, 1 unchanged, 2 changed. Queue/transport acknowledgement,
 * origin arbitration and rate-cache invalidation remain with the consumer. */
typedef enum {
    XENO_EDIT_MATERIAL, XENO_EDIT_EXCITATION, XENO_EDIT_DAMPING, XENO_EDIT_COUPLING
} XenoEdit;

static inline XenoMaterialPatch xeno_performance_applied(const Xeno *s) {
    return (XenoMaterialPatch){s->material,s->excitation,s->damping,s->coupling};
}

static inline int xeno_performance_edit(XenoSamplePerformance *p, Xeno *s,
                                       XenoEdit field, int32_t value, int relative) {
    XenoMaterialPatch a = xeno_performance_applied(s);
    uint8_t *selected;
    int32_t limit = 127;
    switch (field) {
    case XENO_EDIT_MATERIAL: selected = &a.material; limit = XENO_PRESETS-1; break;
    case XENO_EDIT_EXCITATION: selected = &a.excitation; break;
    case XENO_EDIT_DAMPING: selected = &a.damping; break;
    case XENO_EDIT_COUPLING: selected = &a.coupling; break;
    default: return 0;
    }
    if (relative) {
        /* Clamp before adding to avoid overflow on a large encoder delta. */
        if (value < -(int32_t)*selected) value = 0;
        else if (value > limit - *selected) value = limit;
        else value += *selected;
    } else if (value < 0 || value > limit) return 0;
    if (value == *selected) return 1;
    *selected = (uint8_t)value;
    return xeno_performance_controls(p,s,a.material,a.excitation,a.damping,a.coupling) ? 2 : 0;
}

/* Atomic XY gesture: excitation and coupling, with damping/material retained.
 * One invalid axis rejects the whole gesture; no partial application. */
static inline int xeno_performance_xy(XenoSamplePerformance *p, Xeno *s,
                                      unsigned excitation, unsigned coupling) {
    if (excitation > 127u || coupling > 127u) return 0;
    if (s->excitation == excitation && s->coupling == coupling) return 1;
    return xeno_performance_controls(p,s,s->material,excitation,s->damping,coupling) ? 2 : 0;
}
#endif
