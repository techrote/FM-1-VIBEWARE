# TTS-INSTRUMENTS-002 — implementation and qualification receipt

**Disposition:** Draft/HOLD. No merge, automatic merge, physical flashing or installable firmware redistribution is authorized by this candidate.

## Frozen lineage

- TTS-001 qualified checkpoint: `0b81b66530a9b1af496ec54e2187cc5b6b0cc1a6` (PR #37).
- CYDaux-enabled VIBEWARE integration base: `990ffd8cc8ee819c5477367e3f683f03e2e288db`.
- Independent CYDaux client/controller pin: `42706b09ba4c1f3b45132c22b818270bbc46521a` (FM-1-CYDaux PR #22; acknowledgement-paced speech transaction candidate).
- Dinghy: `92f17b28f2d05f2f78fd1b160b58475d518902c8`.
- fm1-emu: `736aded65c8e2e9d652cf595fca248734483a877`.
- pi32v2 LLVM archive SHA-256: `cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990`.

The successor branch is stacked rather than rebasing or rewriting active PLATFORM/CYDAUX work.

The target build reuses the reviewed `platform/companion/prepare_platform.py` overlay from the existing CYD endpoint campaign. It reserves the CY1 SysEx namespace for application `companion_service()`, preventing Dinghy `ota_service()` from racing and consuming a newly assembled speech command between main-loop iterations. No new transport or unrelated SysEx behavior is introduced.

## Corrective architecture

### Event delivery

The target adapters no longer communicate attacks through parity-sensitive one-bit epochs. VOXFORM and GLOSSOLALIA each own a bounded four-entry FIFO containing complete immutable event/plan objects.

- Admission order is FIFO.
- The engines remain deliberately monophonic.
- At most one admitted event is consumed at an audio-block boundary.
- Consuming an event replaces the currently sounding plan; queued events preserve admission order.
- A full FIFO rejects the newest event, increments explicit overflow telemetry and returns CY1 error 7 to a remote submitter.
- Panic has a separate monotonically changing serial plus a command-snapshotted FIFO cutoff; it cannot disappear through event parity, cancels active/pre-panic speech, immediately makes retired FIFO capacity reusable, and preserves a later restart admitted before the next audio block.
- Plan construction, grammar generation, text parsing and USB/session service execute outside the audio callback.
- CY1 applied-state replies are withheld until the command snapshot has been audio-applied and the newest admitted speech event has crossed the FIFO/audio boundary.
- Target normalized↔semantic parameter arithmetic matches the common CYDaux profile conversion (including rounded VOXFORM rate and GLOSSOLALIA BPM/syllable ranges), so reported applied codes describe the values the renderer actually received rather than a neighboring quantization bucket.

### VOXFORM

Target functionality now includes bounded arbitrary supported text, explicit phonetic submission, four phrase banks, pronunciation override through explicit phonetics, pitch/rate/formant/whisper/articulation controls, cancellation/panic and applied-state telemetry. Standalone `SCL` selects deterministic phrase looping; phrase plans can run one-shot or repeat at phrase boundaries while note/MIDI phoneme triggers remain one-shot.

The speech core preserves the TTS-001 independent-formant-carrier renderer as comparative mode 0. Default mode 1 uses harmonic excitation shaped by a bounded formant spectral envelope plus noise-dominant unvoiced articulation. Explicit stress `0` is retained, supplied plans are validated before rendering, and `AY EY OY AW ER` expand into two-segment transitions. Formant controls are sampled at the next phonetic boundary rather than remaining stale until another phrase event.

Whitespace now separates lexical words without allocating a full silence segment; punctuation alone inserts explicit pauses. This keeps the shared long-form comparison item within the unchanged 192-segment bound and avoids choppy 65 ms gaps between every word. `JH` and `PAU` are accepted as compatibility aliases for the shared first-wave phonetic corpus.

### GLOSSOLALIA

The actual seeded grammar is now present in the FM-1 target path. The three operating modes are:

1. seeded generated artificial language;
2. text-derived phonetic speech;
3. explicit phonetic composition.

Controls cover syllable count, syllabic complexity, mutation, density, rhythmic BPM, root, pitch scale, deterministic seed and four selectable phonetic inventories: Balanced, Sonorant, Fricative and Plosive. Generation and mutation both respect the selected inventory. In generative mode, seed changes from K3 or CYDaux atomically generate and admit a replacement plan, providing live phrase evolution with explicit queue-full refusal.

## CYDaux integration

No new transport family was created. VOXFORM and GLOSSOLALIA use the common CY1 session/sequence/lease/panic/applied-state lifecycle as instrument identities 4 and 5.

Two backwards-compatible speech operations are defined:

- `TextChunk=10`: mode + 14-bit offset + 1..43 printable ASCII bytes.
- `TextCommit=11`: mode + 14-bit total length.

A transaction is bounded to 384 bytes. The CYDaux controller snapshots the editor text, starts replacement with an acknowledged Panic, then permits exactly one speech mutation on the wire at a time: each TextChunk waits for its matching State before the next chunk, and TextCommit waits for the final chunk acknowledgement. This matches the pinned Dinghy platform's single assembled-SysEx application slot and prevents correctness from depending on incidental USB spacing. Timeout, endpoint error, Panic, disconnect or session retirement aborts without replay. Endpoint queue pressure is explicit `QueueFull=7`, not silent loss. The eighth GLOSS parameter uses the existing two-byte 7-bit state mask; no SysEx data byte exceeds 127.

Partial speech staging is session-scoped in practice: panic, USB/session disconnect and lease expiry clear the target staging buffer. A replacement CY1 session cannot commit chunks staged by the retired session; target qualification explicitly exercises this stale-commit refusal.

The independently qualified CYDaux client SHA is compiled directly against the VIBEWARE endpoint during target qualification. Separately, FM-1-CYDaux PR #22 implements the touchscreen text/phoneme editor, phrase/mode controls, expressive parameter pages, applied-state feedback and emergency inhibition.

## Qualification contract

The final candidate must pass all of the following before this receipt can record a software-qualified Draft/HOLD disposition:

- strict native VOXFORM/GLOSSOLALIA tests on Linux and Windows;
- Linux UBSan;
- deterministic native specimen generation and independent PCM analysis;
- deterministic replay of all 17 IDs/payloads from `techrote/USBaudio-ESP32S3` `tools/tts/comparative_corpus.json` at `4927113c5d0f58e0ce7f03d45f19bdd5d186cd59`, with matching shared-corpus text/diphthong items also exercised on the FM-1 target;
- planner-cost and renderer-cost benchmarks;
- exact pinned FM-1-CYDaux client ↔ VIBEWARE speech endpoint interoperability;
- pi32v2 build/link of the actual FM-1 adapters;
- existing deterministic pinned virtual-target campaign;
- pinned fm1-soc USB execution of the actual pi32v2 target, including target-generated PCM;
- simultaneous input pressure and observed bounded overflow;
- panic, delayed restart, full-FIFO same-boundary panic→restart, lease expiry, stale-staging refusal across reconnect, standalone recovery and reconnect;
- VOXFORM standalone one-shot/repeat behavior, including audible output beyond one normal phrase pass with repeat enabled;
- all three GLOSS modes, GLOSS live seed-evolution PCM contrast and VOXFORM vowel-space PCM contrast;
- modeled audio-callback deadline, static target size and stack-reserve evidence.

## Evidence limits

A virtual-target result is not a measurement of physical FM-1 timing. The CYDaux software qualification is not physical touchscreen or radio qualification. Generated audio is objective regression evidence only; no human intelligibility result is asserted. The emitted raw XIP and ELF files are evaluator/link artifacts and are explicitly not presented as installable FM-1 firmware.

## Final qualification

The implementation is frozen for final CI at the branch head. Exact workflow run IDs, measured benchmark values, target resource figures and any remaining HOLD reasons will be recorded here from the final-head evidence before disposition.
