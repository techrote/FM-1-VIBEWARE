# Chronomorph M2 — temporal gravity

Draft/HOLD. Separate successor of #56 `c886d776a18b16aa794ceb61c4a30afd40a0450a`,
original chrono.c blob `f02f04f6ec61ab98ec100dcde30a5bfcbc17ba9c`.
Original core, origin-aware performance seam and frozen donor refs stay unchanged.

## Instrument

Three polymetric clocks affect each other's rates through signed phase gravity.
Attraction accelerates trailing clocks and brakes leaders; repulsion separates
phases. INERTIA gives tempo and relationships a memory. Phase-near sounding
events rotate a future event within the receiving clock's cycle. Empty patterns
stay empty and no event queue grows. FREEZE holds clocks while voices decay;
PERTURB shifts one lane by up to a quarter cycle without resetting its neighbours.
Pitched voices slew frequency/envelope targets and preserve oscillator phase.

Scenes: Tidal Attraction, Capture, Repulsive Flock, Time Glass,
Collision Orchard, Migrating Memory. Scenes preserve running phase/ownership;
reset alone recreates initial patterns.

## Local semantic profile v2 proposal

TEMPO 40–220, WARP −60–60, VARIATION 0–100, GRAVITY −100–100,
INERTIA/MIGRATION 0–100; six scenes; transport, freeze, perturbation and patterns.
Read-only three phases/rates, hits/ticks, collision/migration counters and owner.
Local semantics only: no new wire IDs or qualified device feedback.

Remote start/stop/session-loss cannot steal a running panel performance.
Explicit panic is global. Effective stop/panic returns a flush indication;
the adapter owns rate-cache invalidation. Standalone operation needs no companion.

## Author cloud evidence

GCC strict C11 ASan/UBSan PASS: state164 B; 2,775,600 stress frames; peak11,462;
2,397,928 sounding samples; 136 migrations; trace `9dcc0e15`.
Exact partitioned PCM/full-state identity, malformed controls, rate/phase bounds,
freeze, panic and ownership pass. A matched fixture ends with circular phase
separation2,856,960 under attraction versus144,000,000 under repulsion after
308,400 samples. This is a fixture result, not universal synchronisation proof.
Recovered source was rebuilt after cloud restart with identical metrics.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all chrono_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```
Leak detection is disabled for ptrace execution; there is no allocation.

## Later physical audition card

**First sound:** Tidal Attraction, start.
**Controls:** TEMPO sets destination speed; WARP stretches relationships;
GRAVITY attracts/repels; INERTIA controls temporal memory.
**Try:** Capture→Repulsive Flock; perturb one lane; change tempo at high INERTIA;
freeze and release. **Stress:** Collision Orchard, maximum migration, repeated
perturbation, then panic. **Compare:** original Chronomorph with matched seed,
patterns and score. **Judge:** steerability, clarity, recovery, control range,
noise and glitches. No physical or subjective musical acceptance is claimed.
