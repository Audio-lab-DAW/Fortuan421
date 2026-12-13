# MIDI Toolkit: a plain-language guide

MIDI Toolkit is Fortuan's **all-in-one MIDI transformer** for instrument tracks. Drop it on a track with a MIDI clip and you can **lock notes to any scale** (or follow the song's **Project key** automatically), **transpose** by up to four octaves, keep pitches inside a playable **note range**, add up to **two scale-aware harmony voices**, **compress, expand, fix, or randomise velocity**, **humanise** timing and note lengths, thin out patterns with **Probability**, and generate tempo-synced **MIDI note echoes** that climb or fall in pitch. MIDI Toolkit has **zero audio latency**, passes audio untouched, runs identically note-for-note in both **421Thalamus** and the **web engine**, and sits under **MIDI** in the Effects Browser and Mixer `＋ Add effect` menu.

*(Want a 16-step rhythmic arpeggio? Use [Arpeggiator](arpeggiator.md). Want one-finger chords with up to 16 voices and upward strum on live keyboard input? Use [Chord](chord.md). Want physics-driven bouncing note patterns? Use [Bouncy Notes](bouncy-notes.md).)*

(Source of every name, range, scale, formula, and preset below: `SCL`, `SCN`, `ROOTS`, `inScale`, `quant`, `mup`, `ftKeyTk`, `MFXRUN.mutil`, `ND('mutil')`, `FXSPEC.mutil`, `SDIV`, `mfxNotes`, `nbMfx`, `DVSTART.mutil`, and `FXCAT` in `index.html`, plus `al::midi::Pass` in `native/engine/core/dev_midi.h`. The recipes are starting points to judge by ear.)

## The idea in one minute
1. **Add MIDI Toolkit to an instrument track with a MIDI clip:**
   - Click **＋ Add effect** → **MIDI** → **MIDI Toolkit** (in the Devices panel or Mixer).
   - A new MIDI Toolkit opens **unfolded** (parameter rail visible) on **Scale > Lock to C minor** (`Scale: Minor`, `Root: C`). Every out-of-key note in your clip immediately snaps to the nearest note in C minor — watch the **6-octave keyboard** light up in **blue** (in scale), **purple** (incoming clip notes), and **yellow** (outgoing notes).
2. **Follow your song's key — or pick any of 15 scales:**
   - Set **Scale** to **Project key (follows the song)** and MIDI Toolkit automatically tracks the song key you set in the Piano Roll, Settings, or Push 1 — change the song's key once and every locked track follows.
   - Or pick a fixed scale (**Major**, **Minor**, **Dorian**, **Phrygian**, **Phrygian dominant**, **Pentatonic minor**, **Hungarian minor**, etc.) and drag the **blue triangle** above the keyboard (or slide **Root**) to choose the root note.
3. **Layer feel, harmony, and MIDI echoes in one card:**
   - Turn **Harmony 1** (`+7` for a fifth, `+4` for a scale third) and **Harmony 2** (`+12` for an octave) to turn single-note lines into scale-locked chords or thick stacks.
   - Add `6–15 ms` of **Humanize** and `6–12` of **Vel random** to take the mechanical edge off programmed clips, or turn **Echo repeats** to `3` with **Echo time** `1/8 dotted` for rhythmic note-based synth delays that retrigger the instrument's envelopes on every repeat.

Tips:
- **Acts on MIDI clips:** like [Arpeggiator](arpeggiator.md) and [Bouncy Notes](bouncy-notes.md), MIDI Toolkit transforms notes inside **MIDI clips** (in both 421Thalamus and the web engine). Keys played live on your computer keyboard or MIDI controller go straight to the instrument.
- **Repeatable randomness:** **Probability**, **Humanize**, **Length random**, and **Vel random** use a fixed seed per clip, so a groove that sounds great in playback renders the exact same notes every time you play or export.
- **Signal order inside MIDI Toolkit:** each clip note passes through the stages in this order: **Probability** → **Transpose** → **Scale lock** → **Harmony 1 & 2** *(also snapped to the scale)* → **Range limit** (`Low`/`High` + `Out of range`) → **Velocity shaper** → **Strum & Humanize** → **MIDI Echo**.
- **Chaining with other MIDI effects:** MIDI Toolkit, [Arpeggiator](arpeggiator.md), and [Bouncy Notes](bouncy-notes.md) run **left to right** in the order their cards appear on the track. Put MIDI Toolkit *after* [Arpeggiator](arpeggiator.md) to lock transposed arp steps to a scale or add probability and humanisation; put it *before* Arpeggiator to feed scale-locked harmony chords into the arpeggio. If [Chord](chord.md) is also on the track, Chord expands each resulting note right before the instrument.
- **Stays active with `FX off` and `Freeze`:** bypassing track audio effects (**FX off**) keeps MIDI Toolkit running, and **Freeze → Without effects** bakes its transformed notes into the frozen audio while keeping audio effects live.

## What each control does, in sound terms

### Header & toolbar
- **On / off (`⏻`):** bypasses MIDI Toolkit cleanly so original clip notes pass straight through.
- **Preset menu:** loads any of the **33 built-in presets** across five groups (**Scale**, **Transpose and harmony**, **Feel**, **Echo**, **Psytrance**).
- **Params (`eye`):** shows or hides the parameter rail (starts **open**).
- **Remove (`✕`):** removes MIDI Toolkit from the track.
- **Scale** *(default **Minor** on a new device)*: chooses which notes are allowed (**17 options**):
  - **No scale (off)** — passes all chromatic pitches untouched.
  - **Project key (follows the song)** — tracks the song's key (`S.prKey`, set in Piano Roll, Settings, or Push 1: *none*, *major*, *minor*, *harmonic minor*, *dorian*, *minor pentatonic*, or *major pentatonic*).
  - **15 built-in scales:** *Major*, *Minor* (natural minor), *Dorian*, *Phrygian*, *Lydian*, *Mixolydian*, *Harmonic minor*, *Melodic minor*, *Pentatonic major*, *Pentatonic minor*, *Blues*, *Whole tone*, *Diminished* (8-note whole-half), *Phrygian dominant*, and *Hungarian minor*.
  - Out-of-scale notes snap to the nearest in-scale pitch (if two scale notes are equally close, MIDI Toolkit snaps **downward**).
- **Out of range** *(default **Fold octaves**)*: decides what happens to notes below **Low limit** or above **High limit**:
  - **Fold octaves** — shifts out-of-range notes up or down by whole octaves (`±12 st`) until they fit inside the window (drops a note only if the window is narrower than one octave and no octave lands inside).
  - **Clamp** — pulls any low note up to **Low limit** and any high note down to **High limit**.
  - **Drop** — mutes notes outside the range completely (handy for keyboard splits across two synth tracks).
- **Echo time** *(default **`1/8`**)*: tempo-synced spacing between MIDI echo repeats — **`1/16`**, **`1/16 dotted`**, **`1/8 triplet`**, **`1/8`**, **`1/8 dotted`**, **`1/4 triplet`**, **`1/4`**, **`1/4 dotted`**, or **`1/2`**.

### Interactive display (`560 px`)
- **6-octave keyboard (`C1–B6`, MIDI `24–95`):**
  - **Blue keys** highlight notes inside the active scale; **purple keys** show live incoming clip notes; **yellow keys** show live outgoing transformed notes; **dark dimmed keys** sit outside `Low limit`–`High limit`.
  - **Blue triangle above `C4–B4` (`Root note`):** drag sideways to set the scale root (`C` to `B`) for fixed scales.
  - **Two red dots below the keyboard (`Low limit` & `High limit`):** drag sideways along `C1–C7` to narrow the playable range (use the **Low limit** / **High limit** knobs to reach notes below `C1` or above `C7`).
  - **Top-right status line:** shows the active scale and root (e.g. `C Minor`) plus quick tags whenever Transpose, Harmony, Probability, Humanize, or Strum is active.
- **Velocity box (`VELOCITY IN → OUT`, bottom left):**
  - Displays the blue input-to-output velocity curve with white dots plotting live incoming notes. Drag the **blue dot** vertically to lift or lower **Vel offset** (`−64` to `+64`); use the **Vel compress** knob to tilt the slope.
- **Echo box (`ECHO TAPS`, bottom right):**
  - Displays the original note (purple bar) followed by each decaying MIDI echo tap (yellow bars). Drag the **yellow dot** vertically to adjust **Echo decay** (`10–100 %`); use the **Echo repeats** knob to raise the repeat count up to `8`.

### Pitch, scale & range controls
- **Transpose** *(knob, `−48` to `+48` semitones, default `0`)*: shifts every incoming note up or down by up to 4 octaves *before* scale lock and range folding.
- **Root** *(slider, `0` to `11` = `C` to `B`, default `0` = `C`)*: chooses the tonic note of the active fixed scale (ignored while **Scale** is set to **Project key**).
- **Low limit** *(knob, `0` to `127` / `C−1` to `G9`, default `0`)* & **High limit** *(knob, `0` to `127`, default `127`)*: sets the lowest and highest MIDI pitches allowed through by **Out of range**. Keep **Low limit** at or below **High limit**.

### Harmony & strum controls
- **Harmony 1** *(knob, `−24` to `+24` semitones, default `0` = off)* & **Harmony 2** *(knob, `−24` to `+24` semitones, default `0` = off)*: each adds an extra voice at that semitone interval from the transposed note. When **Scale** is active, each harmony voice snaps into the scale — so setting `Scale: Minor` with `Harmony 1: +4` and `Harmony 2: +7` automatically builds in-key minor and major triads as your melody moves!
- **Strum** *(knob, `0` to `200 ms`, default `0 ms`)*: rolls MIDI Toolkit's harmony voices by delaying **Harmony 1** by `1 × Strum` ms and **Harmony 2** by `2 × Strum` ms after the root note. *(Needs at least one non-zero Harmony voice; it does not stagger separate notes already written together in a clip.)*

### Velocity controls
- **Vel compress** *(knob, `−100` to `+100 %`, default `0 %`)*: reshapes dynamics around a medium pivot (velocity `~76`). Positive values pull soft and loud hits closer together (`+100 %` evens everything to `76`); negative values exaggerate soft-to-loud contrast. *(Ignored while **Fixed vel** is above `0`.)*
- **Vel offset** *(knob, `−64` to `+64`, default `0`)*: shifts every note's velocity uniformly louder or softer afterwards.
- **Fixed vel** *(slider, `0` to `127`, default `0` = off)*: when set above `0`, locks every incoming note to that exact velocity (still followed by **Vel offset** and **Vel random**).
- **Vel random** *(slider, `0` to `64`, default `0`)*: adds repeatable random `±` velocity jitter to each note (and each harmony voice) so repetitive 16ths breathe naturally.

### Humanize & probability controls
- **Humanize** *(knob, `0` to `60 ms`, default `0 ms`)*: nudges each note's start time slightly early or late by up to `±Humanize` ms (never earlier than beat `0`). Around `5–12 ms` adds gentle live feel; `18–35 ms` gives a loose, unquantised pocket.
- **Length random** *(slider, `0` to `50 %`, default `0 %`)*: randomly shortens or extends each note's duration by up to `±Length random %` (minimum `0.02` beats).
- **Probability** *(knob, `0` to `100 %`, default `100 %`)*: chance that each clip note plays (along with its harmonies and echoes). Drop to `60–80 %` on busy 16th-note percussion, hi-hats, or acid lines for evolving grooves that still repeat identically on playback.

### MIDI echo controls
- **Echo repeats** *(knob, `0` to `8`, default `0` = off)*: adds `1` to `8` tempo-synced MIDI note copies after each note (and each harmony voice), retriggering the synth's filter and amp envelopes cleanly on every tap.
- **Echo decay** *(knob, `10` to `100 %`, default `60 %`)*: multiplies each echo's velocity by this percentage (`60–75 %` gives a musical fade; `100 %` keeps repeats at full volume). Repeats stop early if velocity drops below `4 %`. Each repeat plays at `80 %` of the source note's length.
- **Echo pitch step** *(slider, `−12` to `+12` semitones, default `0`)*: shifts each successive echo by this many semitones (`+12` climbs an octave per echo, `+7` rises in fifths, `−12` tumbles downward). Echo pitches clamp to `0–127` and are not re-snapped to the scale.

### Built-in presets (33)
- **Scale (7):** *Lock to C minor* (initial preset), *Lock to C major*, *A minor pentatonic*, *D dorian*, *Harmonic minor (A)*, *Blues (E)*, *Hungarian minor (D)*.
- **Transpose and harmony (7):** *Octave up* (`+12 st`), *Octave down* (`−12 st`), *Add fifth* (`H1 +7`), *Add octave* (`H1 +12`), *Scale triad (3rd and 5th)* (`C minor`, `H1 +4`, `H2 +7`), *Power chord and octave* (`H1 +7`, `H2 +12`), *Wide pad stack* (`H1 +12`, `H2 −12`).
- **Feel (9):** *Humanize light* (`8 ms`, `6 %` length, `±8` vel), *Humanize loose* (`22 ms`, `15 %` length, `±18` vel), *Strum chords* (`35 ms` — add `Harmony 1`/`2` to hear the roll), *Slow harp strum* (`90 ms` — add `Harmony 1`/`2`), *Probability 70 %*, *Sparse 40 %*, *Fixed velocity 100*, *Velocity compress* (`+60 %`), *Velocity expand* (`−60 %`).
- **Echo (6):** *Echo 1/8, 3 times*, *Dotted echo, 4 times* (`1/8 dotted`), *Tight echo 1/16*, *Rising echo (+12)*, *Echo up fifths* (`+7`), *Falling echo* (`5× 1/8 dotted`, `−12`).
- **Psytrance (4):** *E phrygian*, *Phrygian dominant (E)*, *Dotted 1/8 note echoes, E phrygian* (`3× 1/8 dotted`, `70 %` decay), *Bass first note softer* (`E phrygian`, `Vel compress +40 %`, `Vel random 6`).

## Three quick recipes (starting points)

1. **Instant psytrance dotted-eighth lead from sparse notes.** Drop MIDI Toolkit on a bright polyphonic lead or [Acid](acid.md) synth track, write just three or four short single notes per bar, and load **Psytrance > Dotted 1/8 note echoes, E phrygian** (`Scale: Phrygian`, `Root: E`, `Echo repeats: 3`, `Echo time: 1/8 dotted`, `Echo decay: 70 %`). Because the echoes are real MIDI notes instead of an audio delay, every repeat hits the synth's filter envelope cleanly and follows its velocity sensitivity. Try setting **Scale** to **Project key (follows the song)** if your track is in a different key.
2. **One-note melody turned into strummed in-key triads.** Put MIDI Toolkit on a warm polyphonic keys or pad track with a single-note melody clip. Load **Transpose and harmony > Scale triad (3rd and 5th)** (`H1: +4`, `H2: +7`), switch **Scale** to **Project key (follows the song)** (or your song's key), and raise **Strum** to `25–45 ms` with **Humanize** at `6 ms` and **Vel random** at `8`. Every melody note blooms into a natural, in-key chord rolled gently across its three voices.
3. **Humanised, evolving 16th-note percussion or rolling bass.** Add MIDI Toolkit to a programmed hi-hat, percussive synth, or [Psy Bass](psy-bass.md) track. Set **Scale** to **No scale (off)** (important on drum kits so drum pitches aren't remapped!), dial **Vel compress** to `+30 %`, **Vel random** to `10–16`, **Humanize** to `6–12 ms`, and **Length random** to `10 %`. For hypnotic minimal grooves or top-loop ear candy, pull **Probability** down to `70–85 %` so occasional hits drop out tastefully.

## If it does not sound right
- **I play keys on my keyboard and nothing changes:** MIDI Toolkit transforms **MIDI clips**, not live keyboard input. Record or draw notes in a MIDI clip and press **Play** (on an Ableton Push 1, use the Push's **Scale** button for live scale locking).
- **My drum kit plays the wrong sounds after adding MIDI Toolkit:** a new MIDI Toolkit starts on **Scale > Lock to C minor**, which snaps drum MIDI notes onto the nearest C-minor key! Always switch **Scale** to **No scale (off)** when using MIDI Toolkit for humanisation, velocity shaping, probability, or MIDI echo on a Drum kit or Sampler.
- **The *Strum chords* or *Slow harp strum* preset didn't strum my chord clip:** MIDI Toolkit's **Strum** staggers its own **Harmony 1** and **Harmony 2** voices, not separate notes already written at the same beat in a clip. Either dial in **Harmony 1** / **Harmony 2** (with single notes in your clip), or use [Chord](chord.md) with its **Strum** knob for full multi-note chord strumming.
- **Dragging the blue velocity dot or yellow echo dot won't compress velocity or raise echoes past `1`:** use the **Vel compress** knob (below the display) to change the curve slope and the **Echo repeats** knob to raise repeats up to `8`; the canvas velocity dot adjusts **Vel offset** vertically and the canvas echo dot adjusts **Echo decay** vertically.
- **No notes play after adjusting `Low limit` / `High limit`:** check that **Low limit** isn't set higher than **High limit**, and remember that **Out of range: Drop** silences everything outside the highlighted keyboard window (switch to **Fold octaves** to wrap notes back inside instead).
- **Changing the `Root` slider or dragging the blue triangle did nothing:** check the **Scale** dropdown — when set to **Project key (follows the song)**, the root always comes from your song's key (change it in the Piano Roll, Settings, or Push 1). Switch **Scale** to a specific scale if you want a separate local root.
