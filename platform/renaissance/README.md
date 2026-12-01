# FM-1 Instrument Renaissance 001

**Draft/HOLD.** Six substantial successors and two new instruments, with actual
C-core audition and separate FM-1 target evaluators. The eight original #56
instruments remain unchanged. No physical acceptance, installation, M-Flasher
compatibility or release is established.

| Candidate | New behavior | Main macros | Regimes |
|---|---|---|---:|
| [Xeno Matter](../../instruments/xenoresonator/RENAISSANCE.md) | Prepared coupled objects, nonlinear damping, sustained contact and resonant memory. | ENERGY / DECAY / BOND | 6 |
| [Chrono Gravity](../../instruments/chronomorph/RENAISSANCE.md) | Three interacting clocks, temporal inertia, collisions and event migration. | TEMPO / GRAVITY / MIGRATE | 6 |
| [Ecophon Habitat](../../instruments/ecophon/RENAISSANCE.md) | Grazers, symbionts and predators in seasonal habitats; ecological interactions articulate voices. | FERTILE / SHARE / PRESSURE | 6 |
| [Grimoire Orbit2](../../instruments/grimoire/RENAISSANCE.md) | Four coupled bodies, capture, counterrotation, geometry modulation and recorded-path recall. | GRAVITY / ECCENTRICITY / MEMORY | 6 |
| [FERROPHASE](../../instruments/ferrophase/README.md) | Six hysteretic domains retain polarity; collective flips excite voices, including frustrated opposing fields. | FIELD / MEMORY / DISORDER | 6 |
| [RESERVOIR](../../instruments/reservoir/README.md) | Four finite compartments transfer a conserved quantity through valves and hysteretic siphons. | PRESSURE / VALVES / MEMORY | 6 |
| [VOXFORM Mouth](../../instruments/chimeravox/RENAISSANCE.md) | Live tract movement, breath and anticipatory articulation inside planned phrases. | MOUTH / BREATH / LEGATO | 4 |
| [CHIMERAVOX Renaissance](../../instruments/chimeravox/RENAISSANCE.md) | Two interacting vocal identities, vowel memory, call/response and hysteretic role exchange. | IDENTITY / MOUTH / COUPLING | 4 |

GLOSSOLALIA and Semantic Herald remain part of the unchanged donor population.
Candidate status concerns successor integration; physical promotion remains open.

## Computer audition

The **Instrument Renaissance cloud qualification** workflow produces:

- `renaissance-native-*`: 53 actual-core WAVs, test logs and source/PCM receipts.
- `renaissance-audition-ubuntu-24.04` / `renaissance-audition-windows-latest`:
  interactive native audition folders, uploaded only after extraction tests pass.
- `renaissance-target-*`: target execution WAVs, LCD snapshots, maps and receipts.
  Installable images are excluded.
- `renaissance-browser-evidence`: actual interface tests and screenshots.

Extract a prebuilt audition folder and use its START launcher with Python 3.12+.
It requires no compiler or pip packages. The local service binds only 127.0.0.1.
Choose a system and scene, press PLAY, and move its macros. Preview gain starts
at 15%. PANIC or Esc clears scheduled playback and requests native panic.
Factory restore gives a known state. The browser plays returned C-core PCM;
it contains no replacement synthesizer. For a source checkout with GCC:

```sh
python platform/renaissance/audition/server.py --open
```

Computer output and browser buffering do not establish FM-1 sound or latency.
Follow the linked instrument cards for later, separately approved physical tests.

## Implemented FM-1 controls

K1–K3 expose the macros; SCL/SEL advances scenes; PLAY retriggers or resumes;
note keys select pitch. GLO invokes contact, freeze, pause or repeat according to
the instrument. EDIT perturbs. Grimoire additionally uses REC for a short path
and SEQ for recall: record while unfrozen, then wait at least a second.
HOME is global panic; ENV is deterministic factory restore.

MIDI uses notes, note-off and velocity-zero note-on; CC16–18 macros; CC64 extra
mode; CC69 perturb; program-change scene; CC120/123 panic; CC121 restore.
Pitch clamps to 36–84, or 36–72 for the foundry systems. Performance is monophonic
even when several internal voices sound. Clocks, ecology and one-shot vocal
phrases intentionally continue after note-off; use panic to stop them.
Chronomorph's remote start cannot steal an existing panel-owned performance.
Physical MIDI transport remains unqualified.

The fixed 16-event queue is bounded; audio owns instrument state. Overflow
requests fail-mute. Panic cuts off stale events and guarantees a silent nonempty
callback before a fresh queued note may restart. Zero-frame calls cannot consume
that barrier. No audio allocation, file/network access or unbounded planning is
added. Vocal plans are static and prepared outside audio.

## Reproduce cloud qualification

```sh
python platform/renaissance/native.py --cc gcc --sanitizer undefined --out native-evidence
python platform/renaissance/native.py --cc clang --sanitizer address,undefined --out clang-evidence
python platform/renaissance/target.py --name xenoresonator --out target-evidence --cache target-deps
python platform/renaissance/package.py --cc gcc --out native-audition-package
```

The native runner executes seven core test groups plus eight runtime variants.
It generates 36 matched Xeno/Chrono/Eco renders, eight Grimoire renders, seven
vocal renders and two multi-scene foundry scores. CI compares all 53 WAV bytes
and eight runtime traces across Linux GCC, Linux Clang and Windows GCC.
The 36-render helper uses a strict native build; sanitizer flags apply to the
core/runtime groups and other renderers. Leak detection is disabled for the
ptraced author environment.

The target runner builds actual pi32v2 images and executes repeated panel,
intervention and MIDI-only scores. It checks sounding output, exact repeat PCM,
control effect, note/release admission, panic silence and fresh-note recovery.
Malformed event, queue-overflow and counter-wrap properties are native runtime
coverage. These scores do not qualify physical USB/UART behavior or every
malformed MIDI-byte sequence.

Target dependencies are pinned to Dinghy
`92f17b28f2d05f2f78fd1b160b58475d518902c8`, fm1-emu
`736aded65c8e2e9d652cf595fca248734483a877`, and pi32v2 LLVM archive SHA256
`cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990`.
Receipts capture source hashes before compilation and retain image hashes.

This emulator CLI advances one CPU0 model tick per instruction and enables
timed LCD behavior. Its strict cost/alignment/cache model is **not run**.
Callback counters report time inside that model, excluding outer audio ISR
work. Linked memory sections and reserved stacks are reported; runtime stack
high-water is unmeasured. These numbers do not prove hardware deadlines,
analogue behavior, physical stability, control feel or owner acceptance.

## Donor and delivery boundaries

The base is #56 at `c886d776a18b16aa794ceb61c4a30afd40a0450a`. Xeno M2 also
derives from corrected fractional-decay donor #49 at
`133b82661662ab8f21452349065d0e8ae0549638`. The gallery compares original #56
with M2; it does not substitute #49 as the before arm. Digital gain is unchanged,
so a level difference must not be mistaken for musical superiority.

Frozen donor files are not overwritten. Package successor #61 and physical
Grimoire delivery #65 remain separate. No FM-1-CYDaux files or numeric CY1 wire
IDs are changed. Enhanced capability descriptions are instrument-side proposals,
not completed companion interoperability. Standalone operation is retained.

Implemented experiments were curated. The nearly silent quasi-static Xeno
contact was replaced with bounded seeded surface grain. The fully closed
Reservoir topology was rejected as the default after saturation exposed the
need for a real outlet. Frustrated opposing fields remain an unusual Ferrophase
regime. Bounded arithmetic supports audition; only the owner can judge whether
these systems make worthwhile physical instruments.
