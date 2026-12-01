#ifndef XENO_M2_H
#define XENO_M2_H
#include <stddef.h>
#include <stdint.h>
#define XENO2_RATE 24000u
#define XENO2_MODES 6u
#define XENO2_PRESETS 4u
#define XENO2_SCENES 6u
/* Side-by-side corrected #49 successor; original ABI remains unchanged. */
typedef struct {
    int32_t re[XENO2_MODES], im[XENO2_MODES];
    int16_t cs[XENO2_MODES], sn[XENO2_MODES];
    int16_t re_frac[XENO2_MODES], im_frac[XENO2_MODES];
    uint32_t rng;
    int32_t dc_q8;
    uint16_t burst, memory;
    int16_t contact;
    uint8_t material, note, velocity, excitation, damping, coupling, held;
    uint8_t position, preparation, bow, morph, scene, countdown;
    uint8_t energy_target, damping_target, coupling_target;
    uint8_t position_target, preparation_target, bow_target, morph_target;
} Xeno2;
void xeno2_reset(Xeno2 *s, uint32_t seed, unsigned scene);
/* ENERGY shapes impact, DECAY increases ring time, BOND shares energy.
 * All macros are clamped 0..127 and slew at fixed sample time. */
void xeno2_controls(Xeno2 *s, unsigned energy, unsigned decay, unsigned coupling);
void xeno2_object(Xeno2 *s, unsigned position, unsigned preparation, unsigned bow, unsigned morph);
int xeno2_scene(Xeno2 *s, unsigned scene);
void xeno2_strike(Xeno2 *s, unsigned note, unsigned velocity);
void xeno2_release(Xeno2 *s);
void xeno2_panic(Xeno2 *s);
void xeno2_render(Xeno2 *s, int16_t *out, size_t frames);
uint32_t xeno2_mode_level(const Xeno2 *s, unsigned mode);
#endif
