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

Target functionality now includes bounded arbitrary supported text, explicit phonetic submission, four phrase banks, pronunciation override through explicit phonetics, pitch/rate/formant/whisper/articulation controls, cancellation/panic and applied-state telemetry. Standalone `GLO` selects deterministic phrase looping; phrase plans can run one-shot or repeat at phrase boundaries while note/MIDI phoneme triggers remain one-shot.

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

**Qualified implementation head:** `16f03114e053a3a3e838a743da4855fe0f0c6573` on PR #40.

All required software qualification gates passed on that exact implementation SHA:

- Native Linux + Windows: run **46200086778**, PASS.
  - Linux artifact **15284913996**; Windows artifact **15284958779**.
  - Six native specimen receipts are semantically identical across platforms; all six PCM SHA-256 values match.
  - Shared comparative corpus: **17/17 PASS**, aggregate `6cbb1de5a429eb18`, source `USBaudio-ESP32S3@4927113c5d0f58e0ce7f03d45f19bdd5d186cd59`.
  - Linux benchmark: VOXFORM planning 2,110,149.8 plans/CPU-s and render 107,124,106.6 frames/CPU-s; GLOSSOLALIA planning 807,102.5 plans/CPU-s and render 52,674,897.1 frames/CPU-s.
  - Windows benchmark: VOXFORM planning 1,000,000.0 plans/CPU-s and render 54,954,666.7 frames/CPU-s; GLOSSOLALIA planning 714,285.7 plans/CPU-s and render 64,000,000.0 frames/CPU-s.
  - Portable state sizes: VOXFORM synth **1,248 bytes**, bounded plan **1,156 bytes**; GLOSS settings **16 bytes**.

- TTS FM-1 virtual target: run **46200086801**, PASS; evidence artifact **15285810149**.
  - Exact pinned CYDaux client interoperability PASS for VOXFORM/GLOSSOLALIA identities, 8-bit parameter mask and explicit queue-full semantics.
  - VOXFORM emulator XIP **63,624 bytes**, XIP SHA-256 `e31818d6f5ca5505b1ea6402311cce66ede4431168685e42fad404010a781d92`; linked section total **112,572 bytes**.
  - GLOSSOLALIA emulator XIP **64,912 bytes**, XIP SHA-256 `c2400d4a92e7c87129645d223437210c745b0a25da785e1f9ed81706e0ea588c`; linked section total **113,828 bytes**.
  - RAM-addressed linked sections including the 30,720-byte target pool: VOXFORM **52,264 bytes**, GLOSSOLALIA **52,232 bytes**.
  - Deliberate queue pressure produced `event_overflow=15` for both instruments; `target_reply_deferrals=0`.
  - Maximum modeled audio callback cost: VOXFORM **6,708 ticks** and GLOSSOLALIA **6,614 ticks**. At the harness's 24 MHz tick model this is approximately **0.280 ms** and **0.276 ms**, respectively, about 4.8% of a 256-frame/44.1 kHz block budget.
  - Emulated stack use: VOXFORM main **3,668 bytes**, supervisor **2,596 bytes**; GLOSSOLALIA main **1,932 bytes**, supervisor **1,556 bytes**. The harness retains more than its required 1 KiB reserve in both stack regions.
  - Applied-state request RTT across the target campaign ranged **2–40 ms** in emulated target time. Ordinary one-chunk speech staging took **2–4 ms** for the chunk plus **40 ms** for TextCommit to reach applied-state acknowledgement. Active-speech panic/cancellation acknowledgements were **39–40 ms**. GLOSS live seed evolution reached applied-state acknowledgement in **7 ms**. These are emulator/model measurements, not physical FM-1 latency claims.
  - Target-generated deterministic PCM: VOXFORM **179,456 frames**, peak 6,629, SHA-256 `4b1bca9256a5180cc67fd8bf693643d45e08a2899015b1ea52b85e128fde7e81`; GLOSSOLALIA **179,456 frames**, peak 6,567, SHA-256 `1d8f21642ef8ff2525a5680ae18f3691044c160411d9768ecfd33ed11b2665ad`. Both verify a **500 ms silent tail** after HOME/panic and are mutually distinct.
  - Actual pi32v2 target harness PASS includes: full-FIFO pressure, full-FIFO same-boundary panic→restart, VOXFORM one-shot/phrase-repeat behavior, all four GLOSS panel inventories, GLOSS live seed evolution, all three GLOSS modes, arbitrary text and explicit phonetics, target PCM contrast, applied-state readback, lease expiry, stale staging refusal, standalone recovery and new-session reconnect.

- Shared CYDaux endpoint regression: run **46200086769**, PASS.
  - Xenoresonator endpoint artifact **15285292003**.
  - Grimoire endpoint artifact **15284653233**.
  - The speech endpoint extensions therefore do not regress the existing common CY1 target consumers exercised by that campaign.

### Final disposition

**Software-qualified Draft/HOLD.**

The functional discrepancy identified by TTS-INSTRUMENTS-002 is closed in software: both target adapters now execute real speech-generation paths, target event delivery is bounded and non-parity-based, GLOSSOLALIA runs its actual generative planner on the FM-1 target, VOXFORM exposes programmable text/phonetics and explicit phrase repeat, and the common CYDaux path submits commands that are observed in target-applied state and target-generated PCM.

Remaining HOLD boundaries are deliberate:

- no physical FM-1 flashing or hardware timing qualification;
- no physical CYD touchscreen/radio acceptance;
- no human intelligibility assessment;
- raw XIP/ELF outputs remain evaluator/link artifacts, not installable firmware packages;
- no automatic merge is authorized.

CHIMERAVOX and SEMANTIC HERALD remain the next speech-instrument families after owner review of this first-wave candidate.
