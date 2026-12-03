#ifndef ECO_RESOURCE_ROUTE_H
#define ECO_RESOURCE_ROUTE_H
#include "ecophon.h"
/* Local performer gesture: redistribute existing habitat resources towards a
 * chosen patch. Call only from the serialized engine owner, between renders.
 * No new energy, RNG use, voice reset, allocation, state layout or wire IDs.
 * Returns amount actually moved; invalid, frozen or muted gestures do nothing.
 * Donors contribute proportionally; residual units are assigned in cyclic
 * patch order. Every loop is bounded by ECO_PATCHES, never by amount. */
static inline unsigned eco_resource_route(Eco *e, unsigned patch, unsigned amount) {
    if (!e || patch >= ECO_PATCHES || amount > ECO_CAP || e->muted || e->ablation)
        return 0;
    unsigned total=0;
    for (unsigned p=0;p<ECO_PATCHES;++p) {
        if (e->resource[p]>ECO_CAP) return 0;
        if (p!=patch) total+=e->resource[p];
    }
    unsigned room=ECO_CAP-e->resource[patch];
    unsigned move=amount<room?amount:room;
    if (move>total) move=total;
    if (!move) return 0;
    unsigned left=move;
    for (unsigned p=0;p<ECO_PATCHES;++p) if(p!=patch) {
        unsigned take=(unsigned)((uint32_t)e->resource[p]*move/total);
        e->resource[p]=(uint16_t)(e->resource[p]-take);
        left-=take;
    }
    for (unsigned i=1;i<ECO_PATCHES && left;++i) {
        unsigned p=(patch+i)%ECO_PATCHES;
        if(e->resource[p]) { --e->resource[p]; --left; }
    }
    e->resource[patch]=(uint16_t)(e->resource[patch]+move-left);
    return move-left;
}
#endif
