# Frequency Shifter: a plain-language guide

Frequency Shifter is a **single-sideband Bode-style frequency shifter and ring modulator** with feedback and an LFO. Unlike a pitch shifter (which multiplies every frequency so chords and melodies stay in tune), a frequency shifter **adds or subtracts a fixed number of Hertz** to every overtone at once. Tiny shifts (`±0.2 to ±5 Hz`) blended with the dry signal create silky detune beating and **endless barber-pole phasing** that climbs or falls forever; larger shifts (`±20 to ±2000 Hz`) break the harmonic spacing of a sound into metallic bells, alien percussion, sci-fi voices, and spiraling risers. It runs in both **421Thalamus** and the web engine with **zero reported latency** (a tiny 31-sample / `~0.7 ms` internal Hilbert filter delay in shift modes, and zero delay in ring modulator mode), and sits in the **Modulation** group of both the Effects browser and the track Add Effect menu.

*(Want classic sweeping phase notches that keep harmonic pitch intact? Use [Phaser](phaser.md). Want warm stereo pitch chorus or jet flanging? Use [Chorus / Flanger](chorus.md). Want filtered vowel or resonant sweeps? Use [Auto Filter](auto-filter.md).)*

(Source of every name, range, and default below: the Frequency Shifter panel, presets, display, handles, and `al-fshift` worklet in `index.html`, and the native engine in `native/engine/core/dev_modulation.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or drag right on the display.** A newly added Frequency Shifter loads **Shift > Barber-pole phaser (slow)** (`Mode: Frequency shift`, `Shift: +0.4 Hz`, `Feedback: 60%`, `Mix: 60%`, `LFO rate: 0.0 Hz`, `LFO depth: 0 Hz`, `Spectrum direction: Up = shift up`, `Output: 0.0 dB`). Open **Preset** for 20 starting points across **Shift**, **Ring mod**, **Creative**, and **Psytrance**, or drag the three coloured dots directly on the display.
2. **Read the live display (`20 Hz` to `20 kHz`):**
   - **Grey spectrum (`input`):** the signal entering Frequency Shifter.
   - **Purple-to-cyan spectrum (`output`):** the shifted or ring-modulated signal leaving it. A short horizontal indicator line near `1 kHz` points right for positive shifts and left for negative shifts.
   - **Lower bar (`SHIFT` or `RING FREQUENCY`):** fills from the center (`0 Hz`) in **purple** for positive values and **cyan** for negative values, with the exact Hertz value underneath. Its scale is zoomed in near `0 Hz` so tiny shifts (`0.1 to 10 Hz`) are easy to dial by hand while still reaching `±2000 Hz` at the ends.
   - **Glowing yellow ball on the lower bar:** appears whenever both **LFO rate** and **LFO depth** are above `0`, gliding back and forth to show the live LFO sweep speed and range.
3. **Closed by default (`display-first`):** Frequency Shifter has 6 knobs, so a newly added device opens with its side rail tucked away. Hover over the display for the bottom dock (or use the anchored chips in **On the picture** view), or click the **eye** button in the top-right corner of the header to reveal all 6 knobs plus **Mode**, **Spectrum direction**, and **Preset**.

Tips:
- **Why tiny shifts create a barber-pole phaser:** at `50–65%` **Mix**, the slightly shifted signal drifts continuously in and out of phase with the dry signal (across the internal 31-sample Hilbert filter delay), and **Feedback** stacks extra shifted copies on top — creating notches that appear to sweep endlessly upward (`+` shift) or downward (`−` shift) without ever resetting.
- **Stereo behaviour:** Frequency Shifter shifts both left and right channels by the same Hertz amount, preserving your track's stereo image while beating against the dry signal when **Mix** is below `100%`. For extra stereo width afterward, follow it with [Stereo Imager](stereo-imager.md) or [Chorus / Flanger](chorus.md).
- **Level-matched presets:** most built-in presets include a small **Output** boost (`+1.5 to +5.0 dB`) so switching between Ring mod, Shift, and bypass stays close in loudness.

## Direct picture handles
You can adjust four controls straight on the canvas:
- **Purple dot on the lower bar (`Shift`):** drag **left** to shift down (to `−2000 Hz`) or **right** to shift up (to `+2000 Hz`). Dragging near the center gives fine `0.1 Hz` precision.
- **Cyan dot on the right (`Feedback`):** drag **up** for more feedback (up to `90%`) or **down** toward `0%`.
- **Yellow dot in the upper area (`LFO rate · depth`):** drag **left or right** for **LFO rate** (`0 to 20 Hz`) and **up or down** for **LFO depth** (`0 to 1000 Hz`).

## What each control does, in sound terms

### Presets, Mode, and Spectrum direction (top of rail / dock)
- **Preset**: 20 starting points across **Shift**, **Ring mod**, **Creative**, and **Psytrance**.
- **Mode** (`Frequency shift` *(default)*, `Ring modulator`, or `Shift + ring`):
  - **`Frequency shift`**: true single-sideband shift — moves every frequency up or down by **Shift** Hz cleanly without generating the mirror-image lower/upper sideband. Best for barber-pole phasing, detuning, spiraling risers, and crisp metallic shifts.
  - **`Ring modulator`**: multiplies the signal by a pure sine wave at the **Shift** frequency, creating both sum (`input + Shift`) and difference (`input − Shift`) frequencies at once. Below `20 Hz` it produces choppy **tremolo**; at `30–150 Hz` it makes classic **robot/Dalek voices** and sub grit; at `400–2000 Hz` it turns drums, hi-hats, and synths into clanging **bells and hi-tech metal**.
  - **`Shift + ring`**: blends the single-sideband shifted output and the ring-modulated output together (`70%` sum) before the feedback loop — denser, crunchier, and more complex than either mode alone.
- **Spectrum direction** (`Up = shift up` *(default)* or `Flipped`):
  - **`Up = shift up`**: positive **Shift** moves frequencies higher, negative **Shift** moves them lower.
  - **`Flipped`**: reverses the shift direction so positive **Shift** moves frequencies **down** and negative **Shift** moves them **up** — handy for inverting a preset or an automation curve in one click. Has no effect in pure **Ring modulator** mode (because a ring modulator already creates both upper and lower sidebands symmetrically).

### Shaping knobs
- **Shift** (`−2000 to +2000 Hz`, default `0 Hz`; `+0.4 Hz` in the initial preset): how many Hertz every frequency is shifted (or the carrier frequency in **Ring modulator** mode).
  - **`±0.2 to ±2 Hz`** with **Mix** around `50–60%` and **Feedback** around `55–75%`: endless barber-pole phaser sweep.
  - **`±2 to ±8 Hz`** at `40–55%` **Mix**, `0%` **Feedback**: gentle beating detune thickener.
  - **`±20 to ±150 Hz`**: warped, detuned percussion, gritty bass, or robot voices (in Ring mod).
  - **`±200 to ±2000 Hz`**: bell tones, glassy shimmer, hi-tech psytrance hats, and sci-fi metallic FX.
- **Feedback** (`0 to 90%`, default `0%`; `60%` in the initial preset): feeds the shifted output back into the input so each pass gets shifted *again*. At **`0%`**, the sound is shifted once cleanly. At **`40–70%`**, small shifts turn into rich barber-pole phasing and medium shifts produce metallic, resonant chimes. At **`75–90%`**, notes smear into long upward or downward **spiraling tails** and sci-fi drones.
- **Mix** (`0 to 100%`, default `100%`; `60%` in the initial preset): blends dry (`0%`) and shifted/ring-modulated (`100%`) audio. Keep **`30–60%`** for barber-pole phasing, subtle detuning, or adding a metallic sheen onto hi-hats and leads while keeping the original punch; push to **`100%`** for full robot voices, tremolo, or pure frequency-shifted sound design.
- **LFO rate** (`0.0 to 20.0 Hz`, default `0.0 Hz`): speed of the sine-wave LFO modulating **Shift**. Slow rates (**`0.1–0.6 Hz`**) create drifting psy sweeps and wobbles; faster rates (**`3–15 Hz`**) add vibrato-like warble and bubbling alien textures.
- **LFO depth** (`0 to 1000 Hz`, default `0 Hz`): how far above and below **Shift** the LFO swings. Both **LFO rate** and **LFO depth** must be above `0` for the LFO to move.
- **Output** (`−12.0 to +12.0 dB`, default `0.0 dB`): output level trim after the dry/wet mix, useful for matching loudness when **Mix** or **Ring modulator** mode drops perceived level.

### Built-in presets (20)
- **Shift (7):** Barber-pole phaser (slow) *(initial preset)*, Gentle detune +5 Hz, Stereo detune thickener, Wobbling shift, Shift up 50 Hz, Shift down 80 Hz, Inharmonic shimmer.
- **Ring mod (6):** Robot voice (30 Hz), Bell metal (440 Hz), Slow ring tremolo (7 Hz), Sub grit 90 Hz, Cyber 150 Hz, Ring sweep.
- **Creative (5):** Spiral feedback, Metallic riser, Shift and ring crush, Drone smear, Phaser-like.
- **Psytrance (2):** FX spiral up, Metal hats.

## Four quick recipes (starting points)

1. **Endless barber-pole phaser or psytrance FX spiral.** Start on the default **Shift > Barber-pole phaser (slow)** (`Shift: +0.4 Hz`, `Feedback: 60%`, `Mix: 60%`) on a sustained pad, acid sequence, or white-noise sweep for a silky phaser that rises forever without turning back. For a dramatic phrase-ending riser, switch to **Psytrance > FX spiral up** (`Shift: +12 Hz`, `Feedback: 70%`, `Mix: 45%`) or **Creative > Spiral feedback** (`Shift: +40 Hz`, `Feedback: 75%`), and automate the purple **Shift** dot upward over the last two bars (or toggle **Spectrum direction** to **Flipped** to make it spiral down into a drop).
2. **Hi-tech metallic hi-hats and percussion.** Put Frequency Shifter on a hi-hat or percussion loop and load **Psytrance > Metal hats** (`Mode: Ring modulator`, `Shift: +1300 Hz`, `Feedback: 0%`, `Mix: 35%`). Drag the purple **Shift** dot slowly between `+700 Hz` and `+1800 Hz` while the beat plays until the hats pick up a crisp, futuristic metallic ring, then adjust **Mix** (`20–45%`) so the original groove stays tight.
3. **Classic robot voice or bell-like synth lead.** On a spoken vocal sample, load **Ring mod > Robot voice (30 Hz)** (`Mode: Ring modulator`, `Shift: +30 Hz`, `Mix: 100%`) or **Ring mod > Cyber 150 Hz** (`+150 Hz`). On a melodic pluck or synth lead, try **Ring mod > Bell metal (440 Hz)** (`+440 Hz`, `Mix: 80%`) or **Shift > Inharmonic shimmer** (`+210 Hz`, `Feedback: 45%`, `Mix: 55%`) to turn ordinary notes into shimmering, glassy bells.
4. **Warm beating detune or choppy tremolo.** To thicken a mono synth or pad without heavy chorus, load **Shift > Gentle detune +5 Hz** (`+5 Hz`, `Mix: 50%`) or **Shift > Stereo detune thickener** (`−3 Hz`, `Mix: 50%`), and dial **Shift** down toward `±1–3 Hz` for a slower, gentler pulse. For a vintage pulsing tremolo on chords or guitars, load **Ring mod > Slow ring tremolo (7 Hz)** (`Mode: Ring modulator`, `Shift: +7 Hz`, `Mix: 100%`) and pull **Shift** to `3–6 Hz` (or lower **Mix** to `50%` for a softer pulse).

## If it does not sound right
- **Chords or melodies sound completely out of tune:** that is how frequency shifting works — adding `+50 Hz` turns `100 Hz` and `200 Hz` (an octave) into `150 Hz` and `250 Hz` (no longer an octave). For in-tune shifting, use **Shift** within `±0.2 to ±5 Hz` (blended with **Mix** around `50%`), or use Pitch & Formant instead when you want musical pitch transposition.
- **Switching Spectrum direction to Flipped changed nothing:** **Spectrum direction** flips single-sideband shifting (**Frequency shift** and the shifted half of **Shift + ring**). In pure **Ring modulator** mode it has no effect because ring modulation produces both upper and lower sidebands equally. (Note also that the lower bar and arrow on the canvas still point in the sign of the **Shift** knob even when **Flipped** is selected.)
- **Feedback rings loudly or keeps building up:** **Feedback** above `70%` sends the signal around the loop many times. Pull the cyan **Feedback** dot down to `40–60%`, lower **Mix**, or trim **Output** (`−3 to −6 dB`).
- **Turning LFO rate down to 0 left the Shift slightly off-center:** lowering **LFO rate** to `0.0 Hz` pauses the LFO wherever it was in its cycle if **LFO depth** is still above `0`. Pull **LFO depth** down to `0 Hz` (bottom of the yellow dot) to stop LFO modulation cleanly.
- **"Stereo detune thickener" did not spread a mono sound wide left and right:** Frequency Shifter shifts left and right by the same frequency, so the thickening comes from beating against the dry signal at `50%` **Mix**. Put [Chorus / Flanger](chorus.md) or [Stereo Imager](stereo-imager.md) after it when you want extra stereo width.
- **The tooltip mentions two dots, but I see a third cyan dot on the right:** the cyan dot on the right controls **Feedback** (`0–90%`), alongside the purple **Shift** dot on the lower bar and the yellow **LFO rate · depth** dot above.
