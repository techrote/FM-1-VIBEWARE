# Owner physical preflight — Grimoire P0

**Do not install Grimoire until this card has an exact package SHA-256.**

1. Start M-Flasher 0.12.1 or newer and connect the FM-1.
2. Save Device Info: model, firmware, bootloader and flash ID.
3. Back up the whole 1 MiB flash. Keep the .bin and companion .json outside this repository.
4. Record whether flash ID is old `0x856014` or new `0xB36014`.
5. Select the qualified Grimoire `.fwsc`. Review M-Flasher's flash-map plan before approving.
6. Abort if M-Flasher reports wrong model, wrong chip key, damaged package, unexpected boot-area write, or any region outside the declared firmware package.
7. Install firmware. M-Flasher must retain the current bootloader and complete readback verification.
8. Restart. First test HOME/panic, then PLAY/gate, notes, preset/material and K1/Y.
9. Power-cycle twice. Confirm Grimoire starts and controls/audio still work. This power-cycle is mandatory, especially on flash `0xB36014`.
10. Re-enter M-Flasher download mode and confirm it can still identify/read the unit. Do not claim new-flash support unless this succeeds.
11. On any anomaly, stop and restore the saved whole-flash backup.

Record physical correctness separately from musical opinion. Owner evidence is required for PASS.
