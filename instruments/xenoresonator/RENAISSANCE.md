# Xenoresonator M2 — prepared matter

Draft/HOLD. Separate successor of #49 `133b82661662ab8f21452349065d0e8ae0549638`:
source blob `53083864e01d585205e0d1fb11e16e8d2c6f6b58`, header
`50288565077f9f1ae2a3e4966b7e55338957008c`. It retains the eight fractional
modal bits, low-damping taper and corrected Alien coupling divisor 32.
The original instrument source and all frozen donor branches remain unchanged.

## Instrument

Strike position changes modal nodes and excitation balance between two objects.
Preparation adds amplitude-dependent modal loss: loud attack and quiet tail
decay differently. Material morph interpolates mode ratios and losses.
Bounded stick/slip contact reacts to resonator velocity; seeded surface grain
sustains rubbing in scenes whose friction would otherwise settle near silence.
Energy history slowly detunes prepared matter and relaxes. Fixed-sample control
slew and output DC removal limit discontinuities and static contact bias.

The six scenes are Singing Glass, Alien Vessel, Bowed Grain, Prepared Wood,
Sympathetic Memory and Molten Alloy. Scene changes retain sounding state.
A strike retunes immediately; panic clears sounding state, contact, DC history
and memory. Release removes contact and increases modal damping.

## Implemented standalone controls

These are the mappings in `platform/renaissance/app.c` and `engine.h`.
The display numbers scenes **1–6**; the core API and WAV names use **0–5**.

| Panel control | Musical action |
|---|---|
| K1 ENERGY | Strike excitation, 0–127. |
| K2 DECAY | Less damping towards the high end, 0–127. |
| K3 BOND | Energy exchange between the resonant objects, 0–127. |
| Note keys | Strike at a new pitch; releasing the current key releases contact. |
| PLAY | Strike/hold the selected pitch again; repeated PLAY retriggers. |
| GLO | Toggle sustained contact override; use with a held key or PLAY. |
| EDIT or SEQ | Strike the selected pitch at a fixed velocity of 90. |
| SEL/SCL | Advance scene, preserving resonant state. |
| HOME / ENV | Panic / deterministic restore to scene 1, stopped. |

Position, preparation and material morph are supplied by the scenes and by the
core API. They have no independent knob assignments in this target adapter.
MIDI notes, CC16–18 for the three macros, CC64 for contact, CC69 for strike,
program changes for scenes, CC120/123 for panic and CC121 for restore are
implemented; the physical MIDI transport remains unqualified.

## Local semantic profile v2 proposal

ENERGY, DECAY, BOND, POSITION, PREPARATION, BOW and MATERIAL MORPH are 0–127.
Read-only telemetry can expose six mode magnitudes, memory 0–4095 and held state.
These are instrument-side profile proposals. Existing companion wire profiles
are untouched and no new wire IDs are assigned. Standalone operation needs no
companion; the expanded telemetry has no claim of completed CYDaux delivery.

## Author cloud evidence and limits

GCC strict C11 ASan/UBSan PASS: 132-byte host state; 1,850,400 stress frames;
peak 4,289; 1,442,392 nonzero samples; trace `4e020a66`. Exact partitioned
PCM/full-state identity, clamping, invalid scene rejection, repeated notes,
modal/contact/memory bounds, position/preparation contrast and exact panic
silence pass. A further 1,872,000 samples check held 8–10 s tails: all three
contact scenes exceed 50 PCM RMS, non-contact scenes reach exact silence, and
all scenes reach exact silence within 3 s after release. The checks exposed and
closed a near-silent bowed-tail defect and a small integer DC residue.

Sympathetic Memory has a much stronger feedback regime: its held-tail RMS is
about 11,234 PCM, compared with about 290 for Bowed Grain and 172 for Molten
Alloy. These are digital sample units; the gain contrast needs owner audition.
Recovered source was rebuilt and tested after a cloud-container restart.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all xeno_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```

Leak detection is disabled for ptrace cloud execution; the core allocates
nothing. The independent shared-runtime suite additionally checks actual-core
output partitioning, malformed/repeated events, control bursts and priority
panic, including a silent nonempty callback before a fresh queued restart.

The matched gallery contains six before/after pairs for this instrument.
Its predecessor is exact #56, whose `xeno.c` blob is
`9fab00036d045ab46c48143a5fd509fca42856fa`; #49 is M2's corrected lineage,
not this gallery's before arm. See
[AUDITION-RENAISSANCE.md](../chronomorph/AUDITION-RENAISSANCE.md) for the score
and recorded source identities. The gallery is a strict native build;
sanitizers apply to the separately executed core/runtime suites.

Target build and emulator receipts are separate evidence. The target runner
checks a bounded panel/MIDI script and callback time in its instruction-clock
model. It does not measure physical CPU load, latency, stack high-water,
analogue output, listening quality or control feel. No physical acceptance or
M-Flasher result is established by this card.

## Later physical audition card

**First sound:** On the separately assessed successor, press ENV, then PLAY.
The display should show scene 1, Singing Glass. PLAY retriggers; HOME stops.

**Controls:** Work first with K1 ENERGY, K2 DECAY and K3 BOND. Position and
preparation are reached through scenes, not separate panel controls.

**Try:**

- Hold a midrange note in scene 1, change DECAY, then release the key.
- Advance to scene 3, Bowed Grain; compare a held note with its release.
- Compare scene 4, Prepared Wood, with scene 1 using the same key.
- Enter scene 5, Sympathetic Memory, while sound remains and move BOND.

**Stress:** In scene 5, raise DECAY and BOND, repeat low notes, then press HOME.
Use ENV and PLAY to return to a known scene.

**Compare:** Use `xeno-0-before.wav` / `xeno-0-after.wav` for Singing Glass
and `xeno-4-before.wav` / `xeno-4-after.wav` for Sympathetic Memory. The
gallery preserves digital gain and the external note/control score.

**Judge:** Sound and character; held versus released decay; soft/hard dynamics;
response and useful control range; scene level differences; noise, glitches
and transitions; whether the successor is actually more interesting. All
physical answers remain open.
