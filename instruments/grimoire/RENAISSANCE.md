# Grimoire Orbit M2 — captured constellations

**Draft/HOLD.** This is a separate creative successor, not the physical-delivery
candidate. The original `orbit.c` and `orbit.h` from cumulative #56 at
`c886d776a18b16aa794ceb61c4a30afd40a0450a` remain unchanged. No source or branch
belonging to GRIMOIRE-PHYSICAL-DELIVERY-001 / PR #65 is modified.

## What the performer changes

Four angular bodies interact with their neighbours. Signed phase forces attract
or repel them; proximity can capture a pair with separate entry and release
thresholds. Collisions and revolutions excite voices. Angular geometry also
changes phase modulation and small pitch offsets, so the orbit model directly
affects articulation and spectrum. Counterrotating scenes create different
encounters. This is a bounded musical model, not a calibrated gravity simulation.

The performer can record 32 positions from the first body's path and recall that
path as an additional attraction. Recording takes approximately 640 ms while
the model is running. Recall influences the evolving object rather than replaying
audio or a fixed sequence of notes. FREEZE holds orbital geometry while existing
audio and envelopes continue. PERTURB displaces bodies and changes their velocity
without replacing the entire state.

| Panel scene | Name | Regime |
|---|---|---|
| 1 | Resonant Constellation | Moderate attraction, open intervals, moving collisions. |
| 2 | Capture Choir | Strong attraction, low eccentricity, longer resonant memory. |
| 3 | Counterrotating Dust | Opposing motion, repulsion and close harmonic relationships. |
| 4 | Fast Comet | Faster geometry, wider spectral movement, shorter memory. |
| 5 | Palimpsest | Persistent envelopes and stronger recorded-path influence. |
| 6 | Unbound Glass | Strong repulsion, counterrotation and wide eccentricity. |

Scene changes retain body positions, phases and the recorded path. New notes
retune the constellation and excite it. Release removes the sustained energy
floor; panic clears sounding state and stops recording/recall. Panic retains the
stored path and orbital geometry. ENV/factory restore clears everything.

## Actual target controls

| Control | Action |
|---|---|
| K1 / MIDI CC16 | GRAVITY, 0–127: repulsion below the centre, attraction above it. |
| K2 / MIDI CC17 | ECCENTRICITY: orbital speed differences and spectral modulation. |
| K3 / MIDI CC18 | MEMORY: decay, collision energy and recorded-path attraction. |
| SCL/SEL | Next constellation scene. |
| PLAY / note key | Excite or retune the constellation. Note release permits decay. |
| GLO / CC64 | Freeze/unfreeze orbital geometry. |
| EDIT / CC69 | Perturb the constellation. |
| REC, then SEQ | Record a path, then toggle recall after recording completes. |
| HOME / CC120 or CC123 | Global panic. |
| ENV / CC121 | Factory restore. |

The companion is optional. A future semantic profile may expose four positions,
velocities, capture/collision counters and recording state. This successor does
not allocate new CY1 wire identifiers or claim companion interoperability.

## Executed native evidence and target boundaries

`test_orbit_m2.c` exercises exact PCM/full-state partition equivalence, retained
geometry during freeze, causally effective path recall, refusal of incomplete
recall, 720 seconds of six-scene extreme-control stress, bounded velocities and
envelopes, scene distinction and exact post-panic silence. GCC/UBSan passes;
the stress fixture peaks at 8,389 PCM units. Native state is 172 bytes.

The model updates four bodies and three smoothed macros every 120 samples at
24 kHz. Audio has four fixed voices, bounded integer arithmetic, no allocation,
no file/network work and no unbounded queues. Triangle-wave residual harmonics
remain; this is not an alias-free claim. Whole-target linked resources and actual
emulator execution are recorded by `platform/renaissance/target.py`, separately
from native correctness and separately from physical timing.

The gallery contains six 12-second scene demonstrations and a matched predecessor/
successor pair at note 44, with gates at 0 and 5 seconds, releases at 4 and 9,
and panic at 11.5. Both arms retain their original gain. The predecessor reaches
its 28,000-unit limiter in this score; the successor peaks at 8,444. This level
difference does not establish musical superiority. The gallery is actual C-core
PCM, not a surrogate synthesizer.

## Later physical assessment card

**First sound:** scene 1, middle note or PLAY, with a modest output setting.

**Controls:** K1 attracts or repels, K2 changes orbital/spectral motion, K3 changes
persistence. SCL changes scene; HOME is panic.

**Try:** move K1 across the centre while holding a note; compare Capture Choir
and Counterrotating Dust; press REC, wait a second, then SEQ and EDIT; freeze
the geometry with GLO and release it while sound continues.

**Stress:** Unbound Glass, high eccentricity and memory, repeated notes and scene
changes, then HOME. Verify deliberate restart and factory restore separately.

**Compare:** `grimoire-donor-matched-gsharp2.wav` /
`grimoire-m2-matched-gsharp2.wav` in the native gallery,
then an independently approved physical A/B against the exact frozen donor.
This mission supplies no M-Flasher package or installation instruction.

**Judge:** orbital articulation, meaningful capture/release, decay and dynamics,
control range, path-memory usefulness, noise, clicks, glitches and whether this
successor is actually more interesting. Hardware and owner acceptance remain open.
