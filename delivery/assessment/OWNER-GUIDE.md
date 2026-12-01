# FM-1 VIBEWARE — owner assessment

**Build:** {{SOURCE_COMMIT}}  
**Order:** Reference → Grimoire → Chronomorph → Ecophon.  
These are first physical-assessment candidates. Software checks are recorded in the bundle; your FM-1's audio, controls and recovery still need your assessment.

## Install and switch with M-Flasher

1. Open M-Flasher on your computer and connect the FM-1 with a USB data cable. With the unit running, click **DOWNLOAD MODE** when offered and wait for identification.
2. Check **Device info** identifies FM-1 and your installed bootloader. M-Flasher is the desktop application; **m-bootloader** is the on-device recovery component.
3. Before the first candidate, use **Back up the whole flash**. Keep its 1 MiB file and JSON on your computer.
4. With m-bootloader installed, confirm **hold REC while switching on** brings the unit into download mode and M-Flasher detects it. Complete this recovery check before experimenting.
5. Choose **Install firmware (.fwsc)** and the numbered file from the bundle's **firmware** folder. Review the proposed changes, then let installation and verification finish.
6. Restart/power-cycle. Start at a low physical MASTER setting, press **PLAY**, then raise MASTER gradually.

Use **Install firmware**, which preserves the installed bootloader. The expected application write range is **0x04000–0x92FFF**. These packages use the standard **0x980F** key; a model, key, integrity or flash-layout refusal is a stop condition, not something to override.

To switch instruments, use M-Flasher's **DOWNLOAD MODE** button while the firmware is running, or hold **REC** during power-on with m-bootloader. The runtime also retains **OCT− at power-on** for USB rescue. The latter shows **USE M-FLASHER**. The REC route is the independent recovery path to verify first.

To recover the earlier firmware and its data, use **Restore a backup** and retain **Keep this unit's bootloader**. Do not select Flash bootloader for an ordinary instrument change.

## 00 — Reference: check the hardware first

**What:** A modest 440 Hz sine tone and panel monitor, with silence at startup.

**First sound:** Install the 00-Reference .fwsc file, press PLAY and raise MASTER gently.

**Controls:** PLAY toggles the tone; HOME mutes immediately. Press keys/buttons and turn K1–K3 to see their readout. MASTER controls output level; the other controls do not change the test tone.

**Try:** Toggle PLAY; sweep MASTER; turn all three knobs; press keys at both ends.

**Listen for:** Steady clean tone, channel balance, a clean mute and stable control response.

**Stress:** Move all three knobs while the tone plays. The screen reports last/worst **DSP callback** microseconds and a callback-budget counter. This excludes the rest of the audio interrupt; it is not an underrun counter.

**Limit:** This is a diagnostic tone. Report whether anything is already wrong here before judging the instruments.

## 01 — Grimoire: Orbit Gate

**What:** A continuous low-register synth with three related materials and moving gestures.

**First sound:** Install the 01-Grimoire .fwsc file, press PLAY. The initial material is AMBER.

**Controls:** Keys move pitch; K1 moves material/timbre. SCL selects AMBER / IRON / ABYSS. PLAY toggles sound; HOME mutes. While playing, SEQ selects/starts a gesture; EDIT resumes it after manual takeover.

**Try:** Play AMBER with a slow K1 sweep; compare IRON and ABYSS; start a SEQ gesture; interrupt it with a key or K1; press EDIT to hand movement back.

**Listen for:** Material contrast, useful control travel, clicks at abrupt changes, stable level and response.

**Stress:** While playing a gesture, sweep K1, alternate far-apart keys and switch materials, then press HOME.

**Limit:** Monophonic continuous gesture instrument; keys alone do not start sound. Pitch changes are intentionally stepped. It is not a conventional polyphonic MIDI keyboard synth.

## 02 — Chronomorph: steer a rhythm

**What:** Three interacting internal sound lanes with editable, unequal pattern lengths.

**First sound:** Install the 02-Chronomorph .fwsc file, press PLAY for GLASS LATTICE.

**Controls:** K1 tempo; K2 temporal warp; K3 variation. Keys move warp. SCL selects/resets a preset; SEQ starts the authored score; HOME mutes.

**Try:** Slowly change tempo and warp; compare GLASS LATTICE, BROKEN MERIDIAN and SLOW ECLIPSE; try SEQ. Press EDIT for pattern editing: the first sixteen keys toggle steps, the top three keys select a lane, K1 rotates its pattern and K2 adjusts density. Press EDIT again to return.

**Listen for:** Groove, meaningful variation, clear lane changes, response under fast edits and a reliable stop.

**Stress:** Use high tempo and variation, edit several steps, rotate the pattern, then press HOME.

**Limit:** The standalone assessment target has no external MIDI-note/clock mapping. Some authored scores finish naturally; a stopped score is not automatically a fault.

## 03 — Ecophon: a sound ecosystem

**What:** An experimental population whose sound responds to resources, sharing and pressure.

**First sound:** Install the 03-Ecophon .fwsc file, press PLAY for MUTUALISM.

**Controls:** K1 fertility; K2 pressure; K3 sharing. Keys set pressure. SCL selects/resets a regime; SEQ cycles automatic interventions; PLAY pauses/resumes. HOME mutes and stops the ecology: **press SCL to reset, then PLAY** when you want sound again.

**Try:** Increase fertility; change sharing; slowly raise pressure; compare MUTUALISM with SCARCITY and SEASONAL BLOOM; try a SEQ intervention. EDIT enters memory mode: the first two keys capture two RAM snapshots and the next two recall them.

**Listen for:** Audible cause and effect, texture diversity, whether quiet passages feel meaningful, and whether the controls help you guide the result.

**Stress:** Take pressure/fertility/sharing to their extremes, then press SCL to reset and PLAY if paused.

**Limit:** Population changes can intentionally produce sparse or quiet passages. The frozen regime and drought-style interventions can be very quiet. Reset with SCL if you want a fresh population.

## What persists, and what to report

These candidates keep musical state in RAM. Patches/memory slots reset on power-off or firmware switching. Normal instrument operation does not save settings or invoke the legacy OTA updater. Existing data outside the application region is preserved by the M-Flasher install path.

The standalone candidates use the physical FM-1 panel. They do not require a CYD and do not expose the separately developed enhanced companion control routes or external MIDI-note/clock mappings.

For each candidate, note: **filename; boot result; first-sound result; best sound/gesture; any glitch and the controls that caused it; recovery/switch result**. A phone recording is useful if an issue is audible.

Useful first verdict: **keep / refine / drop**, with one reason. Physical acceptance is yours; an automated PASS is not a claim that this unit has already been played.

Sources: pinned [M-Flasher usage](https://github.com/jvitkauskas/m-flasher/blob/8fbece7348d758ac284325eed455781675ac95ff/docs/usage.md), [Dinghy runtime](https://github.com/zvenson/dinghy/tree/92f17b28f2d05f2f78fd1b160b58475d518902c8), and the source revision recorded above.
