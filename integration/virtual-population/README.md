# Pinned virtual population audition (Draft/HOLD)

Private evaluation only. This additive runner uses the independently qualified
CYDaux Herald UI delta 2f8c39785d20c2e33597dfe98d84bb9e7012f864 (QA069),
unchanged PLATFORM #98 fca07f7b0d5f5ad37b7931dcae751be8efcdac87 and
#58 52fc7865e43432b1d85ec7ad3fa63128dfa7dae2, emulator
736aded65c8e2e9d652cf595fca248734483a877. No registry, target or companion
source mutation. #103 remains frozen.

## Run

Download the original private archives separately (keep ZIPs intact):
- UI source: https://github.com/techrote/FM-1-CYDaux/actions/runs/46829761961/artifacts/15579810472
- Linux host: https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46799954324/artifacts/15565502064
- Target: https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46776114193/artifacts/15556180172

Use Linux x86-64 with Python 3 and g++/UBSan support. Windows users may try
WSL2; not verified on Windows or WSL. No Rust toolchain, Git checkout, package
registry, physical device or flashing is needed. Rename ZIPs ui.zip, host.zip
and target.zip if desired. Run:

    python3 evaluate.py --ui ui.zip --host host.zip --target target.zip --out audition

Open audition/listen.html in a browser. Ten actual virtual-target stereo WAVs,
request/reply traces and provenance are written into a new output directory.
The runner reuses the pinned author controller stimulus, not independent QA.
Initial/fresh speech, expiry, panic tail and capture counts checked. It refuses
changed archive bytes and existing output. The script contains no firmware or
host binary. Preserve the source and original license notices in the original
archives. Raw XIP is emulator-only, not installation format.

Local author test: GCC 14.2 strict UBSan, both controller/target paths PASS
with path spaces, changed UI archive and existing output refused.
QA069 independent receipt: https://github.com/techrote/FM-1-VIBEWARE/issues/9#issuecomment-7338705754
