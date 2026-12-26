# Grid: a plain-language guide

Grid is Fortuan's **modular cable synthesizer**: a virtual patchbay where you wire together any combination of **41 colour-coded modules** — oscillators, filters, wavefolders, ring modulators, envelopes, LFOs, math utilities, and stereo effects — to build custom leads, 303 acid lines, Karplus-Strong plucked strings, classic string machines, drum voices, and generative sci-fi FX from scratch. It includes **66 ready-to-play patches** across 8 categories, runs with **16-voice polyphony** in both **421Thalamus** and the **web engine**, and lives under **Modular** in the **Instruments** browser.

*(For a fast fixed-layout synth, see [Plant](plant.md), [Wavetable](wavetable.md), [FM6](fm6.md), [Acid](acid.md), or [Sub](sub.md); for dedicated physical strings and bells, see [Filament](filament.md), [Resonant Matter](resonant-matter.md), and [Percussion](percussion.md).)*

(Source of every module name, category, colour, port, range, default, interaction, engine detail, and preset below: `GM`, `GCAT`, `GSZ`, `PLAB`, `PCOL`, `GPX`, `GCATS`, `GT`, `gridPatch`, `gridPlay`, `gridPlay2`, `gridDev`, `drawGrid`, `openGridWin`, `niGridInst`, and `PRESETS.grid` in `index.html`, plus `al::inst::Grid` in `native/instruments/grid.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Follow the cables from left to right.** Adding Grid loads **`Basic subtractive`**: an **`Oscillator`** (sawtooth) flows into a **`Filter`** (`LP`), into an **`Amp`**, and finally into **`Output`** — while an **`Envelope`** drives both the filter's `cut` jack and the amp's `cv` jack, and an unpatched **`LFO`** sits ready for you to connect.
2. **Drag cables between dots.** Pull from any **coloured output dot** on the right side of a module to a **ringed input dot** on the left side of another. Try dragging the unpatched **`LFO`** output into **`Filter → cut`** (or **`Oscillator → fm`**) to hear instant wobble or vibrato.
3. **Unplug by pulling from the input.** Grab a cable at its **input dot** and drop it on empty space to disconnect it, or drop it onto another input to re-route it.
4. **Open the Big Editor when building larger patches.** Click **`Editor`** in the top-left toolbar to pop Grid out into a large floating window (`Grid · <track>`). While it is open, the inline device strip turns into a live zoomed-out overview map.
5. **Click empty space to test your sound.** Every plain click on empty canvas space triggers a quick `C3` test note (and plugging in a cable auditions a note too) so you can hear each change right away.

## Navigating and patching the canvas

### Toolbar buttons
- **`Add` (`+`):** opens the multi-column picker showing all **42 modules**, grouped by category and colour. You can also **right-click empty space** anywhere on the canvas to drop a new module right at the cursor.
- **`Editor`:** opens or closes the large floating **Grid** window. While open, the small inline view becomes a live map showing the big window's viewport box.
- **`Fit`:** zooms and centres the view so every module in your patch fits comfortably on screen.
- **`+` / `−`:** smooth zoom in and zoom out (bottom-right on the inline canvas; top bar in the big window).
- **`?`:** hover or click to show the **"How the Grid works"** quick-reference card.

### Mouse & keyboard gestures
- **Patch a cable:** drag from a coloured **output dot** (right edge) to a ringed **input dot** (left edge). One output can feed as many inputs as you want; plugging a new cable into an already-occupied input replaces the old cable. Input rings are colour-coded by role: **yellow** = gate/trigger, **orange** = FM/pitch, **purple** = cutoff/morph/CV, **white** = audio/signal.
- **Unplug / re-route:** drag off an **input dot** onto empty space to unplug, or onto another input to move the cable.
- **Turn knobs & bars:** drag **up or down** on any knob or value bar (hold **`Shift`** for 4× fine adjustment). **Double-click** any knob or bar to reset it to its default.
- **Switch options:** **click** any waveform glyph (`Sin`/`Tri`/`Saw`/`Sqr`) or choice button (`LP`/`HP`/`BP`/`Nt`/`Pk`, `a`/`e`/`i`/`o`/`u`, `-1`/`-2`) to select it directly.
- **Move modules:** drag a module by its body. Modules snap cleanly to a half-grid step; hold **`Alt`** while dragging for free placement, and drag near the canvas edge to auto-pan.
- **Duplicate or delete:** **right-click** any module and choose **`Duplicate`** or **`Delete module`** (deleting also removes all cables attached to it).
- **Pan & zoom:** drag **empty space** (or scroll with two fingers / wheel; **`Shift`+scroll** pans sideways) to move around; hold **`⌘` / `Ctrl` and scroll** (or pinch on a trackpad) to zoom.
- **Test note:** **single-click empty space** (without dragging) to play a `C3` preview note.

## All 42 modules, grouped by colour

### I/O (gold) — 4 modules
- **`Note in`** (`out: gate`): outputs `1` while a MIDI key is held and `0` when released (smoothed over `2 ms` in 421Thalamus). Useful for gating an **`Amp`**, triggering through a **`Slew`** limiter for simple attack/release, or driving **`Filter`**/`Pan` directly.
- **`Velocity`** (`out: cv`): outputs the played note's MIDI velocity (`0` to `1`). Patch into **`Filter → cut`** or **`Morph osc → morph`** so harder notes sound brighter.
- **`Keytrack`** (`out: cv`): outputs a bipolar pitch signal centred at **`C3`** (higher notes positive, lower notes negative).
  - **`Amount`** (`0%` to `100%`, default `50%`): scales how strongly note pitch moves the destination (patch into **`Filter → cut`** so high notes open the filter cleanly).
- **`Output`** (`in: in`): sends the patch to your track's mixer channel (mono or stereo). Every playable patch needs at least one **`Output`** module wired up.
  - **`Level`** (`0%` to `100%`, default `60%`): main output trim of the patch.

### Oscillators (red) — 6 modules
- **`Oscillator`** (`in: fm`, `out: out`): core pitched tone generator.
  - **`Wave`** (`Sin`, `Tri`, `Saw`, `Sqr`; default `Saw`): basic waveform shape.
  - **`Pitch`** (`−24` to `+24 st`, default `0 st`): transposes the oscillator in semitones.
  - **`FM`** (`0%` to `100%`, default `30%`): depth of pitch/frequency modulation from the **`fm`** input (up to `±3×` the note's frequency — works for slow LFO vibrato, fast AD drum pitch drops, and audio-rate FM bells or bass).
- **`Sub osc`** (`out: out`): dedicated sub-bass oscillator locked one or two octaves below the played note.
  - **`Oct`** (`-1` or `-2`, default `-1`): one or two octaves down.
  - **`Wave`** (`Sin`, `Sqr`, `Tri`; default `Sin`): clean sine weight, hollow square, or gentle triangle.
- **`Morph osc`** (`ins: fm, morph`, `out: out`): continuously blends between a pure sine and a bright sawtooth.
  - **`Morph`** (`0%` to `100%`, default `40%`): `0%` = pure sine, `100%` = full saw; anything patched into **`morph`** adds live movement (try an **`Envelope`** or slow **`LFO`**).
  - **`Pitch`** (`−24` to `+24 st`, default `0 st`) and **`FM`** (`0%` to `100%`, default `0%`).
- **`Pulse`** (`in: fm`, `out: out`): band-limited variable-width pulse oscillator for Juno pads, hollow clavinets, arcade leads, and chiptune squares.
  - **`Width`** (`5%` to `95%`, default `25%`): `50%` is a classic hollow square; narrow values (`12.5%–25%`) sound thin, reedy, and nasal.
  - **`Pitch`** (`−24` to `+24 st`, default `0 st`) and **`FM`** (`0%` to `100%`, default `0%`).
- **`Supersaw`** (`out: out`): five detuned sawtooth waves stacked together for instant trance leads, 90s hoovers, reese basses, and lush pads.
  - **`Detune`** (`0` to `60 ct`, default `18 ct`): spread between the five saws — `12–20 ct` for warm pads, `30–58 ct` for thick leads and rave hoovers.
  - **`Pitch`** (`−24` to `+24 st`, default `0 st`).
- **`Noise`** (`out: out`): continuous full-spectrum white noise for snares, claps, hats, wind, risers, breathy flutes, and exciting **`Comb`** plucked strings.

### Filters (green) — 5 modules
- **`Filter`** (`ins: in, cut`, `out: out`): smooth 12 dB/oct multimode filter.
  - **`Type`** (`LP` low-pass, `HP` high-pass, `BP` band-pass, `Nt` notch, `Pk` peaking; default `LP`; *note: `Pk` currently sits at 0 dB gain and passes sound flat*).
  - **`Cutoff`** (`40 Hz` to `16000 Hz`, default `1200 Hz`): centre or corner frequency.
  - **`Reso`** (`0.1` to `20`, default `4`): resonance peak / sharpness at the cutoff.
  - **`Env`** (`0%` to `100%`, default `50%`): how strongly any modulator patched into **`cut`** (envelope, LFO, S&H, velocity, or keytrack) sweeps the cutoff (up to `±6× Cutoff`).
- **`Ladder 24`** (`ins: in, cut`, `out: out`): steep 24 dB/oct dual-stage low-pass filter for fat analog basses, squelchy acid lines, and warm dark pads.
  - **`Cutoff`** (`40 Hz` to `16000 Hz`, default `900 Hz`), **`Reso`** (`0.1` to `14`, default `3`), and **`Env`** (`0%` to `100%`, default `60%`).
- **`Type filter`** (`ins: in, cv`, `out: out`): one **`Type`** dial from low-pass over band and high-pass to notch, so the kind of filter itself can move. The control input moves the type and the cutoff, each by its own amount.
- **`Comb`** (`in: in`, `out: out`): pitch-tracked resonant feedback delay — feed a short burst of **`Noise`** (gated by an **`AD env`** and **`Amp`**) into **`Comb`** for instant Karplus-Strong acoustic guitars, harps, steel strings, and kotos.
  - **`Ratio`** (`0.5×` to `4×`, default `1×`): tunes the comb relative to the played note (`1×` = concert pitch, `0.5×` = octave down, `2×` = octave up).
  - **`Feedback`** (`0%` to `98%`, default `80%`): decay length of the ring (`94–98%` for sustained plucked strings).
  - **`Damp`** (`500 Hz` to `16000 Hz`, default `6000 Hz`): low-pass damping inside the loop — lower for warm nylon/wood, higher for bright steel.
- **`Formant`** (`in: in`, `out: out`): three parallel vocal band-pass resonances for ghostly choirs and talking dubstep basses.
  - **`Vowel`** (`a`, `e`, `i`, `o`, `u`; default `a`): picks the vowel shape.
  - **`Reso`** (`2` to `20`, default `8`): makes the vowel character subtle (`3–6`) or strongly vocal (`8–14`).

### Shapers (orange) — 4 modules
- **`Wavefolder`** (`in: in`, `out: out`): West-Coast sine wavefolder that folds hot peaks back inward — turns plain sine waves into complex, hollow, glassy, or snarling harmonics.
  - **`Amount`** (`0%` to `100%`, default `45%`): number and depth of folds.
- **`Drive`** (`in: in`, `out: out`): smooth auto-levelled `tanh` overdrive for warm bass grit, classic clavinet bite, and screaming leads.
  - **`Drive`** (`0%` to `100%`, default `40%`).
- **`Bitcrush`** (`in: in`, `out: out`): reduces amplitude resolution into jagged lo-fi steps for chiptune and arcade leads.
  - **`Bits`** (`2` to `12`, default `5`): lower values (`2–5`) sound crunchy and retro; higher values (`8–12`) add subtle digital sparkle.
- **`Ring mod`** (`in: in`, `out: out`): multiplies the input by a pitch-tracked sine wave, producing sum and difference metallic sidebands for bells, music boxes, glass mallets, and hi-hats.
  - **`Ratio`** (`0.25×` to `8×`, default `1.5×`): clean whole numbers (`2×`, `3×`) stay musical; fractional values (`1.48×`, `3.51×`) sound clangorous and glassy.

### Modulators (teal) — 4 modules
- **`Envelope`** (`out: cv`): full 4-stage ADSR contour with a live envelope diagram.
  - **`A`** (`0.001` to `3 s`, default `0.01 s`), **`D`** (`0.01` to `3 s`, default `0.3 s`), **`S`** (`0%` to `100%`, default `50%`), **`R`** (`0.01` to `4 s`, default `0.4 s`).
- **`AD env`** (`out: cv`): snappy one-shot Attack–Decay envelope that finishes its decay regardless of when you lift the key — ideal for plucks, mallets, 303 filter accents, and drum pitch/amp sweeps.
  - **`A`** (`0.001` to `2 s`, default `0.005 s`), **`D`** (`0.01` to `4 s`, default `0.4 s`).
- **`LFO`** (`out: cv`): bipolar cyclic modulator (`−1` to `+1`) for vibrato, wobble bass, swirling pans, and evolving pads.
  - **`Wave`** (`Sin`, `Tri`, `Saw`, `Sqr`; default `Sin`), **`Rate`** (`0.05 Hz` to `20 Hz`, default `3 Hz`).
- **`Sample & hold`** (`out: cv`): jumps to a new random value (`−1` to `+1`) at every beat of its clock for retro computer bleeps and random stepped filters.
  - **`Rate`** (`0.5 Hz` to `40 Hz`, default `8 Hz`).

### Math & routing (purple) — 4 modules
- **`Amp`** (`ins: in, cv`, `out: out`): voltage-controlled amplifier that shapes loudness (or scales any modulator) by the signal at **`cv`**. With nothing patched into **`cv`**, it passes audio straight through at unity gain.
- **`Mixer`** (`ins: a, b`, `out: out`): blends two audio or modulation signals together (`0.7×` trim to prevent clipping). Chain two mixers to blend three sources.
- **`Attenuvert`** (`in: in`, `out: out`): scales or flips any audio or CV signal.
  - **`Amount`** (`−1` to `+1`, default `0.5`): `0.5` halves a modulator's depth; negative values (`−1` to `0`) **invert** it (turning an upward envelope into a downward plunge, or flipping an LFO).
- **`Slew`** (`in: in`, `out: out`): rounds off abrupt jumps into smooth glides — patch after **`Sample & hold`** for drifting organic randomness, or after **`Note in`** for a simple gate envelope.
  - **`Time`** (`0.002` to `1 s`, default `0.08 s`): smoothing lag time.

### Effects (sky blue) — 4 modules
- **`Delay`** (`in: in`, `out: out`): stereo-capable echo line (`dry + echoes`).
  - **`Time`** (`0.01` to `1 s`, default `0.25 s`), **`Feedback`** (`0%` to `90%`, default `40%`).
- **`Chorus`** (`in: in`, `out: out`): warm modulated delay (`14 ms ± 6 ms`) for thick Juno pads and 70s string machines.
  - **`Rate`** (`0.05` to `5 Hz`, default `0.6 Hz`), **`Depth`** (`0%` to `100%`, default `40%`), **`Mix`** (`0%` to `100%`, default `50%`).
- **`Pan`** (`ins: in, cv`, `out: out`): equal-power stereo panner with CV control (creates stereo width out of mono oscillators).
  - **`Pan`** (`−1` left to `+1` right, default `0` centre), **`Env`** (`0%` to `100%`, default `50%` — how far a modulator at **`cv`** swings the pan).
- **`Reverb`** (`in: in`, `out: out`): lush stereo space (8-line feedback delay network in 421Thalamus; impulse reverb in the web engine).
  - **`Size`** (`0.3` to `6 s`, default `1.8 s`), **`Mix`** (`0%` to `100%`, default `35%`).

### Rosetta's sounds (pink) — 11 modules
The sound engines of [Rosetta](rosetta.md) as modules of their own. Each has one output, two dials, **`Pitch`** (`−24` to `+24 st`) and two inputs, **`1st`** and **`2nd`**: what you patch in there moves the first or the second dial, so an **`LFO`** or an **`Envelope`** can play them. Swarm, Arcade, Rain and Chord key take their notes from the song's key.
- **`Swarm`**: seven saws, close together or spread over the key. **`Wander`**: wander. **`Spread`**: from detuned to notes of the key.
- **`Bend`**: a sine that bends a sine, folded at the top. **`Bend`**: how much it bends. **`Tones`**: which overtones.
- **`Arcade`**: one pulse that runs through a chord, like an old game. **`Chord`**: chord and width. **`Speed`**: speed.
- **`Endless`**: rises or falls for ever and never arrives. **`Drift`**: falls, stands or rises. **`Octaves`**: how many octaves.
- **`Kick storm`**: every cycle of the note is a small kick drum. **`Land`**: where it lands. **`Fall`**: how far it falls.
- **`Dust loop`**: a tiny loop of noise that slowly becomes another. **`Bright`**: dull to bright. **`Change`**: how fast it changes.
- **`Modem`**: ones and zeros in a loop. **`Speed`**: speed of the bits. **`Bits`**: which row of bits.
- **`Rain`**: drops that fall on notes of the key. **`Dense`**: how dense. **`Drops`**: crackle, drops, bubbles.
- **`Chord key`**: four notes of the song's key from one. **`Wave`**: sine to square. **`Top`**: which note is on top.
- **`Reed`**: puffs of air through a small pipe. **`Mouth`**: mouth. **`Ring`**: how long each puff rings.
- **`Papel picado`**: a wave cut like the paper flags of a feast. **`Holes`**: how many holes. **`Turn`**: turning.

*(Engine note: in **421Thalamus**, Grid runs with **16-voice polyphony**, click-free `5 ms` knob glides on sounding notes, band-limited oscillators with through-zero FM, pitch-accurate **`Comb`** at all octaves, anti-aliased **`Wavefolder`** and **`Drive`**, every voice at twice the song's rate (four times with *High quality everywhere in this song*, once with *High quality off everywhere in this song*), spread-phase **`Supersaw`** starts, pitch-bend & mod-wheel support, and automatic **shared tail effects** — any **`Delay`**, **`Chorus`**, or **`Reverb`** placed at the end of a patch runs once for the whole instrument so echo and reverb tails ring smoothly past note-off at much lower CPU. Moving tiles on screen never interrupts audio.)*

## Built-in presets (80)

### Basics (2)
- **Basic subtractive** *(default)* — Classic saw → low-pass **`Filter`** → **`Amp`** with an **`Envelope`** and an unpatched **`LFO`** ready to explore (`C3–C5`).
- **Init: sine** — Bare minimum patch: one sine **`Oscillator`**, an **`Envelope`**, an **`Amp`**, and **`Output`** — the cleanest starting canvas.

### Lead (8)
- **Supersaw lead** — Detuned **`Supersaw`** through **`Ladder 24`**, **`Chorus`**, and **`Reverb`** for wide trance leads (`C4–C6`).
- **Hoover (Alpha Juno)** — Heavily detuned **`Supersaw`** (`58 ct`, `−12 st`) with **`Drive`**, LFO-swept **`Pan`**, and **`Reverb`** (`C3–C5`).
- **Square lead (Juno)** — Classic square wave through **`Ladder 24`** and **`Delay`** (`C4–C6`).
- **Vibrato flute** — Sine with gentle **`LFO`** vibrato mixed with soft filtered breath **`Noise`** (`C4–C6`).
- **FM brass lead** — Two FM oscillators with a slow attack swell (`C3–C5`).
- **Arcade lead** — Narrow **`Pulse`** crushed through **`Bitcrush`** and a short **`Delay`** (`C4–C6`).
- **Screaming lead** — Driven **`Supersaw`** pushed into a high-resonance filter (`C4–C6`).
- **Wavefolder lead** — Sine folded through **`Wavefolder`** for a bright, hollow West-Coast lead (`C4–C6`).

### Bass (10)
- **Reese bass** — Detuned **`Supersaw`** + sine **`Sub osc`** through an LFO-swept **`Ladder 24`** and **`Drive`** (`C1–C3`).
- **Acid 303** — Sawtooth an octave down into a resonant **`Ladder 24`** (`Reso 12`) snapped by an **`AD env`**, **`Drive`**, and **`Delay`** (`C2–C3`).
- **Deep sub bass** — Sine **`Sub osc`** layered with a triangle an octave down through a warm `180 Hz` **`Ladder 24`** (`C1–C2`).
- **Growl bass** — Sawtooth pushed through **`Wavefolder`**, an LFO-swept **`Ladder 24`**, and **`Drive`** (`C1–C3`).
- **Wobble bass** — Sawtooth an octave down with a `2.4 Hz` **`LFO`** pumping a resonant **`Filter`** (`C1–C3`).
- **FM bass (DX7)** — Classic punchy two-sine FM bass (`C1–C3`).
- **Pluck bass** — Short, snapping low-pass saw bass (`C1–C3`).
- **Moog-style bass** — Sawtooth + **`Pulse`** mixed into a resonant **`Ladder 24`** with **`Drive`** (`C1–C3`).
- **Psytrance rolling bass** — Single sawtooth whose filter and amp snap shut in `~100 ms` — play 16th notes on `E2–A2`.
- **Talking dubstep bass** — **`Supersaw`** through a **`Formant`** vowel filter modulated by an **`LFO`** with **`Drive`** (`C1–C3`).

### Pluck (9)
- **Karplus-Strong pluck** — `25 ms` **`Noise`** burst exciting a `96%` feedback **`Comb`** into **`Reverb`** (`C3–C5`).
- **Steel string (Karplus)** — Brighter, shorter `12 ms` noise burst into an `11 kHz` damped **`Comb`** with **`Chorus`** (`C3–C5`).
- **Wooden marimba** — Fundamental + two-octave-up sine mixed with a crisp `0.45 s` **`AD env`** (`C3–C6`).
- **Buchla bongo (LPG)** — Sine → **`Wavefolder`** with one **`AD env`** closing both the **`Filter`** and **`Amp`** together like a low-pass gate, plus **`Delay`** (`C3–C5`).
- **Square pluck** — Square + octave-up saw mixed into a snappy `0.22 s` filter pluck for arps (`C4–C6`).
- **Kalimba** — High FM sine with a short, woody decay (`C3–C5`).
- **Harp** — Karplus plucked string swimming in a big **`Reverb`** (`C3–C5`).
- **Bell pluck** — Triangle through a `2×` **`Ring mod`** and **`Delay`** (`C4–C6`).
- **Koto** — Crisp, bright **`Comb`** string warmed with subtle **`Drive`** and **`Chorus`** (`C3–C5`).

### Bell, Keys and Organ (9)
In the preset list these sit in three groups: **Bell** (FM bell, Tubular bell, Glass mallet, Music box, Vibraphone), **Keys** (FM electric piano, Clavinet, Wurly piano) and **Organ** (Drawbar organ).
- **FM bell** — Two sines tuned a fifth + octave apart (`+19 st`) in `70%` FM with a `1.2 s` ring (`C4–C6`).
- **Tubular bell** — Sine modulator at `+7 st` driving `85%` FM with a `3.5 s` decay and cathedral **`Reverb`** (`C3–C5`).
- **Glass mallet** — Octave-up sine through a `3.51×` **`Ring mod`**, **`Delay`**, and **`Reverb`** (`C4–C6`).
- **FM electric piano** — Clean two-sine FM tine with **`Chorus`** (`C3–C5`).
- **Drawbar organ** — Three sine drawbars (`0`, `+12`, `+19 st`) chained through two **`Mixer`**s into a rotary-style `5.5 Hz` **`Chorus`** (`C3–C5`).
- **Clavinet** — Narrow `18%` **`Pulse`** through a snapping band-pass **`Filter`** and light **`Drive`** (`C3–C5`).
- **Wurly piano** — Sine-to-triangle FM with LFO tremolo/auto-**`Pan`** and warm **`Drive`** (`C3–C5`).
- **Music box** — High sine (`+24 st`) blended with its `3×` **`Ring mod`** overtone in **`Reverb`** (`C4–C6`).
- **Vibraphone** — Dual sines with `5.5 Hz` auto-**`Pan`** shimmer and **`Reverb`** (`C3–C6`).

### Pad (11)
- **String machine (Solina)** — `50%` **`Pulse`** + **`Supersaw`** through deep **`Chorus`**, warm low-pass **`Filter`**, and **`Reverb`** (`C3–C5`).
- **Wide string machine, phased** — **`Supersaw`** cascaded through **two** **`Chorus`** modules at different rates (`0.45 Hz` + `2.9 Hz`) and a `5 s` **`Reverb`** (`C3–C5`).
- **Juno pad** — `38%` **`Pulse`** + square **`Sub osc`** through a slow-attack **`Filter`** and lush **`Chorus`** (`C3–C5`).
- **Ghost choir** — **`Supersaw`** shaped by an **`o`** **`Formant`** filter into **`Chorus`** and long **`Reverb`** (`C3–C5`).
- **Phase distortion (CZ)** — **`Morph osc`** swept by its **`Envelope`** through a bright **`Filter`** and **`Chorus`** (`C3–C5`).
- **Morphing wavetable** — Slow `0.18 Hz` triangle **`LFO`** sweeping both **`Morph osc`** and **`Ladder 24`** (`C3–C5`).
- **Ambient drone** — Octave-down **`Supersaw`** + **`Noise`** with a `2.4 s` attack, `0.08 Hz` filter drift, and `6 s` **`Reverb`** (hold one note, `C2–C4`).
- **Warm analog pad** — Slow-blooming **`Supersaw`** through **`Ladder 24`**, **`Chorus`**, and **`Reverb`** (`C3–C5`).
- **Glass pad** — **`Morph osc`** into a `2×` **`Ring mod`**, high-pass **`Filter`**, and `6 s` **`Reverb`** (`C3–C5`).
- **Shimmer pad** — Octave-up **`Supersaw`** pouring into `60%` **`Delay`** and a `70%`-wet `6 s` **`Reverb`** (`C3–C5`).
- **Dark cinematic pad** — Two-octaves-down **`Supersaw`** + **`Noise`** moving glacially at `0.05 Hz` (`C2–C4`).

### Drums (8)
- **DFAM drum voice** — Separate **`AD env`** modules driving pitch FM, resonant **`Ladder 24`** sweep, and **`Amp`**, blended with **`Noise`** and **`Drive`** (`C2–C4`).
- **808 kick** — Deep sine pitch-dropped by a fast `60 ms` **`AD env`** with subtle **`Drive`** (play `C3`).
- **Snare** — Band-passed **`Noise`** mixed with a low triangle body and a touch of room **`Reverb`** (`C3–C4`).
- **Metallic hi-hat** — High **`Pulse`** through a `1.48×` **`Ring mod`** mixed with **`Noise`** and a `7.5 kHz` high-pass **`Filter`** (any key).
- **Tom** — Pitch-swept sine tom with a `100 ms` pitch envelope and `450 ms` amp decay (`C2–C4`).
- **Clap** — `1.1 kHz` band-passed **`Noise`** with a `120 ms` burst and tight room **`Reverb`** (any key).
- **Cowbell** — Classic dual square **`Pulse`** waves (`+12` and `+19 st`) through an `800 Hz` band-pass **`Filter`** (any key).
- **Rimshot** — Snappy `35 ms` triangle + **`Noise`** high-passed at `1.5 kHz` (any key).

### FX (9)
- **Random bleeps (S&H)** — `9 Hz` **`Sample & hold`** jumping a resonant low-pass **`Filter`** on a square wave into **`Delay`** (hold a note).
- **Laser zap** — High sawtooth plunged in pitch by a `220 ms` **`AD env`** into **`Delay`** (`C3–C5`).
- **Chiptune square** — Thin `12.5%` **`Pulse`** through a `4`-bit **`Bitcrush`** (`C4–C6`).
- **Noise sweep** — Slow `0.25 Hz` triangle **`LFO`** sweeping a resonant band-pass **`Filter`** on **`Noise`** with **`Delay`** (hold a note).
- **Wind & ocean** — **`Noise`** sculpted by two ultra-slow **`LFO`**s on a band-pass **`Filter`** and stereo **`Pan`** into a `5 s` **`Reverb`** (hold a note).
- **Talking vowels** — **`Supersaw`** through **`Formant`** (`a`) and an LFO-swept band-pass **`Filter`** (`C3–C5`).
- **Noise riser** — `3 s` slow-attack **`Envelope`** sweeping a resonant band-pass **`Filter`** on **`Noise`** into **`Reverb`** (hold a long note).
- **Sci-fi computer** — `14 Hz` **`Sample & hold`** driving **`Oscillator → fm`** directly for stepped random melodies into short **`Delay`** (hold a note).
- **Underwater** — Resonant low-pass **`Filter`** bubbled by a `3 Hz` **`LFO`** into deep **`Chorus`** and **`Reverb`** (`C3–C5`).

### With the Type filter (3)
**Bark through the band** (Lead), **From thin to full** (Pluck) and **It turns inside out** (Pad): the kind of filter moves with the envelope or an LFO.

### With Rosetta's sounds (11)
One for each of the eleven modules, in the groups of the preset list: **Coin run** (Lead), **Tiny reed** (Lead), **Storm in the cellar** (Bass), **Dial-up pluck** (Pluck), **Paper flags** (Pluck), **Bent glass keys** (Keys), **One finger chords** (Keys), **Bees over the key** (Pad), **Old film dust** (Pad), **Stairs without a top** (FX), **Rain on a tin roof** (FX).

## Three quick recipes (starting points)

1. **Expressive West-Coast wavefolder pluck (with velocity).** Load **`Pluck > Buchla bongo (LPG)`**, click **`Add`** (or right-click empty space) and drop in a **`Velocity`** module and a **`Mixer`**. Patch the existing **`AD env`** into **`Mixer → a`**, **`Velocity`** into **`Mixer → b`**, and **`Mixer → out`** into **`Filter → cut`**. Lower **`Filter → Cutoff`** slightly (`160–220 Hz`) and nudge **`Wavefolder → Amount`** to `60–75%` — now soft notes stay dark and woody while accented notes snap open with glassy overtones.
2. **Organic drifting sci-fi texture.** Load **`FX > Sci-fi computer`**, add a **`Slew`** module (`Math & routing`), and re-route **`Sample & hold → out`** into **`Slew → in`**, then **`Slew → out`** into **`Oscillator → fm`**. Turn **`Slew → Time`** up to `0.06–0.18 s` so the harsh stepped pitches melt into liquid sci-fi glissandos, then add a **`Reverb`** (`Size 4.0 s`, `Mix 45%`) right before **`Output`**.
3. **Custom stereo auto-pan electric piano.** Start from **`Keys > FM electric piano`**. Add an **`LFO`** (`Rate 2.5–4.5 Hz`, `Sin`) and a **`Pan`** module (`Effects`), patch **`Chorus → out`** into **`Pan → in`**, **`LFO → out`** into **`Pan → cv`**, and **`Pan → out`** into **`Output → in`**. Set **`Pan → Env`** to `45–65%` for warm classic suitcase-piano stereo sway, and lower **`Oscillator` (carrier) → `FM`** to `22–30%` for mellow chords.

## If it does not sound right
- **The patch makes no sound at all:** trace the audio path from an oscillator to **`Output → in`**. Every audio module in the chain must be connected, **`Output → Level`** must be above `0%`, and if an **`Amp`** has something plugged into its **`cv`** jack, make sure that modulator actually rises above `0` (for example, an **`Envelope`** or **`AD env`**).
- **A note rings forever after I let go of the key:** your oscillator is wired straight to **`Output`** (or through an **`Amp`** with nothing plugged into **`cv`**). Patch an **`Amp`** right before your effects/**`Output`** and wire an **`Envelope`** or **`AD env`** into **`Amp → cv`**.
- **Turning `FM` or `Env` on a module does nothing:** those knobs only scale modulation coming into the matching CV jack (`fm` on oscillators, `cut` on filters, `cv` on **`Pan`**). Patch a modulator (`Envelope`, `AD env`, `LFO`, `Sample & hold`, `Velocity`, `Keytrack`, or another oscillator) into that jack first.
- **`Filter` set to `Pk` (Peaking) doesn't change the tone:** `Pk` currently runs at `0 dB` boost/cut; use **`LP`**, **`HP`**, **`BP`**, or **`Nt`** on **`Filter`** (or **`Ladder 24`** / **`Formant`**) to sculpt the spectrum.
- **High notes on `Comb` plucks play flat in the web engine:** Web Audio's 128-sample feedback-loop floor limits very short comb delays. Switch on **421Thalamus** (desktop app) where **`Comb`** plays accurately in tune across the entire keyboard, or keep **`Comb`** patches in the `C2–C5` range in the web engine.
- **The patch is hard to read on the small inline strip:** click **`Editor`** in the top-left of Grid to open the large floating window, then click **`Fit`** (or hold **`⌘`/`Ctrl` and scroll**) to frame your patch cleanly.
