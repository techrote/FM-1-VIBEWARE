/* Host audition WAV transaction adapter. Linux uses the existing prospective
 * Xenoresonator stage; non-Linux retains checked direct output until its own
 * publication implementation is qualified. No change to synthesis or target. */
#ifndef FM1_SPEECH_AUDITION_WAV_H
#define FM1_SPEECH_AUDITION_WAV_H
#ifdef __linux__
#include "../xenoresonator/wav_stage_posix.h"
typedef WavStage SpeechWav;
static FILE *speech_wav_open(SpeechWav *s,const char *path) {
    return wav_stage_open(s,path);
}
static int speech_wav_finish(SpeechWav *s,FILE *f,int complete) {
    return wav_stage_finish(s,f,complete);
}
#else
typedef struct { int unused; } SpeechWav;
static FILE *speech_wav_open(SpeechWav *s,const char *path) {
    (void)s; return fopen(path,"wb");
}
static int speech_wav_finish(SpeechWav *s,FILE *f,int complete) {
    (void)s; if(fclose(f)) complete=0; return complete;
}
#endif
#endif
