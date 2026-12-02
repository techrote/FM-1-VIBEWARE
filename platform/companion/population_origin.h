/* Local foreground lease generations. No wire identifiers or ABI. */
#ifndef VW_POPULATION_ORIGIN_H
#define VW_POPULATION_ORIGIN_H
#include <stdint.h>
typedef struct { uint32_t last, live; } PopOrigin;
/* Zero is reserved for standalone; never reuse a generation during a boot. */
static inline uint32_t pop_origin_begin(PopOrigin *s) {
    if(!s||s->live||s->last==UINT32_MAX)return 0;
    s->live=++s->last;return s->live;
}
static inline int pop_origin_end(PopOrigin *s,uint32_t token) {
    if(!s||!token||s->live!=token)return 0;
    s->live=0;return 1;
}
static inline int pop_origin_matches(uint32_t live,uint32_t event) {
    return !event||event==live;
}
#endif
