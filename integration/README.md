# Private standalone audition collection — Draft/HOLD

Integration #34, QA #7/#30. This is **native Windows host audition only**, not virtual FM-1, flashable firmware, or a new independent qualification claim. The QA-owned selector and catalogue are consumed at exact revision `3f04306e7553e8b1e549e0dd840c4eaeca4eabf0`; their Git blob identities are enforced before execution. No shared catalogue or original candidate branch is modified.

Download the exact original GitHub Actions ZIPs (GitHub authentication may be required). Save them under these names in one local directory. Do not unzip or repackage the original archives:

| Filename | Original artifact | Independent QA evidence |
|---|---|---|
| chronomorph.zip | [15292924985](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46220606851/artifacts/15292924985) | [46222815322](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46222815322) |
| ecophon.zip | [15294863658](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46223955634/artifacts/15294863658) | [46227148776](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46227148776) |
| xenoresonator.zip | [15284191639](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46196360862/artifacts/15284191639) | [46208909043](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46208909043) |
| grimoire.zip | [15295168809](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46224953508/artifacts/15295168809) | [46227148776](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46227148776) |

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

## Successor collection — checkpoint 014 (29 November 2026)

Adopted QA-promoted pins for Xenoresonator, Ecophon and Chronomorph as a **provisional integration candidate**, retaining Grimoire. Previous accepted collection and target baseline remain available at `d92b341a297f92397e00165601ed91a8ca1c5259`; no independent combined acceptance is transferred. Actual four original archives downloaded, SHA-256 checked, 158 CRC-valid entries, twice assembled with identical receipts, exact QA selector extracted all four in paths with spaces (33 WAVs); selector source ZIP 15290279922 contained exact original Git bytes. Fresh local Linux Ecophon GCC native rebuild passed test_memory_http.py (294 exact blocks), test_arc_http.py (1943 exact blocks), and test_live.py. Fresh Windows reproduction is required: QA rerun 46213731273 Ecophon job 141192948027 failed on unauthorized /memory/step expected 403 with WinError 10053. Preserve the failure even if combined readiness passes; QA and CYBER must resolve or explicitly disposition it before promotion. No target sources changed. See candidate-ledger-014.json and package-batch-014.json. Physical, redistribution and owner merge HOLD.

## Corrective closure collection — checkpoint 018 (29 November 2026)

QA #30 `3f04306e7553e8b1e549e0dd840c4eaeca4eabf0` formally promotes Chronomorph fc82c040, Ecophon 24c0dd4d and Grimoire 8d4ae4cc; Xenoresonator remains 6f6cbee0. [QA selector](https://github.com/techrote/FM-1-VIBEWARE/actions/runs/46231397104) PASS. Ecophon historical WinError 10053 remains retained in package-batch-014.json; corrective independent batch 016 46227148776 passed. Actual four original archives and clean source-only predecessor tooling retrieved; exact new selector Git blobs verified, four archive SHA256 and 158 CRC entries checked, two assemblies byte-identical, exact extraction in paths with spaces (33 WAVs), six menu regressions and three negative controls passed. No local Windows execution; fresh hosted and independent combined checks required. Target source and companion pins unchanged; predecessor `7234a6b1f534a70450d5388fd9c07af1a3046cde` remains immutable for independent batch 017 46231397097. No main merge, physical/rights or distribution approval.

## Staged four-instrument virtual target convergence (29 November 2026)

The cumulative standalone runner now includes Xenoresonator and the expanded Ecophon panel runtime from formally accepted PLATFORM #32 `40921997dd8cfacb191b2cc29223808bf5562985`, retaining Grimoire Ribbon and Chronomorph pattern cases. On a network-enabled Windows development machine, `python platform/emulator/ci_windows.py --list` enumerates all four, and `--play xenoresonator` builds and opens the pinned virtual target after its local smoke witness. This is source-built emulator-only audition, not an installable board image. The historical three-target README sections describe predecessor revisions. Target cores remain independently pinned, and the desktop package catalogue is unchanged. New combined execution and independent QA remain required; physical and distribution HOLD.
