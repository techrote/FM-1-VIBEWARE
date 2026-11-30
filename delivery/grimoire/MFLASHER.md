# Grimoire M-Flasher delivery contract

Mission: GRIMOIRE-PHYSICAL-DELIVERY-001 (#64)

This branch is frozen from PR #24 head `7ae3f3cbe8e75d48531a3ebcc61c1dd141445783`.
It may add packaging, manifests, preflight checks and qualification only. Do not change Orbit Gate DSP or panel semantics without creating and requalifying a successor.

## Selected owner transport

M-Flasher is the primary installation, backup and rollback transport for the first physical Grimoire evaluation.

Target package form: **custom `.fwsc` compatible with M-Flasher**, not a raw emulator XIP.

Required properties:
- package identifies the FM-1 model and is rejected on incompatible targets;
- installation leaves the current bootloader untouched;
- package writes only its declared firmware regions;
- M-Flasher's normal pre-write backup and post-write readback verification remain enabled;
- exact source revision, package SHA-256, payload SHA-256, map/size and toolchain identity accompany the evaluator;
- no stock/proprietary firmware bytes are committed to this repository.

## Flash-family gate

The evaluator manifest must record the owner's flash ID.

Known FM-1 IDs:
- `0x856014`: older flash;
- `0xB36014`: newer late-2026 flash.

Do not claim support for `0xB36014` merely because code executes from flash. Persistent writes and subsequent reflashing must be compatible too. Until the Grimoire target's flash interactions are audited, a new-flash unit remains a separate qualification arm.

## Recovery contract

Before Grimoire installation:
1. M-Flasher Device Info recorded.
2. Whole 1 MiB flash backup completed and retained outside the public repo.
3. Backup metadata/checksum retained.
4. Existing m-bootloader version recorded if installed.
5. Do not replace the bootloader as part of Grimoire firmware installation.

Rollback is M-Flasher Restore from the owner's whole-flash backup. If retaining a newer working m-bootloader is intentional, use M-Flasher's keep-bootloader restore option; otherwise restore the complete owner backup.

## Package qualification

Before owner installation, independently verify:
- exact frozen source pin;
- deterministic package construction;
- model/chip-key/package validation;
- firmware-region boundaries;
- boot area excluded from firmware install;
- malformed/truncated/wrong-model package rejection;
- package hash and payload hash;
- emulator execution from the exact packaged payload where technically possible;
- PLAY, note pitch, K1/Y, preset, release, HOME/panic, mute/restart;
- no starvation and target map/size limits.

Physical PASS remains owner-only evidence.
