/* SPDX-License-Identifier: MIT */
/* TTS-INSTRUMENTS-002 qualification recovery trigger; no protocol semantic change. */
#ifndef VIBEWARE_CYD_ENDPOINT_H
#define VIBEWARE_CYD_ENDPOINT_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* CY1 compatibility is exercised against FM-1-CYDaux's C++ codec in test_contract.cpp.
 * Profiles: Xenoresonator 2, Grimoire 3, VOXFORM 4 and GLOSSOLALIA 5.
 * Source is declared by the build: 1 native, 2 emulated firmware, 3 device.
 * A source tag is never a physical qualification receipt. */
#define CYD_ENDPOINT_MAX_FRAME 63u
#define CYD_ENDPOINT_LEASE_MS 1500u
enum { CYD_XENORESONATOR=2, CYD_GRIMOIRE=3, CYD_VOXFORM=4, CYD_GLOSSOLALIA=5 };
enum { CYD_DISCOVER=1, CYD_IDENTITY, CYD_GET_STATE, CYD_STATE,
       CYD_SET_PARAMETER, CYD_SET_PRESET, CYD_NOTE, CYD_PANIC, CYD_ERROR,
       CYD_TEXT_CHUNK, CYD_TEXT_COMMIT };
typedef struct {
    uint8_t values[8], preset, note, gate, meters[6], output_peak;
    uint16_t revision;
} CydState;
typedef int (*CydApply)(void *, uint8_t op, const uint8_t *payload);
typedef int (*CydRead)(void *, CydState *);
/* Optional foreground-only lifecycle, paired and non-reentrant. The wire
 * session is not a native generation or authentication credential. Open must
 * acquire the local lease atomically or refuse without side effects; close
 * must retire it synchronously. Explicit CYD_PANIC still uses CydApply. */
typedef int (*CydSessionOpen)(void *, uint32_t wire_session);
typedef void (*CydSessionClose)(void *, uint32_t wire_session);
/* Candidate typed request callback. Returns existing error code or zero with
 * an immediate response. The reply payload buffer has 48 bytes; no legacy
 * State or deferred acknowledgement is generated. Foreground only. */
typedef int (*CydTypedDispatch)(void *, uint8_t op, const uint8_t *, size_t,
                                uint8_t *reply_op, uint8_t *, size_t *);
typedef struct {
    uint32_t session, last_ms, accepted, rejected, expired;
    uint16_t sequence, reply_sequence;
    uint8_t source, reply_pending, instrument;
    void *context;
    CydApply apply;
    CydRead read;
    CydSessionOpen open;
    CydSessionClose close;
    CydTypedDispatch typed;
    uint16_t typed_caps;
} CydEndpoint;
void cyd_endpoint_init(CydEndpoint *, uint8_t source, void *, CydApply, CydRead);
/* Select a reviewed profile at initialization; unknown identities fail closed.
 * The legacy initializer retains Xenoresonator behavior. No wire negotiation
 * beyond the existing CY1 Discovery/Identity exchange is introduced. */
int cyd_endpoint_init_profile(CydEndpoint *, uint8_t instrument, uint8_t source, void *, CydApply, CydRead);
/* Opt in before any receive; initialize only new or disconnected endpoints.
 * Both hooks or neither are required. Existing profile IDs are unchanged.
 * Without hooks, disconnect retains the legacy global panic behavior. */
int cyd_endpoint_init_lifecycle(CydEndpoint *, uint8_t instrument, uint8_t source,
                                void *, CydApply, CydRead, CydSessionOpen, CydSessionClose);
/* Explicit evaluator-only opt-in for the jointly proposed speech identities.
 * Does not add them to the legacy profile registry or enable them by default.
 * Both lifecycle hooks and the typed dispatcher are mandatory. */
int cyd_endpoint_init_typed_candidate(CydEndpoint *, uint8_t instrument, uint8_t source,
                                      void *, CydSessionOpen, CydSessionClose, CydTypedDispatch);
/* Returns zero only for another SysEx namespace, otherwise one. reply_size is
 * always initialized; replies never exceed CYD_ENDPOINT_MAX_FRAME bytes. Unknown/malformed data
 * cannot mutate engine state or extend its lease. Opt-in endpoints also
 * process elapsed lease expiry before dispatch, even for foreign frames.
 * Continue calling tick during idle periods and before reply polling. */
int cyd_endpoint_receive(CydEndpoint *, const uint8_t *, size_t, uint32_t now,
                         uint8_t reply[CYD_ENDPOINT_MAX_FRAME], size_t *reply_size);
/* Coalesces state replies to the newest accepted command. read may return zero
 * until the audio callback has applied the published command, with no waiting. */
size_t cyd_endpoint_reply(CydEndpoint *, uint8_t reply[CYD_ENDPOINT_MAX_FRAME]);
void cyd_endpoint_tick(CydEndpoint *, uint32_t now);
void cyd_endpoint_disconnect(CydEndpoint *);
#ifdef __cplusplus
}
#endif
#endif
