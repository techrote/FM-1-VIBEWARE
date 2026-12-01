#ifndef RESERVOIR_H
#define RESERVOIR_H
#include <stddef.h>
#include <stdint.h>
#define RESERVOIR_RATE 24000u
#define RESERVOIR_CELLS 4u
#define RESERVOIR_SCENES 6u
#define RESERVOIR_TICK 100u
#define RESERVOIR_CAPACITY 65535u
/* Finite pressure network and four sounding compartments. Local semantic API. */
typedef struct {
    uint32_t energy[RESERVOIR_CELLS], flow[RESERVOIR_CELLS];
    uint32_t phase[RESERVOIR_CELLS], increment[RESERVOIR_CELLS];
    uint32_t voice[RESERVOIR_CELLS], amplitude[RESERVOIR_CELLS];
    int32_t colour_q8[RESERVOIR_CELLS];
    uint64_t injected, leaked, drained, rejected;
    int32_t macro[3], dc_in, dc_out;
    uint32_t seed, ticks, siphon_events, transfers, clipped;
    uint16_t countdown;
    uint8_t target[3], siphon[RESERVOIR_CELLS];
    uint8_t scene, note, velocity, inlet, held, frozen, muted;
} Reservoir;
void reservoir_reset(Reservoir *s, uint32_t seed, unsigned scene);
void reservoir_controls(Reservoir *s, unsigned pressure, unsigned valves, unsigned memory);
void reservoir_scene(Reservoir *s, unsigned scene);
void reservoir_note_on(Reservoir *s, unsigned note, unsigned velocity);
void reservoir_note_off(Reservoir *s, unsigned note);
void reservoir_perturb(Reservoir *s, unsigned strength);
void reservoir_freeze(Reservoir *s, unsigned frozen);
void reservoir_panic(Reservoir *s);
void reservoir_render(Reservoir *s, int16_t *out, size_t frames);
/* Exact stored quantity for mass balance, not acoustical energy or telemetry. */
uint32_t reservoir_contained(const Reservoir *s);
#endif
