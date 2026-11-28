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
#endif
