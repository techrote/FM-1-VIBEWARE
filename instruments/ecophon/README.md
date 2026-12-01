# Ecophon — first portable acoustic ecosystem

Original C11 implementation, no upstream code copied. Draft/HOLD; no physical or virtual FM-1 qualification.

Eight bounded agents inhabit four replenishing resource patches. They forage, compete for finite stocks, transfer energy to weaker neighbors, migrate toward richer patches, reproduce with inherited/mutated pitch traits, die of starvation and fade out. An extinction seed bank consumes stored resources. Rotating iteration order reduces fixed slot preference; offspring can participate in their birth tick. Agent energy determines amplitude, species selects waveform, and resource abundance changes oscillator pitch. Three authored environmental regimes and a frozen-ecology comparator are provided. The sound engine uses integer phase accumulators, bounded envelopes, no allocation and a fixed 100 Hz simulation at the prototype's 24 kHz mono sample rate (not a verified FM-1 hardware rate).

| Preset | Ecology | Fertility / sharing / pressure |
|---|---|---|
| 0 — Mutualism | Cooperative relatively rich patches | 180 / 200 / 40 |
| 1 — Scarcity | Competition and migration | 100 / 20 / 150 |
| 2 — Seasonal bloom | Rotating resource pulse | 230 / 90 / 85 |
| 3 — Frozen | Matched initial agents, ecology disabled | 180 / 200 / 40 |

Build in this directory:
```sh
cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c host.c -o ecophon
cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c test.c -o test
./test
./ecophon mutualism.wav 0 42 30
./ecophon scarcity.wav 1 42 30
./ecophon bloom.wav 2 42 30
./ecophon frozen.wav 3 42 30
./ecophon intervention.wav 0 42 30 30 0 220
```
The final three optional arguments change environmental interventions before rendering. All actual audio comes from eco_render; the current CLI renders WAV, not real-time interactive playback.

## Evidence (local Linux, original source)

GCC and Clang -O2 UBSan both passed the 12,000-tick / 120-second deterministic block-partition, reset, mute, bounds, pressure death and ablation test. State sizeof(Eco)=204 bytes on these hosts (not target ABI). Seed 42 regime 0: 159 births, 156 deaths, 4490 gifts, 87 migrations, 2456000 resource units consumed; 2879407 of 2880000 samples differ from frozen comparator. These are algorithmic measurements, not listening impressions.

30-second actual-core WAV SHA-256:
- mutualism: 6971486e4a5736a93cc1dda9ed4dc5675edf79f828de1e14a1fad70f2fc9ac88
- scarcity: e6c974d5988449d7880838223cc11a835ffba764ba67854e46558e2f12618b74
- bloom: 155158bdf0d51a2bed10948d9f1bf226d9f6c57e9b8f272c5c6ddcfb99e8bc7b
- frozen: 73e1093fb5103213af9f3ddccf52bce37ad1fbbb9aa5b3a1375c5c2cbcf3a41f

## Live local audition (candidate)

The original core is unchanged. Build the local fixture in this directory:

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -shared -fPIC ecophon.c fixture.c -o libecof.so
python live.py
# Windows (MinGW GCC): gcc -std=c11 -O2 -Wall -Wextra -Werror -shared ecophon.c fixture.c -o ecof.dll
# Then python live.py
```

Open the printed loopback URL. Start/reset with a seed and regime, intervene with fertility/sharing/pressure, compare frozen interactions and inspect the four resource patches and living agents. Panic immediately disconnects the local playback gain and invalidates the server session. One native model serves one local performer; restarting invalidates other tabs. The model advances on demand in fixed 100 ms chunks, not wall time when idle. Actual browser audio continuity depends on host scheduling. The UI displays local native state, never FM-1 telemetry. The environmental XY pad maps horizontal position to fertility and vertical position to survival pressure. Regime selection takes effect on reset, not by silently modifying the current regime. A bounded eight-snapshot buffer draws only completed audio blocks on the audio clock; panic clears queued snapshots and disconnects gain. No wire protocol or CYD firmware is implemented. The provisional profile supplies semantics to PLATFORM and CYDAUX.

`python test_live.py libecof.so` (Windows: `python test_live.py ecof.dll`) exercises real HTTP, persistent native PCM, causal interventions, reset, invalid/stale rejection and panic. Browser playback is a separate gate, not established by this HTTP test. The Chromium job runs test_browser.py against the native library: actual Web Audio graph RMS, XY controls, regime reset, panic, failed request and reconnect. It is not a physical audio-output or listening test.

## Remaining gates

- Host interactive performance: candidate browser/HTTP local fixture now provided; independently qualify extracted Windows execution and actual browser playback.
- Extend same-seed intervention and long-run transition tests, musical articulation and anti-aliasing; current triangle/pulse sound is preliminary.
- PLATFORM #2 owns shared target/emulator integration. Ecophon exports reset, clamped environmental controls, exact mute and block rendering for a thin instrument-specific adapter. Match target sample rate or deliberately resample; validate actual FM-1 controls, ABI, ELF/map, XIP execution and PCM against the pinned emulator. No alternative shared harness, flash image or physical claim.
- QA #7 independently reproduces actual builds and packages. Source/rights and owner review remain outstanding.

## Habitat Arc — authored native performance

Run `python performance.py libecof.so performances` (Windows: `python performance.py ecof.dll performances`) against the built local fixture. Three 24-second mono WAVs and a 10 Hz control/ecology timeline with hashes are generated; the native package includes these under `performances/` without replacing the original four demos. The actual same-seed core begins with four seconds of common mutualism, ramps toward drought over four seconds, holds four seconds, ramps to recovery over four seconds, and sustains eight seconds. Steady and frozen-interaction controls share the exact first four seconds of PCM and snapshots. Frozen interactions stop birth/death/gift/migration/consumption, not patch replenishment. This is an authored environmental composition, not a recording of device telemetry.

Local GCC/UBSan result (seed 42): living agent counts at 4/8/12/16/24 seconds were 8/0/1/2/8 for Habitat Arc; 8/7/7/8/6 for steady control; 8/8/8/8/8 for frozen interactions. Exact repeat of all three WAVs and timelines, matched pre-intervention state, distinct PCM, bounded peak and native panic silence passed. Hosted Windows/Linux exact SHA-256 checks added; independent QA pending. No FM-1 target or transport qualification is implied.

## Companion replay fixture (offline, not a wire protocol)

Run `python companion_fixture.py libecof.so audition/performances/companion-replay.json` (use `ecof.dll` on Windows). The 230,137-byte deterministic JSON contains three Habitat Arc arms, each 240 snapshots at 10 Hz, with four finite resources, eight fixed agent slots, control echoes, cumulative counters and SHA-256 of the corresponding 100 ms little-endian PCM block. Frames mark block ends. Slot indices are stable storage locations, not persistent individual identities. This is local native core state, not device telemetry; consumers may replay it to test common widgets, not transmit it as a device protocol. The runner checks population accounting, range/headroom, frozen agents, exact reset/repeat, invalid control rejection without advancing, and panic silence. GCC/Clang UBSan local rebuilds matched replay SHA-256 `0e5ec4eded3a2145005bf50a8a9abb8bbbf979d693f09d0dfc50f48baefa5adc`; Windows/Linux CI checks the same digest. Original core and fixture ABI unchanged.

FM-1 standalone: PLATFORM #13 at `94a2ffe7673ca2e21cd2bddfb879d42eb78e456b` [run 46061074556](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46061074556) passed actual target compilation and strict virtual PCM repeat, pressure and live SCL preset contrast (39,679/39,690 post-intervention stereo frames differ after matched prefix), HOME 500 ms zero tail. [Evidence](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46061074556/artifacts/15229850685). Author virtual qualification only; independent QA, Windows virtual package, basic MIDI, enhanced transport, device telemetry and physical qualification remain outstanding.

## Population Tide — closed-loop performance experiment

Run `python feedback.py libecof.so feedback` (Windows: `ecof.dll`). After a common four-second prefix, a bounded 10 Hz controller uses the last completed native population count to steer fertility, sharing and pressure toward authored population targets 5, 3 and 6. One-agent dead band, maximum 12 control units per block; no core/ABI changes. Two 32-second actual-core WAVs and aligned traces for seed 42, plus five-seed metrics. Three comparison arms: feedback, steady baseline, and seed-42 feedback controls replayed open-loop on every seed (yoked reference). GCC and Clang UBSan runs were byte-identical across all five output files. Aggregate absolute population error over 1400 post-prefix snapshots: 2755 feedback, 3156 steady, 3126 yoked; feedback improved 4/5 seeds versus steady, not all seeds. Empty population snapshots: 4 feedback, 0 steady, 9 yoked. This is a musical feedback experiment, not a proven stabilizing regulator. Browser manual controls unchanged; not live device telemetry, MIDI or a shared wire protocol. Hosted CI regenerates exact digests. Physical HOLD.

Independent frozen standalone virtual QA: [run 46066974168](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46066974168) PASS; [evidence](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46066974168/artifacts/15231867345). Previous replay-inclusive native/browser [run 46064523437](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46064523437) PASS; [Windows package](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46064523437/artifacts/15230686178). These do not qualify the new feedback experiment on target or companion hardware.

## Live Habitat Arc cues

The native audition now includes Mutualism, Drought and Recovery cue buttons using the same endpoint controls as the authored Habitat Arc score. A cue interpolates from the current controls over 40 native 100 ms requests without resetting the habitat or seed. Manual slider/XY, freeze, feedback activation, reset and panic cancel the active cue; cues are disabled while stopped/frozen. Escape provides emergency local mute even when editing the seed. No device protocol or target/core ABI change. The browser regression verifies native control echoes, generation and tick continuity, endpoint arrival and manual/feedback takeover. These controls represent local native state, not FM-1 device telemetry.

### Whole Habitat Arc live performance

The optional **Play whole Habitat Arc (24 s)** button runs a 240-block local score without resetting the seed, regime, agents or clock. The first 40 blocks blend from the current environment into Mutualism; the remaining blocks match the authored offline Habitat Arc controls exactly (40 drought transition, 40 drought hold, 40 recovery transition, 80 recovery hold). The terminal environment remains at Recovery; the score does not loop. Manual sliders/XY, individual cues, freeze, feedback, reset and panic take over immediately for subsequent requests. Progress is native request/model time, not a physical or wall-clock guarantee. A full browser integration regression records every native control echo and checks exact segment boundaries, tick and generation continuity, cancellation, and panic silence. The provisional profile describes these local semantics for companion widget design, not a transport or device telemetry format.

### Live Arc companion replay and manual takeover

Run `python live_arc_fixture.py libecof.so audition/live-arc` (Windows: `ecof.dll`). Nine 28-second WAVs and a single bounded replay JSON cover Mutualism, Scarcity and Seasonal Bloom, each with a three-second common prelude, a 24-second live Arc or matched steady environment or explicit manual takeover after 100 score blocks, and a one-second native panic tail. The takeover holds fertility/sharing/pressure at 150/240/70 for the remainder. The fixture provides 2,520 block-end snapshots, actual PCM hashes, eight agent slots, four resources, control and clock echoes, counters and mute flags. It models the local semantic intervention, not actual companion transport or device telemetry.

GCC and Clang UBSan native builds reproduced all nine WAVs and replay byte-for-byte, including exact prelude and takeover prefixes, population accounting, bounded headroom and silent panic. Final pre-mute population (Arc/steady/takeover): Mutualism 8/7/4, Scarcity 8/1/4, Seasonal Bloom 8/8/1. Replay SHA-256: `3ea099d0a352e56398f9bd0583103f0971dfa6cbca145be4637a72204411c8f3`. CI regenerates the exact fixture on both operating systems and packages source plus outputs. This is an offline native witness, not a new browser or device qualification.

The preceding whole-score browser/native [author CI](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46093613745) and [independent Windows/Linux successor QA](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46095359490) passed at b45da66cbe49328d7c9da53269ad050171ffcf60; [accepted Windows evaluator](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46093613745/artifacts/15242455667). Retain that accepted package until successor qualification. Standalone virtual evidence is separate; basic MIDI/enhanced/device telemetry and physical gates remain unverified/HOLD.

### Environment memories

Two local session slots (A/B) capture current fertility/sharing/pressure slider intent, not habitat state. Recall ramps from the current controls to a detached target over 40 native blocks, retaining the current seed, agent state and clock. Capture during an active cue does not interrupt it or mutate its target. Recall overrides feedback or previous cue; manual sliders/XY, freeze, other cues, reset and panic take over. Slots survive habitat resets but not page reloads. No wire command or device telemetry is implied. The actual Chromium regression exercises both slots, exact native control/tick/generation continuity during recall, capture during recall and freeze/panic cancellation.

Previous exact feda1327 author [46098655740](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46098655740) 3/3 and [independent 46100339386](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46100339386) both Ecophon operating systems passed. [Accepted Windows evaluator](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46098655740/artifacts/15243929322) SHA-256 460a50113c35d263755a9d6a04941cc4119c397a6d48739086a732727aeb95b6. Retain this pin pending successor browser/native and independent QA.

### Environment memory comparative performance

Run `python memory_fixture.py libecof.so memory-evidence` (Windows: `ecof.dll`). Three regimes × four policies yield twelve 19-second native WAVs (3 s matched prelude, 15 s score, 1 s exact mute). Each score recalls drought A, captures the current requested controls back into A after 20 blocks, recalls recovery B, then recalls the overwritten A. Smooth recall snapshots the original target, so capture cannot change the running transition. The step policy instead applies targets immediately and therefore captures a different A; this compares complete recall policies, not an isolated interpolation effect in the final cue. The steady policy ignores recall; manual takeover shares the first 70 score blocks with smooth then cancels B and holds explicit controls. No core reset between cues.

The replay JSON contains 2,280 block-end actual native snapshots, slot intents, events, controls, counters, resources, agent slots and PCM block hashes. Local exact core/header/fixture blobs verified; GCC UBSan and Clang UBSan trap builds produced byte-identical WAVs and JSON, repeat, bounds, tick continuity, detached capture, manual takeover and mute checks PASS. Final pre-mute populations smooth/step/steady/takeover: Mutualism 1/0/5/6, Scarcity 1/0/1/5, Seasonal Bloom 3/0/8/6. These are algorithmic results for seed 42, not subjective listening or a general claim of superiority. Replay SHA-256 `8102e696b1f32805492faf1b31bfc63d20093f5489dd807aab109958933a4df1`. CI regenerates a separate memory-replay artifact with exact source revision; the native evaluator archive inventory is unchanged.

Predecessor environment memory browser/native [author 46103844336](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46103844336) 3/3 and [independent 46105003795](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46105003795) Ecophon Windows/Linux passed at c886271d838963aa5a4ff27ab2a934522cf178b7. [Accepted Windows evaluator](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46103844336/artifacts/15245883800), SHA-256 `a5a3e78a09c116201e0c8b9f5a381e8f169de768e8cc6abd89ac507061b68fba`. New memory fixture is local native evidence; no device telemetry, transport, wire protocol, target build or physical claim. Independent successor QA pending.

### Native environment-memory semantics for companion consumers

`environment_memory.h` is an optional instrument-specific C11 local control helper, separate from the unchanged Ecophon core, browser and fixture ABI. The caller initializes once per local session, resets with current environmental controls (retaining valid slots), captures current intent, and recalls only while running and unfrozen. A recall owns a detached target. Call `eco_memory_next` immediately before each committed 2400-frame native block, then apply the returned triple with `eco_controls` and render that block. Do not advance on rejected/idle requests. Manual controls and freeze cancel recall; call `eco_memory_cancel` before another cue or feedback controller takes over. Stop/panic must cancel and invalidate the caller's playback lease and invoke the actual core mute; the helper alone does not mute audio. Use a fresh init at session teardown if memories must be discarded. No queue, allocation, wire format or device feedback is introduced.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c test_environment_memory.c -o test-memory
./test-memory
```

Local GCC and Clang nonrecovering UBSan builds passed 2,621,440 interpolation positions, invalid input and cancellation cases, and 1,140 actual-core 100 ms PCM/state block comparisons against a separately calculated smooth/manual-takeover schedule across all three regimes. The helper occupied 20 bytes on the tested Linux host (not target ABI evidence); all panic-tail samples were exactly zero. Hosted Windows/Linux regression added; independent reproduction remains required for this successor. This is an integration candidate for the shared CYDaux worker, not yet wired into CYDaux, the FM-1 target or the existing browser. Standalone/basic MIDI/enhanced and physical gates are unchanged.


### Native memory consumer in the existing local audition fixture

The fixture now exports three optional native calls: `int ecof_memory_capture(unsigned slot)`, `int ecof_memory_recall(unsigned slot)` (0=A, 1=B), and `int ecof_memory_step(int16_t *pcm, uint32_t *snap)`. The latter requires the existing 2400-sample and 56-word buffers and returns 56 on a rendered block or 0 on rejection. Capture and recall return 1 on acceptance, 0 otherwise. The existing direct step remains the manual override: valid direct steps cancel recall and set freeze; rejected requests do not advance either state. Reset cancels recall and retains slots within the process; freeze cancels and blocks recall; panic cancels and rejects native memory commands/steps until reset. The existing explicit direct step retains its post-panic silent-render behavior for legacy witnesses. The caller must serialize and validate session generations; there is no new transport, telemetry claim, browser behavior or FM-1 target change. These entrypoints are provisional local fixture functions, not a device ABI. Rebuilding the fixture now requires environment_memory.h, included with the source packages.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c fixture.c test_memory_consumer.c -o test-consumer
./test-consumer
```

Local Linux GCC and Clang nonrecovering UBSan passed 660 exact PCM and 56-word snapshot block comparisons across all three factory regimes, smooth recall and manual takeover; invalid pointers/slots/controls do not advance, overwrite during recall stays detached, freeze/unfreeze and panic/restart checked. A separate local comparison against exact predecessor fixture blob 93c6ba94a6340cdd4054fe642c346abf94588f5c verified 400 deterministic explicit-control PCM/snapshot blocks (including all four presets and 40 silent panic-tail blocks). Existing PCM digest gates remain unchanged. Hosted successor and independent QA are pending; basic MIDI/enhanced and physical remain unqualified. This is a concrete local native consumer for coordinated CYDAUX/PLATFORM adoption, not a competing runtime.

### Native environment memories in browser audition

The browser now uses the same native memory consumer as the local HTTP test. Capture saves the last completed native control block (not uncommitted sliders); the read-only `ecof_memory_get` receipt returns the actual stored triple without advancing ecology or PCM. Reset returns both slots, so a page reload can restore their labels while the local server process remains running. Recall renders via `/memory/step`, displays returned controls, and completes after 40 committed blocks. The audio pump serializes one outstanding memory command with rendering; manual sliders/XY, cues, feedback, freeze and panic cancel recall, and an old in-flight recall response cannot overwrite newer manual intent. The host's direct controls and other cue paths are unchanged. This remains a single-performer, generation-bound loopback fixture, not a device protocol.

The [predecessor native and browser CI](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46121838547) passed all three jobs. The successor extends the existing HTTP and Chromium regressions to check actual native capture/readback, detached target, all 40 native recall blocks, manual override and retained slots after page reload. Successor hosted execution and independent QA are required before acceptance. No FM-1 or physical/transport gate changes.

### Native Habitat Arc endpoint (provisional)

The local fixture exposes `ecof_arc_start()` and `ecof_arc_step(pcm,snap)` (returns the committed block 1–240 or 0 without advancing). The existing 240-block authored score starts from the last committed environment, retains habitat and seed, and does not loop. Capture is non-disruptive; a successful memory recall, direct step, reset or panic cancels the score. Freeze refuses arming. HTTP `/arc/start` and `/arc/step` take only the current generation and return actual cursor/remaining blocks with PCM/state on each step. The existing browser remains unchanged. `python test_arc_http.py <library>` compares the native endpoint with explicit direct controls across three regimes, two seeds, full and interrupted performances, including stale/invalid requests, capture, freeze and panic. This is a local companion semantic candidate, not a device protocol, target qualification or telemetry. Author CI and independent review required.

### Habitat Arc qualification recovery

The first hosted native run [46131067962](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46131067962) reproduced a test-fixture defect: the first issued generation was 1, so generation 0 was malformed (400), not a valid stale session (409). The repaired oracle establishes a prior issued generation and separately exercises zero, positive stale and future generations. It additionally checks malformed recall leaves an active Arc intact, valid recall interrupts it, overwriting the recalled memory does not change the detached target, and reset invalidates an armed cursor. No native DSP, fixture implementation, or HTTP contract changed.

Exact predecessor native source blobs reconstructed locally (ecophon.c b64a4890, ecophon.h 99425a68, environment_memory.h 5d601695, fixture.c 44f161e4, live.py f1942388); the original test e22a6598 reproduced the 400/409 failure. Repaired oracle blob 56e50f2320c144f439bf922af18ba5158bfd4770: GCC and Clang nonrecovering UBSan each passed 1,943 exact PCM/full-state comparisons, 1,726 sounding, identical concatenated PCM SHA256 `4a4c7335f359df0b5ce175ba35570502837dee6a6ad7aeafda00e7ee02117fa1`. A release-mode six-source subset ZIP roundtrip to a path with spaces passed with identical packaged-binary and fresh-rebuild receipts; complete hosted Linux/Windows package roundtrip remains pending. New package includes source-revision.txt, arc-native.log, test.c and memory_fixture.py. QA #22's separate independent rebuild failure (missing environment_memory.h in its copy list) was referred to QA #7; independent successor, browser Arc migration, device/physical gates remain open.

### Whole Habitat Arc: native browser consumer
The complete 240-block score now arms `/arc/start` and renders via `/arc/step`, using the native committed block and controls for progress and readback instead of browser interpolation. Individual 40-block cues remain browser-side. Capture is serialized with rendering and reads the last completed native block; manual controls, freeze, recall, feedback and panic override the score. Unfreeze commits before arming, and an in-flight response cannot overwrite a newer manual action. Invalid cursor receipts cause local panic. The full Chromium regression verifies all 240 native receipts, exact independent score controls, generation/tick continuity, capture during the score and manual takeover. No target or shared wire changes.

The exact endpoint predecessor `e7ce46549f2ff2511a6425d0bec64558bc7deba4` passed all three [author CI jobs](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46135675448), including Linux and Windows extracted archive roundtrip. [Windows evaluator](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46135675448/artifacts/15259746705), archive SHA-256 `500562b13442153a15ad2bfc31d6fed9e1353635414da6c4d5d5bfe20aa6590e`. Independent [QA repair run](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46137407993) passed both Ecophon jobs for earlier #8 revision `eaf276c015fc81185076647762ddf1fd97aa7960`, not the endpoint predecessor or this new browser consumer. Local exact new browser script exercised 240 cursor blocks, capture, freeze deferral, delayed manual takeover and malformed receipt panic with mocked DOM/audio/HTTP; hosted actual Chromium and independent qualification of the successor remain pending. Physical HOLD.


## Habitat Arc portable audio-owner score seam

`habitat_arc.h` is an instrument-local, allocation-free adaptation of the existing 24-second native score for arbitrary **core-sample** callback partitions (24 kHz, not the hardware output rate). Initialize the eight-byte host `EcoArc` state to zero, call `eco_arc_arm` from the serialized audio owner, then render through `eco_arc_render`. It applies the existing five score segments at 100 ms boundaries and continues in recovery after the last block. Cancel explicitly before manual/preset/reset/other-automation commands; mute/freeze observed by the renderer retires the score. An external mute/reset/unmute sequence between renders must also explicitly cancel it. Transport and rate-converter cache invalidation remain the shared runtime owner's responsibility. No new wire encoding, device integration or target timing claim.

`gcc -std=c11 -O2 -Wall -Wextra -Werror ecophon.c test_habitat_arc.c -o test-habitat-arc && ./test-habitat-arc` compares the implementation against a separately expressed block-clock schedule using actual core PCM. Local Linux GCC and Clang nonrecovering UBSan: 18 full 576,777-sample PCM/state comparisons (three regimes, three seeds, two ecology tick phases), mixed callback sizes 1–4,801, plus manual takeover, freeze, mute and reset. Both produced trace `96aac392`; unchanged core blobs `b64a48903a0d7e6723e02ef1c360745292d9a84a` and `99425a68f9184999e05b3a8cceafe94a636e5fbe`. CI additionally exercises extracted source in a path with spaces. The existing browser/fixture remains a separate implementation (#8 independently qualified; #21 author-qualified only). This seam is not yet consumed by PLATFORM's FM-1 adapter. Physical/rights HOLD.


## Native Population Tide — serialized audio-owner consumer

`population_tide.h` adds the previously authored population-feedback experiment to the same allocation-free audio-owner performer as Habitat Arc and environmental memories. Initialize `EcoTide` to zero and call `eco_tide_reset` before use. Render only through `eco_tide_render` before shared output-rate conversion. `eco_tide_start(goal)` steers toward a living population of 1–8, with subsequent live goal changes applied on the next 100 ms core-sample boundary. `eco_tide_score` runs the finite 32-second composition (4 s current environment, then goal 5/3/6), without resetting the ecology. The controller reads actual living agents, limits each parameter change to 12 units per quantum, and holds the final environment on completion. Stop leaves the applied environment unchanged. Explicit manual/freeze, successful recall or Arc arm, reset and panic take over; capture does not cancel. Invalid commands do not cancel. Use the tide wrappers for all mutating calls; capture may use eco_perf_capture on the nested performer. No shared transport, wire IDs or firmware telemetry is assigned. The goal is expressive steering, not a guaranteed stable population.

Local GCC and Clang nonrecovering UBSan plus GCC release, in a path with spaces, passed 7,095 exact PCM/full-core comparisons per build, 10 complete scores, nine live lifecycle cases and a separate arbitrary callback cross-boundary score (trace ba8edf45, additional host state 8 bytes). Exact predecessor archive 15269057025 SHA-256 d20472451e1e8c8d284fb62b861b239dbad468d4913d8fa5bfc0ee61c107e6d5, source 48dacff244e706e58f0bef9c83c117b87dd233bb; extracted core/dependency Git blobs verified after CRLF normalization. The native 32-second seed-42 Mutualism score reproduces all 768,000 samples of the existing Python-driven actual-core Population Tide WAV exactly (raw little-endian PCM SHA-256 484b028df1cbf076e1aba28dc467ccc5e99043f2a549453fc7fcd0ba54061656). The existing native workflow retains all gates and adds historical WAV parity and extracted source reproduction. This is portable author evidence, not new FM-1 target or companion qualification. PLATFORM owns serialized runtime adoption, origin arbitration and rate-cache flushing on effective panic/reset. Physical/rights HOLD.

## FM-1 target performance seam (host witness, not target qualification)

`target_performance.h` provides `EcoTargetPerformance` for the serialized audio owner. Zero-initialize it, reset with the selected preset (0–2 ecological regimes, 3 the existing frozen comparator), and feed `eco_target_next` to PLATFORM's rate converter. PLAY pause/resume freezes ecology and automation progress without resetting; panic cancels automation and requires explicit reset before play. Clear the shared rate cache on effective gate transitions, successful reset and panic; do not clear on unchanged gate commands or ordinary edits. The host witness uses the exact existing PLATFORM `rate.h` at `d4cd1662798cbc83838389605a6d28af05170761` (blob `5f568b0e76df2f1082c5b6c037617674c95c5629`), not a copied or replacement target runtime. Relative encoder changes and atomic fertility/pressure XY use actual applied values and preserve automation on unchanged/rejected commands. Effective edits cancel automation; the current sharing and ablation values survive unrelated edits. Existing Habitat Arc, memory recall and Population Tide operations remain in the nested `tide` object. No wire IDs, profile freeze or new physical assumptions.

Reproduce with the pinned rate header in an external include directory: `gcc -std=c11 -O2 -Wall -Wextra -Werror -I /path/to/platform/emulator ecophon.c test_target_performance.c -o test-target-performance && ./test-target-performance`. Local GCC and Clang O2 nonrecovering UBSan: each **4,553,619 exact PCM frame comparisons**, three full 32-second scores at the existing 44.1 kHz rate boundary, four baseline presets, all 147 gate/cache phases, exact paused-state preservation, reset, panic silence and applied-state edits; trace `f724d125`, four additional host bytes beyond EcoTide. Six engine dependency blobs were independently verified from the downloaded exact predecessor archive, and the rate header matched its pinned Git blob. This is author native execution of the instrument seam against the reviewed converter; the real FM-1 application, queue arbitration, target compile/link/map, emulator controls and independent acceptance remain PLATFORM/QA work. Standalone required; enhanced CYDaux intended, not verified for Ecophon. Physical and rights HOLD.

### Shelter Arc — optional local native performance
Build the matching native fixture from this exact successor and run `python live.py` (or `python live.py --library ecof.dll` on Windows). Start the habitat at low volume and choose either 24-second performance. Habitat Arc is unchanged; Shelter changes only the drought plateau to fertility/sharing/pressure 48/32/195. Switching starts a fresh score from the last committed environment without resetting agents or seed. Manual controls, freeze, memory recall, feedback and panic cancel subsequent score requests. Local HTTP `/arc/start` accepts an optional integer `score` (0 Habitat, 1 Shelter); explicit requests echo the score on successful arm and block receipts. The legacy generation-only request and receipt shape remain unchanged. Rebuild the matching library; do not mix with older extracted native binaries. This is local native audio and state, not FM-1 transport or device telemetry. `python test_arc_http.py <library>` adds 2,412 direct-control PCM/state comparisons, including invalid/stale selectors and same-session switching, to the unchanged legacy oracle. Browser regression exercises the full alternate score and delayed-response takeover. Independent qualification and physical/release HOLD remain separate.
