#ifndef CHRONO_M2_H
#define CHRONO_M2_H
#include <stdint.h>
#define CM2_RATE 24000u
#define CM2_LANES 3u
#define CM2_CYCLE (CM2_RATE*60u*100u)
#define CM2_SCENES 6u
typedef struct {
    uint32_t clock, phase, increment, target_increment, rng, hits, ticks;
    uint16_t mask, env, target_env;
    uint8_t length, step, cycle;
} CM2Lane;
typedef struct {
    CM2Lane lane[CM2_LANES];
    uint32_t master, noise, collisions, migrations, tempo_q8;
    uint16_t bpm, rate_q8[CM2_LANES], countdown;
    int8_t warp, gravity;
    uint8_t beat, variation, playing, preset, scene, inertia, migration, frozen;
    uint8_t owner;
} Chrono2;
void cm2_reset(Chrono2 *s, uint32_t seed, unsigned scene);
int cm2_controls(Chrono2 *s, unsigned bpm, int warp, unsigned variation);
int cm2_relationship(Chrono2 *s, int gravity, unsigned inertia, unsigned migration);
int cm2_pattern(Chrono2 *s, unsigned lane, unsigned length, unsigned mask);
int cm2_scene(Chrono2 *s, unsigned scene);
void cm2_start(Chrono2 *s);
void cm2_stop(Chrono2 *s);
void cm2_panic(Chrono2 *s);
void cm2_freeze(Chrono2 *s, unsigned freeze);
int cm2_perturb(Chrono2 *s, unsigned lane, int amount);
/* Origin 0 panel, 1 companion, 2 session loss; operation 0 start, 1 stop,
 * 2 panic. Result 0 reject, 1 accepted, 2 flush, 3 ignored. Local API only. */
unsigned cm2_transport(Chrono2 *s, unsigned origin, unsigned operation);
void cm2_render(Chrono2 *s, int16_t *out, unsigned count);
#endif
