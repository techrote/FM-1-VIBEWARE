# GLOSSOLALIA — TTS-INSTRUMENTS-001

GLOSSOLALIA is a generative phonetic musical instrument built on the VOXFORM renderer but with a separate seeded phrase grammar, musical quantisation and mutation layer.

It supports three deliberate modes: user text, explicit phoneme sequences and generated pseudo-language. Generated phrases use bounded onset/vowel/coda inventories, deterministic xorshift state, density-controlled CVC structure, a 16th-note articulation grid, a small pitch scale and explicit mutation. Identical settings produce identical plans and audio.

This is designed as an instrument rather than a linguistic model: generated utterances carry no asserted semantic meaning. Future SEMANTIC HERALD work is explicitly separate.

## FM-1 target controls

- Note keys or USB/TRS MIDI Note-On: root pitch + phrase retrigger.
- MIDI CC 120 or 123: panic/mute.
- K1: vocal morph; K2: whisper; K3: articulation rate.
- SEL/SCL physical key: next authored phrase; PLAY: retrigger; HOME: panic/mute.

The seeded text/phoneme/generative planners remain outside the audio ISR. The target adapter renders bounded plans only.

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic ../voxform/voxform.c gloss.c audition.c -o glossolalia
./glossolalia --test
./glossolalia --bench
./glossolalia --generate generated.wav 12345 16 128 52 90 180 40 170
./glossolalia --text melodic.wav "hello machine voice" 12345 112 55 24 160 20 150
```
