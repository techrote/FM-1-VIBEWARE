#ifndef XENO_TARGET_PERFORMANCE_H
#define XENO_TARGET_PERFORMANCE_H
#include "performance_control.h"

/* Instrument-owned audio state for the existing VwNext callback. Zero-init
 * before first reset. Call only from the serialized audio owner. Reset and
 * panic require consumer rate-cache clear; ordinary edits, notes and release
 * retain the causal rate phase. No transport, gate arbitration or wire IDs. */
typedef struct {
    Xeno core;
    XenoSamplePerformance perf;
} XenoTargetPerformance;

static inline int16_t xeno_target_next(void *ctx) {
    XenoTargetPerformance *t = (XenoTargetPerformance *)ctx;
    int16_t sample;
    xeno_performance_render(&t->perf, &t->core, &sample, 1);
    return sample;
}

/* The six existing native audition patches, in the same order as live.html.
 * Factory journeys morph from the applied patch to a detached destination
 * without using either user memory slot. A deliberate new trigger retargets
 * from the actual patch, even during another journey. No note/gate/reset. */
#define XENO_FACTORY_PATCHES 6u
static inline int xeno_target_factory(XenoTargetPerformance *t,
                                      unsigned index, unsigned steps) {
    static const XenoMaterialPatch patches[XENO_FACTORY_PATCHES] = {
        {0,54,0,100}, {0,115,92,12}, {1,48,24,65},
        {2,105,0,100}, {2,127,42,14}, {3,118,9,80}
    };
    if (index >= XENO_FACTORY_PATCHES || !steps || steps > XENO_MORPH_MAX_STEPS)
        return 0;
    XenoMaterialMemory route = {0};
    XenoMaterialPatch target = patches[index];
    if (!xeno_memory_capture(&route, 0, &t->core) ||
        !xeno_memory_store(&route, 1, target.material, target.excitation,
                           target.damping, target.coupling)) return 0;
    return xeno_sample_morph_arm(&t->perf.morph, &t->core, &route, 0, 127, steps);
}

/* The existing profile.json XY mapping is excitation/damping. Keep the
 * earlier excitation/coupling gesture distinct rather than remapping it. */
static inline int xeno_target_profile_xy(XenoTargetPerformance *t,
                                        unsigned excitation, unsigned damping) {
    if (excitation > 127u || damping > 127u) return 0;
    if (t->core.excitation == excitation && t->core.damping == damping) return 1;
    return xeno_performance_controls(&t->perf, &t->core, t->core.material,
        excitation, damping, t->core.coupling) ? 2 : 0;
}

/* Audio-owner snapshot only; caller synchronizes publication. Magnitudes
 * are sampled local modal state, not audio RMS or a transport receipt. */
typedef struct {
    XenoMaterialPatch applied;
    uint32_t mode[XENO_MODES];
    uint16_t elapsed, steps;
    uint8_t position, active, held, note, velocity, memory_valid;
} XenoTargetView;
static inline XenoTargetView xeno_target_view(const XenoTargetPerformance *t) {
    XenoTargetView v = {0};
    v.applied = xeno_performance_applied(&t->core);
    for (unsigned m = 0; m < XENO_MODES; ++m) v.mode[m] = xeno_mode_level(&t->core, m);
    v.elapsed = t->perf.morph.elapsed; v.steps = t->perf.morph.steps;
    v.position = t->perf.morph.position; v.active = t->perf.morph.active;
    v.held = t->core.held; v.note = t->core.note; v.velocity = t->core.velocity;
    v.memory_valid = t->perf.bank.valid;
    return v;
}
#endif
