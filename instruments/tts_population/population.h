#ifndef VW_TTS_POPULATION_H
#define VW_TTS_POPULATION_H
#include "../voxform/voxform.h"
typedef struct { uint8_t pitch, rate, formant, identity, breath, effort, roughness; } CvControls;
typedef struct {
    vf_synth carrier, harmonic;
    CvControls controls;
    uint16_t blend, gain;
    uint32_t rough_phase;
    int32_t dc;
} Chimera;
void cv_init(Chimera *, uint32_t);
int cv_controls(Chimera *, CvControls);
int cv_start(Chimera *, const vf_plan *);
void cv_panic(Chimera *);
int cv_busy(const Chimera *);
int16_t cv_next(Chimera *);

enum { SH_SOURCES=4, SH_VERSION=1, SH_RULE_MAX=128 };
enum { SH_SIGNAL=0, SH_CHANGE, SH_CONFLICT, SH_ACK, SH_CANCEL, SH_KIND_COUNT };
enum { SH_SPOKEN=0, SH_SUNG, SH_RHYTHMIC, SH_WHISPER, SH_ABSTRACT, SH_STYLE_COUNT };
enum { SH_REFUSED=0, SH_PLANNED=1, SH_SUPPRESSED=2 };
typedef struct {
    uint8_t version, source, kind, urgency, certainty;
    uint16_t revision, reference;
} ShEvent;
typedef struct {
    uint8_t style, pitch, rate;
    const char *rule; /* bounded ASCII template or null for default */
    const char *phonemes; /* optional explicit expressive override, not factual receipt */
} ShPolicy;
typedef struct {
    ShEvent last[SH_SOURCES];
    uint8_t active[SH_SOURCES], seen[SH_SOURCES];
} ShContext;
void sh_init(ShContext *);
int sh_plan(ShContext *, const ShEvent *, const ShPolicy *, vf_plan *, CvControls *);
#endif
