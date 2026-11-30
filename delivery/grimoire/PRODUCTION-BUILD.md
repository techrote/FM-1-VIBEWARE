# Grimoire P0 production build route

## Canonical generator

Use pinned Dinghy commit `92f17b28f2d05f2f78fd1b160b58475d518902c8`.

Its GPL-3.0 `tools/fm1pkg_make.py` is the canonical physical package generator. It already implements:
- FM-1 JLFS top-level header/table;
- app-area header and `app.bin` slot;
- `cfg_tool.bin` and `eq_cfg_hw.bin` from the JieLi AC79 SDK;
- FM-1 VM/PRCT/BTIF/USR region descriptors;
- 32-byte block SFC encryption with the unit chip key;
- JieLi UFW file table;
- `.fwsc` identity weaving.

Do not duplicate this as production code. VIBEWARE's `mflasher_fwsc.py` remains an **independent parser/verifier and synthetic contract test**.

## Exact application build

Reuse the #24 compile/link route:
- pi32v2-llvm 23.1.5-2 archive SHA-256 `cb896562418a2be93edb9bac26af4bc81a106a32974002a78e6b9fc203c93990`;
- target `pi32v2`, CPU `ac791n`;
- pinned Dinghy `firmware/app.ld`, CRT/vector/ISR and platform source;
- frozen Grimoire Orbit core and #24 panel/runtime semantics;
- entry `0x02000120`;
- no unresolved symbols.

For the physical build, run Dinghy's normal app/package tooling rather than the emulator-only `elf_xip.py`.

## Required external SDK

Dinghy deliberately does not redistribute JieLi SDK binary components. A local JieLi AC79 SDK checkout must supply:
- `cpu/wl82/tools/uboot.boot`;
- `cpu/wl82/tools/cfg_tool.bin`;
- `cpu/wl82/tools/cfg/eq_cfg_hw.bin`.

Dinghy records these SDK components as Apache-2.0 lineage. Record exact SDK revision and SHA-256 of each consumed binary in the owner manifest.

## Owner-key build

M-Flasher Device Info / backup metadata supplies the unit's 16-bit chip key. Pass it to the pinned Dinghy packer using `--key 0xNNNN`. The resulting package is owner-specific.

Do not publish the owner's stock backup. Do not publish an owner-key-specific physical package as a general release.

## M-Flasher qualification

Before write:
1. VIBEWARE independent parser accepts the package and its CRCs.
2. Identity model is FM-1.
3. Package app decrypts/validates for the owner's chip key; M-Flasher must independently reach AppStatus OK.
4. M-Flasher plan writes from 0x04000 only and retains the installed boot area.
5. Flash map is reviewed.
6. Automatic pre-write backup and post-write readback verification remain enabled.

## Licensing boundary

The target platform and packaging path consume GPL-3.0 Dinghy/Felucca-derived code. A physical evaluator built from it must be treated as GPL-covered combined distribution with corresponding source/notices as required. VIBEWARE currently has no project-wide license declaration; therefore keep P0 private/owner-evaluation only until the original VIBEWARE source licensing decision is made. Do not call it a public release.

## Provisional status

All software architecture needed to produce P0 is identified and pinned. The remaining prerequisites are concrete local inputs, not unresolved design:
- owner M-Flasher Device Info + chip key + flash ID;
- owner whole-flash backup;
- local JieLi AC79 SDK checkout;
- execution of the pinned target/package build and qualification;
- owner physical test.
