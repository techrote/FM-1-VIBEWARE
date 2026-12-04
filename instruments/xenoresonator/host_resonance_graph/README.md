# Xenoresonator resonance graph — host experiment

Original SYNTH110 donor: #150, `4561754b8cdf69feeb66e3ccb3f69466a5cc29ed`. Four donor files preserved byte-exact; dependencies are the admitted #141/#144 host engine and parser. No upstream code added by integration. No target, companion, browser or release claim. Source custody for private owner evaluation; no project-wide licence or distribution permission inferred.

From an extracted evaluator directory, run `graph-score.exe scores/tethered-bells-graph.txt new.wav 100` (prefix with `./` in a Unix shell). The score format is the admitted performance score plus opcode 11: `ms 11 i j gain 0`, 0 <= i < j < voices, gain 0..127. The final CLI parameter scales all coupling 0..100 percent. The output must not exist. Tethered Bells and Lattice Drift each include independently weighted, rounded-mean uniform and uncoupled recordings.

To rebuild the extracted native renderer with GCC: `python build_graph.py performance_score.c graph_score.c`, then `gcc -std=c11 -O2 -Wall -Wextra -Werror -I. xeno.c graph_score.c -o graph-score.exe`. This checks the original parser blob before generating a temporary adapter. Linux extracted executables may require executable permissions. The full focused qualification script requires the repository checkout; the receipt records its exact candidate and input pins. No subjective audition claimed.
