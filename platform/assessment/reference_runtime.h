/* Original VIBEWARE reference: bounded interpolated 440 Hz sine. */
#ifndef VIBEWARE_REFERENCE_RUNTIME_H
#define VIBEWARE_REFERENCE_RUNTIME_H
#include <stdint.h>
enum { REF_PLAY = 1u, REF_PANIC = 2u };
typedef struct { uint32_t phase; uint16_t level; } RefRuntime;
static const int16_t ref_sine[64] = {
    0,401,799,1189,1567,1931,2276,2598,2896,3166,3406,3612,3784,3920,4017,4076,
    4096,4076,4017,3920,3784,3612,3406,3166,2896,2598,2276,1931,1567,1189,799,401,
    0,-401,-799,-1189,-1567,-1931,-2276,-2598,-2896,-3166,-3406,-3612,-3784,-3920,-4017,-4076,
    -4096,-4076,-4017,-3920,-3784,-3612,-3406,-3166,-2896,-2598,-2276,-1931,-1567,-1189,-799,-401
};
static inline void ref_audio(RefRuntime *r, uint32_t command, int32_t *out, uint32_t frames) {
    if ((command & REF_PANIC) || (command & ~3u)) {
        r->phase = 0; r->level = 0;
        for (uint32_t i = 0; i < 2u * frames; ++i) out[i] = 0;
        return;
    }
    for (uint32_t i = 0; i < frames; ++i) {
        if (command & REF_PLAY) { if (r->level < 512u) ++r->level; }
        else if (r->level) --r->level;
        int32_t v = 0;
        if (r->level) {
            unsigned k = r->phase >> 26;
            int32_t a = ref_sine[k], b = ref_sine[(k + 1u) & 63u];
            int32_t fraction = (int32_t)((r->phase >> 10) & 65535u);
            v = (a + (b - a) * fraction / 65536) * (int32_t)r->level / 512;
            r->phase += UINT32_C(42852281); /* nearest increment: 440 Hz at 44100 Hz */
        } else r->phase = 0;
        out[2u * i] = out[2u * i + 1u] = v;
    }
}
#endif
