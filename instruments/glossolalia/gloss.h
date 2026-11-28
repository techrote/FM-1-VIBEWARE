#ifndef VIBEWARE_GLOSSOLALIA_H
#define VIBEWARE_GLOSSOLALIA_H
#include "../voxform/voxform.h"

typedef struct {
    uint32_t seed;
    uint16_t bpm;
    uint8_t syllables;
    uint8_t root_midi;
    uint8_t mutation;
    uint8_t density;
    uint8_t complexity;
    uint8_t scale;
    uint8_t inventory;
} gl_settings;

int gl_settings_valid(const gl_settings *s);
int gl_generate(vf_plan *plan, const gl_settings *settings);
int gl_from_text(vf_plan *plan, const char *text, const gl_settings *settings);
int gl_from_phonemes(vf_plan *plan, const char *symbols, const gl_settings *settings);
void gl_mutate(vf_plan *plan, uint32_t seed, unsigned amount);

#endif
