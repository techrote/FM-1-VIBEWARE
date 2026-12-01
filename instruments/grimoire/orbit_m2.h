#ifndef GRIMOIRE_ORBIT_M2_H
#define GRIMOIRE_ORBIT_M2_H
#include <stddef.h>
#include <stdint.h>
#define ORBIT2_RATE 24000u
#define ORBIT2_SCENES 6u
#define ORBIT2_MEMORY 32u
/* Separate successor; no changes to the frozen Orbit ABI or delivery core. */
typedef struct {
    uint32_t phase[4], increment[4], ticks, collisions, captures, revolutions;
    uint16_t orbit[4], envelope[4], controls_q8[3], memory[32];
    int16_t velocity[4];
    int32_t low, dc;
    uint16_t countdown, energy;
    uint8_t controls[3], scene, gate, note, velocity7;
    uint8_t near_mask, capture_mask, frozen, recording, recalling;
    uint8_t memory_count, memory_cursor, memory_clock;
} Orbit2;
void orbit2_reset(Orbit2 *s,unsigned scene);
void orbit2_scene(Orbit2 *s,unsigned scene);
void orbit2_controls(Orbit2 *s,unsigned gravity,unsigned eccentricity,unsigned memory);
void orbit2_note(Orbit2 *s,unsigned note,unsigned velocity);
void orbit2_release(Orbit2 *s);
void orbit2_perturb(Orbit2 *s,unsigned amount);
void orbit2_freeze(Orbit2 *s,unsigned on);
void orbit2_record(Orbit2 *s);
int orbit2_recall(Orbit2 *s,unsigned on);
void orbit2_panic(Orbit2 *s);
void orbit2_render(Orbit2 *s,int16_t *out,size_t count);
#endif
