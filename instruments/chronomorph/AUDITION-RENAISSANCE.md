# Renaissance matched audition — Xenoresonator, Chronomorph, Ecophon

Run from an exact successor checkout:
```sh
python instruments/chronomorph/render_renaissance.py --out audition
```
A C11 compiler is required; select one with `--cc gcc` or `--cc clang`.
The script builds the preserved original cores and new M2 cores together,
renders **36 WAVs: six scenes × two arms × three instruments**, validates
format, sounding output, hard-clipping bound, pairwise contrast, scene
distinction and exact silent panic tails, then writes `receipts.json`.
The receipt records compiler identity, SHA256 of every compiled core/header
and each WAV. WAVs are mono, PCM16, 24 kHz, 12 seconds, at unchanged digital gain.

These are actual C core renders. The predecessor arm is the preserved #56
source at `c886d776a18b16aa794ceb61c4a30afd40a0450a`; the Xeno M2 lineage
additionally includes the #49 corrected fractional decay donor described in
its Renaissance card. This gallery compares #56 against M2, not #49 against M2.

## Matched performance scripts

| Instrument | Both arms receive |
|---|---|
| Xenoresonator | Same seed42; corresponding material; matched ENERGY/DECAY/BOND starting values; note/velocity pairs48/100,55/64,43/127,60/90 at0,2,4,6 seconds; control move at3 seconds; release at8 seconds; panic at11 seconds. |
| Chronomorph | Same seed42 and original pattern family; matched tempo/warp/variation values; start at0; moves to160/−38/28 at4 seconds and88/40/16 at8 seconds; panic at11 seconds. |
| Ecophon | Same seed42 and corresponding original regime; matched fertility/cooperation/pressure values; depth180 catastrophe at4 seconds;2,000 resource units into patch2 at7 seconds; controls240/220/40 at9 seconds; panic at11 seconds. |

New behaviours stay enabled in the after arm: physical-object controls, temporal
relationships and niche interactions. Original Ecophon lacks intervention
functions, so its harness applies the same finite resource/energy removal and
resource deposit directly; it does not synthesize another ecosystem. The M2
intervention's additional memory and articulation are part of the comparison.

Only the selected arm renders. The unselected state is used to establish
matched starting controls and is never mixed into the WAV. No normalisation
or phase alignment is applied. A/B difference demonstrates changed output, not
musical superiority. The final second must be exactly silent.

## Executed author cloud result

GCC14.2.0 strict C11: **PASS**.36 valid WAVs,18 different A/B pairs, six distinct
after scenes per instrument,10,368,000 rendered frames. Every panic tail is zero.
The renderer wrapper was executed from a reconstructed repository layout after
a cloud-container restart; it regenerated the gallery and source/WAV receipts.

| After arm | Peak range across six scenes | Whole-file RMS range |
|---|---:|---:|
| Xenoresonator M2 |3,187–14,650|84.86–5,485.45|
| Chronomorph M2 |12,180–15,171|1,825.74–2,135.25|
| Ecophon M2 |11,583–16,637|1,189.28–2,782.40|

All units are PCM16 sample units, not volts, perceived loudness or hardware
headphone level. Xenoresonator's Sympathetic Memory scene has substantially
stronger sustained feedback than its other scenes. It needs deliberate owner
gain/character assessment; numerical boundedness does not establish a suitable
physical level. Use each instrument's `RENAISSANCE.md` for the physical-test card.

No physical FM-1, M-Flasher, analogue, control-feel, target-timing, listening,
independent-package or owner-acceptance result is claimed by this gallery.
