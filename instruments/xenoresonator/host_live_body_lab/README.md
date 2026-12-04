# Xenoresonator Body Lab — Live resonance network (Draft/HOLD)

Instrument-local host-only adapter on the admitted Xenoresonator performance and resonance-graph sources. No engine, target or transport change.

## Play

Open the generated `Body Lab.html` in an AudioWorklet-capable browser, click Start audio, then play with the keyboard or on-screen keys. Space is momentary sustain; the Pedal button is a latch. Escape panics. Four independent body preparations control material, interval, excitation, damping, internal coupling, contact and pan.

The Resonance network has six symmetric links in order I–II, I–III, I–IV, II–III, II–IV, III–IV (0–127). Isolated, Paired, Chain, Star and Mesh replace the complete network. Individual sliders edit one link. The uniform Inter-body bridge and horizontal XY gesture replace **all six** link weights; vertical XY controls sustained contact A. Factory body preparations reset sound and set uniform links. The modal magnitudes are actual local engine values, not device telemetry.

## Reproduce from extracted source

From this directory, with clang and matching wasm-ld available on PATH, run:

```sh
python3 build.py
node test_pedal.mjs
node test_network.mjs
```

The focused Ubuntu 24.04 workflow provisions clang-18 and lld-18 and uses their versioned LLVM bin directory. The standalone HTML embeds the compiled WASM and worklet. For native fixture reproduction (trusted scores only):

```sh
gcc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all -I../../xenoresonator-performance -I../host_resonance_graph ../../xenoresonator-performance/xeno.c live.c verify.c -o verify
./verify
./verify lithic-promenade.txt 1536 128 > lithic.raw
```

The source archive includes both sibling engine and graph directories. Author native/WASM tests include simulated callbacks at 24–192 kHz, exact prior unity-gain scores, 6x gain variants and the 265-event Lithic Promenade. QA110 independently qualified native/WASM and mocked UI at the original #153 head; consult the exact-head receipts for applicable evidence. The original hosted actual-browser job failed before execution because wasm-ld was missing. Corrected browser and extracted-package qualification remain pending until recorded PASS. Windows browser, physical audio, target and release are not qualified by the Linux Chromium gate.

Local event semantics only; no CYDaux wire protocol or MIDI transport. Browser message size capped at 32 events; browser message queue and device-buffer latency not qualified. Keep #144 and #118 frozen, no prerequisite imposed.
