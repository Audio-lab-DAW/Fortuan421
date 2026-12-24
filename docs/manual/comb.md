# Comb and Resonator: a plain-language guide

Comb and Resonator runs up to **four tuned stereo delay lines** per channel so any incoming sound — drums, noise, vocals, percussion, or synth hits — rings out like a plucked string, metal pipe, hollow tube, or full four-note chord, or gets carved with deep flanger-like notches. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **EQ & filter** in both the track **`＋ Add effect`** popup and the left **Effects** browser.

*(Want a comb inside a synth-style LFO/envelope filter? Use [Auto Filter](auto-filter.md) or [Filter](filter.md). Want up to 16 orbiting multi-tap delay lines with metallic comb presets? Use [Vector Delay](vector-delay.md). Want to remove unwanted ringing peaks instead of creating them? Use [Resonance Suppressor](resonance-suppressor.md).)*

(Source of every name, range, and default below: `sndCmbCore`, `SNDCB_D`, `SNDCB_CHORDS`, `SNDCB_MODES`, `SNDCB_TIP`, `sndCmbResp`, and `sndDefCmb` (`ND('comb')`) in `index.html`, plus `al::cmb::Comb` in `native/engine/core/dev_cmb.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Comb and Resonator onto a track and pick a starting point.** A newly added device loads **`Pitched ring`** (`Type: Resonator`, `Chord: Single note`, `Pitch: 220 Hz`, `Feedback: +85%`, `Damping: 8000 Hz`, `Spread: 20%`, `Motion: 0%`, `Drive: 0%`, `Mix: 50%`, `Output: 0 dB`). Open **Preset** in the header (or click **`‹` / `›`**) to browse **11 built-in presets** across three groups.
2. **Read the live comb display:**
   - **Gold response curve (`20 Hz` to `20 kHz`):** shows the tall harmonic peaks in **Resonator** mode or the deep evenly spaced valleys in **Notch** mode across a `−36 dB` to `+24 dB` grid (with faint vertical guides at `100 Hz`, `1 kHz`, and `10 kHz`, and a horizontal `0 dB` line).
   - **Soft live spectrum behind the curve:** shows the live output frequency balance.
   - **White vertical line:** marks the base **Pitch**.
   - **Top status line:** summarises **Type**, **Pitch**, **Chord**, and **Feedback** (for example, `Resonator · 220 Hz · Single note · feedback 85%`).
3. **Shape the core sound straight on the picture, or fine-tune in the side rail.** Drag the three coloured dots on the display (**yellow** for **Pitch** & **Feedback**, **purple** for **Damping**, **green** for **Mix**), or click the **eye** button in the header to fold/reopen the side rail.

Tips:
- **Positive vs negative Feedback changes the character:** in **Resonator** mode, **positive** feedback reinforces *every* overtone (`f`, `2f`, `3f`, …) for bright strings, bells, and pipes; **negative** feedback reinforces *odd* overtones only, sounding an octave lower and hollow like a clarinet or closed tube.
- **Exact tuning even when Damping is dark:** the engine automatically subtracts the loop low-pass filter's own phase delay from every delay line, so lowering **Damping** warms and shortens the highs without making the note go flat.
- **Safe, level-matched, click-free:** internal feedback is capped at `±99%` with a `10 Hz` input DC blocker, automatic wet loudness compensation across **Feedback** and **Chord** note counts, and smooth per-sample parameter glides (`10 ms`, delay times `20 ms`) — switching chords or automating **Pitch** never clicks.
- **High quality precision & clean tails:** follows **Settings > Project > High quality** (on by default) — **High quality on** uses 4-point Lagrange fractional delay reading so high-pitched rings stay crisp and bright, while **High quality off** uses lighter linear interpolation. Resonant tails are automatically kept during audio export/bouncing, and in **421Thalamus** the device sleeps once silent for a second.

## Direct picture handles
You can adjust four main settings straight on the display:
- **Yellow dot (`Pitch and feedback`):** drag sideways to set **Pitch** (`20 Hz` to `5000 Hz`), and up or down to set **Feedback** (`−100%` at the bottom, `0%` in the middle, `+100%` at the top).
- **Purple dot (`Damping`, middle height):** drag sideways to set **Damping** (`200 Hz` to `20000 Hz`).
- **Green dot (`Mix`, right edge):** drag up or down to set **Mix** (`0%` to `100%`).

## What each control does, in sound terms

### Header
- **Power (`⏻`)** and **Preset** (`‹` / `›` arrows and menu): bypass the effect or switch between **11 built-in presets** (**Pitched**, **Chords**, **Creative**).
- **Eye button:** folds or opens the right-hand control rail.

### Mode & chord
- **Type** (`Resonator` *(default)* or `Notch`):
  - **`Resonator`** (feedback comb): feeds the delayed signal back around the loop so incoming hits and noise ring out with pitched sustain like a string, bell, or metal pipe.
  - **`Notch`** (feed-forward comb): blends a delayed copy of the dry input with no feedback loop, carving evenly spaced phase notches like a fixed or slowly sweeping flanger without adding a ringing tail.
- **Chord** (10 choices, default **`Single note`**): sets how many tuned delay lines ring together per channel, built upward from **Pitch**:
  - **`Single note`** (1 line: root)
  - **`Octaves`** (2 lines: root, `+12 st`)
  - **`Fifth`** (2 lines: root, `+7 st`)
  - **`Power chord`** (3 lines: root, `+7`, `+12 st`)
  - **`Major`** (3 lines: root, `+4`, `+7 st`)
  - **`Minor`** (3 lines: root, `+3`, `+7 st`)
  - **`Sus4`** (3 lines: root, `+5`, `+7 st`)
  - **`Minor 7`** (4 lines: root, `+3`, `+7`, `+10 st`)
  - **`Major 7`** (4 lines: root, `+4`, `+7`, `+11 st`)
  - **`Open stack`** (4 lines: root, `+7`, `+12`, `+19 st`)

### Core pitch, ring, and colour
- **Pitch** (`20 Hz` to `5000 Hz`, default `220 Hz` = A2): fundamental frequency the comb rings at (or notches around). Low values (`40–120 Hz`) create deep robotic buzzes and sub-metallic drones; mid values (`110–440 Hz`) work for musical chords, plucks, and vocals; high values (`800–5000 Hz`) add glassy chimes and sharp metallic sheen.
- **Feedback** (`−100%` to `+100%`, default `+85%`):
  - In **Resonator** mode: controls how long the note rings. Around `0%` there is no resonance; `+60%` to `+90%` gives tight tonal colour; `+92%` to `+100%` gives long musical sustain. Negative values (`−60%` to `−100%`) flip the loop polarity for a hollow, woody, odd-harmonic ring an octave lower.
  - In **Notch** mode: controls notch depth (`±100%` cuts deepest). Positive cuts the odd half-harmonics (`f/2`, `3f/2`, …); negative cuts the fundamental and its integer harmonics (`f`, `2f`, …).
- **Damping** (`200 Hz` to `20000 Hz`, default `8000 Hz`): low-pass filter inside every delay loop. On each trip around the loop, highs above this frequency fade faster — set **`2500–5000 Hz`** for warm acoustic plucked strings and wood tubes, or **`10000–20000 Hz`** for bright metallic pipes and robot voices.

### Width, movement, warmth, and output
- **Spread** (`0%` to `100%`, default `20%`): detunes the left channel slightly down and the right channel slightly up (up to **±20 cents**, 40 cents total spread at `100%`), turning a mono drum hit, noise burst, or vocal into a wide stereo resonance.
- **Motion** (`0%` to `100%`, default `0%`): slowly wobbles every delay time with a sine LFO (up to `±3%` delay swing), moving in **opposite directions** on left and right. Subtle values (`10–25%`) add shimmering chorus-like detune; high values (`60–100%`) turn **Notch** mode into a rich sweeping stereo flanger.
- **Motion rate** (`0.05 Hz` to `8.00 Hz`, default `0.50 Hz`): speed of the **Motion** LFO — slow atmospheric sweeps (`0.1–0.4 Hz`) up to animated vibrato and metallic shimmer (`3–8 Hz`).
- **Drive** (`0%` to `100%`, default `0%`): soft saturation (`tanh`) inside the feedback loop. Quiet audio passes cleanly untouched, while loud rings compress gently and pick up warm harmonic density — ideal for keeping `95–100%` **Feedback** controlled and musical.
- **Mix** (`0%` to `100%`, default `50%`): dry/wet blend (`0%` dry only, `100%` wet only for send/return tracks or full tonal replacement).
- **Output** (`−24 dB` to `+24 dB`, default `0 dB`): final volume trim after the dry/wet mix.

### Built-in presets (11)
- **Pitched (4):** Pitched ring *(default)*, Metal pipe, Plucked string, Hollow tube.
- **Chords (4):** Minor 7 drone, Major shimmer, Power ring, Psy bell hit.
- **Creative (3):** Soft flange, Notch sweeper, Robot voice.

## Four quick recipes (starting points)

1. **Plucked acoustic string or metallic percussion from a snare or click.** Load **Pitched > Plucked string** (`Type: Resonator`, `Pitch: 196 Hz`, `Feedback: +96%`, `Damping: 3000 Hz`, `Spread: 10%`, `Mix: 60%`) on a crisp snare, rimshot, or noise burst. Tune **Pitch** to your song's root note, pull **Damping** down to **`2000 Hz`** for a warm nylon/wood feel or up to **`9000 Hz`** for a steel string, and nudge **Mix** to **`100%`** to replace the hit completely.
2. **Atmospheric Minor 7 drone bed from hi-hats or background noise.** Load **Chords > Minor 7 drone** (`Chord: Minor 7`, `Pitch: 110 Hz`, `Feedback: +92%`, `Damping: 5000 Hz`, `Spread: 30%`, `Mix: 40%`) on a shaker, hi-hat loop, or soft noise track. Automate **Chord** between **`Minor 7`**, **`Sus4`**, and **`Major 7`** across bars — the voices crossfade smoothly with zero clicks.
3. **Psytrance metallic bell hit on FX or percussion stabs.** Load **Chords > Psy bell hit** (`Chord: Sus4`, `Pitch: 146.8 Hz`, `Feedback: +94%`, `Damping: 7000 Hz`, `Drive: 15%`, `Mix: 35%`). Raise **Spread** to **`45%`** and **Motion** to **`15%`** for a wide, slightly liquid metallic ring that sits behind dry psy drums, or push **Drive** to **`40%`** for denser industrial overtones.
4. **Lush wide stereo flanger without runaway resonance.** Load **Creative > Soft flange** (`Type: Notch`, `Pitch: 260 Hz`, `Feedback: +70%`, `Motion: 70%`, `Motion rate: 0.25 Hz`, `Spread: 40%`, `Mix: 50%`) on a pad or guitar. Switch to **Creative > Notch sweeper** (`Feedback: −80%`, `Motion: 90%`, `Motion rate: 0.15 Hz`) for deeper hollow sweeps, or raise **Motion rate** toward **`1.5 Hz`** for faster movement.

## If it does not sound right
- **The resonance sounds an octave lower and hollow instead of bright:** check **Feedback** — negative values (`−1%` to `−100%`) invert the loop so only odd harmonics ring. Drag the yellow dot into the upper half (or set **Feedback** to a positive value) for the full bright harmonic series.
- **No ringing tail happens even with high Feedback:** check **Type** — **`Notch`** is a feed-forward comb (carves notches like a flanger with no sustain). Switch **Type** to **`Resonator`** for pitched ringing.
- **High-pitched rings (`2–5 kHz`) sound slightly duller than expected:** check **Settings > Project > High quality** (on by default) so Comb and Resonator uses 4-point Lagrange fractional delay interpolation instead of linear interpolation, and raise **Damping** toward **`14000–20000 Hz`**.
- **At very low Damping, the peaks on the display look slightly lower than the note you hear:** the audio engine compensates for the low-pass filter's delay so the heard pitch stays exact, while the display curve draws the uncompensated comb response. Trust your ears (or check with [Tuner](tuner.md)) — the audio is in tune.
- **Turning Feedback up to `100%` gets too sharp or piercing on loud hits:** add **`20–50%` Drive** to softly saturate loud peaks inside the loop, and pull **Damping** down to **`4000–7000 Hz`**.
