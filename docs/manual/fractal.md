# Fractal: a plain-language guide

Fractal is a pulse-pattern synth and effect. A repeating row of short pulses — one level per step, or a curve you draw yourself — chops a sound cleanly without harsh digital aliasing. At slow, song-synced speeds it acts as a trance gate, stutter, or looping sidechain pump; turned fast into audio rate (up to 4,000 pulses a second), the pulses fuse into a pitched tone of their own, creating rattles, growls, buzzes, and crackle textures.

Fractal lives in two places in Fortuan: as an **instrument** (under **Synths / Bass** in the Instrument Browser, with its own built-in oscillator and key-tracking) and as an **effect** (under **Modulation** in the Effects Browser, chopping any track you place it on). Both work in **421Thalamus** and the web engine.

(Source of every name and range below: the Fractal instrument and effect in `index.html`, `native/engine/core/dev_crk.h`, and `native/instruments/fractal.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. Choose **Kind**: **Pulse** for rhythmic chopping, gates, stutters, and buzzes, or **Pump** for a looping sidechain dip.
2. Shape the pattern using **Steps** and the step dials (**A** to **H**), or drag directly on the graph — or click **Draw** to sketch any curve freehand from left to right.
3. Turn **Speed** to move smoothly from tempo-synced rhythms (`1/1` down to `1/64` with triplets) up into audio-rate rattles, growls, and buzzes (in Hz).
4. On the **instrument**, open **Sound** to pick the oscillator being chopped (saw, square, sine, noise, two saws, or saw + sub) and use **Pulses follow key** on the **Pattern** tab to play the pulse pattern like a melodic synth.
5. Open **Feel** for smoothness, swing, and repeatable randomness, or **After** to add swirling phaser and 3D width.

## The live display and drawing your own pattern
The graph at the top shows one round of your pattern (steps **A**, **B**, **C**…) with a live playhead while the song plays.

- **Direct handle editing (Draw off):**
  - Drag the **bright dot** on top of a step up or down to set that step's height (**A**–**H**).
  - Drag the **faint vertical hairline** at the right edge of a step left or right to give that step its own **length**.
  - In **Pulse** mode, drag the **small ring** on a step's corner left or right to give that step its own **roundness**.
  - Once you drag an individual step's length or roundness, the global **Length** and **Shape** knobs step aside so each step keeps its own setting. Click **Reset** (`↺` on the instrument, **Reset** on the effect) to return control to the global dials.
- **Freehand drawing (Draw on):** click **Draw** (pencil button) to show a beat-aligned grid and sketch any shape from left to right. You can draw over just one section to touch it up, and the engine plays your exact line in real time. While a freehand drawing is active, the step dials, **Length**, **Shape**, **Swing**, and random timing step aside; click **Reset** (`↺` / **Reset**) to go back to step dials.
- **Instrument audition:** on the Fractal instrument, clicking an empty area of the graph (with Draw off) previews the last played note.

**The strip below the graph** adapts to **Speed**:
- **Slow (under 20 pulses a second):** shows one full bar of the song at the real pulse speed, with a moving bar playhead.
- **Fast (20 pulses a second or more):** shows the overtone spectrum the pattern creates (20 Hz to 20 kHz). The dashed vertical line marks the main pulse pitch; when steps have different heights, extra bars appear below it down to `rate ÷ steps`.

## What each control does, in sound terms

*(In the app the instrument has two tabs. **`Pattern`**: kind, pulse tuning, speed, steps, length, the levels A to H, feel, chance and mix. **`Sound`**: the wave, octave, restart, colour, envelope, phaser and 3D. Levels past the last step, and other controls that do nothing right now, are drawn pale. The length and the edge of a single step are dragged in the picture.)*

**Pattern tab** (instrument and effect)
- **Kind**: **Pulse** (default) cuts the sound into short pulses with silence between them; **Pump** dips the level sharply at the start of each step and swells back up to that step's height, like a looping kick sidechain.
- **Pulses follow key** *(instrument only)*: **Off** (default) lets **Speed** set the pulse rate. **Pulse = key** locks the pulse rate to the note you play so fast buzzes stay cleanly in tune. **Pattern = key** makes one full round of all steps equal the note's pitch (pulses fire `Steps` times faster), turning unequal step heights into rich tuned growls and rattles.
- **Draw** and **Reset** (`↺` / **Reset**): turns freehand left-to-right drawing on or off, and clears any freehand curve or per-step drags back to the dials.
- **Steps**: number of steps in one round before the pattern repeats, 2 to 8 (default 3). Controls how many lettered step dials (**A** to **H**) appear.
- **A to H**: level of each step's pulse, 0 to 100 % (default A 35 %, B 100 %, C 65 %; extra steps appear as you raise **Steps**).
- **Speed**: how fast pulses come. Left half locks to the song tempo: `1/1`, `1/2`, `1/2T`, `1/4`, `1/4T`, `1/8`, `1/8T`, `1/16` (default), `1/16T`, `1/32`, `1/32T`, `1/64` (`T` = triplet). Turning past `1/64` continues smoothly in Hz up to `4000 Hz` (showing the nearest musical note from 20 Hz upward), turning rhythms into rattles, growls, and pitched buzzes.
- **Length**: how long each pulse stays open within its step, 2 to 100 % (default 45 %). Very short settings make crisp clicks and bright crackles; 100 % leaves no silence between steps.
- **Shape**: 0 to 100 % (default 15 %). In **Pulse** mode, 0 % gives sharp square edges (deliberately clicky if Smooth is 0) and higher values round the rise and fall. In **Pump** mode, higher values curve the level back up more steeply after each dip.
- **Mix**: blends the chopped sound against the dry input (or unchopped synth source on the instrument), 0 to 100 % (default 100 %). At 0 %, the effect passes audio untouched with zero latency.

**Feel tab** (instrument and effect)
- **Smooth**: anti-click edge time, 0 to 10 ms (default 0.6 ms). Set to 0 ms for raw clicks and crackle; raise to 1 ms or higher for clean, click-free gating and pumping.
- **Swing**: pushes every second step later (up to a third of a step), 0 to 100 % (default 0 %), for a shuffled groove.
- **Rnd level**: randomly dips each pulse below its dial height, 0 to 100 % (default 0 %), to make repeats feel organic and uneven.
- **Rnd time**: shifts each pulse slightly earlier or later at random, 0 to 100 % (default 0 %). At fast speeds this turns a steady buzz into crackling noise.
- **Seed**: picks the repeatable random sequence, 1 to 99 (default 1). Changing Seed gives a fresh variation while keeping every export identical.

**Sound tab** *(instrument only)*
- **Sound**: the raw wave fed into the chopper — **Saw** (default, bright and full), **Square** (hollow, punchy), **Sine** (smooth low rumble), **Noise** (white noise for crackles and bursts), **Two saws** (detuned thickness), or **Saw and sub** (sawtooth backed by a sine an octave below).
- **Restart**: switch (default off). When on, every new note starts the pattern from step A; when off, the pattern stays locked to the song's clock. (Turning on **Pulses follow key** also restarts each note from step A.)
- **Octave**: shifts the synth pitch by **-2**, **-1**, **0** (default), **+1**, or **+2** octaves.
- **Tone**: low-pass filter on the synth *before* chopping, 60 Hz to 20 kHz (default 20 kHz; all the way up does nothing). Lower it to warm up a sawtooth while keeping the pulse edges sharp.
- **Attack**: note fade-in time, 1 ms to 2 s (default 4 ms).
- **Release**: note fade-out time after key release, 5 ms to 4 s (default 80 ms).
- **Detune**: detunes the second oscillator in **Two saws** mode, 0 to 50 cents (default 14 ct).
- **Sub**: level of the sub-octave sine wave in **Saw and sub** mode, 0 to 100 % (default 60 %).
- **Velocity**: how strongly note volume follows how hard you play, 0 to 100 % (default 30 %).

**After tab** (instrument and effect; applied to the chopped signal only)
- **Phaser**: mixes in a 6-stage stereo phaser (180 Hz to 5 kHz, left and right sweeping a quarter-turn apart), 0 to 100 % (default 0 %).
- **Phaser rate**: speed of the phaser sweep, 0.05 to 8 Hz (default 0.3 Hz).
- **Phaser fb**: phaser feedback/resonance, 0 to 90 % (default 40 %); higher values create deeper, sharper notches.
- **3D spread**: alternates pulses left and right, pushing later steps wider across the stereo field, 0 to 100 % (default 0 %).
- **3D depth**: delays one stereo side slightly behind the other for wide, deep space, 0 to 10 ms (default 0 ms). Check in mono if you push this high.
- **Add after**: one-click buttons that insert matching effects right after Fractal in the track's chain (**Phaser**, **Vector Delay**, **Chorus**, plus **Stereo Imager** on the instrument).

**Built-in presets** are grouped by role across both versions: *Your drawing*, *Sidechain pump*, *Trance gate*, *Stutter*, *Rattle, growl and buzz*, *Crackle and noise*, and *Wild*.

## Three quick recipes (starting points)

1. **Swinging trance gate on a pad (Effect).** Place Fractal on a sustained synth or pad. **Pattern**: Kind **Pulse**, Steps **8**, dial a rhythmic pattern such as A **100 %**, B **60 %**, C **100 %**, D **0 %**, E **100 %**, F **60 %**, G **0 %**, H **100 %**, Speed **1/16**, Length **55 %**, Shape **20 %**, Mix **100 %**. **Feel**: Smooth **1.0 ms**, Swing **35 %**. **After**: 3D spread **50 %**. Turns any plain chord pad into a moving, club-ready rhythmic gate (or switch Kind to **Pump** at Speed **1/4** for instant four-on-the-floor ducking).
2. **Tuned psytrance growl bass (Instrument).** Add Fractal as an instrument. **Pattern**: Kind **Pulse**, Pulses follow key **Pattern = key**, Steps **4**, A **100 %**, B **40 %**, C **80 %**, D **20 %**, Length **40 %**, Shape **10 %**, Mix **100 %**. **Sound**: Sound **Saw and sub**, Tone **1800 Hz**, Sub **75 %**, Attack **4 ms**, Release **60 ms**. **Feel**: Smooth **0 ms**. **After**: Phaser **55 %**, Phaser rate **0.35 Hz**, Phaser fb **60 %**. Play low notes for a snarling, pitch-locked growl that stays clean in the sub.
3. **3D swirling crackle cloud (Instrument or Effect).** On the instrument, set **Sound** to **Noise**, Tone **10 kHz**, Attack **80 ms**, Release **400 ms** (or drop the effect on an atmospheric drone). **Pattern**: Kind **Pulse**, Steps **6**, uneven heights (e.g. **100 / 40 / 80 / 25 / 90 / 55 %**), Speed around **45 to 70 Hz** (just past `1/64`), Length **18 %**, Shape **0 %**. **Feel**: Smooth **0 ms**, Rnd level **55 %**, Rnd time **65 %**, Seed **11**. **After**: 3D spread **100 %**, 3D depth **5 ms**, Phaser **40 %**. Creates a living halo of stereo crackle sparks; click **+ Vector Delay** in **After** to wash it into a wide space.

## If it does not sound right
- **Unwanted clicks on every step**: raise **Smooth** (in **Feel**) to **1 to 2 ms**, or raise **Shape** slightly so edges round off.
- **Step dials or Length/Shape knobs disappeared**: you drew a freehand curve with **Draw** or dragged a step's hairline/ring on the graph. Click **Reset** (`↺` on the instrument, **Reset** on the effect) to bring all dials back.
- **Audio-rate buzz sounds out of tune on the instrument**: set **Pulses follow key** (in **Pattern**) to **Pulse = key** or **Pattern = key** so the pulses lock to the notes you play.
- **No chopping at all (effect)**: check that **Mix** is above 0 %, and that at least one step level is below 100 % (or **Length** is below 100 % in **Pulse** mode).
