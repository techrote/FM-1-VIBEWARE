# VOXFORM — TTS-INSTRUMENTS-001

VOXFORM is an original, bounded 24 kHz procedural vocal synthesizer for the FM-1 VIBEWARE programme. It is **speech-like synthesis**, not a claim of human-level TTS or physiological vocal-tract simulation.

## Architecture

Text/phoneme planning and audio rendering are separate. Planning accepts a documented ASCII-English-lite orthography or an explicit compact phoneme inventory. The audio renderer owns a fixed-size plan, performs no allocation or I/O, and renders voiced/unvoiced excitation plus three continuously interpolated formant oscillators. Controls cover MIDI pitch, articulation rate, whisper mix, vocal/formant morph, spectral tilt and articulation sharpness.

The explicit symbol inventory is `SIL AA AE AH EH IH IY AO UH UW OW P B T D K G F V TH DH S Z SH ZH HH M N NG L R W Y CH J`. Aliases `AY EY ER OY AW` are accepted as approximate convenience spellings. A trailing stress digit `0..2` is accepted on explicit symbols. This is intentionally **not** a complete ARPABET implementation.

`vf_plan_text()` is a deterministic grapheme/word planner for lower/upper ASCII letters plus whitespace and `.,!?;:'-`. It includes a tiny original demo lexicon and bounded fallback grapheme rules. Unsupported characters are rejected. Long text is never unbounded: input is capped at 384 bytes and output at 192 segments.

## FM-1 target controls

- Note keys: deterministic phoneme slot + pitch.
- USB or TRS MIDI Note-On: deterministic phoneme slot from note number + MIDI pitch clamped to the supported 36..84 range.
- MIDI CC 120 or 123: panic/mute.
- K1: formant/voice morph; K2: whisper; K3: articulation rate.
- PLAY: authored phrase; HOME: panic/mute.

Arbitrary text/phoneme ingress remains a host/CYDaux-side future integration item; the qualified FM-1 target consumes bounded preplanned material and live phoneme/note triggers.

## Native audition

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic voxform.c audition.c -o voxform
./voxform --test
./voxform --bench
./voxform --text voice.wav "hello machine voice" 57 100 0 128 128 180
./voxform --phonemes whisper.wav "HH EH1 L OW2" 57 115 220 128 150 120
```

Planner status and synthetic PCM tests are objective regression evidence only. No independent human intelligibility assessment has yet been performed.
