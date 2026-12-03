# Ecophon Score Workshop — isolated host delivery

Draft/HOLD. Finite source custody from 4237ec16455e811436e5b5dfa162f45231109f08; base 4d75f68833944e96caa6828d81dc97b2ead14263. This is an opt-in isolated evaluator, not a replacement of the admitted Ecophon core. The 13 donor files preserve their Git blobs verbatim; no upstream code adopted. Do not link this optional copy into the FM-1 target or treat the WASM output as an installable image.

Build on the desired host:

    python package.py Ecophon.zip

Requires GCC, Python 3, and (unless --native-only is selected) Clang with wasm32/wasm-ld. --cc clang selects native Clang. Both pulse modes are built, six golden WAVs rendered, an audition gallery and optional editable offline WASM workshop generated. The builder checks all package hashes and executes the freshly extracted native executables from a directory containing spaces; it verifies six exact audio hashes, format, terminal mute, invalid score rejection and existing-output refusal. Native-only build does not require a WASM toolchain.

Extract and open START-HERE.html. Native executable names are choir-pulse-0 and choir-pulse-1 (.exe on Windows). Example from extracted directory:

    ./choir-pulse-1 source/scores/tidal-gardens.txt new.wav

Original pulse is 0, centered is 1. Both use single-pass stereo. Score syntax: seed regime blocks (100 ms), then block fertility sharing pressure population-target adaptation contraction width; see choir_score.c. No normalization. The offline score editor does not require an AudioContext for rendering. Live Patch Choir browser UI is outside this finite package.

Author Linux GCC complete package and Clang native-only package executed successfully; all six golden WAVs reproduced exactly on extraction. Full GCC archive SHA256 332311d3b733536ee91e18e3b77bf4e99a099a11a09c029458fd14855fee73a5. Rebuilt 5815-byte WASM and editor HTML match donor archive exactly. Python zip extraction explicitly restores executable mode on Linux. Windows compiler/CRT and clean runtime dependency closure, real browser interaction, independent QA, target/physical and CYDaux are NOT RUN in this candidate. Do not infer acceptance from previous donor tests. Companion tier intended optional, not verified; no wire protocol. Existing platform ownership, frozen baselines, gates, and admission sequencing remain unchanged. No new prerequisite for #145/#146 or earlier candidates.
