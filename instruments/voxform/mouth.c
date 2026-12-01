/* Original bounded vocal-tract motion over the frozen VOXFORM renderer.
 * No phoneme planning, allocation, I/O, floating point or 64-bit arithmetic.
 * Coefficients: 3 formants x 8 harmonics, every 64 samples or phonetic boundary.
 * This is a musical spectral model, not a physiological speech simulator. */
#include "mouth.h"

/* Original repository formant data from #56 voxform.c. Keeping the donor
 * unchanged preserves its API, exact PCM and independently qualified blobs. */
static const uint16_t tract[VF_PH_COUNT][3] = {
    {0,0,0},{730,1090,2440},{660,1720,2410},{600,1220,2550},
    {530,1840,2480},{400,1990,2550},{300,2300,3000},{570,840,2410},
    {440,1020,2240},{300,870,2240},{450,900,2500},{800,1700,3000},
    {700,1400,2600},{1500,3000,4200},{1200,2600,3500},{1300,2200,3600},
    {900,1900,3000},{1000,2800,4300},{900,2500,3900},{1200,2600,4100},
    {900,2200,3600},{1800,3900,6100},{1500,3500,5400},{1400,2800,4300},
    {1300,2600,4100},{700,1700,2900},{250,1200,2100},{300,1700,2700},
    {280,2100,3000},{400,2400,3200},{500,1350,1700},{350,800,2200},
    {300,2200,3000},{1600,3000,4600},{1400,2700,4200}
};
static int32_t approach(int32_t value,int32_t target,int divisor) {
    int32_t delta=target-value, step=delta/divisor;
    if (!step&&delta) step=delta>0?1:-1;
    return value+step;
}
static uint32_t midi_millihz(int note) {
    static const uint32_t hz[12]={261626u,277183u,293665u,311127u,329628u,349228u,
        369994u,391995u,415305u,440000u,466164u,493883u};
    if (note<0) note=0;
    if (note>127) note=127;
    int octave=note/12-5;
    uint32_t value=hz[note%12];
    return octave>0?value<<(unsigned)octave:value>>(unsigned)-octave;
}
static uint32_t increment(uint32_t millihz) {
    const uint32_t unit=UINT32_MAX/VF_RATE;
    return (millihz/1000u)*unit+(millihz%1000u)*unit/1000u;
}
static unsigned current_pitch(const VfMouth *m) {
    const vf_segment *s=&m->voice.plan.segments[m->voice.segment_index];
    return (unsigned)((int)m->controls.pitch+s->pitch_semitones+(s->stress==2u?2:0));
}
void vm_init(VfMouth *m,uint32_t seed) {
    if (!m) return;
    unsigned char *bytes=(unsigned char *)m;
    for (size_t i=0;i<sizeof *m;++i) bytes[i]=0;
    vf_init(&m->voice,VF_RATE,seed);
    m->controls=(VmControls){57,100,128,12,170,160};
    m->smooth[0]=128*256;m->smooth[1]=12*256;
    m->smooth[2]=170*256;m->smooth[3]=160*256;
    m->observed_segment=UINT16_MAX;
    (void)vm_controls(m,m->controls);
}
int vm_controls(VfMouth *m,VmControls c) {
    if (!m||c.pitch<36u||c.pitch>84u||c.rate<50u||c.rate>200u) return 0;
    m->controls=c;
    return vf_set_controls(&m->voice,c.pitch,c.rate,m->voice.whisper,
        m->voice.morph,m->voice.spectral_tilt,m->voice.articulation);
}
int vm_mode(VfMouth *m,unsigned mode) {return m&&vf_set_synthesis_mode(&m->voice,mode);}
int vm_repeat(VfMouth *m,unsigned enabled) {return m&&vf_set_repeat(&m->voice,enabled);}
int vm_start(VfMouth *m,const vf_plan *plan) {
    if (!m||!vf_plan_valid(plan)||plan->truncated||vm_busy(m)) return 0;
    m->observed_segment=UINT16_MAX;m->coefficient_clock=0;m->dc_q8=0;m->pitch_inc=0;
    return vf_start(&m->voice,plan);
}
void vm_panic(VfMouth *m) {
    if (!m) return;
    vf_cancel(&m->voice);m->voice.noise_lp=0;m->dc_q8=0;m->pitch_inc=0;
    m->observed_segment=UINT16_MAX;m->coefficient_clock=0;
}
int vm_busy(const VfMouth *m) {return m&&vf_busy(&m->voice);}

static void coefficients(VfMouth *m,unsigned first) {
    vf_synth *s=&m->voice;
    const vf_segment *seg=&s->plan.segments[s->segment_index];
    unsigned ph=seg->phoneme,next=ph,anticipation=0;
    unsigned mouth=(unsigned)m->smooth[0]/256u,legato=(unsigned)m->smooth[3]/256u;
    uint32_t f0=midi_millihz((int)current_pitch(m));
    m->pitch_target=increment(f0);
    if (!m->pitch_inc) m->pitch_inc=m->pitch_target;
    /* Anticipate the next phoneme during the final third, up to half-way.
     * Silence and final phrase boundaries remain exact rests. */
    unsigned ni=s->segment_index+1u;
    if (ni==s->plan.count&&s->repeat) ni=0;
    if (ni<s->plan.count&&ph!=VF_PH_SIL&&
        s->plan.segments[ni].phoneme!=VF_PH_SIL&&s->segment_samples) {
        uint32_t start=s->segment_samples*2u/3u;
        if (s->segment_pos>start) {
            anticipation=(s->segment_pos-start)*128u/(s->segment_samples-start);
            anticipation=anticipation*legato/255u;
            next=s->plan.segments[ni].phoneme;
        }
    }
    uint32_t f[3];
    for (unsigned j=0;j<3u;++j) {
        uint32_t base=((uint32_t)tract[ph][j]*(256u-anticipation)+
            (uint32_t)tract[next][j]*anticipation)/256u;
        /* Aperture raises F1 while narrowing F2/F3 spacing. */
        unsigned scale=j==0u?65u+mouth*70u/255u:
            j==1u?118u-mouth*36u/255u:110u-mouth*20u/255u;
        f[j]=base*scale/100u;
        if (f[j]>10000u) f[j]=10000u;
        m->formant_target[j]=f[j]*(UINT32_MAX/VF_RATE);
        if (first) m->formant_inc[j]=m->formant_target[j];
    }
    for (unsigned i=0;i<8u;++i) {
        uint32_t h=f0*(i+1u)/1000u,score=0;
        for (unsigned j=0;j<3u;++j) {
            unsigned strength=j==0u?220u:j==1u?180u:110u;
            uint32_t distance=h>f[j]?h-f[j]:f[j]-h;
            uint32_t width=70u+f[j]/10u+legato/4u;
            score+=strength*width/(width+distance);
        }
        /* Cull explicit high partials. Triangle residuals remain: not bandlimited. */
        if (h>VF_RATE*9u/20u||ph==VF_PH_SIL) score=0;
        if (score>255u) score=255u;
        m->harmonic_target[i]=(uint8_t)score;
        if (first) m->harmonic_q8[i]=(int32_t)score*256;
    }
    ++m->coefficient_updates;
}
int16_t vm_next(VfMouth *m) {
    if (!vm_busy(m)) return 0;
    vf_synth *s=&m->voice;
    unsigned values[4]={m->controls.mouth,m->controls.breath,m->controls.brightness,m->controls.legato};
    for (unsigned i=0;i<4u;++i) m->smooth[i]=approach(m->smooth[i],(int32_t)values[i]*256,96);
    s->whisper=(uint8_t)((unsigned)m->smooth[1]/256u);
    s->spectral_tilt=(uint8_t)((unsigned)m->smooth[2]/256u);
    s->articulation=(uint8_t)(96u+(unsigned)m->smooth[3]/512u);
    unsigned changed=m->observed_segment!=s->segment_index||!s->segment_pos;
    unsigned first=m->observed_segment==UINT16_MAX;
    if (changed||!m->coefficient_clock) {
        coefficients(m,first);m->observed_segment=s->segment_index;m->coefficient_clock=64u;
    }
    --m->coefficient_clock;
    m->pitch_inc=(uint32_t)approach((int32_t)m->pitch_inc,(int32_t)m->pitch_target,128);
    /* Compensate the unsmoothed increment added by the frozen renderer using
     * unsigned modulo phase arithmetic. No phase reset on a live pitch change. */
    uint32_t original=increment(midi_millihz((int)s->midi_pitch+
        s->plan.segments[s->segment_index].pitch_semitones+
        (s->plan.segments[s->segment_index].stress==2u?2:0)));
    s->pitch_phase+=m->pitch_inc-original;
    for (unsigned i=0;i<3u;++i) {
        m->formant_inc[i]=(uint32_t)approach((int32_t)m->formant_inc[i],(int32_t)m->formant_target[i],128);
        s->formant_inc[i]=m->formant_inc[i];s->formant_step[i]=0;
    }
    for (unsigned i=0;i<8u;++i) {
        m->harmonic_q8[i]=approach(m->harmonic_q8[i],(int32_t)m->harmonic_target[i]*256,96);
        s->harmonic_gain[i]=(uint8_t)((unsigned)m->harmonic_q8[i]/256u);
    }
    unsigned silence=s->plan.segments[s->segment_index].phoneme==VF_PH_SIL;
    int16_t output=0;vf_render(s,&output,1);
    if (silence) {m->dc_q8=0;return 0;}
    int32_t value=output;
    m->dc_q8+=(value*256-m->dc_q8)/512;value-=m->dc_q8/256;
    if (value>18000) value=18000;
    if (value< -18000) value= -18000;
    return (int16_t)value;
}
void vm_render(VfMouth *m,int16_t *out,unsigned frames) {
    if (!out) return;
    for (unsigned i=0;i<frames;++i) out[i]=vm_next(m);
}
