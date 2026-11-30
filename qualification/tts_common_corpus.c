/* TTS-INSTRUMENTS-002 common first-wave speech corpus replay.
 * Payloads/IDs track techrote/USBaudio-ESP32S3
 * tools/tts/comparative_corpus.json at 4927113c5d0f58e0ce7f03d45f19bdd5d186cd59.
 * Engine-specific control metadata is normalized here to FM-1 VOXFORM/GLOSSOLALIA.
 */
#include "../instruments/voxform/voxform.h"
#include "../instruments/glossolalia/gloss.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef enum { CORPUS_TEXT, CORPUS_PHONEMES } corpus_mode;
typedef struct { const char *id, *category, *payload; corpus_mode mode; int pitch_delta; unsigned rate; } corpus_item;

static const corpus_item corpus[] = {
    {"hello-world","ordinary","Hello world.",CORPUS_TEXT,0,100},
    {"machine-voice","ordinary","The machine has found its voice.",CORPUS_TEXT,0,100},
    {"seashells","consonant-contrast","She sells seashells by the seashore.",CORPUS_TEXT,0,100},
    {"pangram","broad-coverage","The quick brown fox jumps over the lazy dog.",CORPUS_TEXT,0,100},
    {"signal-statement","intonation","The signal is ready.",CORPUS_TEXT,0,100},
    {"signal-question","intonation","Is the signal ready?",CORPUS_TEXT,0,100},
    {"count-one-ten","numbers","Count from one to ten: one, two, three, four, five, six, seven, eight, nine, ten.",CORPUS_TEXT,0,100},
    {"word-music","musical-language","The word becomes music.",CORPUS_TEXT,0,100},
    {"vowel-words","vowel-contrast","Beat bit bet bat bot bought book boot bird bait bite boat boy bout.",CORPUS_TEXT,0,100},
    {"consonant-words","consonant-contrast","Pat bat, tan Dan, coat goat, fan van, sip zip, thin then, ship vision, chin gin.",CORPUS_TEXT,0,100},
    {"punctuation","punctuation","Ready, steady, speak; pause. Are we ready? Yes!",CORPUS_TEXT,0,100},
    {"long-phrase","long-form","A small offline speech instrument should remain responsive while it receives commands, changes voice settings, survives stream transitions, and continues to produce bounded deterministic audio without relying on a network connection.",CORPUS_TEXT,0,100},
    {"phoneme-vowels","explicit-phonemes","IY1 IH1 EH1 AE1 AA1 AO1 UH1 UW1 ER1 EY1 AY1 OW1 OY1 AW1",CORPUS_PHONEMES,0,100},
    {"phoneme-consonants","explicit-phonemes","P B T D K G F V TH DH S Z SH ZH CH JH M N NG L R W Y HH",CORPUS_PHONEMES,0,100},
    {"phoneme-diphthongs","diphthongs","EY1 AY1 OW1 OY1 AW1 PAU EY2 AY2 OW2 OY2 AW2",CORPUS_PHONEMES,0,100},
    {"pitched-vowels-high","musical-vocalisation","AA1 IY2 OW1 UW2 AE1 ER2",CORPUS_PHONEMES,7,70},
    {"pitched-vowels-low","musical-vocalisation","UW2 AO1 AA2 ER1 IY2",CORPUS_PHONEMES,-5,145}
};

typedef struct { uint64_t hash, frames, nonzero; unsigned peak; } render_receipt;

static render_receipt render_plan(const vf_plan *plan, unsigned midi, unsigned rate, uint32_t seed) {
    vf_synth synth;
    int16_t block[128];
    render_receipt receipt={1469598103934665603ull,0,0,0};
    unsigned guard=0;
    vf_init(&synth,VF_RATE,seed);
    assert(vf_set_controls(&synth,midi,rate,0,128,170,190));
    assert(vf_set_synthesis_mode(&synth,1));
    assert(vf_start(&synth,plan));
    while(vf_busy(&synth) && guard++<40000u) {
        vf_render(&synth,block,128u);
        for(unsigned i=0;i<128u;i++) {
            int value=block[i], magnitude=value<0?-value:value;
            uint16_t raw=(uint16_t)block[i];
            receipt.hash^=(uint8_t)(raw&255u);receipt.hash*=1099511628211ull;
            receipt.hash^=(uint8_t)(raw>>8);receipt.hash*=1099511628211ull;
            receipt.nonzero+=(value!=0);
            if((unsigned)magnitude>receipt.peak)receipt.peak=(unsigned)magnitude;
        }
        receipt.frames+=128u;
    }
    assert(!vf_busy(&synth));
    assert(receipt.nonzero>64u && receipt.peak>100u);
    return receipt;
}

static int same_receipt(render_receipt a, render_receipt b) {
    return a.hash==b.hash && a.frames==b.frames && a.nonzero==b.nonzero && a.peak==b.peak;
}

int main(void) {
    const gl_settings base={0x43f19a2du,120u,12u,52u,0u,160u,160u,0u,0u};
    uint64_t aggregate=1469598103934665603ull;
    assert(sizeof corpus/sizeof corpus[0]==17u);
    for(unsigned i=0;i<sizeof corpus/sizeof corpus[0];i++) {
        const corpus_item *item=&corpus[i];
        vf_plan vox,gloss;
        gl_settings settings=base;
        int status=item->mode==CORPUS_TEXT?vf_plan_text(&vox,item->payload):vf_plan_phonemes(&vox,item->payload);
        assert(status==0 && vf_plan_valid(&vox));
        settings.root_midi=(uint8_t)(57+item->pitch_delta);
        assert(settings.root_midi>=36u && settings.root_midi<=84u);
        assert(item->mode==CORPUS_TEXT?gl_from_text(&gloss,item->payload,&settings):gl_from_phonemes(&gloss,item->payload,&settings));
        assert(vf_plan_valid(&gloss));
        render_receipt va=render_plan(&vox,settings.root_midi,item->rate,0x13579bdu+i);
        render_receipt vb=render_plan(&vox,settings.root_midi,item->rate,0x13579bdu+i);
        render_receipt ga=render_plan(&gloss,settings.root_midi,item->rate,0x2468aceu+i);
        render_receipt gb=render_plan(&gloss,settings.root_midi,item->rate,0x2468aceu+i);
        assert(same_receipt(va,vb) && same_receipt(ga,gb));
        aggregate^=va.hash;aggregate*=1099511628211ull;
        aggregate^=ga.hash;aggregate*=1099511628211ull;
        printf("CORPUS id=%s category=%s mode=%s vox_segments=%u gloss_segments=%u vox_frames=%llu gloss_frames=%llu vox_hash=%016llx gloss_hash=%016llx\n",
               item->id,item->category,item->mode==CORPUS_TEXT?"text":"phonemes",
               vox.count,gloss.count,(unsigned long long)va.frames,(unsigned long long)ga.frames,
               (unsigned long long)va.hash,(unsigned long long)ga.hash);
    }
    printf("COMMON_CORPUS_PASS items=17 aggregate=%016llx source=USBaudio-ESP32S3@4927113c5d0f58e0ce7f03d45f19bdd5d186cd59 render_rate=%u\n",
           (unsigned long long)aggregate,VF_RATE);
    return 0;
}
