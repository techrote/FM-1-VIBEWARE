# VIBEWARE #56 — private Windows native audition (Draft/HOLD)

Source c886d776a18b16aa794ceb61c4a30afd40a0450a, tree 743f4423f658db163a717e1af75903b75355d9a3. Fresh original native build only, not target firmware or release. This package is for authorized private evaluation; do not redistribute. No hardware connection or flashing. Python 3.12 is required; no pip dependencies. Extract the inner ZIP into a new directory. Run from that directory:

    python launch.py list
    python launch.py probe
    python launch.py xenoresonator
    python launch.py ecophon
    python launch.py chronomorph
    python launch.py grimoire

Each interactive server binds to loopback; close with Ctrl+C before starting another. For speech use `python launch.py voxform`, `glossolalia`, `chimeravox` or `semantic-herald` to open a representative WAV. All eleven specimens are in speech/gallery. Voxform and Glossolalia have native CLI synthesis (see their instrument READMEs). Chimeravox and Semantic Herald share the population specimen generator; no live custom-text UI implied. The original source and compiler/source receipts accompany this build.

The gallery is immutable for owner use. The build-only render helper is not a launcher command; use `python launch.py probe` for an isolated, verified speech re-render without changing the gallery.

The package probe exercises four actual native cores and their HTTP/lifecycle fixtures and checks eleven byte-identical extracted speech re-renders. Independent QA, full virtual target and physical qualification remain separate. No merge, flashing or release authority is conferred.
