#ifndef FERROPHASE_H
#define FERROPHASE_H
#include <stddef.h>
#include <stdint.h>
#define FERRO_RATE 24000u
#define FERRO_DOMAINS 6u
#define FERRO_SCENES 6u
#define FERRO_TICK 96u
/* Local semantic API. No companion wire ID or transport is allocated. */
typedef struct {
    uint32_t phase[FERRO_DOMAINS], increment[FERRO_DOMAINS];
    int32_t magnet[FERRO_DOMAINS], bias[FERRO_DOMAINS];
    uint32_t energy[FERRO_DOMAINS], amplitude[FERRO_DOMAINS];
    int32_t macro[3], kick, dc_in, dc_out;
    uint32_t seed, ticks, flips, clipped, driver;
    uint16_t countdown;
    int8_t polarity[FERRO_DOMAINS];
    uint8_t target[3], scene, note, velocity, held, frozen, muted;
} Ferro;
void ferro_reset(Ferro *s, uint32_t seed, unsigned scene);
void ferro_controls(Ferro *s, unsigned field, unsigned memory, unsigned disorder);
void ferro_scene(Ferro *s, unsigned scene);
void ferro_note_on(Ferro *s, unsigned note, unsigned velocity);
void ferro_note_off(Ferro *s, unsigned note);
void ferro_perturb(Ferro *s, unsigned strength);
void ferro_freeze(Ferro *s, unsigned frozen);
void ferro_panic(Ferro *s);
void ferro_render(Ferro *s, int16_t *out, size_t frames);
/* Mean signed magnetisation; a local model value, not device telemetry. */
int32_t ferro_alignment(const Ferro *s);
#endif
