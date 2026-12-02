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
