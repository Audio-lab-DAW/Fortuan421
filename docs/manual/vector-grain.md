# Vector Grain: a plain-language guide

Vector Grain is Fortuan's **particle-field granular looper**. Instead of fixed LFOs, up to **16 glowing particles** move inside a physics box — orbiting, attracting, repelling like magnets, or drifting through a swirling flow stream — and **every particle continuously loops its own slice of a sample**. Five live properties of each particle (**`X`**, **`Y`**, **`Distance`**, **`Speed`**, and **`Mass`**) can be routed to reshape loop **`Start`**, **`Size`**, **`Pan`**, **`Pitch`**, **`Gain`**, **`Fade`**, or **`Reverse`** on the fly. Every particle's motion is seeded deterministically, so a passage sounds the same live and in exports. Vector Grain runs with **zero latency** (up to **24 voices** normally, or up to **16 held keys** in **`One per key`** mode) in both **421Thalamus** and the **web engine**, supports the **High quality** quality switch for cleaner pitched grains, and lives under **Sampling** in the **Instruments** browser.

*(For launching particles across a frequency spectrogram, see [Emit](emit.md); for direct waveform sampling, multisample zones, and 64-slice chopping, see [Sampler](sampler.md); for applying the same particle physics to FM synthesis or a 16-tap delay effect, see [Vector FM](vector-fm.md) and [Vector Delay](vector-delay.md); for adding hall space or shaping the output, see [Hall](hall.md) and [Pro EQ](pro-eq.md).)*

(Source of every knob range, default, tooltip, target, canvas handle, engine detail, and preset below: `vfCore`, `VGWLB` (`al-vgrain`), `VGP`, `VGL`, `VGTIP`, `VGTG`, `VGDIV`, `vgPar`, `vgDraw`, `vgDev`, `vgInit`, `VGPRE`, `VG`/`VGOLD`, `SQ.DEV['inst:vgrain']`, `ivtReg('vg_main')`, and `PRZDEF.vgrain` in `index.html`, plus `al::inst::VectorGrain` in `native/instruments/vgrain.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play a chord (`C3–C5`) — or click the picture to audition.** Adding Vector Grain loads **`Texture > Orbits`** over **`Choir "ahh"`**, with six coloured particles circling the centre: left-to-right position pans each grain across stereo, while height gently shifts where in the sample each loop starts. Click anywhere inside the particle field to hear a **`C3`** test note.
2. **Watch the sample strip at the bottom.** Every glowing dot in the box has a matching colour band on the waveform strip underneath, showing the exact piece of the sample that particle is looping right now (and wrapping smoothly from the end of the sample back to the start).
3. **Box the particles in with the two teal range bars.** Drag either end dot of the **horizontal bar** (bottom) or **vertical bar** (left) to shrink the dashed teal zone where particles are allowed to roam, or drag the middle of a bar to slide that zone across the field.
4. **Drop in any audio file.** Drag a **`WAV`, `MP3`, `AIFF`, or `FLAC`** file straight onto the canvas (or open **`Sample > Sample > Load a file…`**) to turn your own vocals, chords, synth drones, or field recordings into a living swarm of loops.
5. **Fold or open the control rail with the sliders button in the header.** The top two rows of knobs (**`Scale`**, **`Speed`**, **`Gain`**, **`Grains`**, and **`Attack` / `Decay` / `Sustain` / `Release`**) stay visible across all four tabs: **`Grain`**, **`Vectors`**, **`Particles`**, and **`Sample`**.

## The particle field, range bars, and sample strip

The dark canvas shows three linked layers:

- **The particle field:** concentric distance rings (`25%`, `50%`, `75%`, `100%`), centre crosshairs, a dashed teal box showing the particles' scaled movement bounds, and up to **16 colour-coded particles** with fading motion trails. Larger dots represent heavier particles (**`Mass`**), and brighter dots represent louder grains. When no notes sound, the picture runs a live **`Preview. Play a note to hear it`** simulation using the exact same physics (showing `3` particles when **`One per key`** is on, or **`Grains`** particles otherwise); while notes play in the web engine, it tracks the sounding engine's particles (`<N> particles`).
- **The two teal range bars:**
  - **Bottom horizontal bar (`Across`):** sets the left/right walls (**`X from`** to **`X to`**, `0–100%`, minimum `4%` span) inside which particles bounce.
  - **Left vertical bar (`Up`):** sets the bottom/top walls (**`Y from`** to **`Y to`**, `0–100%`, minimum `4%` span).
  - **Drag either white-centred end dot** to move one wall; **drag the teal bar between the dots** to shift the entire window without changing its width. Hovering or dragging shows the exact `Across` / `Up` percentage readout.
- **The waveform strip at the bottom:** displays the loaded sample's outline with one coloured marker and shaded loop span per active particle.
- **Click empty space in the field:** auditions a **`C3`** test note (when **`Lock`** is off, or while the song is playing).
- **Drop an audio file anywhere on the canvas:** loads that sample into Vector Grain and redraws the strip.

## What each control does, in sound terms

### Always-visible top row
- **`Scale`** (`0%` to `200%`, default `100%`): magnifies or shrinks how far particle **`X`**, **`Y`**, and **`Distance`** values swing around the centre (clamped at the box edges). Raise above `100%` to make small orbits produce dramatic sweeps; lower below `100%` to calm everything down without changing particle physics.
- **`Speed`** (`0%` to `400%`, default `100%`): overall playback speed of the particle simulation. At **`0%`** particles freeze completely (great for static frozen pads); high values (`200–400%`) whip particles rapidly around the box for glitchy, shimmering textures.
- **`Gain`** (`0%` to `100%`, default `60%`): overall output loudness of Vector Grain (in addition to the device header's `Output` trim).
- **`Grains`** (`1` to `16`, default `6`): how many particles — and therefore simultaneous sample loops — each note plays. Vector Grain automatically scales loudness by `1 / √Grains` so adding more particles thickens the texture without blowing up the volume. *(When **`One per key`** is on, **`Grains`** is ignored and every held key gets its own single particle up to `16`. Note: changes to **`Grains`** take effect on newly triggered notes.)*
- **`Attack`** (`0.001 s` to `5.00 s`, default `0.02 s`, logarithmic): how long each note takes to fade in.
- **`Decay`** (`0.005 s` to `5.00 s`, default `0.40 s`, logarithmic): how long each note takes to fall from full peak to **`Sustain`** (audible whenever **`Sustain`** is below `100%`).
- **`Sustain`** (`0%` to `100%`, default `100%`): held level while a key stays down. Lower to `0%` with a short **`Decay`** for percussive grain plucks.
- **`Release`** (`0.01 s` to `8.00 s`, default `0.50 s`, logarithmic): how long each note fades out after you let go of the key.

### Grain tab
Controls the sample loop played by every particle. To stay click-free, **`Start`**, **`Size`**, **`Fade`**, and **`Reverse`** are picked up cleanly at the beginning of each new loop pass, while **`Pan`**, **`Gain`**, and **`Pitch`** glide continuously mid-loop.

#### Switches
- **`One per key`** (default **off**): when **off**, every note you play drives all **`Grains`** particles at once. When **on**, every held key claims **one** particle of its own (up to `16` simultaneous keys), so playing a chord puts each note at a different place in the particle field — pan, loop start, and movement split naturally across the chord.
- **`Reverse`** (default **off**): plays every particle's looped slice backwards. *(A **`Vectors`** route targeting **`Reverse`** can also flip individual particles backwards or forwards dynamically as they move.)*
- **`Sync`** (default **off**) and **Note length** menu (default **`1/8`**): when **on**, replaces the millisecond **`Size`** knob with a tempo-locked musical duration — **`1/32`**, **`1/16`**, **`1/8`**, **`1/8 dot`**, **`1/4`**, **`1/4 dot`**, **`1/2`**, or **`1 bar`** — so loops stutter and pulse in time with your song.

#### Loop knobs
- **`Start`** (`0%` to `100%`, default `20%`): base starting point inside the sample (`0%` = very beginning). Loops wrap seamlessly around the end of the sample back to the start.
- **`Size`** (`5 ms` to `2000 ms`, default `220 ms`, logarithmic): base length of each particle's loop when **`Sync`** is **off** (clamped to the sample's length). Tiny values (`10–40 ms`) buzz and glitch; medium values (`120–350 ms`) shimmer and chop; long values (`600–2000 ms`) bloom into slow ambient clouds. *(Ignored while **`Sync`** is on.)*
- **`Fade`** (`0%` to `100%`, default `30%`): how much of each loop pass is crossfaded with a smooth S-curve (a `2 ms` minimum anti-click edge is always kept). Raise to `70–100%` for silky, seamless pads; lower to `15–30%` for rhythmic chops and stutters.
- **`Fade center`** (`−100%` to `+100%`, default `0%`): shifts where **`Fade`** sits inside each loop:
  - **`−100%` (all the way left):** sharp attack (`2 ms`), fading **out** across the tail — snappy, percussive plucks and stutters.
  - **`0%` (centre):** symmetrical fade-in and fade-out (up to `50%` in / `50%` out when **`Fade`** is `100%`).
  - **`+100%` (all the way right):** slow swell **in** from the start, cutting off cleanly at the end (`2 ms`) — eerie, reversed-style swells.
- **`Pan`** (`L100` to `R100`, default `C`): base stereo position before any particle modulation.
- **`Gain`** (`0%` to `100%`, default `80%`): base per-grain level before particle modulation (particles routing to **`Gain`** can push a grain from silent up to `2×` this level).
- **`Pitch`** (`−24 st` to `+24 st`, default `0 st`, snapped to semitones): shifts all grains up or down by up to two octaves (`+12` for shimmer octaves, `−12` for dark beds).

### Vectors tab
Five independent modulation lanes link each particle's physical state to its loop settings. Every lane has a bipolar depth knob (**`−100%` to `+100%`**) above a target menu (**`Nothing`**, **`Start`**, **`Size`**, **`Pan`**, **`Pitch`**, **`Gain`**, **`Fade`**, or **`Reverse`**):

- **`X`** (default **`+100%` → `Pan`**): left-to-right position (`−1` at left edge to `+1` at right edge, scaled by **`Scale`**). Left pushes the target one way, right pushes it the other.
- **`Y`** (default **`+30%` → `Start`**): bottom-to-top height (`−1` at bottom to `+1` at top, scaled by **`Scale`**).
- **`Distance`** (default **`0%` → `Nothing`**): distance from the centre of the box (`0` at centre to `1` at the outer ring, scaled by **`Scale`**). Great for making outer particles quieter (`−70% → Gain`), longer (`+30% → Size`), or softer-edged (`+30% → Fade`).
- **`Speed`** (default **`0%` → `Nothing`**): how fast the particle is moving (`0` when still up to `1` when sprinting, scaled by **`Speed`**). Route to **`Size`**, **`Gain`**, or **`Pitch`** so energetic bursts sound brighter, shorter, or louder.
- **`Mass`** (default **`0%` → `Nothing`**): each particle's individual weight (`0` to `1`, spread out by **`Rnd > Mass`**). Needs **`Rnd > Mass`** above `0%` so particles have different masses — try routing **`Mass` → `Size`** so big dots play long loops while tiny dots play short chirps.

**How much each target moves at `±100%`:**
- **`Start`**: scans up to a full `±100%` around the sample (wrapping cleanly).
- **`Size`**: multiplies or divides loop length by up to **`±3` octaves** (`1/8×` to `8×` the base **`Size`** or **`Sync`** note length).
- **`Pan`**: sweeps from hard left to hard right.
- **`Pitch`**: bends pitch continuously by up to **`±24` semitones** (`±2` octaves). For gentle chorus-like drift, keep the depth small (`5–15%`).
- **`Gain`**: scales grain loudness from `0%` (silent) up to `200%`.
- **`Fade`**: adds or subtracts up to `±100%` to **`Fade`**.
- **`Reverse`**: flips a particle backwards whenever its combined **`Reverse`** value passes **`0.5`** (for example, with **`Reverse`** off and **`Y` at `+100%` → `Reverse`**, particles in the upper quarter play backwards while lower particles play forwards).

### Particles tab
Controls the physics engine shared by all particles (the simulation resets to its **`Seed`** whenever a new note starts after silence, so songs replay identically):

- **`Motion`** (default **`Forces`**):
  - **`Forces`** — Particles pull and push one another (**`Gravity`** and **`Magnet`**) and are tethered toward the centre of the active range box (**`Center`**).
  - **`Flow`** — A slowly evolving invisible current carries particles in smooth swirling streams.
  - **`Flock`** — the particles fly like birds, each following its nearest neighbours: **`Gravity`** keeps them close, **`Magnet`** apart, **`Detail`** makes them fly alike, **`Drift`** makes them restless, **`Flow`** is their speed and **`Center`** how firmly they circle the middle.
- **`Mass`** (`0.2` to `5.0`, default `1.0`, logarithmic): average weight of the particles. Heavier particles exert stronger **`Gravity`** on others and are harder for **`Magnet`** or **`Flow`** to accelerate.
- **`Rnd > Mass`** (`0%` to `100%`, default `30%`): how differently particles are weighted around **`Mass`** (and how widely dot sizes vary on the display). At `0%` every particle weighs the same; raise above `0%` when using **`Vectors > Mass`**.
- **In `Forces` mode:**
  - **`Gravity`** (`−100%` to `+100%`, default `30%`): mutual pull between particles. Positive values draw particles into lively orbiting swarms; negative values make them repel and scatter toward the walls.
  - **`Magnet`** (`0%` to `100%`, default `0%`): gives alternating particles opposite magnetic poles — matching poles push apart, opposite poles pull together for jittery pairs and chaotic slingshots.
  - **`Center`** (`0%` to `100%`, default `40%`): spring pulling particles toward the middle of the active range box. With **`Drag`** at `0%`, particles orbit smoothly around the middle.
- **In `Flow` mode:**
  - **`Flow`** (`0%` to `100%`, default `50%`): strength of the stream pushing particles along.
  - **`Detail`** (`0%` to `100%`, default `30%`): fineness of the eddies and curls in the stream. Low values create broad, sweeping rivers; high values create tight, turbulent swirls.
  - **`Drift`** (`0%` to `100%`, default `30%`): how quickly the flow pattern itself morphs over time.
- **`Drag`** (`0%` to `100%`, default `0%`): friction that slows particles down. In **`Forces`** mode, keep **`Drag`** at `0%` (or very low, `2–5%`) for perpetual orbits; in **`Flow`** mode, moderate **`Drag`** (`40–55%`) keeps particles surfing smoothly with the current instead of overshooting.
- **`Start speed`** (`0%` to `100%`, default `50%`): initial orbital push given to each particle when spawned.
- **`Seed`** (`1` to `99`, default `1`): starting number for all random spawn positions, masses, and flow angles. Try flipping **`Seed`** to audition fresh variations of the same patch; the same **`Seed`** always replays the exact same motion.

### Sample tab
- **`Sample`** (default **`Choir "ahh"`**): pick one of the three built-in samples (**`Choir "ahh"`**, **`Glass tone`**, **`Rain texture`**), any audio clip already in your song (**`Audio 1`**, **`Audio 2`**, …), or **`Load a file…`** (`WAV`, `MP3`, `AIFF`, `FLAC`). Stereo samples are summed to mono inside Vector Grain before per-particle panning.
- **`Keys change pitch`** (default **on**): when **on**, **`C3`** plays the sample at its recorded pitch and other notes transpose it chromatically. Switch **off** for noise, rain, or percussion samples when you want every key to hold the original pitch.
- **`Lock`** (default **off**): when **on**, notes you play by hand (computer keyboard, MIDI keyboard, or clicking the picture) only sound while the song transport is playing — MIDI clips always play as normal. Useful when you have an evolving texture track armed and want to avoid stray previews while stopped.

*(Engine & High quality note: in **421Thalamus**, Vector Grain glides every knob smoothly (`6 ms`), follows live **`Pitch`**, pitch bend, and mod wheel immediately on sounding loops, and reads samples with **4-point cubic (Hermite)** interpolation — automatically upgrading to **band-limited windowed-sinc** interpolation on upward-pitched grains whenever `32` or fewer total grains are active. In the **web engine**, turn on the device's **High quality** switch for windowed-sinc grain interpolation (stepping to 4-point Hermite above `32` total grains) so pitched-up grains keep a clean top end without harsh aliasing.)*

## Built-in presets (38)

- **22 more, added 23 December 2026:** pads (rain as a pad, choir in fifths, glass backwards, one long still grain, two octaves down, a five second swell), textures that use Mass, the push away from the middle, slow and wild currents and a narrow part of the sample, keys (glass bell, choir, stab, hard left and right pluck), tempo chops in eighths and triplets, a backwards stutter, and effects two octaves up, as dust and with falling pitch.

### Init (1)
- **One still loop** — Single frozen particle (`Grains 1`, `Speed 0%`, `Size 300 ms`, `Fade 50%`) looping **`Choir "ahh"`** with no modulation: a clean starting point (`C3–C5`).

### Texture (4)
- **Orbits** *(default when added)* — Six particles circling the centre over **`Choir "ahh"`** (`Size 260 ms`, `Fade 50%`, `X → Pan`, `Y → Start`, `C3–C5`).
- **Swarm** — Twelve lively particles over **`Choir "ahh"`** (`Gravity 55%`, `Speed 120%`) where outer particles fade quieter (`Distance −70% → Gain`) and faster particles widen their loops (`Speed +20% → Size`, `C3–C5`).
- **Magnets** — Eight magnetically paired particles over **`Glass tone`** (`Magnet 70%`, `Fade center −60%` for plucked tails, `Mass +50% → Size`, `Rnd > Mass 80%`, `C3–C5`).
- **River** — Ten particles surfing a **`Flow`** stream (`Flow 55%`, `Drag 45%`) over **`Rain texture`**, dipping softly when they speed up (`Speed −20% → Gain`, `Any key`).

### Pad (5)
- **Wide choir pad** — Twelve slow particles (`Speed 30%`, `Size 800 ms`, `Fade 90%`, `Attack 1 s`, `Release 3 s`) spread wide across stereo over **`Choir "ahh"`** (`C3–C5`).
- **Glass shimmer, octave up** — Eight particles tuned an octave higher (`Pitch +12 st`, `Size 400 ms`, `Fade 60%`) over **`Glass tone`** for airy breakdown layers (`C3–C5`).
- **Dark grains, octave down** — Six particles tuned an octave lower (`Pitch −12 st`, `Size 600 ms`, `Fade 70%`) over **`Choir "ahh"`** for brooding beds (`C2–C4`).
- **Backwards cloud** — Nine **`Flow`** particles (`Size 700 ms`, `Fade 90%`, `Fade center +40%` swell-in) over **`Choir "ahh"`** where particles rising into the upper field flip into **`Reverse`** (`Y +100% → Reverse`, `Distance +35% → Start`, `C3–C5`).
- **Frozen** — Seven stationary particles (`Speed 0%`, `Seed 4`, `Size 900 ms`, `Fade 100%`, `Distance +20% → Size`) holding a lush, motionless **`Choir "ahh"`** cloud (`C3–C5`).

### Keys (2)
- **One particle per key** — **`One per key`** enabled over **`Choir "ahh"`** (`Size 500 ms`, `X → Pan`, `Y → Start`, `Distance +30% → Fade`): hold a chord and each note rides its own particle (`C3–C5`).
- **Grain pluck** — Six brisk loops (`Size 150 ms`) shaped by a sharp pluck envelope (`Attack 1 ms`, `Decay 0.25 s`, `Sustain 0%`) over **`Glass tone`** for arps and chords (`C4–C6`).

### Rhythm (2)
- **Tempo chops 1/16** — Four particles locked to **`Sync 1/16`** over **`Choir "ahh"`** (`Fade 30%`, `X → Pan`, `Y → Start`) for tempo-tight vocal chops (`C3–C5`).
- **Glass stutter** — Five **`Sync 1/16`** particles over **`Glass tone`** with sharp **`Fade center −100%`** decay shapes and **`Mass +60% → Size`** (`Rnd > Mass 100%`) so heavier dots play longer stutters while lighter dots fire rapid clicks (`C3–C5`).

### FX (2)
- **Glitch swarm** — Sixteen rapid-fire particles (`Speed 300%`, `Size 30 ms`, `Fade 20%`, `Start speed 100%`) over **`Rain texture`** for crackling digital swarms (`Any key`).
- **Drifting pitch** — Eight repelling/magnetic particles (`Gravity −20%`, `Magnet 30%`, `Scale 200%`) over **`Glass tone`** with subtle height-to-pitch drift (`Y +8% → Pitch`, `C4–C5`).

## Three quick recipes (starting points)

1. **Swirling ambient pad from any vocal or guitar sample.** Start from **`Pad > Wide choir pad`**, then drag a vocal phrase, piano chord, or guitar tail onto the canvas. Open **`Particles`**, switch **`Motion`** to **`Flow`** (`Flow 35%`, `Detail 25%`, `Drift 30%`, `Drag 50%`), and on **`Vectors`** route **`Distance` → `Gain`** (`−40%`) so particles bloom softly as they pass through the middle. Drag the **vertical range bar** (`Up`) to focus on the sweetest section of your sample, and finish with [Hall](hall.md) (`Mix 35%`).
2. **Tempo-locked polyrhythmic stutter bed.** Load **`Rhythm > Glass stutter`** (or **`Rhythm > Tempo chops 1/16`**), drop in a synth chord or percussive loop, and check that **`Grain > Sync`** is **on** at **`1/16`** or **`1/8`**. Keep **`Fade center`** around **`−75%` to `−100%`** for tight percussive chops, then raise **`Vectors > Mass → Size`** (`+40%` to `+70%`, with **`Particles > Rnd > Mass`** at `80–100%`) so different particles lock to longer and shorter rhythmic subdivisions at the same time.
3. **Expressive chord pad where every note orbits on its own.** Load **`Keys > One particle per key`**, switch **`Sample`** to **`Glass tone`** (or your own sustained pad), set **`Grain > Fade`** to `65%`, **`Attack`** to `0.15 s`, **`Release`** to `2.0 s`, and on **`Vectors`** add a touch of **`Y → Pitch`** (`+3%` to `+6%`) for gentle tape-like detune as notes orbit. Play slow 3- and 4-note chords: each key spawns its own drifting dot with its own pan, loop window, and micro-detune.

## If it does not sound right
- **I see dots moving, but clicking the picture or pressing keys makes no sound:** check the status text at the top-left of the canvas — if it says **`Preview. Lock is on: it only sounds while the song plays`**, open the **`Sample`** tab and switch **`Lock`** **off** (or press Play).
- **Turning `Size` does nothing:** open the **`Grain`** tab and check whether **`Sync`** is **on** — while **`Sync`** is enabled, the note-length dropdown (`1/32` to `1 bar`) sets the loop length instead of the **`Size`** knob.
- **Turning `Vectors > Mass` does nothing:** open **`Particles`** and raise **`Rnd > Mass`** above **`0%`** — at `0%` every particle has the exact same mass, so **`Mass`** modulation stays flat.
- **The particles stop moving after a few seconds:** in **`Particles > Forces`** mode, **`Drag`** slows particles to a halt. Lower **`Drag`** to **`0%`** (or switch **`Motion`** to **`Flow`**) for continuous movement.
- **Changing `Grains` while holding a long chord does not add new dots to the held chord:** each note claims its grains when triggered (and when **`One per key`** is on, **`Grains`** is bypassed). Release and replay the note to hear the new grain count.
- **High notes sound slightly gritty or metallic:** turn on the device's **High quality** switch (in the web engine) — or play in **421Thalamus** — for cleaner windowed-sinc interpolation on pitched-up grains.
- **Every key plays the exact same pitch (or a rain/percussion sample shifts pitch when I do not want it to):** open the **`Sample`** tab and toggle **`Keys change pitch`** on or off to match your sample.
