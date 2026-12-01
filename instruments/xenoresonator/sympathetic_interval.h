#ifndef XENO_SYMPATHETIC_INTERVAL_H
#define XENO_SYMPATHETIC_INTERVAL_H
#include "xeno.h"
/* Optional audio-owner gesture, semitones relative to body A's note.
 * Retunes only body B, preserving modal state, gate, RNG and excitation.
 * Effective B note is clamped to the existing 36..84 tuning domain.
 * A regular strike/material change restores ordinary tuning: explicitly
 * reapply the desired interval after either operation. No wire semantics. */
static inline int xeno_sympathetic_interval(Xeno *s, int semitones) {
    if (!s || semitones < -12 || semitones > 12 ||
        s->note < 36 || s->note > 84 || s->material >= XENO_PRESETS) return 0;
    int note = (int)s->note + semitones;
    if (note < 36) note = 36;
    if (note > 84) note = 84;
    Xeno tuning = {0};
    tuning.note = (uint8_t)note;
    xeno_material(&tuning, s->material);
    for (unsigned m = 3; m < XENO_MODES; ++m) {
        s->cs[m] = tuning.cs[m];
        s->sn[m] = tuning.sn[m];
    }
    return 1;
}
#endif
