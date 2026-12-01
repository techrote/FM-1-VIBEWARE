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
sustains rubbing in scenes whose friction would otherwise settle near silence. Energy history slowly
detunes prepared matter and relaxes. Fixed-sample control slew and output DC
removal limit discontinuities and static contact bias.

Six scenes: Singing Glass, Alien Vessel, Bowed Grain, Prepared Wood,
Sympathetic Memory, Molten Alloy. Scene changes retain sounding state.
A strike retains immediate pitch retuning; panic clears sounding state, contact,
DC history and memory. Release removes contact and increases modal damping.

## Local semantic profile v2 proposal

ENERGY, DECAY, BOND, POSITION, PREPARATION, BOW, MATERIAL MORPH are 0–127.
Note/velocity, release, six scenes and panic are local operations. Read-only
telemetry: six mode magnitudes, memory 0–4095, held state. Existing companion
wire profiles are untouched. No new wire IDs, physical MIDI or device-feedback
qualification is asserted. Standalone operation requires no companion.

## Author cloud evidence

GCC strict C11 ASan/UBSan PASS: 132-byte host state; 1,850,400 stress frames;
peak 4,289; 1,442,392 nonzero samples; trace `4e020a66`. Exact partitioned
PCM/full-state identity, clamping, invalid scene rejection, repeated notes,
modal/contact/memory bounds, position/preparation contrast and exact panic
silence pass. A further 1,872,000 samples check held 8–10 s tails: all three
contact scenes exceed 50 PCM RMS, non-contact scenes reach exact silence, and
all scenes reach exact silence within 3 s after release. This closes a real
near-silent bowed-tail defect found by a dedicated render, and removes a small
integer DC residue. Sympathetic Memory is deliberately a much stronger feedback
regime; its tail RMS is about11,234 PCM, while Bowed Grain and Molten Alloy are
about290 and172 PCM. This gain contrast needs owner audition. Recovered source
was rebuilt after a cloud-container restart; the corrected source was tested anew. No listening, independent QA or target-cost claim.

Reproduce in this directory:
```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all xeno_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```
Leak detection is disabled for ptrace-based cloud execution; the core allocates nothing.

## Later physical audition card

**First sound:** Singing Glass, midrange strike and hold.
**Controls:** ENERGY shapes impact; DECAY extends ring time; BOND transfers energy.
**Try:** move strike position; compare soft/hard preparation; hold and release
Bowed Grain; change into Sympathetic Memory while energy remains.
**Stress:** maximum DECAY/BOND, repeated low notes, then panic.
**Compare:** matched pitch/velocity/seed/gain against frozen #56 and separately
#49 corrected decay. **Judge:** decay shape, playable contact, transitions,
character, control range, noise, clicks and dropouts. Physical results remain unknown.
