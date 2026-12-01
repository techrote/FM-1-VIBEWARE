/* Local native-domain receipts; not a CY1 frame or a wire ABI. */
#ifndef VW_POPULATION_RECEIPT_H
#define VW_POPULATION_RECEIPT_H
#include "../../instruments/tts_population/population.h"

typedef struct {
    ShEvent event;
    uint8_t active;
} PopCanonicalReceipt;

typedef struct {
    ShEvent event; /* last successfully started event; version 0 for Chimera */
    CvControls controls; /* actual engine controls, even during mute */
    uint32_t event_id, event_version, command_version, panic_serial, pending;
    uint8_t event_valid, active, owner, muted;
    uint32_t event_origin, active_origin; /* local generation; zero is standalone */
    uint32_t companion_epoch; /* lease observed at this audio boundary, not event origin */
} PopAppliedReceipt;

/* Foreground-owned canonical context. Refusal leaves output untouched. */
static inline int pop_canonical_read(const ShContext *s, unsigned source,
        PopCanonicalReceipt *out) {
    if(!s||!out||source>=SH_SOURCES||!s->seen[source])return 0;
    *out=(PopCanonicalReceipt){s->last[source],s->active[source]};
    return 1;
}

/* Called only after successful audio-side cv_start, not at queue admission.
 * event_valid is explicit; event_id zero can be a legitimate wraparound. */
static inline void pop_receipt_started(PopAppliedReceipt *r, ShEvent event,
        uint32_t id, uint32_t version) {
    r->event=event;r->event_id=id;r->event_version=version;r->event_valid=1;
}
#endif
