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

/* Opt-in speech wire IDs are not credentials. Remember every admitted ID
 * during this boot as disjoint inclusive ranges. CYDaux normally advances
 * its 28-bit ID, so reconnect runs compress to one range. Never evict a
 * used ID: at capacity a new disjoint range fails closed, while existing
 * ranges can still grow. Standalone and legacy profiles are unaffected.
 * Foreground only; commit=0 is a side-effect-free preflight. */
enum { POP_SESSION_RANGES=32 };
typedef struct { uint32_t lo,hi; } PopSessionRange;
typedef struct { PopSessionRange ranges[POP_SESSION_RANGES]; unsigned count; } PopSessionHistory;
static inline int pop_session_claim(PopSessionHistory *h,uint32_t id,int commit){
    if(!h||!id||id>0x0fffffffu||h->count>POP_SESSION_RANGES)return 0;
    unsigned left=POP_SESSION_RANGES,right=POP_SESSION_RANGES;
    for(unsigned i=0;i<h->count;i++){
        PopSessionRange r=h->ranges[i];
        if(id>=r.lo&&id<=r.hi)return 0;
        if(r.hi+1u==id)left=i;
        if(id+1u==r.lo)right=i;
    }
    if(left==POP_SESSION_RANGES&&right==POP_SESSION_RANGES&&h->count==POP_SESSION_RANGES)return 0;
    if(!commit)return 1;
    if(left!=POP_SESSION_RANGES){
        h->ranges[left].hi=id;
        if(right!=POP_SESSION_RANGES){
            h->ranges[left].hi=h->ranges[right].hi;
            h->ranges[right]=h->ranges[--h->count];
        }
    }else if(right!=POP_SESSION_RANGES)h->ranges[right].lo=id;
    else h->ranges[h->count++]=(PopSessionRange){id,id};
    return 1;
}
#endif
