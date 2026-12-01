#include "reference_runtime.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int32_t whole[2u * 44100u], partitioned[2u * 44100u];
int main(void) {
    RefRuntime a = {0}, b = {0};
    ref_audio(&a, 0, whole, 44100);
    for (unsigned i = 0; i < 88200; ++i) assert(!whole[i]);
    ref_audio(&a, REF_PLAY, whole, 44100);
    for (unsigned at = 0; at < 44100;) {
        unsigned n = (at % 257u) + 1u;
        if (n > 44100u - at) n = 44100u - at;
        ref_audio(&b, REF_PLAY, partitioned + 2u * at, n);
        at += n;
    }
    assert(!memcmp(whole, partitioned, sizeof whole));
    assert(a.phase == b.phase && a.level == b.level);
    int32_t peak = 0;
    unsigned crossings = 0;
    int64_t sum = 0;
    for (unsigned i = 0; i < 44100; ++i) {
        int32_t v = whole[2u * i];
        assert(v == whole[2u * i + 1u] && v >= -4096 && v <= 4096);
        int32_t mag = v < 0 ? -v : v;
        if (mag > peak) peak = mag;
        if (i && whole[2u * (i - 1u)] <= 0 && v > 0) ++crossings;
        sum += v;
    }
    assert(peak >= 4000 && crossings >= 439 && crossings <= 441);
    assert(sum > -44100 * 16 && sum < 44100 * 16);
    ref_audio(&a, 0, whole, 1024);
    for (unsigned i = 1024; i < 2048; ++i) assert(!whole[i]);
    assert(!a.level && !a.phase);
    ref_audio(&a, REF_PLAY, whole, 1024);
    ref_audio(&a, REF_PANIC | REF_PLAY, whole, 1024);
    for (unsigned i = 0; i < 2048; ++i) assert(!whole[i]);
    assert(!a.level && !a.phase);
    ref_audio(&a, REF_PLAY, whole, 1024);
    ref_audio(&a, 8u, whole, 1024);
    for (unsigned i = 0; i < 2048; ++i) assert(!whole[i]);
    for (unsigned trial = 0; trial < 10000; ++trial) {
        ref_audio(&a, trial % 3u, whole, trial % 256u + 1u);
        for (unsigned i = 0; i < 2u * (trial % 256u + 1u); ++i) assert(whole[i] >= -4096 && whole[i] <= 4096);
    }
    printf("reference PASS: exact partition, startup/stop/panic, 10000 rapid changes, peak=%d crossings=%u mean=%g\n",
           (int)peak, crossings, (double)sum / 44100.0);
    return 0;
}
