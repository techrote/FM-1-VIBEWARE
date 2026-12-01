# Owner-assessment DSP evidence

These focused tests compile the actual checked-out instrument cores. They do not
fetch earlier frozen engines. Hosted timings and WAVs are engineering evidence;
physical FM-1 timing, output and listening remain separate.

## Grimoire

Compile and run from the repository root:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
  -fno-sanitize-recover=all instruments/grimoire/orbit.c \
  qualification/owner_assessment_dsp/grimoire_assessment.c \
  -lm -o grimoire-assessment
./grimoire-assessment > grimoire-assessment.json
```

An optional single path prefix writes three six-second 24 kHz mono WAVs.
Create the destination directory first:

```sh
./grimoire-assessment output/grimoire > output/grimoire-assessment.json
```

The receipt covers default sound, all 24 carrier pitches at three Y settings,
all 16,384 XY pairs per material, 4,096 full-distance changes per material,
uneven render partition identity, invalid controls, reset, release and panic.
It reports peak, RMS, mean, limiter residence and the largest rapid-control
sample step. Host CPU time is for the whole test, not an FM-1 callback budget.

The old Iron mix can reach about 49,150 PCM units before a 28,000 output clamp.
Amber/Abyss can reach 32,767. The assessment revision applies gains before
filtering and the envelope: 3/4 for Amber/Abyss, 9/16 for Iron. Mathematical
bounds become 24,576 and 27,648; the emergency clamp remains present. The
material mix ratios, API, state layout and gesture behavior are unchanged.
New PCM needs new qualification; previous frozen receipts keep their original
source identity.

X remains a chromatic pitch selection. Y still drives material directly through
the existing bounded filter; rapid-control step measurements are not a promise
of click-free hardware output. These integer cores cannot produce NaNs or
denormals. The sanitizer checks executed undefined-arithmetic paths.

## Chronomorph and Ecophon

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined \
  -fno-sanitize-recover=all instruments/chronomorph/chrono.c \
  instruments/ecophon/ecophon.c \
  qualification/owner_assessment_dsp/portfolio_assessment.c \
  -lm -o portfolio-assessment
./portfolio-assessment > portfolio-assessment.json
```

Twenty-four dense Chronomorph cases cover minimum/maximum tempo, warp and
variation across every preset. Twelve Ecophon cases cover all three regimes
with moderate, starvation and dense-population controls. The tests check
complete state/PCM partition identity, bounds, invalid controls and stop/mute.

The original Ecophon species-1 waveform used a 25%-duty pulse with equal
positive/negative levels, adding an unwanted negative mean. Actual GCC/Clang
baseline results are retained in `ecophon_dc_baseline.json`: the isolated
eight-agent fixture averaged -2999.207698 PCM units. Normal evolving populations
also showed a measurable offset.

The correction uses quarter-duty pulse levels +49152/-16384 in the existing
32-bit accumulator. It preserves the AC waveform within one integer waveform
unit while removing its approximately -4096 offset. The shared phase means
the combined triangle/pulse waveform is bounded to -28671..20479, preserving
the eight-agent mixer headroom. There is no new filter, state, allocation,
latency or ecosystem-rule change. The dense fixture now requires absolute
mean below 64 PCM units. Fresh final receipts must qualify the changed PCM.
