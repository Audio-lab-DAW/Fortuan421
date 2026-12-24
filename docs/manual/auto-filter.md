# Auto Filter: a plain-language guide

Auto Filter is Fortuan's self-moving multimode filter. It combines **twelve filter types** — from clean 12 and 24 dB cuts, band-pass, notch, peak, talking **Formant / vowel** banks, and metallic **Comb** resonators to warm **Ladder 24**, squelchy **Diode 24**, and screaming **MS-20 12** analogue models — with a tempo-syncable **LFO** and a bipolar **Envelope follower** that sweeps the filter automatically in time with the song or in reaction to every note you play. It runs in both 421Thalamus and the web engine with zero extra latency, and sits in **EQ & filter** (in the track Add Effect menu) and **Tone & colour** (in the Effects browser).

*(Want a static character filter with a separate Output trim and explicit Shape/Oversampling menus? Use **Filter**. Want to draw a custom beat-synced filter shape by hand? Try **LFO Shaper** in Filter mode.)*

(Source of every name, range, and default below: the Auto Filter panel, presets, tooltips, display, and `al-snd-filter` High quality core in `index.html`, and the native engine in `native/engine/core/dev_filt.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or choose a Type.** A newly added Auto Filter loads **Sweeps > Slow low-pass sweep** (**Low-pass 24**, gently drifting with the LFO) so you hear movement right away. Open **Preset** for 40 starting points across **Sweeps**, **Wah and envelope**, **Rhythmic**, **Formant**, **Comb and metal**, **Utility**, and **Psytrance**.
2. **Read the live display:**
   - **Gold curve (`20 Hz` to `20 kHz`, `−48` to `+24 dB`):** shows the filter's base tonal shape (including **Mix**), filled toward `0 dB` over a live amber spectrum of the filtered output. **Low-pass** and **High-pass** types add a cutoff corner tick along the bottom; **Band-pass**, **Notch**, and **Peak** add an octave-width caliper across the band.
   - **Translucent cyan band:** shows the full **LFO** sweep range around your base **Cutoff** (up to `±4 octaves` at `100 %`).
   - **Glowing cyan vertical line + Hz readout:** tracks the live modulated cutoff as the **LFO** and **Envelope follower** move it in real time.
   - **Bottom-right status line:** shows the active **Type** and active LFO speed (such as `· LFO 1/4` when synced or `· LFO 0.08 Hz` when free).
3. **Drag the three dots on the picture, or fine-tune in the side rail.** Auto Filter opens with its side rail visible; click the **eye** button at the top right whenever you want to collapse or reopen the controls.

Tips:
- **Layer LFO and Envelope together:** the LFO and Envelope follower add together onto the same cutoff, so a bass or synth can wobble rhythmically on the beat *and* snap brighter whenever a louder note hits.
- **Smooth, click-free sweeps:** with **High quality On** (the default on new devices), Auto Filter runs at **2× oversampling** with smooth per-sample sweeps and zero-comb dry/wet blending. In 421Thalamus, tempo-synced LFOs stay locked to song bar position and a `2 ms` modulation smoother keeps **Saw** and **Square** LFO edges free of clicks.

## Direct picture handles
You can shape the main filter and modulation settings right on the display:
- **Gold dot (on the curve):** drag **left or right** to set **Cutoff** (`30 to 18000 Hz`), and **up or down** to adjust **Resonance** (`0.3 to 20.0`).
- **Cyan dot (top edge):** drag **left or right** to widen or narrow **LFO amount** (`0 to 100 %`, spanning up to `±4 octaves` around Cutoff).
- **Red dot (bottom edge):** drag **left or right** to set **Env amount** (`−100 to +100 %`) — drag to the **right** of Cutoff so loud hits open the filter, or to the **left** of Cutoff so loud hits close it.

## The twelve filter types
- **Low-pass 12**: gentle 2-pole (`12 dB/oct`) low-pass for natural darkening and open, musical sweeps.
- **Low-pass 24** *(default)*: steeper 4-pole (`24 dB/oct`) low-pass for deep DJ cuts, wobbles, and punchy synth sweeps (flat Butterworth response at low resonance with **High quality On**).
- **High-pass 12**: smooth `12 dB/oct` high-pass for thinning out lows or gentle bright risers.
- **High-pass 24**: tight `24 dB/oct` high-pass for clean DJ build-ups and removing sub rumble.
- **Band-pass**: isolates a focused slice of frequencies around **Cutoff**, cutting both lows and highs — classic for auto-wah, telephone/radio textures, and swirling psy leads.
- **Notch**: carves a narrow dip around **Cutoff** for hollow, phaser-like movement across pads and guitars.
- **Peak**: sweeps a resonant `+12 dB` boost bell across the spectrum to spotlight harmonics without losing the rest of the sound.
- **Formant / vowel**: a parallel vowel filter bank (5 formants with **High quality On** / 421Thalamus; 3 formants in web Classic mode) that makes synths, basses, and pads speak. Turn **Vowel** to morph between **A**, **E**, **I**, **O**, and **U**, and move **Cutoff** to make the vocal tract sound deeper or smaller.
- **Comb**: a short resonant delay tuned to the **Cutoff** frequency (`40 Hz` and up) for metallic rings, flanger-like sweeps, and plucked-string resonances.
- **Ladder 24 (High quality)**: warm Moog-style 4-pole low-pass with saturation inside every stage and automatic bass-weight compensation.
- **Diode 24 (High quality)**: squelchy 303-style 4-pole diode ladder low-pass that bites into gritty acid character with **Drive** raised.
- **MS-20 12 (High quality)**: raw, aggressive 2-pole Sallen-Key low-pass whose resonant feedback soft-saturates so high **Resonance** screams without blowing up.

*(Keep **High quality On** when using **Ladder 24 (High quality)**, **Diode 24 (High quality)**, or **MS-20 12 (High quality)** — in the web engine with **High quality Off**, those three fall back to a plain 12 dB low-pass.)*

## What each control does, in sound terms

### Filter type, LFO shape, sync, and quality (side-rail menus)
- **Type** *(default `Low-pass 24`)*: picks one of the twelve filter circuits above.
- **LFO** (`Sine` *(default)*, `Triangle`, `Saw`, `Square`): chooses the shape of the automatic LFO sweep. **Sine** and **Triangle** glide smoothly back and forth; **Saw** ramps steadily upward and snaps back (ideal for rhythmic risers and pulsing gates); **Square** switches sharply between low and high cutoffs for choppy rhythmic stutters.
- **Rate sync** (`Free` *(default)*, or 13 musical divisions from `1/32` to `4 bars`): locks the LFO speed to the project tempo (`1/32`, `1/16`, `1/16 dotted`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`, `4 bars`). Leave on **Free** to set the speed in Hz with **LFO rate**.
- **High quality** (`On` *(default on new devices)* or `Off`): **On** runs the upgraded 2× oversampled filter engine with smooth per-sample modulation, circuit-internal **Drive**, zero-comb parallel **Mix**, 5-band **Formant**, damped feedback **Comb**, and the three analogue `(High quality)` models. **Off** uses the lighter, faster mode for busy projects or slower machines. Switching presets keeps your **High quality** setting unchanged.

### Filter, modulation, and blend knobs
- **Cutoff** (`30 to 18000 Hz`, default `1200 Hz`; new device starts at `900 Hz` via first preset): the resting frequency point before the LFO and Envelope move it. On **Comb**, it sets the resonant pitch in Hz (`220 Hz` = A2, `440 Hz` = A3). On **Formant / vowel**, `1200 Hz` is natural human voice scale; lower sounds deeper and larger, higher sounds smaller and brighter.
- **Resonance** (`0.3 to 20.0`, default `1.2`; starts at `2.5`): boosts and rings the frequencies right around **Cutoff**. Values around `0.7–1.2` stay smooth and flat; `2.5–6` add clear sweep character; `8–20` create screaming acid peaks and strong metallic ring. On **Comb**, higher values increase feedback sustain (safely capped below runaway).
- **Drive** (`0 to 100 %`, default `0 %`; starts at `5 %`): adds warm saturation. With **High quality On**, Drive pushes the internal filter circuit (**Ladder 24**, **Diode 24**, **MS-20 12**) or filter input (**SVF**, **Comb**, **Formant**), thickening low end and adding grit to high resonance; `0 %` is clean.
- **LFO amount** (`0 to 100 %`, default `0 %`; starts at `45 %`): how far the LFO sweeps **Cutoff** above and below its resting point, reaching up to `±4 octaves` at `100 %`. Set to `0 %` to turn the LFO off.
- **LFO rate** (`0.02 to 20.0 Hz`, default `0.5 Hz`; starts at `0.08 Hz`): speed of the LFO when **Rate sync** is **Free** — from a slow 50-second drift (`0.02 Hz`) to a fast fluttering tremolo-like blur (`20 Hz`). Ignored while **Rate sync** is set to a tempo division.
- **Env amount** (`−100 to +100 %`, default `0 %`): makes **Cutoff** follow the loudness of the incoming audio.
  - **Positive (`+1` to `+100 %`):** louder notes push the filter **open** (classic funk auto-wah, snappy plucks, acid squelch).
  - **Negative (`−1` to `−100 %`):** louder notes push the filter **closed**, and the filter opens back up as the sound decays (dubby ducked chords and breathing pads).
- **Env speed** (`10 to 1000 ms`, default `120 ms`): how quickly the envelope follower reacts to volume changes. Short values (`10–80 ms`) track fast 16th-note hits tightly; `100–200 ms` give classic groovy wah bounce; `300–1000 ms` swell smoothly over long notes.
- **Mix** (`0 to 100 %`, default `100 %`): blends the filtered sound against the untouched dry audio. Great for keeping solid dry bass underneath a resonant **Band-pass**, **Comb**, or **Formant / vowel** sweep.
- **Output** (`-24 to +24 dB`, default `0 dB`): the level after the blend, as in [Filter](filter.md). The presets with a high **Resonance** or **Drive** turn it down, so that none is more than 2.5 dB louder than what goes in.
- **Vowel** (`0.0 to 4.0`, default `1.0`): used only when **Type** is **Formant / vowel**. Smoothly morphs across the five vocal shapes: `0.0` = **A**, `1.0` = **E**, `2.0` = **I**, `3.0` = **O**, `4.0` = **U**.

### Presets (40 built-in)
- **Sweeps (8):** Slow low-pass sweep *(initial preset)*, High-pass riser, DJ filter low-pass, DJ filter high-pass, Band-pass sweep, Underwater, Telephone and radio, Opening filter.
- **Wah and envelope (6):** Auto-wah (envelope), Funk envelope low-pass, Pluck opener, Envelope closer, LFO wah, Envelope and LFO wobble.
- **Rhythmic (4):** Dubstep wobble 1/4, Wobble 1/8, Choppy 1/16, Sawtooth ramp 1/8.
- **Formant (5):** Vowel A to U morph, Talking pad (LFO vowels), Talking bass, Robot vowel, Choir ee.
- **Comb and metal (5):** Comb flange, Metallic resonance, Karplus-like pluck tone, Negative comb hollow, Comb sweep 2 bars.
- **Utility (6):** Notch sweeper, Peak boost sweeper, Lo-fi muffle, Sub only, Rumble remover, Brightness.
- **Psytrance (6):** Psy lead swirl, Acid squelch, Rolling bass filter, Trance gate sweep, Acid 3/16 movement, Break: high-pass build.

## Four quick recipes (starting points)

1. **Tempo-locked dubstep or bass wobble.** Start from **Rhythmic > Dubstep wobble 1/4** (**Low-pass 24**, **Cutoff 500 Hz**, **Resonance 6.0**, **Drive 15 %**, **LFO amount 70 %**, **Rate sync 1/4**, **LFO Sine**). Switch **Type** to **Ladder 24 (High quality)** or **Diode 24 (High quality)** for thicker analogue bite, and automate **Rate sync** between `1/4`, `1/8`, and `1/8 triplet` to build bass fills.
2. **Funky note-triggered auto-wah on clav, guitar, or synth chords.** Start from **Wah and envelope > Auto-wah (envelope)** (**Band-pass**, **Cutoff 700 Hz**, **Resonance 5.0**, **Env amount +70 %**, **Env speed 90 ms**). Lower **Cutoff** slightly if the wah sounds too bright, shorten **Env speed** (`40–70 ms`) for snappier funk stabs, or pull **Mix** to `70–85 %` to keep the dry low-mid body intact.
3. **Psytrance dotted-8th acid groove.** Start from **Psytrance > Acid 3/16 movement** (**Low-pass 24**, **Resonance 12.0**, **Drive 20 %**, **LFO amount 45 %**, **Rate sync 1/8 dotted**, **Env amount +85 %**, **Env speed 120 ms**), or switch **Type** to **Diode 24 (High quality)** for authentic 303 squelch. Because the LFO runs in dotted 8ths against a 16th-note line while the envelope snaps on every hit, even a plain sawtooth sequence immediately comes alive.
4. **Talking synth pad or dubby envelope-ducked chords.**
   - *Talking pad:* load **Formant > Talking bass** (**Formant / vowel**, **Vowel 1.0**, **LFO amount 55 %**, **Rate sync 1/4**), change **Rate sync** to `1 bar` or `2 bars` for slow pad motion, and slowly automate **Vowel** between `0.0` (**A**), `2.0` (**I**), and `4.0` (**U**) while blending **Mix** around `65–85 %`.
   - *Dubby ducked chords:* load **Wah and envelope > Envelope closer** (**Low-pass 24**, **Cutoff 9000 Hz**, **Env amount −70 %**, **Env speed 140 ms**). Each loud chord strike clamps the highs down and lets the brightness bloom back as the chord fades.

## If it does not sound right
- **Turning LFO rate does nothing:** check **Rate sync** in the side rail — when it is set to a musical division (like `1/4` or `1/8`), the tempo controls the LFO speed and **LFO rate** is ignored. Switch **Rate sync** back to **Free** to dial Hz freely.
- **LFO or Envelope is not moving the filter:** make sure **LFO amount** (for LFO) or **Env amount** (for the envelope follower) is above `0 %` (or negative for closing). *(Tip: the **Formant > Talking pad (LFO vowels)** preset loads with **LFO amount** at `0 %` — raise **LFO amount** to `35–60 %` to start the sweep.)*
- **Turning Vowel does nothing:** **Vowel** only applies when **Type** is set to **Formant / vowel**.
- **Ladder 24, Diode 24, or MS-20 12 sounds plain in the browser:** make sure **High quality** is switched **On** in the side rail so the analogue models run instead of falling back to the lightweight low-pass in the web engine.
- **Negative comb hollow stops sounding hollow after tweaking Resonance:** that preset uses a hidden negative comb feedback (`−0.8`) to create its hollow clarinet character, whereas dragging the **Resonance** knob moves it into the positive `0.3–20` range. Reload **Comb and metal > Negative comb hollow** (or use **Filter** with **Model: Comb** and **Shape: Notch**) whenever you want a negative comb.
- **High Resonance or Drive gets too loud or harsh:** keep **High quality On** so 2× oversampling prevents harsh digital aliasing, lower **Resonance** below `8–10`, or pull **Mix** back below `100 %` to balance the sweep against the dry track.
