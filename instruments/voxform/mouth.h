#ifndef VIBEWARE_VOXFORM_MOUTH_H
#define VIBEWARE_VOXFORM_MOUTH_H
#include "voxform.h"

typedef struct {
    uint8_t pitch, rate, mouth, breath, brightness, legato;
} VmControls;
typedef struct {
    vf_synth voice;
    VmControls controls;
    int32_t smooth[4]; /* mouth, breath, brightness, legato: Q8 */
    uint32_t pitch_inc, pitch_target;
    uint32_t formant_inc[3], formant_target[3];
    int32_t harmonic_q8[8];
    uint8_t harmonic_target[8];
    uint16_t observed_segment;
    uint8_t coefficient_clock;
    uint32_t coefficient_updates;
    int32_t dc_q8;
} VfMouth;

void vm_init(VfMouth *, uint32_t seed);
int vm_controls(VfMouth *, VmControls);
int vm_mode(VfMouth *, unsigned carrier_or_harmonic);
int vm_repeat(VfMouth *, unsigned enabled);
int vm_start(VfMouth *, const vf_plan *);
void vm_panic(VfMouth *);
int vm_busy(const VfMouth *);
int16_t vm_next(VfMouth *);
void vm_render(VfMouth *, int16_t *, unsigned frames);
#endif
