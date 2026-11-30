# Four-instrument speech collection — private owner evaluation

**Draft/HOLD.** No merge, flashing, installable firmware release or public redistribution. The collection composes immutable artifacts; it does not change the instrument cores or common protocol.

## Reproduce

Download the seven original Actions archives named by ID in `collection.py`, save them as `github-actions-artifact-<ID>.zip`, and run:

    python collection.py /path/to/archives "/path/to/Private Speech Collection" --replay windows

Use `--replay linux` on Linux. No Python is required to use the assembled Windows launch.cmd menu. WAV association is required. Windows system/UCRT imports only were observed; fresh hosted Windows execution remains an explicit gate. The assembly refuses corrupt archives and an existing output. Original artifact 15286080046 expires 12 December 2026; preserve privately.

## Owner evaluation

- VOXFORM: bounded text/phoneme CLI, K1 morph, K2 whisper, K3 rate, SEL bank, GLO repeat; common CY1 ID 4.
- GLOSSOLALIA: seeded actual grammar and text/phoneme CLI, K1 mutation, K2 complexity, K3 seed, SEL mode, GLO inventory; common CY1 ID 5.
- CHIMERAVOX: select from four freshly generated identity/excitation specimens. Target K1 blend, K2 formant, K3 rate, SEL bank, GLO breath/roughness. New common profile proposal only.
- SEMANTIC HERALD: select from five freshly generated fictional expressive styles; K1 urgency, K2 certainty, K3 rate, SEL source, GLO style. New common profile and typed event transport proposal only. Not semantic understanding.

All four support target PLAY/HOME and MIDI as documented in their original source. The two newer entries share a production-core population executable, not arbitrary interactive editors. Native replay is offline WAV generation, not real-time target emulation. Try every menu entry, compare native and target captures at equal gain, and listen for discontinuities. Use the original first-wave CLI readmes to vary text, phonetic stress, grammar seed and controls.

The collection includes original target captures and raw emulator-only ELF/XIP evidence, not a flashable release. Build fm1-emu from commit 736aded65c8e2e9d652cf595fca248734483a877 using Rust 1.95.0 and cargo build --release --locked -p fm1-emu. Follow the pinned qualification scripts for exact target journeys; upstream emulator runtime is not bundled. Optional corrected common CYDaux #23 Windows evaluator: https://github.com/techrote/FM-1-CYDaux/actions/runs/46286951763/artifacts/15320721138 ; actual two-profile route evidence: https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46309198286/artifacts/15329481701 . Not a fully integrated four-profile route.

## Evidence and blockers

Frozen #40 7e72c35cdb1b29268d6873d88e94de25f6f7306e / tree ab9a13fc052fa3d241dd11375a8e060b28883b35 and #43 915e8272029f8b5a2cd9aa4d36b7fe8ed9a49469 / tree 8712f468dbaf69dd61c160ca1d8878e41c3af366. Original author target and native campaigns are green. Corrected first-wave QA replay passed; QA owns formal disposition. No newer profile wire IDs have been allocated. Do not change common protocol or frozen refs without owners.

Local assembly and fresh Linux extracted replay passed: seven outer digests, 204 original entries, 15 cross-platform byte-identical native WAVs, four original target/repeat captures with exact 500 ms silence, 11 freshly generated WAV matches, 157-file downloadable package manifest. Largest population adjacent transition 23,442 in CHIMERAVOX specimen 3 at 0.209 s; first-wave native GLOSSOLALIA 31,784. Preserve raw PCM; not a demonstrated click fix or quality acceptance. Target peak/size evidence is original, not physical timing. Independent four-instrument review, interactive native editors, new common endpoints/typed receipts, live four-profile route, and physical qualification remain HOLD. The accompanying CI replays extracted originals rather than re-qualifying target source or granting independent acceptance. No upstream binaries are committed.

## Coordination

See #34, #9, #7 and companion #21 for claim and owner handoff. Do not disturb #35 or #37/#40/#43. Owner delivery archive built during this session: SHA256 ea30c1f2d8d3367d0f16608e07a9ca4d59a7a5486f327b51ae8effed16518719. Its packaged README is a more detailed owner-specific guide.
