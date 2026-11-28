# GLOSSOLALIA — TTS-INSTRUMENTS-002

GLOSSOLALIA is a seeded generative phonetic performance instrument built on the VOXFORM renderer. TTS-INSTRUMENTS-002 moves the **actual grammar and mutation engine** onto the FM-1 target path instead of selecting from three authored target plans.

Generated utterances have no asserted semantic meaning. SEMANTIC HERALD remains a separate future family.

## Three operating modes

1. **Generative** — seeded artificial-language planning.
2. **Text-derived** — bounded orthographic input is converted to a phonetic plan, then musically quantised/mutated.
3. **Explicit phonetic** — supplied phonetic composition is validated, quantised and optionally mutated.

All planning occurs in main/control time. The audio callback receives only complete bounded plans.

## Generative controls

The target exposes:

- syllable count;
- syllabic complexity;
- mutation amount;
- phrase density;
- rhythmic quantisation BPM;
- root note;
- pitch scale: Open Fifths, Minor, Whole Tone or Chromatic;
- deterministic seed;
- phonetic inventory: Balanced, Sonorant, Fricative or Plosive.

The selected inventory drives generation **and mutation**, so mutation cannot silently escape the chosen consonant/vowel family. Reusing the same complete settings regenerates the same plan. In generative mode, changing the seed is also a bounded live-evolution action: K3 and the CYDaux seed control build and admit a replacement plan atomically; a full FIFO refuses the evolution instead of acknowledging an unapplied seed.

## Target event ownership

GLOSSOLALIA uses the same four-entry FIFO and panic policy as VOXFORM. Each accepted plan replaces the current monophonic plan at the next audio block; admitted plans remain ordered. Queue pressure rejects the newest event explicitly and increments overflow telemetry. Panic is non-droppable and permits a fresh restart.

## FM-1 controls

- Note keys / MIDI Note-On: set root and regenerate.
- CC 16..23: syllables, complexity, mutation, density, BPM, scale, seed and inventory.
- Program Change: select generative, text-derived or phonetic mode.
- K1: mutation; K2: complexity; K3: seed + live evolution while generative mode is active.
- SEL: mode; GLO: inventory + regenerate; PLAY: deterministic regenerate; HOME: panic.
- CC 120/123: panic.

Standalone operation remains usable after companion lease loss.

## CYDaux / CY1

GLOSSOLALIA is CY1 instrument 5. It uses the existing session/sequence/lease contract and the same bounded TextChunk/TextCommit extension as VOXFORM. Text mode and explicit-phonetic mode are selected by the chunk transaction; generative mode is a normal preset/mode operation.

Applied-state telemetry reports all eight grammar controls, mode, root note, playing state, segment index, FIFO overflow, output peak and revision. The eight-parameter state mask is encoded as the existing two-byte 7-bit CY1 mask, preserving SysEx cleanliness.

## Native audition

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic ../voxform/voxform.c gloss.c audition.c -o glossolalia
./glossolalia --test
./glossolalia --bench
./glossolalia --generate generated.wav 12345 16 128 52 90 180 40 170
./glossolalia --text melodic.wav "hello machine voice" 12345 112 55 24 160 20 150
```

The native benchmark reports grammar planning cost separately from audio rendering cost. Objective tests cover deterministic generation, quantisation, mutation, inventory contrast and target-safe bounds; no human intelligibility claim is made.
