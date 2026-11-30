# Grimoire P0 — owner-key personalization boundary

The final physical package is intentionally **not** committed to this public repository.

## Inputs

1. Qualified plaintext FM-1 app-area image produced by the pinned pi32v2 target build.
2. M-Flasher backup metadata JSON from the owner's unit. It contains the 16-bit `chip key`.
3. Package identity `FM-1_GRIMOIRE-P0`.
4. A package boot-area stand-in. M-Flasher 0.12.x does not write it during firmware installation; the physical unit's installed boot area is retained.

The stock 1 MiB backup itself is not needed to derive the SFC key and must not be uploaded.

## Cipher

M-Flasher's pinned `app_read` decrypts each 32-byte app block with:

`ENC(block, chip_key XOR (app_offset >> 2))`

JieLi ENC is symmetric, so applying the same operation to qualified plaintext creates the stored-flash ciphertext. `mflasher_fwsc.py:sfc_crypt_area` implements exactly this transform.

The build must immediately decrypt its generated ciphertext again and compare it byte-for-byte with the plaintext input. A package is not emitted if this check fails.

## Security/privacy

The chip key is device configuration, not an account credential, but it is unnecessary to publish it. The owner-specific manifest/package should remain a local evaluator artifact. CI uses synthetic keys only.

## Remaining target-build boundary

This solves package encryption/personalization. It does **not** create a valid pi32v2 firmware from a host executable or emulator fixture. The Grimoire target must still be linked into the actual FM-1 app/JLFS layout with valid file-table CRCs and region descriptors before SFC encryption. Existing emulator target evidence proves the engine/adapter path, not that complete installable layout.

Provisional completion therefore means:
- package format: solved;
- unit-key personalization: solved;
- backup/recovery: solved;
- physical test procedure: solved;
- complete production app-layout builder: remaining implementation boundary;
- physical owner evidence: pending hardware.
