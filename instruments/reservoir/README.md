# RESERVOIR — conservative energy-flow instrument

**Renaissance M1 / Draft-HOLD.** Four finite compartments hold a symbolic energy
quantity. Pressure differences move it through ordinary valves, check valves and
hysteretic siphons. The performer chooses where to inject it, how quickly to pump,
which graph connects the compartments, and how strongly the system remembers it.
Flow and leakage excite four phase-continuous voices; siphon state and throughput
change their spectrum. There is no random event sequencer underneath the model.

Every transfer conserves the stored quantity exactly. Accepted injection equals
current storage plus leakage plus deliberate panic drain. Refused input at a full
compartment is counted separately. A fourth-chamber outlet prevents a continuously
pumped closed loop merely filling all compartments. This models a musical system,
not literal fluid acoustics or physical conservation of emitted sound energy.

## Controls and scenes

| Control | Musical meaning |
|---|---|
| PRESSURE, 0–127, default 72 | Nonlinear pump rate while a note is held; zero stops automatic input. |
| VALVES, 0–127, default 72 | Closed at zero; above zero changes conductance and siphon drainage. |
| MEMORY, 0–127, default 75 | Retention, threshold separation and how much must accumulate before release. |
| Note / velocity | Pitch and inlet selection; successive semitones choose the four inlets. Velocity scales initial injection and pump. |
| Perturb | Add a bounded charge to the selected inlet; overflow is rejected and counted. |
| Freeze | Stop the pressure model without erasing it; audio tails continue. |
| Panic / factory reset | Drain, clear audio, latch exact silence / reconstruct a seeded empty system. |

Macros smooth over roughly 33 ms. Spectral changes use approximately 5 ms smoothing
and voice amplitudes a short attack. Pitch changes retain phase. Note-off releases
only the current clamped note; unrelated stale releases cannot stop the pump.
The model is monophonic with four sounding compartments, not four independent
MIDI voices.

| Scene | Name | Graph and behaviour |
|---|---|---|
| 0 | Cascade | Three check valves and a returning siphon; unequal volumes. |
| 1 | Tide Pool | Bidirectional ring; differences in pressure seek equilibrium. |
| 2 | Siphon Bells | Four hysteretic siphons; filling and draining create events. |
| 3 | Countercurrent | Cross connections, check valves and a returning siphon. |
| 4 | Lock Chamber | Alternating holding siphons and one-way connections. |
| 5 | Pressure Choir | Six interconnected bidirectional paths; collective flow. |

Scene changes preserve stored energy and clear only siphon latches, then retune
voices. The optional companion proposal uses semantic names and no new wire IDs;
actual FM-1 button mapping and any MIDI parser belong to the cumulative adapter.

## Reproduce cloud evidence

    cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic instruments/reservoir/reservoir.c instruments/reservoir/test.c -o reservoir-test
    ./reservoir-test
    cc -std=c11 -O2 instruments/reservoir/reservoir.c instruments/reservoir/render.c -o reservoir-render
    ./reservoir-render reservoir.wav

The actual-core 48-second score gives each scene eight seconds: start, close
valves and build pressure, open valves, perturb, freeze, resume, release and panic.
The test covers exact arbitrary block partition equality, distinct non-silent
scenes, 480 seconds of full-range note/control/scene stress, exact conservation,
full-compartment backpressure, valve reopening, 250-second emptying recovery,
repeated siphons, freeze, note ownership and latched panic. Compiler, sanitizer,
target and emulator results are recorded separately by the Renaissance runner.

State is 200 bytes on the GCC host ABI. Audio uses four fixed voices at 24 kHz;
the model updates four compartments and at most six edges at 240 Hz. All storage
is bounded, and no audio allocations, queues, files, floating-point or trig-library
calls occur. State and audio use integer arithmetic; conservation counters use
64 bits. A fundamental and smoothed second partial remain below Nyquist at the
clamped highest note. Host timing is not hardware timing.

## Physical audition card — after separate delivery approval

**First sound:** Siphon Bells, low-middle note, PRESSURE 72, VALVES 72, MEMORY 75.
Hold the note long enough to fill a chamber; begin at a quiet physical output.

**Try:** close VALVES, wait briefly, then open them. Choose adjacent notes to move
the inlet; compare how the same graph responds. Freeze during a flow, unfreeze,
then perturb. Compare Tide Pool with Siphon Bells using identical gestures.

**Stress:** maximum pressure, closed valves, repeated injection, then full opening
and rapid scene changes. Release must stop pumping; panic must clear everything
and remain silent until a deliberate new event.

**Judge:** whether accumulation and release are musically legible, useful macro
ranges, dynamics, noise, discontinuities, decay and whether it feels influenceable
instead of becoming an unchanging drone. No physical sound, analogue behaviour,
timing, M-Flasher compatibility, installation or owner acceptance is claimed.
