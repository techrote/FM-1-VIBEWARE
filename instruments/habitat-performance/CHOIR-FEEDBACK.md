# Habitat Choir and Feedback — native host evaluator

Two exact source donors from #118 (049470e2108cb8db6fc923c18f806f68016d7208), using the sixteen already-admitted dependency/fixture identities. No browser, transport, target, or existing engine changes. Build with Python 3 and GCC:

`python build_choir_package.py "new choir evaluator"`

Linux also supports `--cc clang --sanitize`. The package contains both actual native executables, six factory comparison performances (stereo resonators, mono ecology and mixed monitor), editable environmental score, CSV traces, sources and receipt. Rebuild from the packaged source directory into a new destination.

From the evaluator directory:
- `habitat_choir.exe score.txt fresh.raw 1 173` (adaptive 0/1, chunk 1–256)
- `habitat_feedback.exe score.txt fresh.raw 127 12 173` (strength 0–127, transpose encoded as 5–19 = -7 to +7 semitones, chunk 1–256)

On Linux prefix executable with ./; fresh.raw is little-endian signed 16-bit interleaved L/R/ecology at 24 kHz. Score header requires exactly 164 blocks; the inherited event grammar is described in habitat_score.c. Existing output is refused. Factory score has terminal panic at block 162. Fixed/adaptive and feedback/pitch ablations are separate causal comparisons. Source package and private evaluation only; no physical or public distribution clearance.
