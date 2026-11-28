# Private standalone audition collection — Draft/HOLD

Integration #34, QA #7/#30. This is **native Windows host audition only**, not virtual FM-1, flashable firmware, or a new independent qualification claim. The QA-owned selector and catalogue are consumed at exact revision `53eedad2fac561e0ce17d3dec1aee0a5780d4e76`; their Git blob identities are enforced before execution. No shared catalogue or original candidate branch is modified.

Download the exact original GitHub Actions ZIPs (GitHub authentication may be required). Save them under these names in one local directory. Do not unzip or repackage the original archives:

| Filename | Original artifact | Independent QA evidence |
|---|---|---|
| chronomorph.zip | [15279473591](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46186260720/artifacts/15279473591) | [46189212462](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46189212462) |
| ecophon.zip | [15277437134](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46180301532/artifacts/15277437134) | [46189212462](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46189212462) |
| xenoresonator.zip | [15279029719](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46185552898/artifacts/15279029719) | [46189212462](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46189212462) |
| grimoire.zip | [15282500863](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46191928057/artifacts/15282500863) | [46194241190](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46194241190) |

Use Python 3.10+; no pip dependencies. Extract the source-only integration delivery (after successful CI) so that collection.py and qa-selector/ are adjacent. Alternatively retrieve the three original files selector.py, native-packages.json and SELECTOR.md from catalogue/ at the frozen QA revision, preserving original file bytes. Windows launch:

```text
python collection.py prepare "original archives" --out "Owner audition"
python collection.py check "Owner audition"
python collection.py launch "Owner audition" --instrument xenoresonator
```

Select chronomorph, ecophon or grimoire in the same way. Close the local server with Ctrl+C before launching another. The selector retains its original verified extraction and readiness safeguards. The integration wrapper verifies all four original archives on each invocation; use a single local invocation at a time. No implicit downloads, no driver changes, no hardware access. The source-only hosted artifact does not contain any native instrument archives or binaries. Assemble your private local copy from the original artifacts; rights review is still required for redistribution.

## Optional one-command private retrieval

With the source-only tooling extracted, install the GitHub CLI if needed and authenticate with an account that can read this repository's Actions artifacts (`gh auth login`). Run:

```text
python collection.py fetch "Owner audition"
python collection.py probe "Owner audition"
python collection.py launch "Owner audition" --instrument xenoresonator
```

The explicit fetch command verifies the exact QA selector before contacting GitHub, downloads only the four fixed artifact IDs, verifies their original archive SHA-256 values, and reuses the existing assembly checks. It does not accept alternate repositories or artifact IDs. Existing destinations are refused; failed retrievals leave no completed collection. The manual download/prepare procedure above remains available if GitHub CLI or network access is unavailable. Expired artifacts are not silently replaced. No credentials are stored by this tooling. This is private retrieval, not redistribution. Run only one collection invocation at a time.

## Interactive Windows launcher

After the private collection is assembled, keep the `Owner audition` directory alongside the extracted tooling and double-click `Audition.cmd` (Python 3 installed). Choose any of the four instruments by number or name. The launcher delegates to the existing collection and exact QA selector, retaining all archive, extraction and native readiness checks. One instrument is launched per invocation; close the server before launching again. No implicit downloads or browser launch in probe mode. For a differently located collection:

```text
python audition.py --directory "D:\\My private collection"
```

The launcher is source-only and does not add or redistribute any instrument binaries. Its offline tests exercise all four menu selections, invalid input, cancellation, missing collection and child failure propagation. Hosted Windows qualification retains the original all-four native readiness probes and additionally routes one real probe through the menu.

## Integration author evidence — historical first collection

28 November 2026: all four actual downloaded ZIP digests matched the independently qualified QA pins; 106 ZIP entries total passed CRC validation; all four exact entrypoint/DLL pairs present. Two separate assemblies produced byte-identical collection.json receipts. Existing destination, corrupt archive, missing archive and missing QA selector were refused. Local script Git blob e38ca9490d70a0e78d0f30213a5c406487c910aa, SHA-256 e2b5dd5d72e97db31663ddfff57fcb633176d28cafc2c180e1b339f48bda. Direct Git checkout blocked by DNS; artifact retrieval succeeded through repository connector. No Windows runtime/selector launch or native audio executed locally. New hosted workflow exercises all four exact original archives using pinned QA selector and paths with spaces; results pending until actually observed. Independent QA remains separate. Newer author revisions are not substituted for independently qualified originals. No new target, companion, firmware or physical claim.

## Successor collection — checkpoint 008

Adopted the four exact catalogue pins from QA #30 revision `5029113637d8379751c6592e840877743c0f4099` after [independent package and target batch](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46178459751) and [QA selector qualification](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46183654885). All four original artifact metadata digests match and artifacts are unexpired at inspection. The earlier integration package preflight remains historical evidence. Existing predecessor collections are not overwritten: assemble the new collection into a new directory. Six local synthetic ZIP/mock-download regression tests passed against collection.py blob `234ec39e7bf045833b7cb97632337fc9e48c9cfa`. Fresh integrated Windows retrieval/probe execution and independent acceptance remain outstanding. No target source change or physical claim.

## Successor collection — checkpoint 010

28 November 2026: adopted QA #30 exact catalogue 1fc8e1e477c81d77722489c597101c2a66a4c1d8 (selector qualification [46194156759](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46194156759)). Three independently accepted successor packages from QA batch 008; Grimoire remains at 95663974 pending formal catalogue promotion of its newer candidate. All four original archives were actually downloaded and assembled locally twice: four SHA-256 digests, 155 CRC-valid ZIP entries, native entrypoint/DLL presence, byte-identical receipts. Six synthetic/mock retrieval regressions passed. Tested collection.py blob 232f4c74e4a153c362a4716c2836db0673845507. No new local native Windows execution, audio audition or firmware distribution. The prior integrated tree 55b814fe6408368a04869ebb3c94b05c61927dee passed all five hosted jobs; fresh combined successor qualification and independent acceptance remain outstanding. Target imports unchanged.

## Successor collection and score edit ingress — checkpoint 011

28 November 2026: adopted Grimoire a08c66af from QA catalogue 53eedad2 (selector run 46198848950 PASS; independent package run 46194241190 PASS). Three other package pins unchanged. Actual four original ZIPs downloaded, SHA256 and 155 CRC entries checked, repeated assemblies byte-identical; exact selector extracted all four in paths with spaces (33 WAVs), six offline menu tests PASS. Standalone QA selector ZIP 15284641467 contained CRLF checkout bytes; local LF restoration matched all three exact Git blob hashes. Integration workflow continues to use git show for exact bytes; no hash relaxation. Adopted independently qualified PLATFORM 45708e90 five-path delta, preserving companion sources. Previous combined 5/5 hosted PASS; fresh combined qualification and independent reproduction pending. No local Windows or virtual-target execution, physical/rights approval or redistribution.
