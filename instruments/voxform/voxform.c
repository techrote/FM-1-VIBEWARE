#include "voxform.h"

static size_t vf_strlen(const char *s){size_t n=0;while(s&&s[n])++n;return n;}
static int vf_memeq(const char *a,const char *b,size_t n){for(size_t i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static int vf_streq(const char *a,const char *b){size_t i=0;while(a[i]&&b[i]){if(a[i]!=b[i])return 0;++i;}return a[i]==b[i];}
static int vf_isalpha(unsigned char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z');}
static int vf_isspace(unsigned char c){return c==' '||c=='\t'||c=='\n'||c=='\r'||c=='\f'||c=='\v';}
static char vf_upper(unsigned char c){return (char)((c>='a'&&c<='z')?c-('a'-'A'):c);}
static char vf_lower(unsigned char c){return (char)((c>='A'&&c<='Z')?c+('a'-'A'):c);}
static const char *vf_find(const char *s,char c){while(*s){if(*s==c)return s;++s;}return c==0?s:0;}

typedef struct {
    const char *name;
    uint16_t duration_ms;
    uint16_t f1, f2, f3;
    uint8_t a1, a2, a3;
    uint8_t voiced;
    uint8_t noise;
} vf_def;

/* Original compact parameter table. Values are deliberately approximate and
 * intended for a synthetic musical voice, not a physiological speech model. */
static const vf_def defs[VF_PH_COUNT] = {
    {"SIL", 70,    0,    0,    0,   0,   0,   0, 0,   0},
    {"AA", 110,  730, 1090, 2440, 255, 150,  75, 1,  12},
    {"AE", 105,  660, 1720, 2410, 255, 165,  72, 1,  10},
    {"AH", 100,  600, 1220, 2550, 245, 145,  65, 1,  16},
    {"EH", 100,  530, 1840, 2480, 248, 160,  68, 1,  10},
    {"IH",  95,  400, 1990, 2550, 240, 166,  62, 1,  10},
    {"IY", 105,  300, 2300, 3000, 236, 174,  54, 1,   8},
    {"AO", 110,  570,  840, 2410, 255, 142,  72, 1,  12},
    {"UH", 100,  440, 1020, 2240, 250, 148,  65, 1,  12},
    {"UW", 110,  300,  870, 2240, 240, 140,  56, 1,   8},
    {"OW", 110,  450,  900, 2500, 250, 144,  62, 1,  10},
    {"P",   55,  800, 1700, 3000,  80, 150, 190, 0, 255},
    {"B",   60,  700, 1400, 2600, 110, 130,  95, 1,  85},
    {"T",   50, 1500, 3000, 4200,  70, 160, 220, 0, 255},
    {"D",   58, 1200, 2600, 3500, 105, 145, 105, 1,  90},
    {"K",   58, 1300, 2200, 3600,  80, 155, 215, 0, 255},
    {"G",   65,  900, 1900, 3000, 115, 145, 100, 1,  90},
    {"F",   75, 1000, 2800, 4300,  50, 150, 230, 0, 255},
    {"V",   80,  900, 2500, 3900,  85, 145, 150, 1, 150},
    {"TH",  75, 1200, 2600, 4100,  55, 145, 220, 0, 255},
    {"DH",  80,  900, 2200, 3600,  90, 140, 145, 1, 145},
    {"S",   85, 1800, 3900, 6100,  25, 130, 255, 0, 255},
    {"Z",   85, 1500, 3500, 5400,  65, 135, 190, 1, 180},
    {"SH",  95, 1400, 2800, 4300,  35, 170, 245, 0, 255},
    {"ZH",  95, 1300, 2600, 4100,  65, 165, 180, 1, 185},
    {"HH",  70,  700, 1700, 2900,  65, 120, 155, 0, 220},
    {"M",   85,  250, 1200, 2100, 210,  80,  45, 1,  28},
    {"N",   80,  300, 1700, 2700, 205, 100,  50, 1,  30},
    {"NG",  90,  280, 2100, 3000, 205, 105,  48, 1,  35},
    {"L",   80,  400, 2400, 3200, 205, 150,  58, 1,  25},
    {"R",   90,  500, 1350, 1700, 225, 165, 100, 1,  24},
    {"W",   80,  350,  800, 2200, 220, 135,  55, 1,  20},
    {"Y",   75,  300, 2200, 3000, 210, 170,  55, 1,  18},
    {"CH",  80, 1600, 3000, 4600,  45, 160, 240, 0, 255},
    {"J",   85, 1400, 2700, 4200,  80, 155, 185, 1, 185}
};

typedef struct { const char *word; const char *phonemes; } vf_lex;
static const vf_lex lexicon[] = {
    {"hello", "HH EH L OW"},
    {"machine", "M AH SH IY N"},
    {"voice", "V OY S"},
    {"vocal", "V OW K AH L"},
    {"speech", "S P IY CH"},
    {"synth", "S IH N TH"},
    {"synthesis", "S IH N TH EH S IH S"},
    {"music", "M Y UW Z IH K"},
    {"robot", "R OW B AA T"},
    {"cyber", "S AY B ER"},
    {"sand", "S AE N D"},
    {"formant", "F AO R M AH N T"},
    {"artificial", "AA R T IH F IH SH AH L"},
    {"language", "L AE NG G W IH J"},
    {"glossolalia", "G L AA S OW L EY L IY AH"},
    {"phonetic", "F OW N EH T IH K"},
    {"instrument", "IH N S T R AH M EH N T"},
    {"signal", "S IH G N AH L"}
};

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state ? *state : 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static int32_t tri(uint32_t phase) {
    uint32_t q = phase >> 16;
    int32_t v = (int32_t)(q < 32768u ? q : 65535u - q);
    return v * 2 - 32767;
}

static int16_t sat16(int32_t v) {
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

static int vowel(vf_phoneme p) {
    return p >= VF_PH_AA && p <= VF_PH_OW;
}

const char *vf_phoneme_name(vf_phoneme p) {
    if ((unsigned)p >= VF_PH_COUNT) return "?";
    return defs[p].name;
}

int vf_phoneme_from_name(const char *name, size_t len, vf_phoneme *out) {
    static const struct { const char *alias; vf_phoneme p; } aliases[] = {
        {"AY", VF_PH_AE}, {"EY", VF_PH_EH}, {"ER", VF_PH_R}, {"OY", VF_PH_AO},
        {"AW", VF_PH_AA}, {"JH", VF_PH_J}, {"PAU", VF_PH_SIL}
    };
    unsigned i;
    if (!name || !len || !out) return 0;
    for (i = 0; i < VF_PH_COUNT; ++i) {
        size_t n = vf_strlen(defs[i].name);
        if (n == len && vf_memeq(defs[i].name, name, len)) { *out = (vf_phoneme)i; return 1; }
    }
    for (i = 0; i < sizeof aliases / sizeof aliases[0]; ++i) {
        size_t n = vf_strlen(aliases[i].alias);
        if (n == len && vf_memeq(aliases[i].alias, name, len)) { *out = aliases[i].p; return 1; }
    }
    return 0;
}

void vf_plan_clear(vf_plan *plan) {
    if (plan) {
        unsigned char *p = (unsigned char *)plan;
        for (size_t i = 0; i < sizeof *plan; ++i) p[i] = 0;
    }
}

int vf_plan_append(vf_plan *plan, vf_phoneme p, unsigned duration_ms, int pitch, unsigned stress) {
    if (!plan || (unsigned)p >= VF_PH_COUNT || duration_ms < 10u || duration_ms > 2000u || pitch < -24 || pitch > 24 || stress > 2u) return 0;
    if (plan->count >= VF_MAX_SEGMENTS) { plan->truncated = 1; return 0; }
    plan->segments[plan->count].phoneme = (uint8_t)p;
    plan->segments[plan->count].duration_ms = (uint16_t)duration_ms;
    plan->segments[plan->count].pitch_semitones = (int8_t)pitch;
    plan->segments[plan->count].stress = (uint8_t)stress;
    ++plan->count;
    return 1;
}

int vf_plan_valid(const vf_plan *plan) {
    if (!plan || !plan->count || plan->count > VF_MAX_SEGMENTS) return 0;
    for (unsigned i = 0; i < plan->count; ++i) {
        const vf_segment *seg = &plan->segments[i];
        if (seg->phoneme >= VF_PH_COUNT || seg->stress > 2u ||
            seg->duration_ms < 10u || seg->duration_ms > 2000u ||
            seg->pitch_semitones < -24 || seg->pitch_semitones > 24) return 0;
    }
    return 1;
}

static int append_default(vf_plan *plan, vf_phoneme p) {
    return vf_plan_append(plan, p, defs[p].duration_ms, 0, vowel(p) ? 1u : 0u);
}

static int symbol_eq(const char *s,size_t len,const char *literal) {
    size_t n=vf_strlen(literal);return n==len&&vf_memeq(s,literal,len);
}
static int append_transition(vf_plan *plan,vf_phoneme a,vf_phoneme b,unsigned stress) {
    unsigned da=defs[a].duration_ms*3u/4u,db=defs[b].duration_ms*3u/4u;
    if (da < 40u) da = 40u;
    if (db < 40u) db = 40u;
    if(!vf_plan_append(plan,a,da,0,stress))return 0;
    if(!vf_plan_append(plan,b,db,0,0u))return 0;
    return 1;
}

static int append_symbol_string(vf_plan *plan, const char *s) {
    while (*s) {
        const char *start;
        size_t len;
        vf_phoneme p;
        unsigned stress = 0;
        int explicit_stress = 0;
        while (*s == ' ') ++s;
        if (!*s) break;
        start = s;
        while (*s && *s != ' ') ++s;
        len = (size_t)(s - start);
        if (len && start[len - 1] >= '0' && start[len - 1] <= '2') {
            stress = (unsigned)(start[len - 1] - '0');
            explicit_stress = 1;
            --len;
        }
        {
            unsigned resolved=explicit_stress?stress:1u;
            vf_phoneme a=VF_PH_COUNT,b=VF_PH_COUNT;
            if(symbol_eq(start,len,"AY")){a=VF_PH_AE;b=VF_PH_IH;}
            else if(symbol_eq(start,len,"EY")){a=VF_PH_EH;b=VF_PH_IY;}
            else if(symbol_eq(start,len,"OY")){a=VF_PH_AO;b=VF_PH_IY;}
            else if(symbol_eq(start,len,"AW")){a=VF_PH_AA;b=VF_PH_UW;}
            else if(symbol_eq(start,len,"ER")){a=VF_PH_UH;b=VF_PH_R;}
            if(a!=VF_PH_COUNT){
                if(!append_transition(plan,a,b,resolved))return plan->truncated?1:0;
                continue;
            }
        }
        if (!vf_phoneme_from_name(start, len, &p)) return 0;
        if (!vf_plan_append(plan, p, defs[p].duration_ms, 0, explicit_stress ? stress : (vowel(p) ? 1u : 0u))) return plan->truncated ? 1 : 0;
    }
    return 1;
}

int vf_plan_phonemes(vf_plan *plan, const char *symbols) {
    char upper[VF_TEXT_MAX + 1u];
    size_t i, n;
    if (!plan || !symbols) return -1;
    vf_plan_clear(plan);
    n = vf_strlen(symbols);
    if (n > VF_TEXT_MAX) return -1;
    for (i = 0; i < n; ++i) upper[i] = vf_upper((unsigned char)symbols[i]);
    upper[n] = 0;
    if (!append_symbol_string(plan, upper)) { vf_plan_clear(plan); return -1; }
    return plan->count ? (plan->truncated ? 1 : 0) : 2;
}

static int append_word(vf_plan *plan, const char *word) {
    size_t i, n = vf_strlen(word);
    for (i = 0; i < sizeof lexicon / sizeof lexicon[0]; ++i) {
        if (vf_streq(word, lexicon[i].word)) return append_symbol_string(plan, lexicon[i].phonemes);
    }
    for (i = 0; i < n; ) {
        char c = word[i], d = i + 1u < n ? word[i + 1u] : 0;
        if (c == 't' && d == 'h') { if (!append_default(plan, VF_PH_TH)) return 1; i += 2; continue; }
        if (c == 's' && d == 'h') { if (!append_default(plan, VF_PH_SH)) return 1; i += 2; continue; }
        if (c == 'c' && d == 'h') { if (!append_default(plan, VF_PH_CH)) return 1; i += 2; continue; }
        if (c == 'p' && d == 'h') { if (!append_default(plan, VF_PH_F)) return 1; i += 2; continue; }
        if (c == 'n' && d == 'g') { if (!append_default(plan, VF_PH_NG)) return 1; i += 2; continue; }
        if (c == 'e' && d == 'e') { if (!append_default(plan, VF_PH_IY)) return 1; i += 2; continue; }
        if (c == 'e' && d == 'a') { if (!append_default(plan, VF_PH_IY)) return 1; i += 2; continue; }
        if (c == 'o' && d == 'o') { if (!append_default(plan, VF_PH_UW)) return 1; i += 2; continue; }
        if (c == 'a' && (d == 'i' || d == 'y')) { if (!append_default(plan, VF_PH_EH)) return 1; i += 2; continue; }
        if (c == 'o' && (d == 'u' || d == 'w')) { if (!append_default(plan, VF_PH_AA)) return 1; i += 2; continue; }
        if (c == 'q' && d == 'u') { if (!append_default(plan, VF_PH_K) || !append_default(plan, VF_PH_W)) return 1; i += 2; continue; }
        if (c == 'e' && i + 1u == n && n > 2u) { ++i; continue; }
        switch (c) {
            case 'a': if (!append_default(plan, VF_PH_AE)) return 1; break;
            case 'b': if (!append_default(plan, VF_PH_B)) return 1; break;
            case 'c': case 'k': case 'q': if (!append_default(plan, VF_PH_K)) return 1; break;
            case 'd': if (!append_default(plan, VF_PH_D)) return 1; break;
            case 'e': if (!append_default(plan, VF_PH_EH)) return 1; break;
            case 'f': if (!append_default(plan, VF_PH_F)) return 1; break;
            case 'g': if (!append_default(plan, VF_PH_G)) return 1; break;
            case 'h': if (!append_default(plan, VF_PH_HH)) return 1; break;
            case 'i': if (!append_default(plan, VF_PH_IH)) return 1; break;
            case 'j': if (!append_default(plan, VF_PH_J)) return 1; break;
            case 'l': if (!append_default(plan, VF_PH_L)) return 1; break;
            case 'm': if (!append_default(plan, VF_PH_M)) return 1; break;
            case 'n': if (!append_default(plan, VF_PH_N)) return 1; break;
            case 'o': if (!append_default(plan, VF_PH_OW)) return 1; break;
            case 'p': if (!append_default(plan, VF_PH_P)) return 1; break;
            case 'r': if (!append_default(plan, VF_PH_R)) return 1; break;
            case 's': if (!append_default(plan, VF_PH_S)) return 1; break;
            case 't': if (!append_default(plan, VF_PH_T)) return 1; break;
            case 'u': if (!append_default(plan, VF_PH_AH)) return 1; break;
            case 'v': if (!append_default(plan, VF_PH_V)) return 1; break;
            case 'w': if (!append_default(plan, VF_PH_W)) return 1; break;
            case 'x': if (!append_default(plan, VF_PH_K) || !append_default(plan, VF_PH_S)) return 1; break;
            case 'y': if (!append_default(plan, VF_PH_Y)) return 1; break;
            case 'z': if (!append_default(plan, VF_PH_Z)) return 1; break;
            default: return 0;
        }
        ++i;
    }
    return 1;
}

int vf_plan_text(vf_plan *plan, const char *text) {
    char word[64];
    size_t wi = 0, i, n;
    int saw_word = 0;
    if (!plan || !text) return -1;
    vf_plan_clear(plan);
    n = vf_strlen(text);
    if (n > VF_TEXT_MAX) return -1;
    for (i = 0; i <= n; ++i) {
        unsigned char uc = (unsigned char)text[i];
        int alpha = vf_isalpha(uc);
        if (alpha) {
            if (wi + 1u >= sizeof word) { vf_plan_clear(plan); return -1; }
            word[wi++] = vf_lower(uc);
            continue;
        }
        if (text[i] == '\'' || text[i] == '-') continue;
        if (wi) {
            word[wi] = 0;
            if (!append_word(plan, word)) { vf_plan_clear(plan); return -1; }
            saw_word = 1;
            wi = 0;
            if (plan->truncated) return 1;
        }
        if (!text[i]) break;
        if (vf_isspace(uc)) continue;
        if (vf_find(".,!?;:", text[i])) {
            if (saw_word && plan->count && plan->segments[plan->count - 1u].phoneme != VF_PH_SIL) {
                unsigned pause = vf_find(".!?", text[i]) ? 130u : 65u;
                if (!vf_plan_append(plan, VF_PH_SIL, pause, 0, 0)) return 1;
            }
            continue;
        }
        vf_plan_clear(plan);
        return -1;
    }
    while (plan->count && plan->segments[plan->count - 1u].phoneme == VF_PH_SIL) --plan->count;
    return plan->count ? (plan->truncated ? 1 : 0) : 2;
}

static uint32_t phase_inc(uint32_t hz, uint32_t rate) {
    uint32_t unit;
    if (!rate) return 0u;
    unit = 0xffffffffu / rate;
    return hz * unit;
}

static uint32_t midi_millihz(int midi) {
    static const uint32_t milli_hz[12] = {
        261626u, 277183u, 293665u, 311127u, 329628u, 349228u,
        369994u, 391995u, 415305u, 440000u, 466164u, 493883u
    };
    int oct, note;
    uint32_t mhz;
    if (midi < 0) midi = 0;
    if (midi > 127) midi = 127;
    oct = midi / 12 - 5;
    note = midi % 12;
    mhz = milli_hz[note];
    if (oct > 0) mhz <<= (unsigned)oct;
    else if (oct < 0) mhz >>= (unsigned)(-oct);
    return mhz;
}

static uint32_t midi_phase_inc(int midi, uint32_t rate) {
    uint32_t mhz = midi_millihz(midi), unit;
    if (!rate) return 0u;
    unit = 0xffffffffu / rate;
    return (mhz / 1000u) * unit + ((mhz % 1000u) * unit) / 1000u;
}

void vf_init(vf_synth *s, uint32_t rate, uint32_t seed) {
    if (!s) return;
    {
        unsigned char *p = (unsigned char *)s;
        for (size_t i = 0; i < sizeof *s; ++i) p[i] = 0;
    }
    s->sample_rate = rate ? rate : VF_RATE;
    s->rng = seed ? seed : 1u;
    s->midi_pitch = 57u;
    s->rate_percent = 100u;
    s->morph = 128u;
    s->spectral_tilt = 128u;
    s->articulation = 128u;
    s->synthesis_mode = 1u;
}

int vf_set_controls(vf_synth *s, unsigned midi, unsigned rate_percent, unsigned whisper,
                    unsigned morph, unsigned tilt, unsigned articulation) {
    if (!s || midi < 36u || midi > 84u || rate_percent < 50u || rate_percent > 200u || whisper > 255u || morph > 255u || tilt > 255u || articulation > 255u) return 0;
    s->midi_pitch = (uint8_t)midi;
    s->rate_percent = (uint16_t)rate_percent;
    s->whisper = (uint8_t)whisper;
    s->morph = (uint8_t)morph;
    s->spectral_tilt = (uint8_t)tilt;
    s->articulation = (uint8_t)articulation;
    return 1;
}

int vf_set_synthesis_mode(vf_synth *s, unsigned mode) {
    if (!s || mode > 1u) return 0;
    s->synthesis_mode = (uint8_t)mode;
    return 1;
}

int vf_set_repeat(vf_synth *s, unsigned enabled) {
    if (!s || enabled > 1u) return 0;
    s->repeat = (uint8_t)enabled;
    return 1;
}

static uint32_t scaled_formant(const vf_synth *s, uint32_t hz, unsigned index) {
    int scale = 85 + (int)s->morph * 30 / 255;
    if (index == 1u) scale += ((int)s->morph - 128) / 16;
    if (index == 2u) scale += ((int)s->morph - 128) / 12;
    hz = hz * (uint32_t)(scale < 60 ? 60 : scale) / 100u;
    if (hz > s->sample_rate / 2u - 100u) hz = s->sample_rate / 2u - 100u;
    return hz;
}

static void begin_segment(vf_synth *s) {
    const vf_segment *seg = &s->plan.segments[s->segment_index];
    const vf_def *d = &defs[seg->phoneme];
    uint32_t samples = seg->duration_ms ? seg->duration_ms : d->duration_ms;
    uint32_t target[3];
    unsigned i;
    if (s->sample_rate && samples <= 2000u && s->sample_rate <= 1000000u)
        samples = (samples * s->sample_rate) / 10u / s->rate_percent;
    else samples = 8u;
    if (samples < 8u) samples = 8u;
    s->segment_samples = samples;
    s->segment_pos = 0;
    s->formant_hz[0] = scaled_formant(s, d->f1, 0);
    s->formant_hz[1] = scaled_formant(s, d->f2, 1);
    s->formant_hz[2] = scaled_formant(s, d->f3, 2);
    target[0] = phase_inc(s->formant_hz[0], s->sample_rate);
    target[1] = phase_inc(s->formant_hz[1], s->sample_rate);
    target[2] = phase_inc(s->formant_hz[2], s->sample_rate);
    for (i = 0; i < 3u; ++i) {
        uint32_t start_inc = s->formant_inc[i] ? s->formant_inc[i] : target[i];
        int32_t delta = (int32_t)target[i] - (int32_t)start_inc;
        s->formant_inc[i] = start_inc;
        s->formant_step[i] = delta / (int32_t)s->segment_samples;
    }
    {
        const unsigned amp[3] = {d->a1,d->a2,d->a3};
        uint32_t f0 = midi_millihz((int)s->midi_pitch + seg->pitch_semitones +
                                   (seg->stress == 2u ? 2 : 0)) / 1000u;
        if (!f0) f0 = 1u;
        for (i = 0; i < 8u; ++i) {
            uint32_t harmonic = f0 * (i + 1u), score = 0u;
            for (unsigned j = 0; j < 3u; ++j) {
                uint32_t formant = s->formant_hz[j];
                uint32_t distance = harmonic > formant ? harmonic - formant : formant - harmonic;
                uint32_t width = 90u + formant / 12u;
                score += (uint32_t)amp[j] * width / (width + distance);
            }
            s->harmonic_gain[i] = (uint8_t)(score > 255u ? 255u : score);
        }
    }
}

int vf_start(vf_synth *s, const vf_plan *plan) {
    if (!s || !vf_plan_valid(plan) || s->playing) return 0;
    vf_plan_clear(&s->plan);
    s->plan.count = plan->count;
    s->plan.truncated = plan->truncated;
    for (unsigned i = 0; i < plan->count; ++i) s->plan.segments[i] = plan->segments[i];
    s->segment_index = 0;
    s->pitch_phase = 0;
    s->playing = 1;
    begin_segment(s);
    return 1;
}

void vf_cancel(vf_synth *s) {
    if (!s) return;
    s->playing = 0;
    s->segment_pos = 0;
    s->segment_samples = 0;
    s->segment_index = 0;
}

int vf_trigger_phoneme(vf_synth *s, vf_phoneme p, unsigned stress) {
    vf_plan plan;
    if ((unsigned)p >= VF_PH_COUNT || stress > 2u) return 0;
    vf_plan_clear(&plan);
    if (!vf_plan_append(&plan, p, defs[p].duration_ms, 0, stress)) return 0;
    return vf_start(s, &plan);
}

int vf_busy(const vf_synth *s) { return s && s->playing; }

void vf_render(vf_synth *s, int16_t *out, unsigned frames) {
    unsigned n;
    if (!s || !out) return;
    for (n = 0; n < frames; ++n) {
        const vf_segment *seg;
        const vf_def *d;
        uint32_t noise_u;
        int32_t noise, glot, source, carrier[3], mixed;
        int32_t sum;
        uint32_t env = 32767u;
        uint32_t attack, release, remain;
        int pitch;
        unsigned a1, a2, a3;
        if (!s->playing) { out[n] = 0; continue; }
        seg = &s->plan.segments[s->segment_index];
        d = &defs[seg->phoneme];
        pitch = (int)s->midi_pitch + seg->pitch_semitones + (seg->stress == 2u ? 2 : 0);
        s->pitch_phase += midi_phase_inc(pitch, s->sample_rate);
        glot = tri(s->pitch_phase);
        noise_u = xorshift32(&s->rng);
        noise = (int32_t)(noise_u >> 16) - 32768;
        if (d->voiced) source = (glot * (int32_t)(255u - s->whisper) + noise * (int32_t)s->whisper) / 255;
        else source = noise;
        source = (source * (int32_t)(d->voiced ? (255u - d->noise / 3u) : d->noise)) / 255;
        if (s->synthesis_mode == 0u) {
            for (unsigned i = 0; i < 3u; ++i) {
                s->formant_inc[i] = (uint32_t)((int32_t)s->formant_inc[i] + s->formant_step[i]);
                s->formant_phase[i] += s->formant_inc[i];
                carrier[i] = tri(s->formant_phase[i]);
            }
            a1 = d->a1;
            a2 = d->a2 * (64u + s->spectral_tilt * 3u / 4u) / 255u;
            a3 = d->a3 * (32u + s->spectral_tilt * 7u / 8u) / 255u;
            sum = carrier[0] * (int32_t)a1 + carrier[1] * (int32_t)a2 + carrier[2] * (int32_t)a3;
            mixed = sum / (int32_t)(a1 + a2 + a3 + 1u);
            if (d->voiced) mixed = (mixed * 3 + source) / 4;
            else mixed = (mixed + source * 2) / 3;
        } else if (d->voiced) {
            int32_t harmonic_sum = 0;
            unsigned harmonic_weight = 0;
            for (unsigned i = 0; i < 8u; ++i) {
                unsigned tilt = 256u - i * (255u - s->spectral_tilt) / 10u;
                unsigned gain = (unsigned)s->harmonic_gain[i] * tilt / 256u;
                harmonic_sum += tri(s->pitch_phase * (i + 1u)) * (int32_t)gain;
                harmonic_weight += gain;
            }
            mixed = harmonic_weight ? harmonic_sum / (int32_t)harmonic_weight : source;
            mixed = (mixed * 3 + source) / 4;
        } else {
            s->noise_lp += (noise - s->noise_lp) >> 3;
            mixed = (source * 2 + (noise - s->noise_lp)) / 3;
        }
        attack = s->sample_rate * (4u + (255u - s->articulation) / 24u) / 1000u;
        release = s->sample_rate * (6u + (255u - s->articulation) / 18u) / 1000u;
        if (!attack) attack = 1;
        if (!release) release = 1;
        if (s->segment_pos < attack) env = s->segment_pos * 32767u / attack;
        remain = s->segment_samples - s->segment_pos;
        if (remain < release) {
            uint32_t rr = remain * 32767u / release;
            if (rr < env) env = rr;
        }
        if (seg->stress == 2u) env = env > 28672u ? 32767u : env * 9u / 8u;
        else if (seg->stress == 0u && vowel((vf_phoneme)seg->phoneme)) env = env * 7u / 8u;
        out[n] = sat16(mixed * (int32_t)env / 65534);
        ++s->segment_pos;
        if (s->segment_pos >= s->segment_samples) {
            ++s->segment_index;
            if (s->segment_index >= s->plan.count) {
                if (s->repeat) {
                    s->segment_index = 0;
                    s->pitch_phase = 0;
                    begin_segment(s);
                } else {
                    s->playing = 0;
                    s->segment_pos = s->segment_samples = 0;
                }
            } else begin_segment(s);
        }
    }
}
