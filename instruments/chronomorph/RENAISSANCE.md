# Chronomorph M2 — temporal gravity

Draft/HOLD. Separate successor of #56 `c886d776a18b16aa794ceb61c4a30afd40a0450a`,
original `chrono.c` blob `f02f04f6ec61ab98ec100dcde30a5bfcbc17ba9c`.
The original core, origin-aware performance seam and frozen donor refs remain
unchanged.

## Instrument

Three polymetric clocks affect each other's rates through signed phase gravity.
Attraction accelerates trailing clocks and brakes leaders; repulsion separates
phases. INERTIA gives tempo and relationships a memory. Phase-near sounding
events rotate a future event within the receiving clock's cycle. Empty patterns
stay empty and no event queue grows. FREEZE holds clocks while voices decay;
PERTURB shifts one lane by up to a quarter cycle without resetting its neighbours.
Pitched voices slew frequency/envelope targets and preserve oscillator phase.

The scenes are Tidal Attraction, Capture, Repulsive Flock, Time Glass,
Collision Orchard and Migrating Memory. Scenes preserve running phase and
ownership; reset alone recreates initial patterns.

## Implemented standalone controls

These are the mappings in `platform/renaissance/app.c` and `engine.h`.
The display numbers scenes **1–6**; the core API and WAV names use **0–5**.

| Panel control | Musical action |
|---|---|
| K1 TEMPO | Destination tempo, 40–220 BPM. |
| K2 GRAVITY | Repulsion through neutral to attraction, −100 to +100. |
| K3 MIGRATE | Probability of moving a future event at a clock collision, 0–100. |
| Note keys | Start/claim panel performance and perturb one of three clock lanes. |
| PLAY | Start/reassert panel performance and perturb the selected lane again. |
| GLO | Freeze/release clocks while existing voice tails decay. |
| EDIT or SEQ | Displace the lane selected by the most recent note. |
| SEL/SCL | Advance scene, retaining current clock phase and patterns. |
| HOME / ENV | Panic / deterministic restore to scene 1, stopped. |

Note-key release does not stop the autonomous clocks; use HOME. WARP, INERTIA
and VARIATION come from scenes and the core API, without independent panel
knobs. Scene 4, Time Glass, supplies maximum inertia for a tempo-memory trial.
MIDI CC16–18 map to TEMPO/GRAVITY/MIGRATE; CC64 freezes, CC69 perturbs,
program changes select scenes, CC120/123 panic and CC121 restores.

## Local semantic profile v2 proposal

TEMPO is 40–220, WARP −60–60, VARIATION 0–100, GRAVITY −100–100 and
INERTIA/MIGRATION 0–100. Six scenes, transport, freeze, perturbation and
bounded patterns are core operations. Read-only state can expose the three
phases/rates, hits/ticks, collision/migration counters and owner.
These are local proposals, with no new companion wire IDs or delivered
device-feedback claim. Standalone operation needs no companion.

Remote start/stop/session-loss cannot steal a running panel performance.
Explicit panic is global. Effective stop/panic returns a flush indication;
the adapter owns rate-cache invalidation. An ignored remote start preserves
both actual PCM and that cache; the runtime regression suite exercises this.

## Author cloud evidence and limits

GCC strict C11 ASan/UBSan PASS: 164-byte host state; 2,775,600 stress frames;
peak 11,462; 2,397,928 sounding samples; 136 migrations; trace `9dcc0e15`.
Exact partitioned PCM/full-state identity, malformed controls, rate/phase bounds,
freeze, panic and ownership pass. A matched fixture ends with circular phase
separation 2,856,960 under attraction versus 144,000,000 under repulsion after
308,400 samples. This establishes the fixture's changed phase behaviour, not
universal synchronisation. Recovered source was rebuilt after a cloud restart
with identical metrics.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all chrono_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```

Leak detection is disabled for ptrace execution; the core allocates nothing.
The shared-runtime suite additionally checks actual-core PCM under different
callback partitions, malformed/repeated events, control bursts, panic queue
priority and a silent callback before a fresh queued restart. Editing one macro
must preserve unrelated native-resolution scene controls.

The six matched before/after gallery pairs use the exact #56 predecessor,
seed 42, the same initial pattern family and the same external control score.
After-arm clock migration and rate memory remain enabled, so internal event
times deliberately diverge. See
[AUDITION-RENAISSANCE.md](AUDITION-RENAISSANCE.md) for source identities and
timing. The gallery is a strict native build; sanitizers apply to the separate
core/runtime suites.

Target receipts separately record pi32v2 linkage and bounded panel/MIDI
emulator scripts. Native malformed-event tests do not establish malformed
physical MIDI transport behaviour. Callback time is an instruction-clock
model measurement; physical deadlines, latency and stack high-water are not
measured. No physical control-feel, noise, listening or M-Flasher evidence is
claimed.

## Later physical audition card

**First sound:** Press ENV, then PLAY for scene 1, Tidal Attraction.
Use HOME to stop; releasing a note or pressing PLAY again does not stop.

**Controls:** K1 TEMPO changes destination speed; K2 GRAVITY changes the
relationship between clocks; K3 MIGRATE redirects collision-driven evolution.

**Try:**

- In scene 1, sweep GRAVITY through its centre and compare the resulting rhythm.
- Advance through scene 2, Capture, to scene 3, Repulsive Flock.
- In scene 4, Time Glass, make a large TEMPO move and judge temporal memory.
- Play adjacent keys, use EDIT to displace a selected lane, then freeze/release
  with GLO.

**Stress:** Scene 5, Collision Orchard; raise MIGRATE, press EDIT repeatedly,
then HOME. Restore with ENV and PLAY.

**Compare:** Use `chrono-0-before.wav` / `chrono-0-after.wav` and
`chrono-4-before.wav` / `chrono-4-after.wav`. The same score tests changed
clock relationships and synthesis together.

**Judge:** Sound, rhythmic identity and steerability; response to tempo,
gravity and perturbation; tail decay during freeze; dynamics, control range,
noise and glitches; whether the successor is actually more interesting.
Physical and subjective acceptance remain open.
