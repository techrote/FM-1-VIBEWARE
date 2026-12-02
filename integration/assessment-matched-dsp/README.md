# Assessment matched DSP audition witness — INTEGRATION 062

Draft/HOLD, separate from frozen #67. This witness does not change either core, any golden, firmware, or acceptance gate. Legacy #56 c886d776a18b16aa794ceb61c4a30afd40a0450a orbit.c blob 191827b6b08ef718758e84ffd4c35b492cbdc5a3; corrected #67 1df4cb8190f2fcab63dbe473925e817ab8690249 orbit.c blob dbd38c99b0bf4e006d6a9de03625fea9f3454eb9. Verify both blob identities and unchanged header before compilation.

From exact corrected checkout, with legacy orbit.c available separately as legacy-orbit.c:

```bash
set -eu
g=instruments/grimoire
f="-std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all"
test "$(git hash-object legacy-orbit.c)" = 191827b6b08ef718758e84ffd4c35b492cbdc5a3
test "$(git hash-object "$g/orbit.c")" = dbd38c99b0bf4e006d6a9de03625fea9f3454eb9
for cc in gcc clang; do
  mkdir "$cc-audio"
  "$cc" $f -I"$g" -Dorbit_reset=old_reset -Dorbit_xy=old_xy -Dorbit_gate=old_gate -Dorbit_panic=old_panic -Dorbit_render=old_render -c legacy-orbit.c -o "$cc-old.o"
  "$cc" $f -I"$g" "$g/orbit.c" integration/assessment-matched-dsp/grimoire_matched.c "$cc-old.o" -o "$cc-matched"
  "./$cc-matched" "$cc-audio" > "$cc.csv"
done
cmp gcc.csv clang.csv
diff -r gcc-audio clang-audio
```

Author-side native results (both compilers exact):
| Material | Frames | Legacy peak | Corrected peak | Legacy limiter-threshold samples | Corrected threshold samples | Max scaled PCM error |
|---|---:|---:|---:|---:|---:|---:|
| Amber | 288000 | 28000 | 24086 | 668 | 0 | 9 |
| Iron | 288000 | 28000 | 26900 | 9740 | 0 | 8 |
| Abyss | 288000 | 26038 | 19528 | 0 | 0 | 10 |

All 864000 matched frame pairs preserve phase, envelope, ticks, gate, XY and preset exactly, with exact final one-second panic silence. Gain comparison uses old *unclamped* filter state; intentional output-energy/low state changes are not treated as regressions. Threshold visits count absolute PCM == 28000, not inferred internal clamp branches. Comparison audio unnormalized. No subjective audition, independent QA, target execution or promotion claim. Independent author/QA disposition of gain change and golden policy remains required before adopting any changed expectations. No installation or distribution of firmware.
