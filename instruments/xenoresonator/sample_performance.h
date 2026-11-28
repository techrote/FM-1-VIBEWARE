#ifndef XENO_SAMPLE_PERFORMANCE_H
#define XENO_SAMPLE_PERFORMANCE_H
#include "sample_morph.h"

/* Instrument-local consumer of the sample-clock performer. Zero-initialize
 * before first reset. All calls belong to one serialized audio owner, before
 * output rate conversion. Origin/session ownership and cache flush are external.
 * No wire format. Material selection is discrete, not coefficient interpolation. */
typedef struct {
    XenoMaterialMemory bank;
    XenoSampleMorph morph;
} XenoSamplePerformance;

static inline int xeno_performance_reset(XenoSamplePerformance *p, Xeno *s,
                                        uint32_t seed, unsigned material) {
    if (material >= XENO_PRESETS) return 0;
    xeno_sample_morph_cancel(&p->morph);
    xeno_reset(s, seed, material);
    return 1;
}

static inline int xeno_performance_recall(XenoSamplePerformance *p, Xeno *s,
                                         unsigned slot, unsigned steps) {
    if (slot >= 2u || !(p->bank.valid & (1u << slot))) return 0;
    XenoMaterialMemory route = {0};
    XenoMaterialPatch target = p->bank.slot[slot];
    if (!xeno_memory_capture(&route, 0, s) ||
        !xeno_memory_store(&route, 1, target.material, target.excitation,
                           target.damping, target.coupling)) return 0;
    /* Start at the actual applied controls, including mid-flight retargets.
     * Invalid requests leave the previous trajectory and core untouched. */
    return xeno_sample_morph_arm(&p->morph, s, &route, 0, 127, steps);
}

static inline int xeno_performance_controls(XenoSamplePerformance *p, Xeno *s,
    unsigned material, unsigned excitation, unsigned damping, unsigned coupling) {
    if (material >= XENO_PRESETS || excitation > 127u || damping > 127u ||
        coupling > 127u) return 0;
    if (material == s->material && excitation == s->excitation &&
        damping == s->damping && coupling == s->coupling) return 1;
    xeno_sample_morph_cancel(&p->morph);
    xeno_memory_apply(s, (XenoMaterialPatch){(uint8_t)material,
        (uint8_t)excitation, (uint8_t)damping, (uint8_t)coupling});
    return 1;
}

static inline void xeno_performance_panic(XenoSamplePerformance *p, Xeno *s) {
    xeno_sample_morph_cancel(&p->morph);
    xeno_panic(s);
}

static inline void xeno_performance_render(XenoSamplePerformance *p, Xeno *s,
                                          int16_t *out, size_t frames) {
    xeno_sample_morph_render(&p->morph, s, out, frames);
}
#endif
