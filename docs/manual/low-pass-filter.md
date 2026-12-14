# Low-pass filter: a plain-language guide

Low-pass filter is Fortuan's fast, two-knob **12 dB/oct low-pass filter** for instant tone darkening, breakdown sweeps, soft top-end roll-offs, and resonant acid squelch. With just **Cutoff**, **Resonance**, **Gain**, and **28 built-in presets**, it is the quickest way to take harshness off a sound or automate a clean filter sweep without opening a multi-model rack.

Low-pass filter adds **zero latency** in both **421Thalamus** (running a smooth TPT state-variable low-pass) and the **web engine** (running a standard 2-pole low-pass biquad), sits under **EQ & filter** in the `＋ Add effect` popup and **Tone & colour** in the left **Effects** browser, and appears in the Mixer's effects rack as **`LPF`**.

*(Want 7 character models like Ladder 24, Diode 24, MS-20, Comb, or Formant vowels with built-in Drive and Mix? Use [Filter](filter.md). Want an LFO or envelope follower moving the filter automatically? Use [Auto Filter](auto-filter.md). Want drawn tempo-synced filter rhythms? Use [LFO Shaper](lfo-shaper.md) in **Filter** mode. Need a high-pass cut or multi-band EQ? Use [Pro EQ](pro-eq.md).)*

(Source of every name, range, and default below: `FXDEF.filter`, `HND.filter`, `vizFilter`, `ineVizFilter`, `FXPRE.filter`/`FXSPEC.filter`, `FXCAT`, `FBG`, `FXDESC.filter`, `SDL_FX.filter`, `DVANC.filter`, and `mkFxNode` in `index.html`, plus `nb::Filter` in `native/engine/core/dev_nb.h` and `native/engine/core/fx_defaults.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Low-pass filter onto a track and drag the green dot.** A new Low-pass filter opens at **`Init > Default settings`** (`Cutoff: 2500 Hz`, `Resonance: 1.0`) in display-first mode, keeping the controls tucked out of the way until you hover the picture or click the **Eye** button.
2. **Read the frequency display:**
   - **Grid (`20 Hz` to `20 kHz`):** logarithmic frequency scale with subtle vertical reference lines at **`100`**, **`1k`**, and **`10k`**.
   - **Bright green curve & fill:** shows the gentle `12 dB/oct` low-pass roll-off above **Cutoff** and the resonant peak around it, shaded back to the `0 dB` reference line.
   - **Bottom corner tick:** shows the exact **Cutoff** frequency readout right below the curve.
   - **Green `Cutoff · Q` dot:** drag **left or right** to sweep **Cutoff** (`40 Hz` to `18000 Hz`) and **up or down** to raise or lower **Resonance** (`0.1` to `18`). Hovering or dragging shows a live pill (`Cutoff · Q  <freq> · <q>`).
3. **Fine-tune or browse presets:** hover the display (or click the **Eye** button to pin the side rail open) to pick from **28 built-in presets**, dial in exact **Cutoff** and **Resonance** knob values, or balance output loudness with **Gain**.

Tips:
- **Zero latency and Render Ahead friendly:** Low-pass filter introduces zero delay, works seamlessly during live playing, and stays compatible with background **Render Ahead**.
- **Smooth automation in 421Thalamus:** 421Thalamus glides both **Cutoff** (on a musical logarithmic scale) and **Resonance** over `15 ms`, so fast breakdown sweeps and automation curves stay click- and zipper-free.
- **Instant tonal framing in chains:** pair Low-pass filter with [Drive](drive.md) for a warm telephone or lo-fi tone, or place it at the end of a [Bitcrusher](bitcrusher.md) + [Chorus / Flanger](chorus.md) chain around `4.5 kHz` (`Resonance 0.7`) to turn bright keys into dusty lo-fi keys.

## What each control does, in sound terms

### Header & hover bar
- **Power (`⏻`):** bypasses Low-pass filter cleanly so you can A/B the filtered tone against the original track.
- **Preset** (`‹` / `›` arrows and dropdown): choose from **28 built-in presets** grouped into **Init**, **Dark**, **Soft**, **Resonant**, **Extreme**, and **Psytrance**.
- **Eye button:** pins the side rail open (keeping **Cutoff**, **Resonance**, and **Gain** visible at all times) or folds it back to display-first hover mode. *(In **On the picture** mode, **Cutoff** and **Resonance** appear as compact chips beside the green dot while **Preset** and **Gain** sit in the overflow drawer.)*

### Knobs and output fader
- **Cutoff** (`40 Hz` to `18000 Hz`, default `2500 Hz`): sets the corner frequency where higher frequencies begin rolling off smoothly at `12 dB/oct`.
  - **`40–400 Hz`:** deep sub and muffled "next-room" lows — hides almost all mids and highs for intros, underwater breaks, or isolating kick/sub weight.
  - **`500–3500 Hz`:** warm, focused midrange — ideal for dub sends, softened pads, lo-fi keys, telephone effects, and acid sweeps.
  - **`4500–12000 Hz`:** gentle top-end polish — removes harsh digital sizzle, cymbal fizz, or brittle synth air without making the track sound dull.
- **Resonance** (`0.1` to `18`, default `1.0`): boosts a narrow peak right at the **Cutoff** frequency (in the audio engine, the number sets roughly `+0.1 dB` to `+18 dB` of resonant emphasis).
  - **`0.5–1.5`:** smooth, natural roll-off with little or no peak — best for invisible tone softening and clean breakdown sweeps.
  - **`2.0–7.0`:** noticeable vocal/nasal emphasis and wah-like colour — great for dub sends, vowel-style midrange focus, and warm bass growl.
  - **`8.0–18.0`:** sharp, aggressive acid squelch and high-Q ringing — makes sweeps cut right through a dense mix.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`): output level fader on the device frame (`dug`) for restoring volume after heavy high-end cuts or pulling back loud resonant peaks (double-click to reset to `0 dB`).

### Built-in presets (28)
- **Init (1):** Default settings (`2500 Hz`, `Q 1.0`).
- **Dark (5):** Muffle (`400 Hz`, `Q 0.7`), Underwater (`800 Hz`, `Q 3.0`), Sub only (`120 Hz`, `Q 0.7`), Kick body (`250 Hz`, `Q 2.0`), Dub send dark (`1500 Hz`, `Q 2.0`).
- **Soft (7):** Warm low-pass (`4500 Hz`, `Q 0.7`), Tape roll-off (`9000 Hz`, `Q 0.5`), De-harsh (`12000 Hz`, `Q 0.7`), Pad soften (`3200 Hz`, `Q 1.0`), Gentle top cut (`7000 Hz`, `Q 0.9`), Radio dull (`3500 Hz`, `Q 1.5`), Soft top cut (`5500 Hz`, `Q 2.0`).
- **Resonant (8):** Rez bass (`300 Hz`, `Q 8.0`), Acid (`700 Hz`, `Q 14.0`), Squelch (`1100 Hz`, `Q 10.0`), Wow (`500 Hz`, `Q 12.0`), Vowel ooh (`650 Hz`, `Q 6.0`), Vowel aah (`1400 Hz`, `Q 6.0`), Mid pinch (`1800 Hz`, `Q 5.0`), Bright wah (`2600 Hz`, `Q 7.0`).
- **Extreme (5):** Sweep start (`200 Hz`, `Q 4.0`), Resonant ping (`900 Hz`, `Q 18.0`), Self-whistle (`2000 Hz`, `Q 18.0`), Cave (`600 Hz`, `Q 5.0`), Top cut 3 kHz (`3000 Hz`, `Q 4.0`).
- **Psytrance (2):** Break: lead at 1.5 kHz (`1500 Hz`, `Q 0.9`), Acid, mid resonance (`900 Hz`, `Q 9.0`).

## Four quick recipes (starting points)

1. **Classic breakdown filter sweep on a lead or full synth group.** Load **Psytrance > Break: lead at 1.5 kHz** (`1500 Hz`, `Q 0.9`) or **Extreme > Sweep start** (`200 Hz`, `Q 4.0`). Automate **Cutoff** smoothly upward from `250–1500 Hz` up to `18000 Hz` over 4 or 8 bars heading into the drop — keeping **Resonance** around `0.9–3.5` for a wide, clean build or pushing it to `6–10` for dramatic tension.
2. **Squelchy acid or resonant psy lead.** Start from **Psytrance > Acid, mid resonance** (`900 Hz`, `Q 9.0`) or **Resonant > Acid** (`700 Hz`, `Q 14.0`) on a bright saw or square synth. Automate **Cutoff** between `400 Hz` and `4500 Hz` across phrases, trim **Gain** down by `−3` to `−6 dB` so the resonant peak does not clip downstream, and optionally follow with [Drive](drive.md) to round the peak into warm grit.
3. **Warm pad or dusty lo-fi keys without losing body.** Load **Soft > Pad soften** (`3200 Hz`, `Q 1.0`) or **Soft > Warm low-pass** (`4500 Hz`, `Q 0.7`) on bright pads, arps, or keys that fight with your vocals or hats. For an instant lo-fi telephone colour, set **Cutoff** around `2600 Hz` with **Resonance `2.0`** and place [Drive](drive.md) (`Drive 40%`, `Mix 60%`) right after it.
4. **Dark dub echo send or deep sub-only layer.** On a Return track right before [Echo delay](echo-delay.md) or [Timeless delay](timeless-delay.md), load **Dark > Dub send dark** (`1500 Hz`, `Q 2.0`) so only warm midrange echoes bloom behind the dry track. To isolate pure sub weight from a layered bass, start from **Dark > Sub only** (`120 Hz`, `Q 0.7`) and slide **Cutoff** between `90` and `160 Hz` by ear.

## If it does not sound right
- **High Resonance (`10–18`) gets very loud or piercing:** at high **Resonance**, the filter boosts frequencies around **Cutoff** by up to `+18 dB`. Pull the **Gain** fader down to compensate, lower **Resonance** to `6–9`, or put [Drive](drive.md) or [Clipper](clipper.md) after it — or switch to [Filter](filter.md) (**Ladder 24** / **Diode 24** / **MS-20 12**) for built-in analogue peak saturation.
- **The green curve looks taller or droopier than what I hear at very low or very high Resonance:** the curve and green dot currently plot **Resonance** as a linear Q ratio while the audio engine applies it in decibels, and the dot stops descending visually below `0.71` even while **Resonance** continues down to `0.1`. Use the **Resonance** knob in the hover dock or side rail for fine settings below `0.7`, and trust your ears for the exact peak height.
- **I want a steeper `24 dB/oct` cut, a high-pass/band-pass/notch filter, or a dry/wet Mix control:** Low-pass filter is intentionally a lightweight `12 dB/oct` low-pass only. Switch to [Filter](filter.md) for `24 dB/oct` models, five filter shapes, built-in **Drive**, and parallel **Mix** (or [Pro EQ](pro-eq.md) for surgical cuts up to `48 dB/oct`).
- **A fast Cutoff sweep sounds slightly steppy in the web engine:** switch to **421Thalamus** (Fortuan's default native engine), where both **Cutoff** and **Resonance** glide smoothly over `15 ms` on every move — or use [Filter](filter.md) / [Auto Filter](auto-filter.md), which smooth sweeps per sample in both engines.
- **Turning Low-pass filter on makes the track quieter:** cutting bright harmonics naturally lowers overall loudness; nudge the **Gain** fader on the right edge of the device up by `+1` to `+3 dB` to level-match your A/B comparison.
