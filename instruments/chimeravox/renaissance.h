#ifndef VIBEWARE_CHIMERAVOX_RENAISSANCE_H
#define VIBEWARE_CHIMERAVOX_RENAISSANCE_H
#include "../voxform/mouth.h"

enum {CVR_DUET=0,CVR_ANTIPHON,CVR_MOLT,CVR_CHOIR,CVR_SCENES};
typedef struct {uint8_t pitch,rate,mouth,identity,coupling,breath,effort;} CvrControls;
typedef struct {
    VfMouth lead,shadow;
    CvrControls controls;
    uint8_t scene,frozen,role,remembered_vowel,previous_vowel;
    uint8_t syllable,posture;
    uint16_t observed_segment,blend,gain;
    uint32_t gestures,exchange_count;
    uint16_t control_clock;
    int32_t dc_q8;
} CvRenaissance;
void cvr_init(CvRenaissance *,uint32_t seed);
int cvr_controls(CvRenaissance *,CvrControls);
int cvr_scene(CvRenaissance *,unsigned);
int cvr_freeze(CvRenaissance *,unsigned);
void cvr_perturb(CvRenaissance *);
int cvr_start(CvRenaissance *,const vf_plan *);
int cvr_repeat(CvRenaissance *,unsigned);
void cvr_panic(CvRenaissance *);
int cvr_busy(const CvRenaissance *);
int16_t cvr_next(CvRenaissance *);
void cvr_render(CvRenaissance *,int16_t *,unsigned);
const char *cvr_scene_name(unsigned);
#endif
