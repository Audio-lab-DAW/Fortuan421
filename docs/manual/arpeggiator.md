# Arpeggiator: a plain-language guide

Arpeggiator is Fortuan's **step-sequenced MIDI arpeggiator**. Drop it on an instrument track, write a held chord or even a single long note in a MIDI clip, and Arpeggiator turns it into a tempo-synced melodic or rhythmic pattern. You can choose from **12 note-ordering styles**, **10 synced step rates** (`1/32` to `1/2`), **1 to 4 octaves**, **Gate** (`5–200 %`), and **Swing** (`0–75 %`), then sculpt the groove directly on its **16-step velocity and transpose editor** — complete with adjustable pattern length (`1–16` steps), **6 one-click pattern tools**, a live input/output keyboard, and **29 built-in presets**. Arpeggiator has **zero audio latency**, passes audio untouched, runs identically note-for-note in both **421Thalamus** and the **web engine**, and sits under **MIDI** in the Effects Browser and Mixer `＋ Add effect` menu.

*(Want to turn single notes into full block or strummed chords? Use [Chord](chord.md). Want live arpeggiation while holding pads on an Ableton Push 1? Press the Push's hardware **Repeat** button. Want scale locking, humanisation, probability, or MIDI echoes? Use [MIDI Toolkit](midi-toolkit.md). Want bouncing physics-driven note patterns? Use [Bouncy Notes](bouncy-notes.md).)*

(Source of every name, range, style, rate, formula, and preset below: `ND('arp')`, `ARS`, `arSteps`, `arp0`, `arSeq`, `MFXRUN.arp`, `arPush`, `SDIV`, `FXSPEC.arp`, `ARPST`, `mfxNotes`, `nbMfx`, `DVSTART.arp`, and `FXCAT` in `index.html`, plus `al::midi::Pass` in `native/engine/core/dev_midi.h`. The recipes are starting points to judge by ear.)

## In Fortuan (the native app, from 1.851)
- The four small signs beside the picture change the whole row at once: **Earlier** and **Later** move it one step along (what leaves at one end comes back at the other), **Random** makes another one, **Reset** makes every step play the note itself. A right-click on the picture lists the same by name. Each is one step to undo.
- Only the steps inside the **Pattern length** move round.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Add Arpeggiator to an instrument track with a MIDI clip:**
   - Click **＋ Add effect** → **MIDI** → **Arpeggiator** (in the Devices panel or Mixer).
   - A new Arpeggiator starts **compact** (parameter rail closed — hover the bottom edge for the quick dock or click **Params** / the eye to open the full rail) on **Classic > Up 1/16** (`Up`, `1/16`, `1` octave, `80 %` gate, `0 %` swing, `16` steps).
   - Draw a held chord (or a single long note) in a MIDI clip and press **Play**: the chord breaks into steady 16th notes climbing from lowest to highest.
2. **Shape the pattern right on the display:**
   - **Velocity (top purple bars):** drag any step's purple dot up or down to accent or soften that step, pull it to the bottom to mute the step, or **click** a dot without dragging to toggle it between **off** and **`80 %`**.
   - **Transpose (middle gold dots):** drag any step's gold dot up or down to shift that individual step by up to **`±24` semitones** (great for octave bass bounces and fifth jumps).
   - **Pattern length (blue dot under the step numbers):** drag left or right to loop anywhere from `1` to `16` steps — try `12` steps for triplets or `3`, `6`, or `7` steps for evolving cross-rhythms against `4/4`.
3. **Dial in movement with Style, Rate, Octaves, Gate, and Swing:**
   - Switch **Style** to **Up-down**, **Converge**, **Chord** (for rhythmic chord chops), or **Thumb up** / **Pinky up** (for pedal-tone bass and lead riffs).
   - Shorten **Gate** (`35–60 %`) for punchy trance plucks and rolling bass, or push it past `100 %` (`120–160 %`) so notes overlap into smooth legato glides and shimmering harp cascades.

Tips:
- **Clips and live keys:** Arpeggiator plays from **MIDI clips** and from keys you hold live on your computer keyboard, a MIDI keyboard or Push. With the song stopped the pattern starts at your first key; while it plays, the steps follow the song's beat.
- **One held note is enough:** you don't need a multi-note chord to use Arpeggiator. Drop a single 4-bar note on a bass or lead track, then use the **Transpose** lane (`0`, `+7`, `+12`), **Octaves**, and muted steps to build rolling basslines, acid sequences, and trance hooks.
- **How new chords reset the pattern:** whenever the set of held notes in your clip changes (or after a silence), the **note-ordering** sequence restarts from its first note, while the **16-step velocity and transpose lane** stays locked to the clip's step grid so your accents stay tight with the beat.
- **Chaining with other MIDI effects:** **Arpeggiator**, [MIDI Toolkit](midi-toolkit.md), and [Bouncy Notes](bouncy-notes.md) run **left to right** in the order they appear on the track. Put [MIDI Toolkit](midi-toolkit.md) *after* Arpeggiator to lock transposed steps to a scale or add probability and humanisation; put it *before* Arpeggiator to feed scale chords into the arpeggio. If **[Chord](chord.md)** is also on the track, Chord expands each arpeggiated step into a full chord right before the instrument.
- **Stays active with `FX off` and `Freeze`:** bypassing track audio effects (**FX off**) keeps Arpeggiator running, and **Freeze → Without effects** bakes the arpeggio directly into the frozen audio while leaving audio effects live.

## In the app (the steps in the picture)
- The 16 bars are how loud each step plays. **Drag over the bars** to draw them; at the bottom a step is silent.
- The number under a bar is that step's transpose. **Drag it up or down** (up to 24 semitones), **double-click** it for 0.
- **Over the bars** stand the notes they make from a held C major chord: which one comes when, how long, how loud. So you see what a **Style** does before you play.
- **Drag the dot at the end of the steps** for the **Pattern length**, the end of the first note for the **Gate**, the yellow dot under the notes for the **Swing**, and the blue dot at the right up or down for the **Octaves**.
- **Style** and **Rate** are the two buttons beside the picture. Every preset brings its own steps.
- The controls below describe the same settings as they looked in the earlier web version.

## What each control does, in sound terms

### Header & toolbar
- **On / off (`⏻`):** bypasses Arpeggiator so the original held clip notes play straight through.
- **Preset menu:** loads any of the **29 built-in presets** across five groups (**Classic**, **Rhythmic**, **Bass and lead**, **Pads and chords**, **Psytrance**).
- **Params (`eye`):** opens or closes the parameter rail (`Octaves`, `Gate`, `Swing`, `Pattern length`). When closed, hovering the bottom edge of the display reveals the quick dock.
- **Remove (`✕`):** removes Arpeggiator from the track.
- **Style** *(default **Up**)*: chooses the order in which held notes (and their octave copies) are stepped through:
  - **Up** — lowest note to highest, repeating from the bottom.
  - **Down** — highest note to lowest, repeating from the top.
  - **Up-down** — climbs up and comes back down, repeating the highest and lowest notes at each turnaround (`1-2-3-3-2-1`).
  - **Down-up** — falls down then climbs back up, repeating the lowest and highest notes at each turnaround (`3-2-1-1-2-3`).
  - **Up-down (no repeat)** — smooth pendulum bounce without doubling the top or bottom note (`1-2-3-2`).
  - **Converge** — alternates outside-in from the lowest and highest notes toward the middle (`1-N-2-(N−1)…`).
  - **Diverge** — opens outward from the middle notes to the outer extremes.
  - **Random** — shuffles the held notes (and octave copies) on each step using a fixed seed per clip, so the random pattern sounds lively yet stays **repeatable** on every playback and export.
  - **As played** — steps through the notes in the order their start times appear in the clip, repeating that exact order in each extra octave.
  - **Chord** — retriggers **all held notes together** on every active step, shaped by the velocity, transpose, rate, gate, and swing controls (great for rhythmic chord stabs and chops; **Octaves** is not added in Chord style).
  - **Thumb up** — alternates the **lowest** held note with each higher note in turn (`1-2-1-3-1-4…`) for pedal-tone riffs and driving basslines.
  - **Pinky up** — alternates each lower note with the **highest** held note (`1-N-2-N-3-N…`) for sparkling top-pedal melodies and rolling psy grooves.
- **Rate** *(default **`1/16`**)*: tempo-synced length of each step — **`1/32`**, **`1/16`**, **`1/16 dotted`**, **`1/8 triplet`**, **`1/8`**, **`1/8 dotted`**, **`1/4 triplet`**, **`1/4`**, **`1/4 dotted`**, or **`1/2`**.

### Six pattern buttons (toolbar)
- **Random pattern:** generates a fresh 16-step groove (~20 % chance of muting a step; ~35 % chance of transposing a step to `−12`, `0`, `+7`, or `+12` semitones).
- **Reset pattern:** resets all 16 steps to `80 %` velocity and `0 st` transpose.
- **Accent 1-3-5:** sets every fourth step (`1, 5, 9, 13`) to `100 %` velocity and the rest to `55 %`, keeping your existing transpositions.
- **Shift ◀:** rotates the 16-step velocity and transpose pattern one step to the left (wrapping step 1 to step 16).
- **Shift ▶:** rotates the 16-step velocity and transpose pattern one step to the right (wrapping step 16 to step 1).
- **Octave jumps:** alternates `0 st` on odd steps and `+12 st` on even steps across all 16 steps, keeping your existing velocities.

### Interactive 16-step display & live keyboard
- **Velocity lane (top half, purple bars & dots):**
  - Drag a dot vertically to set step velocity from **`5 %` to `100 %`** (in `5 %` steps), or drag all the way to the bottom (`< 4 %`) to turn the step **off**.
  - **Click** a dot without dragging to quickly toggle that step between **off** and **`80 %`**.
  - Muted steps leave a rest while still advancing the note-order counter. Active step velocities scale the held clip note's velocity smoothly (with a subtle `+5 %` accent push above `90 %`).
  - Steps past **Pattern length** dim to grey so you can see the active loop at a glance.
- **Transpose lane (middle, gold stems & dots):**
  - Drag any step's gold dot vertically to transpose that step from **`−24` to `+24` semitones** (`±2` octaves). Faint horizontal guides mark **`+12 st`** and **`−12 st`**; dragging past the guides reaches the second octave up or down.
- **Pattern length handle (blue dot below the step numbers):**
  - Drag sideways between steps **`1` and `16`** to change where the velocity/transpose loop wraps.
- **Live keyboard strip (bottom):**
  - Auto-ranges around your clip's pitches (at least 3 octaves, `C3–C6`). During playback, **purple** keys show the clip's held input notes (`● held notes`) and **gold** keys show the arpeggiated notes going to the instrument (`● arp output`).

### Main knobs (4)
- **Octaves** (`1` to `4`, default `1`): adds `0` to `3` extra octave copies above the held notes before stepping through them (used by every style except **Chord**).
- **Gate** (`5` to `200 %`, default `80 %`): sets each generated note's length as a percentage of one step (minimum `0.02` beats).
  - **`15–55 %`** — crisp, tight plucks, rolling psy bass, and staccato synth chops.
  - **`70–95 %`** — classic balanced arpeggio separation.
  - **`100 %`** — notes meet end-to-end with no gap.
  - **`105–200 %`** — overlapping notes that trigger legato/glide on monophonic synths (like [Acid](acid.md)) or create ringing harp and pad cascades on polyphonic synths.
- **Swing** (`0` to `75 %`, default `0 %`): pushes every even-numbered step (`2, 4, 6, …`) slightly later in time, up to `37.5 %` of a step. Around **`30–50 %`** adds a lively house/acid groove; **`67 %`** gives an exact `2:1` triplet swing feel.
- **Pattern length** (`1` to `16`, default `16`): sets how many steps of the velocity and transpose lanes play before looping back to step `1` (mirrors the blue handle on the display).

### Built-in presets (29)
- **Classic (8):** *Up 1/16* (initial preset), *Up 1/8*, *Up-down 1/16*, *Down 1/16*, *Converge*, *Diverge*, *Random 1/16*, *Triplet roll 1/8T* (`12`-step `1/8 triplet`).
- **Rhythmic (7):** *Trance pluck 1/16*, *Offbeat stabs 1/8* (Chord style on offbeats), *Gallop*, *Syncopated 3-3-2*, *Pumping 1/16*, *Swung 1/16* (`40 %` swing), *Shuffle 1/8* (`55 %` swing).
- **Bass and lead (5):** *Rolling bass 1/16* (Thumb up with `+12 st` every 4th step), *Octave bounce*, *Sub pulse 1/8*, *Acid 16* (swung `1/16` with `+12` and `+7` jumps), *Lead run 1/32* (3-octave `1/32` Up-down).
- **Pads and chords (5):** *Pad shimmer 1/8* (3 octaves, `140 %` overlapping gate), *Chord chop 1/4*, *Chord stabs 1/8*, *Harp cascade 1/16* (3 octaves, `160 %` overlapping gate), *Bells, as played* (`As played`, `120 %` gate, `+12 st` sparkle).
- **Psytrance (4):** *Psy gallop bass* (Pinky up with 6-step accent and `+12 st` jump), *Goa 3/16 accents, falling* (3-octave Down `1/16` with 3-step cross-rhythm accents and `35 %` gate), *Rolling bass off the kick* (K-B-B-B velocity contour with `+12 st` on step 4), *Full-on lead run 1/16* (2-octave Up-down with every 4th step accented).

## Three quick recipes (starting points)

1. **Psytrance K-B-B-B rolling bass from one long note.** Drop Arpeggiator on a [Psy Bass](psy-bass.md) or tight monophonic saw bass track, draw a single 4-bar note on `F1` or `E1`, and load **Psytrance > Rolling bass off the kick** (`Up`, `1/16`, `1` oct, `45 %` gate). If you want the downbeat completely silent under the kick instead of soft (`25 %`), click step `1`, `5`, `9`, and `13`'s purple velocity dots to turn them **off** (or set **Pattern length** to `4` and turn only step `1` off — all four beats follow automatically!).
2. **Hypnotic Goa / trance 3-against-4 pluck hook.** Put Arpeggiator on a bright pluck or [Acid](acid.md) lead track with a 3-note minor chord held for 2 bars. Pick **Psytrance > Goa 3/16 accents, falling** (or **Rhythmic > Trance pluck 1/16**), drag the blue **Pattern length** dot to **`6`** or **`9`** steps so the accents shift across the barline, and set **Gate** around `40–55 %`. Follow with dotted-eighth [Echo delay](echo-delay.md) or [Timeless delay](timeless-delay.md) to fill the spaces.
3. **Lush overlapping harp / pad shimmer.** Add Arpeggiator to a warm polyphonic pad, bell, or pluck synth and hold slow 2-bar chords in a clip. Choose **Pads and chords > Pad shimmer 1/8** or **Harp cascade 1/16** (`Octaves` `3`, **Gate** `140–160 %`). Because the gate exceeds `100 %`, each note rings into the next like a held sustain pedal. Follow with [Space reverb](space-reverb.md) or [Blur](blur.md) for wide cinematic atmosphere.

## If it does not sound right
- **I play keys on my keyboard and hear plain chords, not an arpeggio:** check that Arpeggiator is on (`⏻`) and sits on the track you are playing.
- **Nothing plays even though my clip has notes:** check that the purple **Velocity** bars aren't all pulled down to **off**, that the clip notes are long enough to cover at least one step at your chosen **Rate** (a tiny 1/32 note at beat `0.1` can sit between `1/8` steps), and that Arpeggiator is on (`⏻`) on an **instrument track**.
- **Changing `Octaves` does nothing:** check **Style** — **Chord** style intentionally retriggers your exact held chord voicing on each step without adding extra octaves. Switch to **Up**, **Up-down**, or any other style (or use the **Transpose** lane) to span multiple octaves.
- **Clicking a pattern button (`Random pattern`, `Shift ◀`, etc.) didn't undo with `⌘Z`:** pattern toolbar buttons edit the 16 steps directly in place. Use **Reset pattern** or re-select your preset to start fresh (and note that in 421Thalamus it can take up to a second for a toolbar-button change to sync if you don't also nudge a knob or dot).
