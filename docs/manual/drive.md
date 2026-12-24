# Drive: a plain-language guide

Drive is a fast, single-band saturation and distortion effect with **ten distinct waveshaping curves**. Use it whenever you want to warm up a thin synth or bass, thicken a kick drum, add crunchy harmonic glue to a drum bus, push an acid line into gritty overdrive, or smash a sound with fuzz or wavefolding — all from one compact panel.

Drive runs on the exact same zero-latency saturation core as [Saturate](saturate.md) in both **421Thalamus** and the **web engine** (processing the full signal in one band instead of splitting into three), sits under **Colour & distortion** in the `＋ Add effect` popup and **Tone & colour** in the left **Effects** browser, and appears in the Mixer's effects rack as **`Drive`**.

*(Want all-in-one drum drive, upper-band crunch, transients, and tuned sub boom? Use [Drum Bus](drum-bus.md). Want to distort Low, Mid, and High frequencies separately with different models and levels? Use [Saturate](saturate.md). Want to shave peaks cleanly at an exact dB ceiling? Use [Clipper](clipper.md). Want lo-fi bit-depth and sample-rate grit? Use [Bitcrusher](bitcrusher.md).)*

(Source of every name, range, and default below: `FXDEF.drive`, `HND.drive`, `vizDrive`, `FXPRE.drive`/`FXSPEC.drive`, `sndSatCore`, `SNDS_MODELS`, `SNDS_TIP`, `sndSatSel`, `sndSatDefs`, `SQ_HOOKS.reg('drive', ...)`, and `DVANC.drive` in `index.html`, plus `sat::Drive` in `native/engine/core/dev_sat.h` and `native/engine/core/fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- The picture is one wave: thin as it comes in, bold as it leaves, bent through the curve the engine uses. Drag its side for **Drive** and the ring for **Bias**. **Model**, at the top of the dials, chooses one of the ten curves below; a preset brings its own, and the group **Curves** has presets that use the other nine. While sound passes, the wave is as high as the sound is loud, so you see how hard the curve bends it.
- **Output** (`-24 to +24 dB`, default `0 dB`) sets the level after the blend, as in [Saturate](saturate.md). Every preset sets it so that Drive comes out about as loud as what goes in, at most 2.5 dB louder. Songs saved before keep their level.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Drive onto a track and drag the orange dot.** A new Drive starts at **`Init > Default settings`** (`Model: Rational`, `Drive: 30%`, `Mix: 100%`, `Tone: 20000 Hz`, `Bias: 0%`) in display-first mode (controls fold cleanly until you hover the picture or click the **Eye** button).
2. **Read the transfer-curve display:**
   - **Diagonal faint line:** clean 1:1 reference (sound leaves untouched).
   - **Bright orange curve (`IN →`):** bends steeper and flatter as **Drive** increases, and relaxes back toward the diagonal line as you lower **Mix**. Its warm glow pulses gently with your live audio level.
   - **Top-left readout:** shows **`drive <N>% · mix <N>%`**.
   - **Orange `Drive · mix` dot:** drag **up or down** for **Drive** (`0–100%`) and **left or right** for **Mix** (`0–100%`).
3. **Pick a flavour and polish it:** hover the display (or click the **Eye** button to pin the side rail open) to choose any of the **10 saturation Models**, browse **23 built-in presets**, warm up even harmonics with **Bias**, tame distortion fizz with **Tone**, or match volume with **Gain**.

Tips:
- **Zero latency and phase-matched parallel blend:** Drive adds no latency, stays compatible with automatic background **Render Ahead**, and keeps the dry and wet paths phase-aligned even when **High quality** is switched on and **Mix** is below `100%`.
- **Automatic level balance and headroom above 0 dBFS:** built-in make-up compensation keeps loudness from jumping wildly as you turn **Drive** up, and every curve continues saturating smoothly past `0 dBFS` instead of hitting a sudden digital wall.
- **Built-in 3 Hz DC blocker:** turning **Bias** or using asymmetrical models (**Tape**, **Diode**, **Rectify**) stays cleanly centred so downstream compressors and sub-bass never drift off zero.
- **Presets keep your chosen Model:** picking any of Drive's 23 built-in presets updates **Drive**, **Mix**, **Tone**, and **Bias** while leaving your active **Model** untouched — so you can pick **Tube**, **Tape**, or **Diode** and step through different drive/mix intensities without losing that colour.

## The ten saturation models
Switching **Model** while audio plays glides smoothly without clicks:
- **Tube**: warm and round, like a valve stage — smooth peak rounding with rich odd harmonics.
- **Tape**: soft and slightly lopsided, like analogue tape — gentle warmth with a touch of even harmonics.
- **Soft**: a gentle cubic bend that stays clean for longer before rounding off — ideal for subtle bus or master glue.
- **Rational** *(default)*: smooth and open, the classic Fortuan Drive curve — forgiving even when pushed hard.
- **Fuzz**: furry, dense, and rich in overtones.
- **Diode**: lopsided, like a diode clipper — strong even overtones and lively midrange bite.
- **Sine**: a smooth bend that curls over at the top for creamy, blooming colour.
- **Clip**: hard flat tops — bright, immediate, and aggressive clipping.
- **Fold**: folds loud peaks back on themselves — metallic, synth-like, and wild.
- **Rectify**: flips the bottom half of the wave upward — raw octave-up grit and sizzle.

## What each control does, in sound terms

### Header & hover bar
- **Power (`⏻`):** bypasses Drive cleanly so you can A/B the added warmth or grit.
- **Preset** (`‹` / `›` arrows and menu): choose from **23 built-in presets** across **Init**, **Subtle**, **Medium**, **Heavy**, and **Psytrance**.
- **Model** (`Tube` to `Rectify`, default `Rational`): selects which of the ten waveshaping curves shapes your sound.
- **Eye button:** pins the right-hand side rail open (revealing **Drive**, **Mix**, **Tone**, **Bias**, **Gain**, and **High quality** at all times) or folds it back to display-first hover mode. *(In **On the picture** mode, **Drive** and **Mix** sit as compact chips beside the orange dot, while **Tone**, **Bias**, **Model**, **Preset**, and **Gain** sit in the overflow drawer.)*

### Knobs, fader, and quality switch
- **Drive** (`0%` to `100%`, default `30%`): how hard the audio is pushed into the chosen curve. Low values (`8–25%`) add subtle harmonic sheen and density; mid values (`30–60%`) give clear crunch, punch, and midrange presence; high values (`70–100%`) deliver full overdrive, fuzz, or aggressive squashing.
- **Mix** (`0%` to `100%`, default `100%`): blends the saturated signal against your untouched dry audio. Lowering **Mix** (`25–65%`) gives instant **parallel saturation** — keeping crisp transients and solid low end while thickening the body underneath.
- **Tone** (`500 Hz` to `20000 Hz`, default `20000 Hz`): smooth low-pass filter on the **wet saturated sound only**. All the way up (`20000 Hz`) is completely off; pulling it down (`2500–12000 Hz`) rounds off harsh distortion sizzle while keeping any dry **Mix** signal bright.
- **Bias** (`−100%` to `+100%`, default `0%`): pushes the wave off-centre before the curve so one half saturates harder than the other. Adds warm **even harmonics** and subtle octave thickness even on symmetrical models like **Tube**, **Soft**, or **Rational**, while the built-in 3 Hz DC blocker keeps the output centred.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`): output level fader on the right edge of the device frame for matching active vs. bypassed loudness (double-click to reset to `0 dB`).
- **High quality** *(Quality toggle in the side rail)*: runs the waveshaper at **2× oversampling with anti-aliasing (ADAA)** so heavy **Drive** and bright curves (**Clip**, **Fold**, **Rectify**) stay free of harsh digital fizz. Turn **High quality** off to drop to 1× ADAA and save CPU on gentle settings.

### Built-in presets (23)
- **Init (1):** Default settings (`30%` / `100%`).
- **Subtle (6):** Tape warmth (`15%` / `100%`), Tube glow (`25%` / `100%`), Master subtle (`8%` / `100%`), Vocal edge, half mixed (`18%` / `50%`), Pad warm (`22%` / `70%`), Gentle, mixed in (`30%` / `60%`).
- **Medium (4):** Kick saturation (`35%` / `80%`), Bass grit (`40%` / `60%`), Drum bus heat (`45%` / `45%`), Crunch (`50%` / `100%`).
- **Heavy (8):** Overdrive (`60%` / `100%`), Parallel crunch (`65%` / `35%`), Lead scream (`70%` / `90%`), Bass parallel (`75%` / `30%`), Distortion (`80%` / `100%`), Fuzz (`85%` / `100%`), Wall of grit (`95%` / `60%`), Total destruction (`100%` / `100%`).
- **Psytrance (4):** Psy bite (`55%` / `70%`), Acid squash (`90%` / `75%`), Rolling bass edge (`28%` / `35%`), Kick top (`20%` / `70%`).

## Four quick recipes (starting points)

1. **Thick, punchy rolling bass without losing sub weight.** Load **Psytrance > Rolling bass edge** (`Drive 28%`, `Mix 35%`) or **Medium > Bass grit** (`Drive 40%`, `Mix 60%`). Switch **Model** to **`Tube`** or **`Diode`**, add **`Bias +15%` to `+25%`** for extra harmonic growl that cuts through on small speakers, and pull **Tone** to **`6000–10000 Hz`** if the top end gets clicky.
2. **Parallel drum bus heat and glue.** Put Drive on your Drums group and start with **Medium > Drum bus heat** (`Drive 45%`, `Mix 45%`) or **Heavy > Parallel crunch** (`Drive 65%`, `Mix 35%`). Switch **Model** to **`Tape`** (for warm punch) or **`Clip`** (for aggressive snap), set **Tone** around **`8000–12000 Hz`** so hi-hats stay silky, and drag the orange dot sideways to dial in the exact **Mix** pocket.
3. **Classic squashed acid or psytrance lead bite.** Place Drive right after [Acid](acid.md) or a resonant [Filter](filter.md) and load **Psytrance > Acid squash** (`Drive 90%`, `Mix 75%`) or **Psytrance > Psy bite** (`Drive 55%`, `Mix 70%`). Try **`Diode`** for snarling midrange bite or **`Fuzz`** / **`Fold`** for wild synth edge, make sure **High quality** is on, and roll **Tone** down to **`5000–9000 Hz`** to tame shrill resonance spikes.
4. **Warm vocal presence or subtle mix-bus polish.** On a vocal, start from **Subtle > Vocal edge, half mixed** (`Drive 18%`, `Mix 50%`) with **Model** on **`Tube`** or **`Tape`** and **`Bias +10%`** so the voice steps forward without sounding distorted. On a master or synth bus, try **Subtle > Master subtle** (`Drive 8%`, `Mix 100%`) with **`Soft`** or **`Tape`** and adjust **Gain** so bypassed and active match in loudness.

## If it does not sound right
- **The orange curve on the display did not change shape when I switched Model or turned Bias:** the display currently previews **Drive** and **Mix** using the classic Rational curve shape even though the audio switches immediately to your chosen **Model**, **Bias**, and **Tone**. Judge models and Bias by ear (or use [Saturate](saturate.md) if you want to see each model's exact curve shape).
- **Picking `Tape warmth`, `Tube glow`, or `Fuzz` kept the previous Model:** Drive's built-in presets change **Drive**, **Mix**, **Tone**, and **Bias** while keeping your current **Model** active. Pick **`Tape`**, **`Tube`**, or **`Fuzz`** in the **Model** dropdown to match the preset's character, or switch back to **`Rational`** for the default sound.
- **High frequencies sound fizzy or brittle at high Drive:** click the **Eye** button to open the side rail, make sure **High quality** is switched on, and pull **Tone** down (`4000–12000 Hz`) — especially on **Clip**, **Fold**, or **Rectify**.
- **My bass lost its deep clean sub when I drove the whole track:** lower **Mix** (`30–50%`) for parallel blend, or switch to [Saturate](saturate.md) so you can keep the **Low** band clean while distorting only the **Mid** and **High** bands.
- **Everything sounds squashed flat with no transient punch:** drag the orange dot to the left to pull **Mix** down (`25–60%`), letting the dry drum or synth attacks cut right through the saturated sustain.
- **Turning Drive on makes the track noticeably louder or quieter:** drag the **Gain** fader on the right edge of the device (or Alt-click **`⏻`** for level-matched compare) so you evaluate harmonic colour rather than volume change.
