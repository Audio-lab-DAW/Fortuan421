# Tuner: a plain-language guide

Tuner is a real-time chromatic and stringed-instrument pitch meter with a colour-coded cents gauge, scrolling pitch-history graph, adjustable concert reference (`400–480 Hz`), and eight built-in instrument string tunings. Use it to tune live guitars, basses, violins, or vocals before recording, check whether a synth patch or sample has drifted off pitch, or dial a tuned kick tail or 808 right into your song's key. Tuner is a pure analysis device: it has **zero latency**, passes your audio through **untouched bit-for-bit** in both **421Thalamus** and the **web engine**, and sits in **Pitch & voice** in the track **＋ Add effect** menu (and under **Analysis** in the Effects browser).

*(Want to automatically pull a vocal or monophonic instrument onto a scale in real time? Use [Pitch Correction](pitch-correction.md). Want to shift pitch or formants creatively? Use [Pitch & Formant](pitch-and-formant.md).)*

(Source of every name, range, and default below: `ND('tuner')`, `FXSPEC.tuner`, `DVSTART.tuner`, and `NBTP` in `index.html`, and the native analysis tap in `native/engine/core/dev_tap.h`. The recipes are starting points to use by ear.)

## In the app (what you see and what you can drag)
- **The scale at the top** shows how far you are from the note, 50 cents to each side: green within 5 cents, yellow within 20, red beyond. The large letter is the note, **Too low, tune up** or **Too high, tune down** says what to do.
- **The graph** is the last six seconds. **The row under it** has the strings of the chosen instrument, or the twelve notes; the one you play lights up.
- **Drag the two bars at the bottom**: the left one is the **A reference** (400 to 480 Hz), the right one **Transpose**, which tunes all strings of an instrument higher or lower.
- It reads from about **A-1 (27.5 Hz) to C7 (4186 Hz)**, so an open low E on a bass is no problem, and a steady note to a fraction of a cent.
- The sound is measured only while the device shows. The parts below describe the same settings as they looked in the earlier web version, with its own limits.

## The idea in one minute
1. **Drop Tuner first in a track's effect chain and play one sustained note.** A newly added Tuner starts on **Standard > Chromatic A440** (`A reference: 440 Hz`, `Transpose: 0`, `Tuning: Chromatic`, `Hold last note: on`). Open **Preset** for **13 starting points** across **Standard** (5 concert-pitch references) and **Instruments** (8 stringed-instrument tunings).
2. **Read the live display:**
   - **Cents gauge (left):** a semicircle from `−50` to `+50` cents (`0` straight up) with a glowing needle and colour-coded arc — **green** (`within ±5 cents`, **`in tune`**), **yellow** (`±5` to `±20 cents`), or **red** (more than `±20 cents` off). Underneath the big note name, it reads **`too flat ▲`** (tune up) or **`too sharp ▼`** (tune down) along with the exact detected frequency and cents (for example `440.0 Hz · +0.0 cents`).
   - **`PITCH HISTORY (cents)` (top right):** a scrolling cyan trace (`±60 cents` around the centre `0`-cent line, last `180` readings) showing pitch stability, vocal vibrato, string settling, or a synth's pitch glide over time.
   - **String strip (bottom right):** in any **Instrument** tuning, shows one labelled box per open string (`E1`, `A1`, …) and lights up the closest string **green** (in tune) or **yellow** (out of tune). In **Chromatic** mode, shows `chromatic: nearest note`.
   - **`A = 440 Hz` readout (bottom right):** shows your active concert-pitch reference next to the draggable cyan dot.
3. **Folded by default:** Tuner opens with its side rail tucked away so the gauge and pitch history fill the panel, with a hover-reveal bottom dock and an **On-the-picture** handle for **A reference**. Click the **eye** button in the top-right header whenever you want the **A reference** and **Transpose** dials; **Tuning** and **Hold last note** stay visible in the top toolbar.

Tips:
- **Feed it one clean note at a time:** Tuner uses a YIN fundamental-pitch detector across **`50 Hz` to `1500 Hz`** (roughly **G0** to **F♯5**) and ignores quiet background noise below roughly `−48 dBFS`. Place it **before** distortion, chorus, delay, or reverb — and play single notes rather than chords — for the steadiest needle.
- **Zero sound change, zero latency:** in **421Thalamus**, Tuner copies the audio into an analysis tap while passing the original stereo stream bit-for-bit (and skips the tap completely during offline exports). You can safely leave it on any track while mixing.
- **Down-tuned guitars and capos:** pick an instrument tuning (such as **Guitar (EADGBE)**) and set **Transpose** to `-1` (E♭ standard), `-2` (D standard), or `+2` (capo on fret 2) — every string box and target pitch shifts together automatically.

## Direct picture handles
- **Cyan dot (`A reference`, bottom-right edge beside `A = 440 Hz`):** drag **left / right** to adjust concert pitch from `400 Hz` to `480 Hz` in `1 Hz` steps. *(Note: the status hint refers to "the dot on the gauge", while the handle sits along the bottom-right edge right beside the `A = 440 Hz` readout.)*

## What each control does, in sound terms

### Toolbar: Preset, Tuning, and Hold last note
- **Preset**: 13 starting points across **Standard** (5 concert references) and **Instruments** (8 open-string tunings).
- **Tuning** (9 modes, default **Chromatic**, menu): chooses which target notes the gauge compares your pitch against:
  - **Chromatic**: locks onto the nearest of all 12 chromatic notes in any octave.
  - **Guitar (EADGBE)**: 6-string standard — `E1, A1, D2, G2, B2, E3`.
  - **Guitar drop D**: 6-string drop D — `D1, A1, D2, G2, B2, E3`.
  - **Guitar DADGAD**: 6-string DADGAD — `D1, A1, D2, G2, A2, D3`.
  - **Bass (EADG)**: 4-string bass — `E0, A0, D1, G1`.
  - **Ukulele (GCEA)**: standard high-G re-entrant ukulele — `G3, C3, E3, A3`.
  - **Violin (GDAE)**: 4-string violin — `G2, D3, A3, E4`.
  - **Cello (CGDA)**: 4-string cello — `C1, G1, D2, A2`.
  - **Banjo (gDGBD)**: 5-string open-G banjo (high 5th drone string `G3`) — `G3, D2, G2, B2, D3`.
- **Hold last note** (checkbox, default **on**): keeps the last detected note name and needle reading on screen after the sound stops, dimming the gauge to grey after `1.5 seconds` of silence. Untick it if you want the display to clear immediately to `—` / `play a note` whenever the signal falls below the level gate.

### Side-rail dials (click the eye button or hover the bottom dock)
- **A reference** (`400 to 480 Hz`, default `440 Hz`, dial & bottom-right handle): calibrates concert pitch for the **A** above middle C (`MIDI 69`, `A3`), shifting every note target proportionally:
  - **`440 Hz`**: modern international standard for pop, electronic, rock, and DAW synths.
  - **`442 Hz` / `444 Hz`**: slightly brighter tuning used by many symphony orchestras and acoustic ensembles.
  - **`432 Hz`**: alternate lower-pitch reference.
  - **`415 Hz`**: historical Baroque pitch (nearly one semitone below A440).
- **Transpose** (`−12 to +12`, default `0`, dial): shifts every open-string target in an **Instrument** tuning up or down in semitones without leaving your chosen string layout — for example `-1` for half-step-down tuning (`E♭ A♭ D♭ G♭ B♭ E♭`), `-2` for whole-step-down (`D G C F A D`), `+2` for a capo on fret 2, or `+12` to tune a bass using 12th-fret harmonics. *(See "If it does not read cleanly" below regarding Chromatic mode and fractional dial stops.)*

### Built-in presets (13)
- **Standard (5):** Chromatic A440 *(initial preset)*, Chromatic A432, Orchestra A442, Baroque A415, Bright A444.
- **Instruments (8):** Guitar standard, Guitar drop D, Guitar DADGAD, Bass 4-string, Ukulele, Violin, Cello, Banjo.

## Four quick recipes (starting points)

1. **Tune a guitar (standard or down-tuned).** Put Tuner first on your guitar input track and load **Instruments > Guitar standard** (or **Guitar drop D** / **Guitar DADGAD**). Pluck one open string cleanly near the neck pickup and let it ring until the pitch settles; tune up from slightly flat until the needle centres green (`within ±5 cents`) and the string box turns green. For E♭ or D standard tuning, open the rail and set **Transpose** to `-1` or `-2`.
2. **Tune a 4-string bass cleanly (including low E0).** Load **Instruments > Bass 4-string**. Tune `A0`, `D1`, and `G1` normally on the open strings. Because open low `E0` (`41.2 Hz`) sits slightly below Tuner's `50 Hz` fundamental floor, lightly touch the string right over the **12th fret** to ring the `E1` harmonic (`82.4 Hz`) — switch **Tuning** to **Chromatic** (or set **Transpose** to `+12` in **Bass (EADG)** mode so the string strip shows `E1 A1 D2 G2`) and tune until `E1` locks dead green.
3. **Check a kick tail, 808, or synth bass against your song's key.** Drop Tuner on your [Kick Designer](kick-designer.md), [Sub](sub.md), or [Psy Bass](psy-bass.md) track using **Standard > Chromatic A440**. Hold a sustained note (or solo the kick's sub body above `50 Hz`) and watch both the **note name** and **`PITCH HISTORY (cents)`**: you can see the pitch sweep down at the attack and settle onto the root note — adjust the instrument's tuning or pitch envelope until the flat tail sits cleanly on `0 cents` of your key.
4. **Check vocal pitch stability or vintage-synth drift.** Drop Tuner on a dry vocal take or analog-style synth lead in **Chromatic A440** and watch **`PITCH HISTORY (cents)`** during long held notes. Even waves centred on the midline mean healthy vibrato; a line drifting steadily above or below the midline shows where a synth oscillator is slightly detuned or where a vocal phrase runs flat or sharp (follow with [Pitch Correction](pitch-correction.md) if you want gentle automatic tightening).

## If it does not read cleanly
- **The needle jumps around or stays silent on a chord, drum loop, or distorted guitar:** Tuner tracks one clear fundamental pitch at a time (`50–1500 Hz`, louder than roughly `−48 dBFS`). Move Tuner **before** distortion, reverb, chorus, or delay, mute other harmonics or strings, and play one sustained note.
- **Open low E0 (`41.2 Hz`) on a bass guitar does not lock or reads an octave high:** the pitch detector's lower limit is `50 Hz` (around **G0**). Pluck the **12th-fret harmonic** (`E1`, `82.4 Hz`) in **Chromatic** mode, or set **Transpose** to `+12` in **Bass (EADG)** mode so the four string targets read `E1 A1 D2 G2`.
- **Changing Transpose in Chromatic mode does not shift the note name (or nudges cents slightly):** **Transpose** is designed to shift the string targets in **Instrument** modes; in **Chromatic** mode, whole semitones cancel out of the displayed note name, and stopping the dial partway between whole numbers can add a slight fractional cents offset even though the dial label rounds to a whole number. Double-click **Transpose** to reset it to `0` in Chromatic mode, and use exact whole numbers when transposing an instrument tuning.
- **I cannot find the A reference handle on the semicircle gauge:** look along the **bottom-right edge** right next to the `A = 440 Hz` label and drag that cyan dot left or right, or click the **eye** button (or hover the bottom dock) to use the **A reference** dial.
- **The last note stays on screen (dimmed) after I stop playing:** **Hold last note** is checked by default so you can still read a fading note after release (the gauge dims grey after `1.5 seconds`). Untick **Hold last note** in the toolbar if you prefer the display to clear immediately on silence.
