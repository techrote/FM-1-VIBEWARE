# Vocal Renaissance: moving mouths and reciprocal identities

Disposition: **CANDIDATE / Draft-HOLD**. These are source-side successors to
the frozen eight-instrument candidate `c886d776a18b16aa794ceb61c4a30afd40a0450a`.
No original VOXFORM, GLOSSOLALIA, CHIMERAVOX or Semantic Herald source is changed.
No physical-delivery source, companion repository or wire identifier is changed.

## What is new

**VOXFORM MOUTH** keeps the original phonetic planner and renderer, but places a
moving vocal tract around it. MOUTH raises the first formant while narrowing the
upper-formant spacing, changing vowel shape instead of uniformly transposing the
voice. The final third of a segment anticipates the next phoneme; LEGATO controls
that anticipation. Mouth, breath, brightness and articulation follow bounded
sample-rate smoothing. Pitch changes follow a continuous phase trajectory.
A held vowel responds before the next phoneme boundary, unlike the frozen donor.

**CHIMERAVOX RENAISSANCE** gives two synchronized mouths separate pitch and tract
trajectories, with reciprocal roles and a finite leaky memory of performed vowels.
The performer controls IDENTITY, MOUTH and COUPLING. The interaction survives
phrase retriggers; factory initialization resets it. It never depends on a random
note generator.

| Regime | Interaction |
| --- | --- |
| DUET | Coupling opens a second interval; recent vowel posture bends the two mouths in opposite directions. |
| ANTIPHON | Vowels exchange the dominant voice; the answering mouth remembers the previous vowel and changes its breathiness. |
| MOLT | Mouth position plus recent posture crosses a hysteretic threshold, exchanging pitch, spectral role and identity without chattering around the centre. |
| CHOIR | An eight-position harmonic relationship advances with performed vowels while remembered vowel posture changes the spectral separation. |

FREEZE holds syllabic memory and role evolution while the phrase continues.
PERTURB exchanges the role and inverts stored posture even while frozen.
PANIC produces exact silence and cancels the phrase; it retains the musical memory.
Calling `cvr_init` is the explicit factory restore.

## Resource and numerical boundaries

The portable rate is 24 kHz, matching the established voice donor. The wrapper
does no allocation, file work, text parsing or phoneme planning in its sample
path. Each mouth updates a fixed three-formant/eight-harmonic coefficient set
every 64 samples or phonetic boundary. All arithmetic is 32-bit integer.
The original renderer and its eight harmonics remain in use; this is a bounded
extension of the existing implementation, not an unrelated audition synth.

Native state sizes are **1,356 bytes for VfMouth** and **2,748 bytes for
CvRenaissance**. Both inherit the existing maximum of 192 planned segments.
Initial pi32v2 freestanding compilation succeeded: added mouth object text 1,630
bytes, interaction object text 1,295 bytes, no data/bss in those objects and no
64-bit division helper. These are object sizes, not whole-firmware flash/RAM
measurements. The integrated target map and emulator evidence belong to the
principal qualification receipt.

Output limits are 18,000 for a mouth and 16,000 for the combined instrument.
The seven normal audition specimens do not hit either limiter. The deliberately
extreme burst test can reach the limiter; this is recorded rather than described
as universally unclipped. Explicit partials above 10.8 kHz are removed from the
harmonic weighting; triangle-wave residual harmonics remain. This is **not a
band-limited or alias-free claim**.

The sidecar accesses the public state fields of the pinned VOXFORM core. A future
core revision must rerun these tests; old donor qualification is not transferred
to this successor. Rate changes remain phonetic-boundary operations so the two
voices retain exactly the same segment clock.

## Reproduce the native audition

From the repository root:

```sh
python instruments/chimeravox/qualify_renaissance.py --cc gcc --out /tmp/vocal-gcc
python instruments/chimeravox/qualify_renaissance.py --cc clang --out /tmp/vocal-clang
python instruments/chimeravox/qualify_renaissance.py --cc gcc --sanitizer undefined --out /tmp/vocal-ubsan
```

The runner compiles the actual donor and successor engines, executes invariants,
then writes seven 8-second mono WAVs at 24 kHz, logs and a source-linked JSON
receipt. The final second is an exact PANIC tail. The VOXFORM pair uses the same
phoneme plan, seed, pitch, rate and timed mouth/breath gestures. The CHIMERAVOX
pair and four regimes share the same plan/seed/pitch/rate and formant gestures;
the successor additionally exercises its new freeze and perturb behavior.
These are matched-input comparisons, not a claim that the parameter meanings
are identical or that a measured difference proves musical superiority.

Tests cover render partition invariance, all phonemes and control extremes,
changes during a single sustained vowel, invalid controls, scene contrast,
synchronized two-voice clocks, freeze/perturb, exact panic and 120 seconds of
control-burst/panic/restart stress. No subjective listening or intelligibility
assessment is claimed.

The original executor restarted during development and lost temporary data.
The recovered source was rebuilt: all seven WAV SHA-256 values reproduce the
interrupted-run GCC/Clang captures exactly. Fresh GCC and nonrecovering UBSan
passed. Fresh AddressSanitizer/UBSan passed with `ASAN_OPTIONS=detect_leaks=0`;
LeakSanitizer itself could not run in the ptraced executor. Native evidence and
initial pi32v2 object compilation do not establish physical FM-1 performance.

## Optional companion semantics

`renaissance-profile.json` proposes versioned instrument-side controls and
local state only. It allocates no numeric CY1 IDs or opcodes. Basic MIDI and panel
mappings are supplied by the mission's separate target adapter and need their
own executed evidence. Enhanced companion interoperability remains unqualified.
Every sound engine can run without a CYD.

## Physical assessment cards

These are later assessment instructions for an independently packaged target.
They do not authorize or describe flashing.

**VOXFORM MOUTH — first sound:** play the representative phoneme phrase
`M AA2 IY1 UW1 OW2 SIL SH EH1 L OW2` at the middle pitch.
Use MOUTH to close/open the vowel shape, BREATH for voiced-to-unvoiced movement,
and LEGATO for spectral anticipation.

Try a slow mouth sweep over a long vowel; jump between two notes; raise breath
during the vowel; compare low and high legato over the same phrase.
Stress the highest note with maximum mouth/brightness and rapid parameter
changes, then PANIC. Compare `voxform-donor.wav` and `voxform-mouth.wav` before
the equivalent physical A/B. Judge vowel character, dynamics, noise, clicks,
pitch transitions and whether the live mouth is more useful to perform.

**CHIMERAVOX RENAISSANCE — first sound:** start DUET with centred identity/mouth
and coupling around three-quarters. Use IDENTITY to move between the two mouths,
MOUTH to change their tract relationship and COUPLING to strengthen interaction.

Try ANTIPHON over several vowels; FREEZE and continue playing; PERTURB the frozen
state; release FREEZE. In MOLT, move the mouth slowly past the role thresholds,
then return through the centre. Stress CHOIR at high pitch/coupling while changing
scenes, then PANIC. Compare the donor and four regime WAVs, using an explicit
factory reset between physical takes. Judge voice identity, response, control
range, noise, glitches, phrase dynamics and whether reciprocal behavior earns
its complexity. Only the physical FM-1 can settle those questions.
