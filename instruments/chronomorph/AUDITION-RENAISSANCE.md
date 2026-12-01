# Renaissance matched audition — Xenoresonator, Chronomorph, Ecophon

Run from an exact successor checkout:

```sh
python instruments/chronomorph/render_renaissance.py --out audition
```

A C11 compiler is required; select one with `--cc gcc` or `--cc clang`.
The script builds the preserved original cores and M2 cores together, renders
**36 WAVs: six scenes × two arms × three instruments**, validates format,
sounding output, clipping bound, A/B contrast, scene distinction and exact
silent panic tails, then writes `receipts.json`. The receipt records compiler
identity, SHA256 of every compiled core/header and each WAV. WAVs are mono,
PCM16, 24 kHz, 12 seconds, at unchanged digital gain.

## Exact predecessor identities

Every before arm uses the preserved #56 source at
`c886d776a18b16aa794ceb61c4a30afd40a0450a`. These six blobs were fetched from
that exact commit and independently matched to local Git object hashes:

| Instrument | Source blob | Header blob |
|---|---|---|
| Xenoresonator | `9fab00036d045ab46c48143a5fd509fca42856fa` | `58f1d962293dac6f6ced9d0affbfe8c885705629` |
| Chronomorph | `f02f04f6ec61ab98ec100dcde30a5bfcbc17ba9c` | `1ec13770d7818277e4b82ab0dcc8e545fe926b21` |
| Ecophon | `b64a48903a0d7e6723e02ef1c360745292d9a84a` | `99425a68f9184999e05b3a8cceafe94a636e5fbe` |

Xeno M2's implementation lineage additionally includes corrected fractional
decay donor #49 at `133b82661662ab8f21452349065d0e8ae0549638`, documented
in its Renaissance card. This gallery's comparison is #56 versus M2.

## Matched performance scripts

All event times are sample-aligned multiples of 240 frames at 24 kHz.

| Instrument | Both arms receive |
|---|---|
| Xenoresonator | Seed 42; corresponding material; matched initial excitation/damping/coupling; note/velocity pairs 48/100, 55/64, 43/127 and 60/90 at 0, 2, 4 and 6 s; control move at 3 s; release at 8 s; panic at 11 s. |
| Chronomorph | Seed 42 and the same initial pattern family; matched tempo/warp/variation; start at 0; controls 160/−38/28 at 4 s and 88/40/16 at 8 s; panic at 11 s. |
| Ecophon | Seed 42 and corresponding original regime; matched fertility/sharing/pressure; depth-180 catastrophe at 4 s; 2,000 resource units into patch 2 at 7 s; controls 240/220/40 at 9 s; panic at 11 s. |

The Xenoresonator control move is excitation 80, damping 7, coupling 80 in
both cores. M2's public DECAY macro is 120 because its meaning is the inverse
of damping. New object, clock and niche behaviour stays enabled in the after
arm. Its resulting internal events and state are expected to diverge.

Original Ecophon lacks intervention functions, so the harness directly applies
the same finite resource removal, energy scaling and resource deposit.
Resource removal uses `resource - floor(resource * depth / 255)` in both
arms; the earlier floor-retention spelling was corrected because its rounding
can differ by one unit. M2's additional detritus, memory and articulation remain
part of the comparison. Initial populations differ: five predecessor agents
and six successor agents. Equal seeds do not imply equal internal stochastic
draw histories or otherwise identical initial state.

Only the selected arm renders. The unselected state establishes matched
starting controls and is never mixed into the WAV. No normalisation or phase
alignment is applied. A/B difference demonstrates changed output, without
establishing musical superiority. The final second must be exactly silent.

## Executed author cloud result

GCC strict C11: **PASS**, including regeneration after the integer-removal
alignment correction. The run produced 36 valid WAVs, 18 different A/B pairs,
six distinct scenes in each arm of every instrument, and 10,368,000 rendered
frames. Every panic tail was zero. The correction changes only the predecessor
Ecophon arm; all successor source and after-arm metrics remain unchanged.

| After arm | Peak range across six scenes | Whole-file RMS range |
|---|---:|---:|
| Xenoresonator M2 | 3,187–14,650 | 84.86–5,485.45 |
| Chronomorph M2 | 12,180–15,171 | 1,825.74–2,135.25 |
| Ecophon M2 | 11,583–16,637 | 1,189.28–2,782.40 |

All units are PCM16 samples, not volts, perceived loudness or headphone level.
Sympathetic Memory has stronger sustained feedback than the other Xeno scenes;
its suitability needs owner gain/character assessment. Instrument cards use
display scene numbers 1–6, while WAV names and APIs use 0–5.

This renderer compiles a strict native executable. The separate core/runtime
suites carry ASan/UBSan qualification; the gallery executable does not inherit
`native.py --sanitizer`. Native PCM and target-emulator PCM are separate
evidence with separate sample rates and callback paths.

Use each instrument's `RENAISSANCE.md` for an executable panel audition card.
The gallery does not establish physical FM-1 audio, control feel, analogue
behaviour, hardware timing, M-Flasher delivery, listening quality or owner
acceptance.
