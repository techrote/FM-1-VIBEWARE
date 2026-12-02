# FM-1 VIBEWARE — Renaissance assessment 002

**Build:** {{SOURCE_COMMIT}}  
**Order:** Xeno Matter → Chrono Gravity → Ecophon Habitat → Grimoire Orbit M2 → Ferrophase → Reservoir → Voxform Mouth → Chimeravox Renaissance.  
These are first physical-assessment candidates. Software checks are recorded in the bundle; your FM-1's audio, controls and recovery still need your assessment.

## Install and switch with M-Flasher

1. Open M-Flasher on your computer and connect the FM-1 with a USB data cable. With the unit running, click **DOWNLOAD MODE** when offered and wait for identification.
2. Check **Device info** identifies FM-1 and your installed bootloader. M-Flasher is the desktop application; **m-bootloader** is the on-device recovery component.
3. Before the first candidate, use **Back up the whole flash**. Keep its 1 MiB file and JSON on your computer.
4. With m-bootloader installed, confirm **hold REC while switching on** brings the unit into download mode and M-Flasher detects it. Complete this recovery check before experimenting.
5. Choose **Install firmware (.fwsc)** and the numbered file from the extracted collection. Review the proposed changes, then let installation and verification finish.
6. Restart/power-cycle. Start at a low physical MASTER setting, press **PLAY**, then raise MASTER gradually.

Use **Install firmware**, which preserves the installed bootloader. The expected application write range is **0x04000–0x92FFF**. These packages use the standard **0x980F** key; a model, key, integrity or flash-layout refusal is a stop condition, not something to override.

To switch instruments, use M-Flasher's **DOWNLOAD MODE** button while the firmware is running, or hold **REC** during power-on with m-bootloader. The runtime also retains **OCT− at power-on** for USB rescue. The latter shows **USE M-FLASHER**. The REC route is the independent recovery path to verify first.

To recover the earlier firmware and its data, use **Restore a backup** and retain **Keep this unit's bootloader**. Do not select Flash bootloader for an ordinary instrument change.


## Common physical controls and first sound

Start at low MASTER. Use PLAY or a note key to start the current scene. K1–K3
are the three macros below, SCL advances scenes, GLO toggles the instrument's
extra mode, EDIT performs its intervention. ENV restores the factory state
and HOME panics/mutes. Use PLAY again to recover after HOME; do not assume a
running generative instrument stops on key release. The LCD shows scene,
macro values, state and any observed rejected input/overflow. Only Grimoire
uses REC and SEQ for recorded-path recall; on the others SEQ is another
intervention. Controls are physical panel mappings, not desktop-only aliases.
Pitch is clamped to the implemented range; internal voices do not imply
polyphonic keyboard operation. Other panel buttons are not claimed as
instrument controls.

| Instrument | K1 | K2 | K3 | GLO / EDIT |
|---|---|---|---|---|
| Xeno Matter | Energy | Decay | Bond | Bow / Strike |
| Chrono Gravity | Tempo | Gravity | Migration | Freeze / Perturb |
| Ecophon Habitat | Fertility | Sharing | Pressure | Pause / Intervene |
| Grimoire Orbit M2 | Gravity | Eccentricity | Memory | Freeze / Perturb |
| Ferrophase | Field | Memory | Disorder | Freeze / Perturb |
| Reservoir | Pressure | Valves | Memory | Freeze / Inject |
| Voxform Mouth | Mouth | Breath | Legato | Repeat / Rephrase |
| Chimeravox Renaissance | Identity | Mouth | Coupling | Freeze / Exchange |

## Playing cards

**01 Xeno Matter.** Press PLAY, try repeated strikes, then select Bowed Grain
and toggle GLO. Sweep Decay and Bond while the object rings. Compare Singing
Glass and Sympathetic Memory at low MASTER; the latter has a stronger native
gain regime. Listen for material contrast, sympathetic response and a useful
tail rather than only loudness. Stress: high Energy/Bond with bow, HOME, PLAY.
Extreme limiting and gain differences remain listening questions.

**02 Chrono Gravity.** PLAY begins the clock system. Sweep Tempo, then Gravity
through attraction and repulsion; change Migration while running. Compare
Capture, Repulsive Flock and Collision Orchard. Listen for coherent clock
relationships and event movement. Stress: rapid tempo/relationship edits and
GLO freeze, HOME, PLAY. Panel transport owns an existing performance; note-off
does not stop the clocks. Physical MIDI transport is unqualified.

**03 Ecophon Habitat.** PLAY starts the habitat; vary Fertility and Sharing,
then increase Pressure. Try Predator Edge and Drought Bank; use EDIT to
intervene and observe recovery. Listen for changing populations and sparse
versus dense texture. Stress: extreme fertility/pressure, HOME, ENV, PLAY.
Sparse output can be intentional. No new energy-accounting rules are added.

**04 Grimoire Orbit M2.** PLAY, change Gravity and Eccentricity; compare Capture
Choir and Counterrotating Dust. REC while the orbit moves, wait at least one
second, then SEQ for recall and sweep Memory. Listen for capture/release,
counterrotation and recurring geometry. Stress: rapid changes, GLO, HOME,
PLAY. Short path recall is RAM-only; physical geometric legibility remains
an audition question.

**05 Ferrophase.** PLAY and sweep Field slowly through its centre, vary Memory
then Disorder, and try EDIT. Compare Remanence and Frustrated Glass. Listen
for retained polarity, hysteresis and collective transitions, not simply pitch.
Stress: extremes, freeze, HOME then PLAY. Frustrated opposing fields and
internal limiting remain deliberate high-risk listening experiments.

**06 Reservoir.** PLAY, close Valves and raise Pressure, then reopen flow.
Compare Cascade and Siphon Bells; try EDIT injection. Listen for accumulation,
discharge, compartment coupling and sustained repeated activity. Stress:
high pressure, alternating valves, HOME, PLAY. Release stops pumping and
panic drains the system. Conservation and the retained real outlet are central.

**07 Voxform Mouth.** PLAY to trigger the phrase. Move Mouth while a vowel
sounds; vary Breath and Legato and compare Long Vowels and Air and Friction.
GLO toggles repeat, EDIT rephrases. Listen for articulation, breath and
coarticulation. Stress: rapid Mouth/Breath edits, HOME, PLAY. It is an
experimental phonetic renderer, not general speech or proven intelligibility.

**08 Chimeravox Renaissance.** PLAY; vary Identity and Coupling, then Mouth.
Compare Duet, Antiphon, Molt and Choir and use EDIT to exchange roles. Listen
for reciprocal responses and contrasting identities. Stress: rapid regime
changes and extreme coupling, HOME, PLAY. Vocal residual harmonics and
intelligibility are unqualified; judge musical identity and responsiveness.

## Computer audition and qualification scope

Use desktop-windows/START.cmd with Python 3.12+ (no compiler or pip needed).
Keep one active browser tab. The desktop preview uses the real C engines,
not a replacement synth. Its preview gain starts low. Exact target-model WAVs
are in gallery/; they are unnormalized and are not physical recordings.
The complete 53-render native comparison is available from the CI native
artifacts. Read manifest.json for included/excluded instruments and evidence.
If any required gate failed, no corresponding firmware is included.

Musical state is RAM-only. Physical boot, analogue sound, control feel,
actual hardware timing, USB/MIDI transport, installation and recovery remain
owner acceptance. No CYDaux is required. Do not override M-Flasher refusals.
For each candidate record filename, first sound, best interaction, fault or
glitch, HOME/restore result and switch/recovery outcome.
