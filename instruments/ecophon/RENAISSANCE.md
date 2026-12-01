# Ecophon M2 — niche chorus

Draft/HOLD. Side-by-side creative successor of cumulative #56 at
`c886d776a18b16aa794ceb61c4a30afd40a0450a`, whose original source blob is
`b64a48903a0d7e6723e02ef1c360745292d9a84a`. Existing Ecophon, Habitat Arc,
seed-gallery code and their qualified source pins remain unchanged.

## Acoustic ecology

Eight agents now occupy three functional niches: grazers consume patch
resources; symbionts exchange energy and improve local fertility/memory;
predators seek populated patches and transfer part of prey energy into their
own reserve, with loss returned to detritus. Four patches have different
seasonal phases. Detritus is slowly recycled and habitat memory changes
recovery and migration. Finite reproduction mutates inherited pitch traits.
Funded seed-bank recolonisation prevents permanent silence when resources recover.

Population composition changes a harmonic offset. Resource stress brightens
the spectrum; movement, feeding cycles, gifts, symbiosis, births and hunts
generate articulation. Predators and symbionts have different spectra.
Events come from ecological interactions rather than random-note assignment.
The seeded RNG influences traits and sharing, not arbitrary audio notes.

Six environments: Symbiotic Basin, Predator Edge, Tidal Niches, Drought Bank,
Seasonal Choir, Selection Garden. Scene changes preserve the living ecosystem.
Rain/resource intervention, selective seeding and catastrophe allow direct
performer intervention. Panic clears sounding envelopes and freezes ecology;
resume creates no queued replay. Reset restores a deterministic initial ecosystem.

## Local semantic profile v2 proposal

FERTILITY, COOPERATION and PRESSURE are 0–255. Optional enhanced operations:
scene0–5, rain(patch0–3,amount0–4096), catastrophe(depth0–255), seed(species0–2),
mute/resume and panic. Read-only population3, resource/detritus/memory4, agent
energy/niche/patch and event counters are bounded actual-core values.
No companion wire IDs are assigned or changed. Standalone operation is complete;
device telemetry, MIDI transport and physical compatibility remain unqualified.

## Executed author cloud evidence

GCC strict C11 ASan/UBSan PASS: host state272 B; 11,102,400 stress frames;
peak16,208; 11,082,955 nonzero samples; 219 births; 309 deaths; 774 hunts;
2,024 symbioses; 9,866 migrations; trace `7529602c`.
Six scenes × three seeds exercise exact partitioned PCM/full-state identity,
bounds, rain, catastrophe, seeded reproduction, recovery, malformed requests,
extreme controls, panic and resume. A matched interaction-ablation fixture
differs in1,198 of1,200 blocks, with hunts present only in the coupled arm.
Full catastrophe is followed by funded recolonisation in the tested fixture.
These are descriptive host results, not a universal ecosystem or musical guarantee.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all eco_m2.c test_m2.c -o test_m2
ASAN_OPTIONS=detect_leaks=0 ./test_m2
```
Leak detection is disabled for ptrace cloud execution; the core allocates nothing.
At most eight agents × bounded eight-agent/four-patch searches run per100 Hz
ecology tick, and eight bounded voices run per audio sample. Target cost is separate.

## Later physical audition card

**First sound:** Symbiotic Basin, resume/play; the ecosystem begins populated.
**Controls:** FERTILITY provides resources; COOPERATION redistributes energy;
PRESSURE increases living cost and spectral stress.
**Try:** add rain to one patch and follow migrations; seed a predator; compare
Predator Edge with Symbiotic Basin; apply a catastrophe then restore fertility.
**Stress:** maximum pressure, repeated rain and seeding, then panic/resume.
**Compare:** original Ecophon using matched seed, macro controls, resource
injection and catastrophe timing. **Judge:** whether interactions are audible,
ecological change feels steerable, silence/recovery is useful, and whether noise,
glitches, abrupt transitions or weak control ranges appear. Physical results are unknown.
