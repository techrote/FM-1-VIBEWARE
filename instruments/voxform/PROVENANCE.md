# Speech-synthesis provenance and source-use boundary

TTS-INSTRUMENTS-001 uses original VIBEWARE source written for this candidate. No third-party speech-synthesis source code, lookup tables or phoneme data were copied into VOXFORM or GLOSSOLALIA.

Prior-art inspection was used only to choose broad engineering directions:

- `s-macke/SAM` documents a compact C adaptation of the 1982 Software Automatic Mouth architecture, including separate reciter and phoneme-to-speech stages and musical pitch/speed controls. The repository root inspected during this mission did not expose a `LICENSE` file, and the README describes lineage from older proprietary software. Treat its source/parameter tables as **not cleared for import** here.
- `ayutaz/tiny-formant-synth` is MIT-licensed and documents a simplified Klatt-style source/filter design with voiced/noise excitation, formant resonators and interpolated phoneme transitions. It was inspected as architectural prior art only; no code or tables were copied.
- MHAC PR #641 was reviewed as an experimental-articulation research reference only. Its own description explicitly does not claim a physical speech model, VST or firmware implementation.

The present implementation therefore keeps a separate bounded text/phoneme planner and procedural renderer, but uses its own phoneme inventory, approximate formant parameters, transition logic, control mapping and tests. Any later adoption of external code or data requires a fresh rights review with exact revision, license and attribution.
