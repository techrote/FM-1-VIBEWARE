# VIBEWARE — optional custom speech audition (Draft/HOLD)

Separate host-only add-on for the accepted eight-instrument #71 collection. No hardware, transport, target or release changes. Do not redistribute. Python 3.12 is recommended; no pip dependencies. No compiler needed for the matching prebuilt package. Unzip to a fresh directory; do not put new output inside it. The original #71 package remains unchanged.

From the extracted directory run `python package.py verify`, then `python package.py probe` for isolated replay of the 21 WAVs, custom speech and refusal cases. Listen to specimens under `gallery/`; `measurements.csv` records PCM and peak values. Start at a low listening volume.

Windows custom speech (choose a NEW output path outside this directory):

    .\speech_audition.exe text "..\new voice.wav" "the voice changes shape" 57 100 128 128 35 180 50
    .\speech_audition.exe phonemes "..\new phonemes.wav" "M AE1 SH IY2 N SIL V OW1 K AH L" 57 100 128 128 35 180 50
    .\speech_audition.exe herald "..\new herald.wav" 3

Controls in order: pitch 36–84, rate 50–200, formant, identity, breath, effort, roughness (last five 0–255); Herald style 0–4. Each render uses a fresh context. Existing output is refused. These are offline actual-core CLI renders, not live text ingress. Linux uses `./speech_audition` and POSIX paths. Source pins and file hashes are checked by the package tool; the manifest is a consistency check, not a signature. Windows execution and independent package acceptance are separate gates; see exact-head workflow receipts. No score compositor until its own review.
