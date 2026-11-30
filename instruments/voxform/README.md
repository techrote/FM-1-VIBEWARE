# VOXFORM — TTS-INSTRUMENTS-002

VOXFORM is a bounded procedural speech-performance instrument for FM-1 VIBEWARE. The TTS-INSTRUMENTS-002 candidate closes the earlier gap between the portable speech core and the FM-1 target adapter: arbitrary supported text, explicit phonetics, phrase banks and expressive voice controls now reach the actual target renderer through the common CY1 companion path while standalone controls remain usable.

It remains **synthetic speech regression evidence**, not a claim of human-level TTS, physiological vocal-tract accuracy or independently measured intelligibility.

## Synthesis architecture

Planning and rendering are separate. The renderer owns a fixed-size plan, performs no allocation or I/O, and accepts only validated segments. Input is bounded to 384 text bytes and 192 phonetic segments.

Two synthesis modes are retained for comparison:

- **Mode 0 — original baseline:** independent formant carriers mixed with excitation.
- **Mode 1 — default TTS-002 renderer:** voiced pulse/harmonic excitation shaped by an eight-harmonic formant spectral envelope, with noise-dominant unvoiced articulation.

Formant targets and harmonic envelopes are recomputed at phonetic segment boundaries. Live vowel/formant controls therefore take effect at the next articulation boundary without requiring an unrelated phrase event. Stress, voiced/unvoiced excitation, consonant noise and transition envelopes remain bounded and deterministic for a fixed seed.

The explicit symbol inventory is `SIL AA AE AH EH IH IY AO UH UW OW P B T D K G F V TH DH S Z SH ZH HH M N NG L R W Y CH J`. Tokens `AY EY OY AW ER` are expanded into bounded two-segment diphthong/rhotic transitions; stress is carried on the first segment. Trailing stress digits `0..2` are accepted and explicit `0` is preserved.

## Target event ownership

The old single-bit trigger epochs are removed. Target events use a four-entry FIFO.

- Admission order is FIFO.
- The instrument is monophonic: each admitted plan or phoneme replaces the currently sounding plan at the next audio block.
- Already-admitted events are not parity-cancelled.
- If the FIFO is full, the newest event is rejected; the overflow counter increments and CY1 returns explicit queue-full error 7.
- Panic uses a separate non-droppable serial and clears active and pending speech before restart.
- Text/phoneme parsing and plan construction occur outside the audio callback.

## FM-1 controls

Standalone operation does not require a companion.

- Note keys: phoneme slot plus pitch.
- MIDI Note-On: phoneme slot plus clamped pitch, 36..84.
- CC 16..20: morph, articulation, rate, whisper and spectral tilt.
- CC 120/123: panic.
- Program Change: phrase-bank selection/playback.
- K1: vowel/formant morph; K2: whisper; K3: speech rate.
- SEL: phrase-bank selection; GLO: phrase-repeat toggle; PLAY: phrase-bank playback; HOME: panic.

Phrase plans can run once or loop deterministically at their phrase boundary. The GLO repeat toggle applies only to phrase-plan playback; note-key and MIDI phoneme triggers remain one-shot. Panic cancels the active loop and pending pre-panic events.

## CYDaux / CY1

VOXFORM is CY1 instrument 4. It reuses the common CYDaux session, sequence, lease, panic and applied-state mechanism.

Optional speech operations add bounded `TextChunk` and `TextCommit` messages. A complete submission is at most 384 printable ASCII bytes, with chunks of at most 43 bytes. Mode 0 invokes the text planner; mode 1 invokes explicit phonetic parsing and therefore also serves as a pronunciation override. Text is never parsed in the audio callback.

Applied-state feedback reports controls, bank, note, playing state, segment progress, FIFO overflow, output peak and revision.

## Native audition

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -pedantic voxform.c audition.c -o voxform
./voxform --test
./voxform --bench
./voxform --text voice.wav "hello machine voice" 57 100 0 128 128 180
./voxform --phonemes voice.wav "HH EH0 L OW2" 57 115 0 128 150 120
```

The regression suite covers explicit stress-zero parsing, invalid-plan refusal, baseline/default renderer contrast, deterministic partitioning, bounded phrase repeat and live morph application at the next phonetic boundary.
