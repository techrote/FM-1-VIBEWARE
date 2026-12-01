/* Native audition ABI: the same RenRuntime and 24k -> 44.1k adapter as target.
 * Build this file eight times with REN_KIND=0..7. Single caller; no audio heap.
 * This is cloud/native evaluation, not hardware timing or analogue evidence. */
#include <limits.h>
#include <string.h>
#include "../runtime.h"

#if defined(_WIN32)
#define REN_EXPORT __declspec(dllexport)
#else
#define REN_EXPORT __attribute__((visibility("default")))
#endif

enum { HOST_ABI=1, HOST_RATE=44100, HOST_MAX_FRAMES=8192, HOST_STATE_WORDS=21 };
static RenRuntime host;
static uint32_t host_peak;

REN_EXPORT unsigned ren_host_abi(void) { return HOST_ABI; }
REN_EXPORT const char *ren_host_name(void) { return REN_NAME; }
REN_EXPORT unsigned ren_host_kind(void) { return REN_KIND; }

REN_EXPORT void ren_host_reset(void) {
    memset(&host,0,sizeof host);
    host_peak=0;
    ren_prepare(&host);
}

/* Validate wide foreign inputs before narrowing into the target event ABI. */
REN_EXPORT int ren_host_event(int kind,int a,int b,int origin,int delta) {
    if(kind<REN_NOTE || kind>REN_RESET || a<0 || a>255 || b<0 || b>255 ||
       origin<0 || origin>1 || delta<INT16_MIN || delta>INT16_MAX) {
        ++host.rejected;
        return 0;
    }
    RenEvent e={(uint8_t)kind,(uint8_t)a,(uint8_t)b,(uint8_t)origin,(int16_t)delta};
    return ren_submit(&host,e);
}

REN_EXPORT int ren_host_render(int16_t *out,unsigned frames) {
    if(frames>HOST_MAX_FRAMES || (!out && frames))return -1;
    host_peak=0;
    for(unsigned at=0;at<frames;) {
        unsigned count=frames-at;
        if(count>256u)count=256u;
        int32_t block[512]={0};
        ren_audio(&host,block,count);
        if(host.peak>host_peak)host_peak=host.peak;
        for(unsigned i=0;i<count*2u;++i) {
            int32_t v=block[i];
            out[at*2u+i]=(int16_t)(v>INT16_MAX?INT16_MAX:v<INT16_MIN?INT16_MIN:v);
        }
        at+=count;
    }
    return (int)frames;
}

/* Fixed integer ABI, independent of compiler structure padding.
 * 0 ABI, 1 instrument, 2 scenes, 3 scene, 4..6 macros, 7 note, 8 velocity,
 * 9 gate, 10 extra-mode, 11 recall, 12 active, 13 queued, 14 overflows,
 * 15 rejected, 16 processed, 17 last render peak, 18 runtime bytes, 19 rate,
 * 20 panic barrier pending. */
REN_EXPORT unsigned ren_host_state(uint32_t *out,unsigned capacity) {
    if(!out || capacity<HOST_STATE_WORDS)return HOST_STATE_WORDS;
    ren_prepare(&host);
    const uint32_t state[HOST_STATE_WORDS]={
        HOST_ABI,REN_KIND,REN_SCENES,host.engine.scene,
        host.engine.macro[0],host.engine.macro[1],host.engine.macro[2],
        host.engine.note,host.engine.velocity,host.engine.gate,host.engine.frozen,
        host.engine.recalling,ren_active(&host.engine),host.write-host.read,
        host.overflows,host.rejected,host.processed,host_peak,sizeof host,HOST_RATE,
        host.panic_pending
    };
    memcpy(out,state,sizeof state);
    return HOST_STATE_WORDS;
}
