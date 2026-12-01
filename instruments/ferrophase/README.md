# FERROPHASE — hysteretic field instrument

**Renaissance M1 / Draft-HOLD.** Original portable C engine, 24 kHz mono. Six
magnetic domains retain their alignment until an opposing field exceeds their
individual coercivity. Neighbours can attract or oppose them; synchronous updates
limit every cascade to six decisions per 96 audio samples. Domain flips excite
six phase-continuous pitched voices. This is a symbolic musical model, not a
calibrated simulation of a real magnetic material.

Frustrated Glass and Domain Storm are the high-risk experiment: disagreement is
stateful, seeded domain bias matters, and opposing neighbours can settle, flip
together or form competing domains. A bounded periodic driving field supplies
excitation while a note is held; the performer can bias, resist, freeze or perturb
it. Interactions, rather than random notes, determine voice excitation.

## Controls and scenes

| Control | Musical meaning |
|---|---|
| FIELD, 0–127, default 64 | Bipolar alignment bias; centre 64 is neutral. |
| MEMORY, 0–127, default 68 | Coercive threshold and domain relaxation; higher retains polarity longer. |
| DISORDER, 0–127, default 35 | Seeded differences between domains and the third partial. |
| Note / velocity | Fundamental and field strength/speed; six voices form one interacting object. |
| Perturb | Bounded field pulse and excitation without erasing magnetic memory. |
| Freeze | Hold domains and driving phase while audio tails continue. |
| Panic / factory reset | Exact latched silence retaining magnetic memory / erase all state. |

| Scene | Name | Structural change |
|---|---|---|
| 0 | Iron Choir | Attractive neighbours and open fifths. |
| 1 | Remanence | Strong attraction, slow field and long tails. |
| 2 | Ferrite Bells | Weak coupling, spaced partials and quicker field. |
| 3 | Frustrated Glass | Opposing neighbours, close pitches and competing domains. |
| 4 | Domain Storm | Strong opposition, fast field and short tails. |
| 5 | Compass Pulse | The driving field is distributed around six domains. |

Macros use approximately 32 ms smoothing. Audio phases survive retriggers and
scene changes. A short amplitude attack softens domain excitation. Note-off only
releases the current clamped note: unrelated stale releases cannot stop it. This
is a monophonic performance model, not a polyphonic note allocator. The cumulative
FM-1 adapter owns button mappings; profile.json allocates no companion wire ID.

## Reproduce cloud evidence

    cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic instruments/ferrophase/ferrophase.c instruments/ferrophase/test.c -o ferro-test
    ./ferro-test
    cc -std=c11 -O2 instruments/ferrophase/ferrophase.c instruments/ferrophase/render.c -o ferro-render
    ./ferro-render ferrophase.wav

The actual-core 36-second score gives each scene six seconds: start, positive field
sweep, negative field/high memory, freeze, perturb, release, panic. Tests check
arbitrary block partition equality, distinct non-silent scenes, 480 seconds of
extreme control/note/scene changes, state bounds, no output hard clipping, coercive
retention, freeze, stale releases, panic and invalid controls. Compiler, sanitizer,
target and emulator evidence are recorded separately by the Renaissance runner.

State is 208 bytes on the GCC host ABI. There are no audio allocations, queues,
files, floating point, trig-library calls or data-dependent loops. Six voices run
at 24 kHz; six cells update at 250 Hz. A 65-entry quarter-wave table supplies the
fundamental and third partial. The pitch clamp keeps that partial below 12 kHz;
this does not claim zero interpolation error or analogue quality.

## Physical audition card — after separate delivery approval

**First sound:** Iron Choir, low-middle note, velocity about 100. Start FIELD 64,
MEMORY 68, DISORDER 35, and a quiet physical output setting.

**Try:** sweep FIELD through both polarities; repeat with high MEMORY. In Frustrated
Glass raise DISORDER, freeze, unfreeze, then perturb. Compare Remanence and Domain
Storm using the same note and gestures.

**Stress:** Domain Storm, maximum disorder, fast opposite field moves, repeated
notes, scene changes and panic. Silence must remain until a deliberate new event.

**Judge:** events versus repetitive pulses, useful field/memory ranges, decay,
dynamics, discontinuities, noise and whether opposing domains have a character
worth performing. No physical audio, feel, timing, installation, M-Flasher
compatibility or owner acceptance is claimed.
