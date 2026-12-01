# Ecophon M2 — niche chorus

Draft/HOLD. Side-by-side creative successor of cumulative #56 at
`c886d776a18b16aa794ceb61c4a30afd40a0450a`, whose original source blob is
`b64a48903a0d7e6723e02ef1c360745292d9a84a`. Existing Ecophon, Habitat Arc,
seed-gallery code and their qualified source pins remain unchanged.

## Acoustic ecology

Up to eight agents occupy three functional niches: grazers consume patch
resources; symbionts exchange energy and improve local fertility/memory;
predators seek populated patches and transfer part of prey energy into their
own reserve, with loss returned to detritus. Four patches have different
seasonal phases. Detritus is slowly recycled and habitat memory changes
recovery and migration. Finite reproduction mutates inherited pitch traits.
Funded seed-bank recolonisation permits recovery after complete extinction.

Population composition changes a harmonic offset. Resource stress brightens
the spectrum; movement, feeding cycles, gifts, symbiosis, births and hunts
generate articulation. Predators and symbionts have different spectra.
Events come from ecological interactions. The seeded RNG influences traits
and sharing rather than assigning arbitrary audio notes.

The six environments are Symbiotic Basin, Predator Edge, Tidal Niches, Drought
Bank, Seasonal Choir and Selection Garden. Scene changes preserve the living
ecosystem. Panic clears sounding envelopes and freezes ecology; resume creates
no queued replay. Reset restores the deterministic initial six-agent ecosystem.

## Implemented standalone controls

These are the mappings in `platform/renaissance/app.c` and `engine.h`.
The display numbers scenes **1–6**; the core API and WAV names use **0–5**.

| Panel control | Musical action |
|---|---|
| K1 FERTILE | Resource supply; panel 0–127 maps to core fertility 0–255. |
| K2 SHARE | Cooperation/energy sharing; panel 0–127 maps to core 0–255. |
| K3 PRESSURE | Living cost and spectral stress; panel 0–127 maps to core 0–255. |
| Note keys | Select a habitat patch, add rain and resume if GLO pause is off. |
| PLAY | Repeat the selected patch's injection/resume operation. |
| GLO | Pause/mute or release the ecological state. |
| EDIT or SEQ | Add 2,500 resource units to the selected patch, capped by capacity. |
| SEL/SCL | Advance environment while retaining the population. |
| HOME / ENV | Panic / deterministic restore to scene 1, stopped. |

Four adjacent keys select the four patch classes; each key also injects
resources. Key release does not stop the ecosystem. Clear GLO pause before
using PLAY to resume. Arbitrary rain amounts, species seeding and catastrophe
are core API/audition operations, not dedicated controls on this panel.
MIDI CC16–18 map to the three macros; CC64 pauses, CC69 adds rain, program
changes select scenes, CC120/123 panic and CC121 restores.

## Local semantic profile v2 proposal

FERTILITY, COOPERATION and PRESSURE are 0–255. Optional enhanced operations
are scene 0–5, rain(patch 0–3, amount 0–4096), catastrophe(depth 0–255),
seed(species 0–2), mute/resume and panic. Read-only population counts, four
resource/detritus/memory values, agent state and event counters reflect bounded
core state. No companion wire IDs are assigned or changed. Standalone panel
operation is complete; expanded device telemetry and physical MIDI transport
remain unqualified.

## Executed author cloud evidence and limits

GCC strict C11 ASan/UBSan PASS: 272-byte host state; 11,102,400 stress frames;
peak 16,208; 11,082,955 nonzero samples; 219 births; 309 deaths; 774 hunts;
2,024 symbioses; 9,866 migrations; trace `7529602c`.
Six scenes × three seeds exercise exact partitioned PCM/full-state identity,
bounds, rain, catastrophe, seeded reproduction, recovery, malformed requests,
extreme controls, panic and resume. A matched interaction-ablation fixture
differs in 1,198 of 1,200 blocks, with hunts present only in the coupled arm.
Full catastrophe is followed by funded recolonisation in the tested fixture.
These are descriptive host results, not universal ecological or musical claims.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all eco_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```

Leak detection is disabled for ptrace cloud execution; the core allocates
nothing. At most eight agents perform bounded eight-agent/four-patch searches
per 100 Hz ecology tick; eight bounded voices run per sample. Actual target
cost must be assessed separately.

The shared-runtime suite checks actual-core callback partitioning,
malformed/repeated events, control bursts, panic queue priority and an
observable silent callback before fresh queued restart. One macro edit
preserves the other scene controls at their native resolution.

Six matched gallery pairs use the exact #56 predecessor and an identical
external event score. The predecessor begins with five agents and M2 with six;
equal seeds therefore do not establish identical stochastic histories or
initial populations. The legacy catastrophe harness uses the same integer
resource-removal rounding and energy scaling as M2; added detritus, memory
and articulation are successor behaviour. See
[AUDITION-RENAISSANCE.md](../chronomorph/AUDITION-RENAISSANCE.md). This gallery
uses a strict native build; the separate core/runtime suites use sanitizers.

Target build/emulator receipts separately cover pi32v2 linkage and bounded
panel/MIDI scripts. They do not exercise every species/catastrophe API path.
Callback timing belongs to the instruction-clock model; physical CPU load,
latency, analogue behaviour and stack high-water are unmeasured. No physical
sound, control-feel, M-Flasher or owner-acceptance result is claimed.

## Later physical audition card

**First sound:** Press ENV, then PLAY for scene 1, Symbiotic Basin. The initial
ecosystem is populated. Use HOME to stop; key releases leave it running.

**Controls:** K1 FERTILE supplies resources, K2 SHARE redistributes energy and
K3 PRESSURE increases stress. EDIT provides the directly reachable intervention.

**Try:**

- Press different adjacent keys, then EDIT, to inject rain into different patches.
- Lower FERTILE and raise PRESSURE; judge changes in density, articulation and tone.
- Advance from scene 1 to scene 2, Predator Edge, while the same population lives.
- Pause/release with GLO and judge continuity without queued event replay.

**Stress:** In scene 4, Drought Bank, set FERTILE low and PRESSURE high. Then
raise FERTILE, lower PRESSURE and add rain with EDIT. Press HOME; ENV and PLAY
restore a known populated state.

**Compare:** Use `eco-0-before.wav` / `eco-0-after.wav` and
`eco-3-before.wav` / `eco-3-after.wav`. Their catastrophe segment is an
API-driven comparison, not a promise of a catastrophe button on the FM-1.

**Judge:** Sound and ecological character; response and audible interactions;
decay, dynamics and useful control range; whether sparse states and recovery
feel steerable; noise, glitches and transitions; whether M2 is actually more
interesting. Physical answers remain open.
