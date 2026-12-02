# INSTRUMENT-RENAISSANCE-DELIVERY-001

**Draft/HOLD.** No physical installation, automatic mainline merge, release, or owner acceptance.

## Pinned inputs

- Main observed: `805a64b215c50b94634925dc25afe245338a6e1b`; Renaissance source descends from it.
- #66: `e488ea9a407266da891ede06bd84721f69c00ed7` (15-job historical campaign 46556263260).
- #67: `1df4cb8190f2fcab63dbe473925e817ab8690249` (7-job historical campaign 46545165952).
- #68: original QA-032 witness retained unchanged in qualification/qa032_selection_epoch.py.
- Integration starts from exact #66, selectively imports #67 package verifier,
  source staging, pinned dependencies and runtime patch. No legacy instrument
  cores from #67 are substituted for the M2/Renaissance cores. The new branch
  is stacked on #66 rather than merging into main or rewriting worker branches.

## Implemented changes

The loopback audition server owns a monotonic session generation. Selection,
including same-instrument selection, requires the current generation and
advances it. Valid panic and factory restore also advance it. Events and
audio requests must match both instrument and generation before reaching
the actual native core. The browser snapshots generation with queued
control/audio requests, ignores stale responses and clears scheduled audio
at barriers. The old independent witness is historical and retains its
original expected failure against #66; the new actual-core HTTP self-test
covers all eight A-B-A cases, repeated selection, stale render/select,
panic, restore and fresh sound. A deliberately constrained single active
browser session remains the contract.

New firmware build scripts select the original eight existing engines and
use #67's verified package and runtime contract (no normal legacy OTA writes,
USB rescue and watchdog preserved). Each candidate independently rebuilds
its app, ELF and package and executes the exact package on both virtual
flash models. Packaging or model failure prevents that candidate's artifact
from being admitted to the owner collection. No physical claim is made.

No speculative DSP changes were made in the integration: preserve the
existing M2 decay, ecology accounting, open reservoir and reciprocal vocal
architectures. Native sanitizer and exact PCM parity gates remain required.
Known higher-gain Xeno, vocal residual harmonics, internal limiting and
Ferrophase frustration are explicit audition concerns, not claimed fixed.

## Qualification and delivery

See the *Instrument Renaissance delivery qualification* workflow. It retains
the original three native/PCM parity, two extracted desktop and browser
qualification paths. Firmware jobs are independently gated and produce
separate diagnostics on failure. The collection assembly checks revision,
source tree, dependency pins, repeat identity, package validator, actual
model execution receipts, gallery digests and source closure. A separate
Windows job downloads the actual ZIP, audits all checksums and source blobs,
extracts the desktop application and executes its actual-core verification.

At initial checkpoint all new tests and packages remain **PENDING** until
the new exact-head workflow completes. Historical successes do not promote
this revision. No qualified download should be inferred from the presence
of source code alone.

Remaining: exact workflow results, independent artifact download audit,
physical boot/recovery/control feel/analogue audio and owner acceptance.
Stack high-water and physical total-ISR timing remain unmeasured.

## First delivery campaign and independent host observations

Campaign [46776087240](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46776087240)
at `617bb39b8b3295418bfd034b8a93fc5dbe7babcc`: all three native compiler/platform
jobs and 53-WAV parity passed. Windows desktop packaging rejected a source-byte
mismatch in `instruments/chimeravox/RENAISSANCE.md`; the checksum gate was not
relaxed. This successor uses exact Git blob rehydration on clean CI checkouts,
permitting only newline-normalization differences and rejecting unrelated changes.

Independent downloaded Linux evidence in the author environment:

- Historical artifact 15444505234, SHA256
  `25923693f7cb686c6ab4522780689c356ae87284b35202b1084c9c7bc65248f0`,
  all 89 manifest files verified and extracted actual-core self-test passed.
  The independently repeated QA-032 A-B-A witness accepted the delayed command
  with HTTP 200 and nonzero PCM in all eight old selections. All panic tails
  were silent.
- Corrected first-delivery artifact 15554511878, SHA256
  `1d6c17fd45e5e9b77eb20633eea0f7d94134851f4e9f33cad9bf22bcdffc3308`,
  all 89 manifest files verified; extracted HTTP self-test passed all eight
  generation barriers and fresh-note/panic/restore recovery from unrelated cwd.
  This evidence is tied to the first-delivery commit, not a later package.
- A local browser run could not navigate the loopback page because the host
  browser's administrator policy blocked it. The hosted browser gate remains
  mandatory; no browser PASS is claimed from that attempt.
- Additional native stress against the unchanged historical eight actual
  libraries: 44 scenes, 176 macro-corner renders, no silent corner, no full-scale
  samples, panic and reset/retrigger pass for every scene. Worst observed PCM
  peaks by instrument: Xeno 15707, Chrono 10792, Eco 11817, Grimoire 13646,
  Ferrophase 10603, Reservoir 15079, Voxform 17390, Chimeravox 16000.
  Sympathetic Memory retains a much stronger sustained gain (normal RMS
  10534 PCM versus 74–297 for the other five scenes in this note fixture).
  This is a deliberate low-MASTER comparison in the guide; bounded peaks do
  not establish equal perceived levels or musical quality. No evidence yet
  warrants changing the scene architecture or normalizing its audio.
  Short-window means and full-scale counts are not internal limiter or
  perceptual DC-bias measurements.

The new actual-core stress script repeats the 44-scene/corner checks and
longer continuous callback sessions on each final Windows/Linux package.
