# Habitat performance: native host evaluator

A separate host-only two-core performance collection, stacked on #137 (exact 18b7317f82d9d78050796ccbea089c19f25b3cec). Frozen original sources from custody a62bdcab552f682c77d7468801b3b5389bf4defa, including the **DC-corrected Ecophon variant**. The admitted Ecophon and Xenoresonator target cores are not replaced. This is not a target/companion/browser or physical qualification. Do not interpret donor acceptance as integrated acceptance.

Build from the repository: `python instruments/habitat-performance/build_evaluator.py "owner habitat"` (GCC and Python 3.11+). Extract the hosted evaluator and open the monitor WAVs. Each of six matched eight-second performances includes stereo resonator stems, mono ecology, monitor and block trace. The editable demo uses a separate environment score and music score with a 100 ms block clock (24 kHz).

To create a new performance from the extracted package, edit copies of the two example text files and run:
`python render_score.py habitat_score_example.txt music_example.txt "my fresh take"`.
The output directory must not exist. The native engine validates both scores; generated files include monitor, separate stems and two traces. Music rows: block, op, a, b, c. Ops 0 note on (36..84, velocity 0..127), 1 note off, 2 pedal (0/1), 3 feedback (0..127), 4 ecology mapping (0/1), 5 bridge (0..128; 128 automatic). Environment ops are documented in habitat_score.c in source/. Terminal panic must be after all music events. Monitor mix is for audition; the native feedback loop uses original stereo stems, not the monitor.

No browser, target, release, install or physical claims; actual listening not established. Private owner evaluation and rights/independent review gates remain.
