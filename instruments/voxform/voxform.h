#ifndef VIBEWARE_VOXFORM_H
#define VIBEWARE_VOXFORM_H

#include <stddef.h>
#include <stdint.h>

#define VF_RATE 24000u
#define VF_MAX_SEGMENTS 192u
#define VF_TEXT_MAX 384u

typedef enum {
    VF_PH_SIL = 0,
    VF_PH_AA, VF_PH_AE, VF_PH_AH, VF_PH_EH, VF_PH_IH, VF_PH_IY, VF_PH_AO, VF_PH_UH, VF_PH_UW, VF_PH_OW,
    VF_PH_P, VF_PH_B, VF_PH_T, VF_PH_D, VF_PH_K, VF_PH_G,
    VF_PH_F, VF_PH_V, VF_PH_TH, VF_PH_DH, VF_PH_S, VF_PH_Z, VF_PH_SH, VF_PH_ZH, VF_PH_HH,
    VF_PH_M, VF_PH_N, VF_PH_NG, VF_PH_L, VF_PH_R, VF_PH_W, VF_PH_Y, VF_PH_CH, VF_PH_J,
    VF_PH_COUNT
} vf_phoneme;

typedef struct {
    uint8_t phoneme;
    uint8_t stress;
    int8_t pitch_semitones;
    uint16_t duration_ms;
} vf_segment;

typedef struct {
    vf_segment segments[VF_MAX_SEGMENTS];
    uint16_t count;
    uint8_t truncated;
} vf_plan;

typedef struct {
    vf_plan plan;
    uint32_t sample_rate;
    uint32_t rng;
    uint32_t pitch_phase;
    uint32_t formant_phase[3];
    uint32_t formant_inc[3];
    int32_t formant_step[3];
    uint32_t formant_hz[3];
    uint8_t harmonic_gain[8];
    int32_t noise_lp;
    uint32_t segment_samples;
    uint32_t segment_pos;
    uint16_t segment_index;
    uint16_t rate_percent;
    uint8_t midi_pitch;
    uint8_t whisper;
    uint8_t morph;
    uint8_t spectral_tilt;
    uint8_t articulation;
    uint8_t synthesis_mode;
    uint8_t repeat;
    uint8_t playing;
} vf_synth;

void vf_plan_clear(vf_plan *plan);
int vf_plan_text(vf_plan *plan, const char *ascii_text);
int vf_plan_phonemes(vf_plan *plan, const char *symbols);
int vf_plan_append(vf_plan *plan, vf_phoneme phoneme, unsigned duration_ms, int pitch_semitones, unsigned stress);
int vf_plan_valid(const vf_plan *plan);
const char *vf_phoneme_name(vf_phoneme phoneme);
int vf_phoneme_from_name(const char *name, size_t len, vf_phoneme *out);

void vf_init(vf_synth *synth, uint32_t sample_rate, uint32_t seed);
int vf_set_controls(vf_synth *synth, unsigned midi_pitch, unsigned rate_percent,
                    unsigned whisper, unsigned morph, unsigned spectral_tilt,
                    unsigned articulation);
int vf_set_synthesis_mode(vf_synth *synth, unsigned mode);
int vf_set_repeat(vf_synth *synth, unsigned enabled);
int vf_start(vf_synth *synth, const vf_plan *plan);
void vf_cancel(vf_synth *synth);
int vf_trigger_phoneme(vf_synth *synth, vf_phoneme phoneme, unsigned stress);
void vf_render(vf_synth *synth, int16_t *out, unsigned frames);
int vf_busy(const vf_synth *synth);

#endif
