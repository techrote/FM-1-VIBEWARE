# Habitat Expression Studio — finite host package successor (HOLD)

Parent: a7fe2dd09d77ea5151abb16b48293a65061d670b. Frozen standalone HTML SHA-256: 1e6d0d8f1c8ab809d5518d351f5b5c055ef2862156412ebed8e90feb8dfc7983.
Frozen Takes WASM SHA-256: 22f94368c6bfc47b38b566ce65214acaf65e7deae884629b242066220c761b01.

From an exact LF-preserving checkout, use Python 3, Node 22 and the previously qualified Clang/lld toolchain (local Clang 17.0.0):

```sh
cd instruments/xenoresonator
python habitat_studio_build.py NEW.html
node habitat_studio_verify.cjs NEW.html NEW_AUDIO_DIR
```

Neither a previous generated HTML, a downloaded WASM nor the previous recording archive is required. Seven host modules, the existing MIDI fixtures and deterministic Pelagic/Legato/Sustain score generators supply all embedded assets. Both WASM and final HTML are verified before output; existing output files/directories are refused. A different compiler or altered checkout may fail identity rather than silently producing another candidate. The template is the prior standalone UI with only its embedded data replaced by a marker. No musical feature, DSP or target/transport change.

The Node worker test checks six previously recorded stem hashes, then renders a new fixed/adaptive pair using the custom eight-increment preparation and Ember attack expression together. It records actual PCM, takes, decision journals, profile and measured metrics without needing reference WAV files. This is author packaging/host worker evidence, not browser, independent Windows, FM-1, CYDaux or human audition. Preserve #118 exact head and its independent evidence; no new prerequisite to that admission.

Rights/release/physical HOLD remain unchanged. No firmware/install image or upstream code adoption. This is a finite optional successor to hand to INTEGRATION and QA; no promotion authorization is inferred.
