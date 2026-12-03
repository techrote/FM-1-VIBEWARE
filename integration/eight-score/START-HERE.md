# VIBEWARE — offline speech score and verified audition (Draft/HOLD)

Optional host-only successor to #77 and the accepted #71 eight-instrument collection. Pinned independent Linux receipts: [score #75](https://github.com/techrote/FM-1-VIBEWARE/pull/75#issuecomment-7320094423) and [timed rests #79](https://github.com/techrote/FM-1-VIBEWARE/pull/79#issuecomment-7318384649). They are not independent acceptance of this combined package. No hardware, live ingress, transport or public redistribution. Keep the accepted collection separate.

Extract to a fresh directory. Python 3.12 recommended, no pip dependencies. Run `python score_package.py verify` then `python score_package.py probe` for isolated score replay. The original 21 WAV gallery files are carried forward byte-identically; new scores and their JSON receipts are under scores/. Start listening at low volume.

Copy a score JSON outside the package, edit it, and render to a NEW external WAV path:
    python score_package.py score "../my score.json" "../my score.wav"

Individual voice auditions, also to new external output paths:
    python score_package.py audition text "../new voice.wav" "the voice changes shape" 57 100 128 128 35 180 50
    python score_package.py audition phonemes "../new rest.wav" "SIL PAU" 57 100 128 128 35 180 50
    python score_package.py audition herald "../new herald.wav" 3

Controls: pitch 36–84, rate 50–200, formant, identity, breath, effort, roughness (last five 0–255); Herald style 0–4. Offline scores use fresh context per cue, 1–32 cues, 32 KiB JSON, maximum 120 seconds, 24 kHz mono PCM16, no mixing. The wrapper verifies audio and unchanged package inventory before exclusive external output creation. Receipts printed to stdout; don't redirect them into the package. The manifest is a consistency check, not a signature or hostile filesystem sandbox.

Rebuild from source checkout using the original #77 inner ZIP (artifact 15506177425, run 46684006973, SHA256 4b9b7f6aa55c2c1214efee8602b1b4d7444215e2aaff4255e19958caa77f583d):
    python integration/eight-score/score_package.py build /path/to/original.zip /path/to/new-package --cc gcc

The original archive is a required pinned input; archive retention applies. Preserve a private exact copy for reproducibility. Windows author and independent combined qualification are distinct; refer to exact-head workflow and QA receipts.
