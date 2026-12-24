# Emit: a plain-language guide

Emit is Fortuan's **particle-over-spectrogram granular synthesizer**. Load a sample and Emit turns it into a glowing frequency picture — time from left to right, low to high pitch (`40 Hz – 16 kHz`) from bottom to top — then launches glowing particles from **one or two emitters** across that picture. Every particle acts as a tiny granular voice playing the exact slice of audio underneath it, filtered to its height (or panned by its height), and **moving backwards whenever it flies to the left**. Because particles are seeded deterministically, every note replays identically live and in exports. Emit runs with **zero latency** and up to **12 voices / 192 simultaneous particles** in both **421Thalamus** and the **web engine**, supports the **High quality** quality switch for cleaner high-pitched grains, and lives under **Sampling** in the **Instruments** browser.

*(For a physics particle-field granular looper with `Forces`/`Flow` and `One per key` mode, see [Vector Grain](vector-grain.md); for direct waveform sampling, multisample zones, and 64-slice chopping, see [Sampler](sampler.md); for turning live audio tracks into granular clouds as an effect, see [Clouds](clouds.md); for particle-driven multi-tap delay, see [Vector Delay](vector-delay.md); for adding hall space or shaping the output, see [Hall](hall.md) and [Pro EQ](pro-eq.md).)*

(Source of every knob range, default, tooltip, movement shape/target, canvas handle, engine detail, and preset below: `emCore`, `EWLB` (`al-emit`), `EMP`, `EML`, `EMK`, `EMTIP`, `EMSH`, `EMTG`, `emPar`, `emDraw`, `emDev`, `emInit`, `EMPRE`, `EM`/`EMOLD`, `SQ.DEV['inst:emit']`, `ivtReg('em_main')`, and `PRZDEF.emit` in `index.html`, plus `al::inst::Emit` in `native/instruments/emit.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play a chord (`C3–C5`) — or click the picture to audition.** Adding Emit loads **`Texture > Sprinkler in the centre`** over **`Choir "ahh"`**, with one amber emitter rotating in the middle. Click any empty space on the spectrogram to hear a `0.9 s` **`C3`** test note.
2. **Read the spectrogram as a playable map.**
   - **Left → right** is the timeline of the sample (start to end). Particle speed never alters pitch — slow particles time-stretch the spot they cross, fast particles scan quickly, and **particles flying to the left play the audio backwards**.
   - **Bottom → top** is frequency from **`40 Hz`** to **`16 kHz`** (marked with faint `100`, `1k`, and `10k` lines). By default (**`Height sets: Filter`**), each particle lets through only the frequency band around its height; switch to **`Pan`** to bypass the filter and pan bottom-to-top from left to right instead.
3. **Move, resize, and aim emitters right on the picture.** Drag an emitter's box to reposition where particles spawn, drag its **bottom-right corner square** to resize the spawn zone, and drag the **white dot** at the tip of its aim line to rotate **`Angle`**.
4. **Drop in any audio file.** Drag a **`WAV`, `MP3`, `AIFF`, or `FLAC`** file straight onto the spectrogram (or pick **`Sound > Sample > Load a file…`**) to paint a fresh spectrogram and explore your own vocals, chords, drums, or field recordings as particle clouds.
5. **Fold or open the control rail with the sliders button in the header.** The right-hand panel is organised into four tabs: **`Emitter 1`**, **`Emitter 2`**, **`Movement`**, and **`Sound`**.

## The spectrogram display and canvas handles

The dark spectrogram canvas shows the loaded sample's frequencies (`40 Hz` at the bottom to `16 kHz` at the top, with brighter cyan/white bands where audio energy is loudest; dense noise samples dim automatically so particles stay easy to see):

- **Emitter boxes & spray cones:** **Emitter 1** is drawn in **amber** and **Emitter 2** in **pink**. The shaded wedge shows **`Width`** around the **`Angle`** line (and mirrors to both sides when **`Bipolar`** is on). When **`Movement`** modulates `Angle`, `Width`, `Left and right`, or `Up and down`, the box and aim line animate live.
- **Glowing particles:** while idle, the canvas runs a live **`Preview. Play a note to hear it`** simulation using the exact same physics; while notes sound, it displays the real sounding particles (`<N> particles`) brightening as they fade in (`12 ms`) and dimming as they fade out.
- **Direct canvas controls:**
  - **Drag inside an emitter box:** moves its spawn region across the spectrogram (clicking an inactive emitter also switches the side panel to its tab).
  - **Drag the bottom-right corner square:** resizes the active emitter's spawn rectangle (`width` and `height`).
  - **Drag the white aim dot:** sets **`Angle`** (`0–360°`).
  - **Click empty space on the spectrogram:** auditions a `0.9 s` **`C3`** note.
  - **Drop an audio file anywhere on the canvas:** loads that sample into Emit and redraws the spectrogram.

## What each control does, in sound terms

### Emitter 1 & Emitter 2 tabs
Both emitters share the exact same controls (**Emitter 1** starts **On** on the left; **Emitter 2** starts **Off** on the right, aimed at `180°`). Each emitter automatically scales its volume for particle density and filter width so dense clouds and narrow bands stay balanced.

#### Emitter switches
- **`On`** (default **on** for Emitter 1, **off** for Emitter 2): turns this emitter on or off.
- **`Bipolar`** (default **off**): fires particles in both **`Angle`** and the exact opposite direction (`+180°`). Because particles moving left play backwards while particles moving right play forwards, **`Bipolar`** creates instant forwards-and-backwards symmetry.
- **`Height sets`** (default **`Filter`**):
  - **`Filter`** — Passes each particle through a resonant high-pass + low-pass band centred on its vertical height (`40 Hz–16 kHz`), with fixed subtle stereo scatter (`±35%` around centre).
  - **`Pan`** — Bypasses the per-particle filter (full-frequency grains) and pans each particle smoothly from **hard left** (bottom edge) to **hard right** (top edge).

#### Motion & spawning knobs
- **`Angle`** (`0°` to `360°`, default `0°` on Emitter 1 / `180°` on Emitter 2): launch direction (`0°` = right / forwards, `90°` = straight up, `180°` = left / backwards, `270°` = straight down). Also set by dragging the white dot on the spectrogram.
- **`Width`** (`0°` to `360°`, default `30°`): how widely shots fan out around **`Angle`**. `0°` fires along a single tight line; `360°` sprays in every direction.
- **`Force`** (`0%` to `100%`, default `40%`): initial launch speed. At `0%`, particles stay frozen where they spawn and hold that exact moment of the sample; higher values shoot particles briskly across the map. *(On pressure-sensitive MIDI keyboards or Push 1, aftertouch defaults to raising Emitter 1 **`Force`** by `+35%`.)*
- **`Friction`** (`0%` to `100%`, default `10%`): drag that slows particles down after launch. At `0%` they glide at constant speed until **`Lifetime`** ends; high values (`45–60%`) make explosive bursts that brake to a stop.
- **`Rate`** (`0.20 Hz` to `40.0 Hz`, default `6.00 Hz`, logarithmic): how many times per second the emitter fires while a key is held.
- **`Burst`** (`1` to `12`, default `1`): how many particles are launched on every shot (great for rhythmic clusters and firework bursts).
- **`Spread`** (`0%` to `100%`, default `0%`): spaces a multi-particle **`Burst`** out across the gap until the next shot. At `0%` every particle in the burst leaves simultaneously; higher values turn a burst into a rapid stream. *(Has an effect only when **`Burst`** is `2` or higher.)*
- **`Grains`** (`1` to `48`, default `16`): maximum particles this emitter may have alive at once per note. When full, new shots wait until older particles fade out.
- **`Lifetime`** (`0.05 s` to `8.0 s`, default `1.5 s`, logarithmic): how long each particle lives before fading out (`12 ms` fade-in; smooth fade-out over the last `40%`, up to `0.25 s`). Particles already in flight when you release a key finish their full lifetime, creating natural tails.

#### Pitch, grain & filter knobs
- **`Pitch`** (`−24 st` to `+24 st`, default `0 st`): transposes this emitter independently in semitones — try `+7 st` (a fifth) or `+12 st` (shimmer octave) on Emitter 2 while Emitter 1 stays at `0 st`.
- **`Glide`** (`0.00 s` to `2.00 s`, default `0.00 s`): how slowly each particle's audio playback spot and height filter follow its physical dot. At `0 s` sound tracks movement instantaneously; raising **`Glide`** (`0.2–0.5 s`) turns jagged bounces or fast drops into smooth sweeping washes.
- **`Blur`** (`0%` to `100%`, default `0%`): smears the sound in time by stretching grain lengths from `60 ms` up to `310 ms` (and in the web engine adding random time-position scatter up to `±6%` of the sample length) so sharp attacks dissolve into ambient pads.
- **`Flt width`** (`0.2 oct` to `8.0 oct`, default `2.0 oct`): width of the band-pass window around each particle's height when **`Height sets`** is **`Filter`**. Narrow values (`0.5–1.2 oct`) whistle and isolate single overtones; wide values (`3.5–8.0 oct`) keep the full richness of the sample.
- **`Q`** (`0.5` to `12.0`, default `0.9`, logarithmic): resonance at the two edges of each particle's band filter. Low values (`0.7–1.0`) stay natural and smooth; higher values (`2.5–6.0`) add glassy, whistling sparkle.
- **`Level`** (`0%` to `100%`, default `70%`): loudness of this emitter (useful for balancing Emitter 1 and Emitter 2).

### Movement tab
Two independent per-note modulators (**`1`** and **`2`**) animate emitter controls automatically. Every note restarts both modulators from the beginning so phrases stay repeatable:

- **Shape** (default **`Sine`**):
  - **`Sine`** — Smooth rounded wave back and forth.
  - **`Triangle`** — Even linear sweep back and forth.
  - **`Ramp up`** — Climbs linearly from `0` to `1` and wraps; on **`Angle`** at **`100%`**, spins the emitter continuously counter-clockwise (`360°` per cycle).
  - **`Ramp down`** — Falls linearly from `1` to `0` and wraps; spins **`Angle`** in the opposite direction.
  - **`Square`** — Alternating high/low step.
  - **`Random steps`** — Picks a fresh random step on every cycle (seeded per note/Seed).
  - **`Fall once`** — One-shot glide from `1` down to `0` at note start, then stays at `0`.
  - **`Rise once`** — One-shot climb from `0` up to `1` at note start, then holds at `1`.
- **`Rate`** (`0.02 Hz` to `20.0 Hz`, default `0.50 Hz`, logarithmic): speed in cycles per second. For **`Fall once`** and **`Rise once`**, the one-shot time in seconds is `1 / Rate` (for example, `0.5 Hz` takes `2.0 s`, `0.25 Hz` takes `4.0 s`).
- **`Amount`** (`−100%` to `+100%`, default `0%`): modulation depth and polarity (up to `±360°` on `Angle`/`Width`, `±24 st` on `Pitch`, `±8 oct` on `Filter width`, `±4` octaves on `Rate`/`Lifetime`, or full canvas width/height on `Left and right`/`Up and down`).
- **Target (`→`)** (default **`Nothing`**): **`Nothing`**, **`Angle`**, **`Width`**, **`Force`**, **`Friction`**, **`Rate`**, **`Lifetime`**, **`Pitch`**, **`Filter width`**, **`Left and right`**, or **`Up and down`**.
- **Emitter selector** (default **`Emitter 1`**): routes the modulator to **`Emitter 1`**, **`Emitter 2`**, or **`Both`**.

### Sound tab
Whole-instrument settings shared by both emitters:

- **`Sample`** (default **`Choir "ahh"`**): pick one of the three built-in samples (**`Choir "ahh"`**, **`Glass tone`**, **`Rain texture`**), any audio clip already in your song (**`Audio 1`**, **`Audio 2`**, …), or **`Load a file…`** (`WAV`, `MP3`, `AIFF`, `FLAC`). Stereo samples are summed to mono inside Emit before per-particle panning.
- **`Sides`** (default **`Bounce`**): what particles do at the left and right edges of the sample:
  - **`Bounce`** — Rebounds back into the sample, reversing horizontal velocity (so a forward-playing particle flips to **backwards**, and vice versa).
  - **`Wrap`** — Fades out cleanly for one tick and re-enters on the opposite end of the sample without reversing direction.
- **`Top and bottom`** (default **`Bounce`**): what particles do at `40 Hz` and `16 kHz` (or hard L/R in `Pan` mode): **`Bounce`** back or **`Wrap`** cleanly to the opposite edge.
- **`Keys change pitch`** (default **on**): when **on**, **`C3`** plays the sample at its original recorded pitch and other notes transpose it chromatically. Turn **off** when using noisy or percussive samples (`Rain texture`, field recordings) so every key plays the original pitch (each key still gets its own seeded particle pattern).
- **`Seed`** (`1` to `99`, default `1`): starting seed for all random spray angles, spawn points, pan offsets, and random steps. Same **`Seed`** + same key = identical particles every time.
- **`Level`** (`0%` to `100%`, default `60%`): overall output level of Emit (in addition to the device header's `Output` trim).

*(Engine & High quality note: in **421Thalamus**, Emit reads grains with **4-point cubic (Hermite)** interpolation and automatically upgrades to **band-limited windowed-sinc** interpolation on upward-pitched grains whenever `32` or fewer total particles are active; sounding grains also follow live **`Pitch`**, pitch bend, and mod wheel immediately. In the **web engine**, turn on the device's **High quality** switch for windowed-sinc grain interpolation (stepping to 4-point Hermite above `32` particles per voice) so high-pitched grains stay free of harsh aliasing.)*

## Built-in presets (35)

- **18 more, added 23 December 2026:** pads from two emitters a fifth or two octaves apart, grains that slide into pitch, a thin whistling band, a wall of grains, movement on the filter width and the pitch, single drips, volleys of twelve, a fast ticker, comets, a rising swarm, random bursts, a low rumble and high dust.

### Init (1)
- **One still emitter** — Single small emitter in the centre of **`Choir "ahh"`** shooting slowly upward (`90°`, `Force 10%`, `Rate 8 Hz`, `Bounce` edges). Plain, steady starting point (`C3–C5`).

### Texture (5)
- **Sprinkler in the centre** *(default when added)* — Rotating emitter in the middle of **`Choir "ahh"`** (`Ramp up 0.35 Hz → Angle`, `Force 52%`, `Rate 16 Hz`, `Wrap` all edges, `C3–C5`).
- **Two sprinklers** — Both emitters spinning in opposite directions over **`Glass tone`**, with Emitter 2 tuned a fifth up (`Pitch +7 st`, `Wrap` all edges, `C3–C5`).
- **Falling rain** — Wide top strip over **`Glass tone`** shooting straight down (`270°`, `Friction 0%`, narrow ringing `Flt width 1.2 oct`, `Q 2.5`, `C4–C5`).
- **Side to side** — **`Bipolar`** emitter in **`Height sets: Pan`** mode over **`Choir "ahh"`**, sweeping slowly left and right (`Sine 0.2 Hz → Left and right`, `C3–C5`).
- **Shimmer, octave up** — Fast, dense upward spray (`Rate 24 Hz`, `Grains 40`) an octave up (`Pitch +12 st`) over **`Glass tone`** for layering over pads (`C3–C5`).

### Pad (4)
- **Glass pad, slow drift** — Wide, slow-drifting cloud (`Width 180°`, `Force 8%`, `Lifetime 4 s`, `Blur 40%`, `Flt width 4.0 oct`) over **`Glass tone`** (`C3–C5`).
- **Slow scan** — Tall narrow emitter at the left edge of **`Choir "ahh"`** shooting straight right (`0°`, `Width 0°`, `Friction 0%`, `Sides: Wrap`) to scan steadily through the choir (`C3–C5`).
- **Still cloud** — Large central hovering cloud over **`Choir "ahh"`** (`Width 360°`, `Force 6%`, `Blur 60%`, `Glide 0.3 s`, `C3–C5`).
- **Low drone, octave down** — Slow, heavily blurred cloud (`Blur 80%`, `Lifetime 4 s`) an octave down (`Pitch −12 st`) over **`Choir "ahh"`** for intros and breakdowns (`C2–C4`).

### Rhythm (3)
- **Pinball** — Sparse, fast zero-friction particles (`Force 75%`, `Friction 0%`, `Grains 10`, `Lifetime 5 s`) bouncing off all four walls of **`Glass tone`** through a tight ringing filter (`Flt width 0.8 oct`, `Q 4.0`, `C4–C5`).
- **Two ways** — **`Bipolar`** emitter shooting forwards and backwards in staggered 4-particle bursts (`Rate 4 Hz`, `Burst 4`, `Spread 60%`) over **`Choir "ahh"`** (`C3–C5`).
- **Rain bursts** — Four tight bursts of 8 particles per second (`Rate 4 Hz`, `Burst 8`, `Friction 50%`, `Lifetime 0.4 s`) over **`Rain texture`** for rhythmic crackle (`Any key`).

### FX (3)
- **Falling sparks** — Top-edge downward shower (`270°`, `Force 60%`, `Rate 20 Hz`) over **`Glass tone`** pitched an octave down (`Pitch −12 st`) with smooth `Glide 0.4 s` filter tails (`C4–C5`).
- **Fireworks** — Explosive 12-particle **`Rain texture`** bursts (`Rate 1.5 Hz`, `Burst 12`, `Width 360°`, `Friction 45%`) jumping randomly across the spectrogram (`Random steps → Left and right`, `Any key`).
- **Breathing out** — **`Rain texture`** swell where two **`Rise once`** modulators accelerate **`Force`** and widen **`Flt width`** as you hold a note (`Blur 35%`, `Grains 40`, `Any key`).

### Psytrance (1)
- **Psy spray, two ways** — Two counter-spinning emitters shooting toward each other (`Emitter 2` a fifth up at `+7 st`, `Ramp up 1.2 Hz` vs `Ramp down 1.5 Hz` on `Angle`, `Wrap` all edges) over **`Choir "ahh"`** for swirling breakdown textures (`C3–C5`).

## Three quick recipes (starting points)

1. **Lush vocal or field-recording ambient pad.** Start from **`Pad > Still cloud`**, then drag a sustained vocal, guitar chord, or piano tail onto the spectrogram. Resize the emitter box to cover the middle `60%` of the sample, raise **`Blur`** to `65–80%`, keep **`Force`** gentle (`6–12%`), and turn on **Emitter 2** at **`Pitch +12 st`** (`Level 35%`, **`Grains 16`**) for an instant airy shimmer layer. Follow with [Hall](hall.md) (`Mix 35%`).
2. **Swirling stereo psytrance breakdown texture.** Load **`Psytrance > Psy spray, two ways`** (or **`Texture > Two sprinklers`**), switch **Emitter 2** to **`Height sets: Pan`** so one layer sparkles through moving bands while the other swirls wide from left to right, and push **Emitter 1 `Q`** to `2.5–3.5` for extra resonant whistles. Run into a synced ping-pong [Echo delay](echo-delay.md) and automate **`Force`** or **`Flt width`** upward into the drop.
3. **Glitchy backwards-and-forwards rhythmic bed from a drum loop.** Drop a drum or percussion loop onto the spectrogram, load **`Rhythm > Two ways`**, go to **`Sound`** and turn **`Keys change pitch`** **off** (so every key keeps the original drum pitch), then set **`Sides: Bounce`**, **`Lifetime`** to `0.6–1.2 s`, and **`Flt width`** to `3.5–5.0 oct`. Lower **`Force`** to `20–35%` and adjust **`Rate`** / **`Burst`** / **`Spread`** until the alternating forward and reverse bursts lock into a textured groove.

## If it does not sound right
- **I see particles moving in the picture, but hear no sound:** Emit animates a silent **`Preview`** whenever no note is playing. Play a MIDI note, press keys on your computer keyboard, or click empty space on the spectrogram to hear it.
- **No particles appear even when I play a note:** check that at least one emitter has **`On`** enabled (on **`Emitter 1`** or **`Emitter 2`**), and check **`Level`** (both on the emitter tab and on the **`Sound`** tab).
- **The sound keeps ringing long after I let go of the key:** particles already in flight always finish their **`Lifetime`** (`up to 8 s`). Shorten **`Lifetime`** (for example `0.3–1.0 s`) for tighter releases.
- **Changing `Flt width` or `Q` does nothing:** check **`Height sets`** at the top of the emitter tab — in **`Pan`** mode the per-particle band filter is bypassed so particles play full-range across stereo. Switch back to **`Filter`** to use **`Flt width`** and **`Q`**.
- **Changing `Spread` does nothing:** **`Spread`** spaces multiple particles within a single shot, so it only acts when **`Burst`** is set to **`2`** or higher.
- **High notes sound slightly gritty or metallic:** turn on the device's **High quality** switch (in the web engine) — or play in **421Thalamus** — for cleaner windowed-sinc grain interpolation on pitched-up notes.
- **Every key plays the exact same pitch:** open the **`Sound`** tab and switch **`Keys change pitch`** back **on**.
