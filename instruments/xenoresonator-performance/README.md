# Xenoresonator performance evaluator (host only, Draft/HOLD)

This isolated native evaluator contains the four-voice prepared-body, key allocator, sympathetic bridge and Spatial Choir source closure from frozen custody a62bdcab552f682c77d7468801b3b5389bf4defa (#90/#93/#99/#106/#118; independent scoped donor receipts QA068/070/071/086). The 19 donor files are byte-identical Git blobs; build_evaluator.py authenticates every one. It is a separate host experimental variant with Q8 residual state, not a replacement for instruments/xenoresonator, and not the admitted FM-1 target ABI. Do not link both cores into the same executable. Existing target, shared workflows, catalogue and legacy PCM receipts remain untouched. No Habitat/Ecophon, browser, companion, physical or installation claims.

Build from this directory with Python 3 and a C11 GCC toolchain:
    python build_evaluator.py "new evaluator"
Linux additionally supports --sanitize. Output must not exist. The package includes native score renderers, editable example scores, three spatial recordings, three score recordings, exact source, and a SHA256/PCM receipt. Run the score executables from the package, for example:
    bridge_score.exe bridge_score_example.txt new.wav 37 1 64
    spatial_choir.exe new-stereo.wav orbit
On Linux prefix executable names with ./.

The builder exercises a copied package in a space-containing path, validates partition-exact PCM, spatial mono fold, silence tails and output refusal. Independent qualification and rights review of this new packaging are still required; no owner distribution or public release permission implied. Keep donor revisions fixed; future Habitat closure must reconcile Ecophon separately.
