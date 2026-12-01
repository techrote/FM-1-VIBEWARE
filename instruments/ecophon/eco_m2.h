#ifndef ECO_M2_H
#define ECO_M2_H
#include <stddef.h>
#include <stdint.h>
#define ECO2_RATE 24000u
#define ECO2_TICK 240u
#define ECO2_AGENTS 8u
#define ECO2_PATCHES 4u
#define ECO2_CAP 4096u
#define ECO2_SCENES 6u
typedef struct {
    uint32_t phase, inc;
    uint16_t energy, age, envelope, call;
    uint8_t patch, species, trait, alive, stress;
} Eco2Agent;
typedef struct {
    Eco2Agent a[ECO2_AGENTS];
    uint16_t resource[ECO2_PATCHES], detritus[ECO2_PATCHES], memory[ECO2_PATCHES];
    uint32_t rng, ticks, births, deaths, gifts, moves, consumed, hunts, symbioses;
    int32_t dc_q8;
    uint16_t countdown;
    uint8_t fertility, sharing, pressure, scene, muted, predator, symbiosis;
    uint8_t population[3], harmony;
} Eco2;
void eco2_reset(Eco2 *s, uint32_t seed, unsigned scene);
void eco2_controls(Eco2 *s, unsigned fertility, unsigned sharing, unsigned pressure);
int eco2_scene(Eco2 *s, unsigned scene);
void eco2_mute(Eco2 *s, unsigned mute);
void eco2_panic(Eco2 *s);
/* Local interventions, not wire IDs: reject invalid patch/amount/species. */
int eco2_intervene(Eco2 *s, unsigned patch, unsigned amount);
void eco2_catastrophe(Eco2 *s, unsigned depth);
int eco2_seed(Eco2 *s, unsigned species);
void eco2_render(Eco2 *s, int16_t *out, size_t frames);
#endif
