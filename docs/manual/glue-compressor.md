# Glue Compressor: a plain-language guide

Glue Compressor is a **classic console-style bus compressor** built to make a group of tracks — drums, synths, vocals, or an entire mix — feel cohesive and played together. It pairs the classic stepped **`2:1` / `4:1` / `10:1`** ratios and **`0.1–30 ms`** attacks with a dual-stage **`Auto` release**, a **`Detector HPF`** so sub-bass does not pump the highs, a **`Range`** ceiling so gain reduction never goes too far, a **`Mix`** dial for instant parallel crush, and an output **`Soft clip`**. It has **zero latency** (no look-ahead), runs identically in both **421Thalamus** and the **web engine** (including exports, freezes, and bounces), and appears under **Dynamics** in the **Effects browser** and the **＋ Add effect** menus (short mixer name: **`Glue`**).

*(Need an external **Sidechain** key, RMS/peak detector blend, adjustable knee, or 6 ms look-ahead? Use [Compressor](compressor.md). Want all-in-one drum drive, crunch, transients, and tuned sub boom? Use [Drum Bus](drum-bus.md). Want audio-rate kick-triggered ducking? Use [Ducker](ducker.md). Want band-by-band glue? Use [Multiband Dynamics](multiband-dynamics.md). Want standalone oversampled peak clipping or true-peak limiting after Glue Compressor? Use [Clipper](clipper.md) or [Limiter](limiter.md).)*

(Source of every name, range, and default below: `GDB`, `ND('glue')`, `gdbGlueCore`, `gdbGlueDraw`, `gdbGlueHnd`, and `FXMETA.glue` in `index.html`, plus `al::gdb::Glue` in `native/engine/core/dev_gdb.h` and `fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, a white dot shows how loud it is on the curve, and the amber line above it how much the Glue Compressor turns it down right now, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Glue Compressor on a group bus, drum bus, or the master channel.** A fresh Glue Compressor opens on **Bus > Gentle mix glue** (`Threshold −10 dB`, `Ratio 2:1`, `Attack 30 ms`, `Release Auto`, `Make-up +1 dB`) so it is ready for subtle mix cohesion right away. Open **Preset** at the top of the right panel for **8 starting points** across **Bus** and **Master**.
2. **Read the display from left to right:**
   - **Gain-reduction meter (left):** a moving-coil style arc running from **`0 dB`** (right) to **`20 dB`** (left), with red ticks starting at **`12 dB`** and a live numeric **`−X.X dB`** readout in the top-left corner. For subtle mix or master glue, aim for the needle to kiss **`1` to `3 dB`**; for punchy drum bus glue, **`3` to `6 dB`**.
   - **`IN / OUT` transfer curve (right):** plots input level (`−40` to `0 dB` horizontal) against output level (`−40` to `0 dB` vertical) over a dashed 1:1 line. The amber line shows the fixed **`6 dB` soft knee**, **Ratio** bend, **Range** ceiling (where the curve returns to a 1:1 slope once reduction reaches Range), and **Make-up** lift. A moving **white dot** rides the curve at your live input level.
   - **Bottom summary strip:** shows `RATIO`, `ATK`, and `REL` at a glance, plus `HPF ... HZ`, `MIX ...%`, and `CLIP` whenever those extras are active.
3. **Switch between the three right-hand tabs:** **Glue** holds the five main compression controls (`Threshold`, `Range`, `Ratio`, `Attack`, `Release`), **Detector** holds `Detector HPF`, and **Output** holds `Make-up`, `Mix`, and `Soft clip`. Fortuan remembers your last open tab.

Tips:
- **Zero latency & no hidden make-up:** unlike [Compressor](compressor.md), Glue Compressor adds **0 ms latency** (safe for live playing and tight drum tracking) and **no hidden automatic make-up gain**, so you stay in full control of output loudness with **Make-up**.
- **Stereo-linked detector:** left and right channels are always turned down by the same amount, keeping panned hi-hats, guitars, and stereo pads rock-solid in the centre image.
- **Built-in Assistant workflows:** when you ask Fortuan's Assistant to **master** a song or **glue** a group of tracks, it automatically reaches for **Glue Compressor** and level-matches your variants for fair A/B comparison.

## Direct picture handle
- **Amber dot (`Threshold`):** drag left or right on the **`IN / OUT`** transfer curve to set **Threshold** (`−40` to `0 dB` in `0.5 dB` steps).

## What each control does, in sound terms

### Preset menu (top of right panel)
- **Preset**: 8 curated starting points across **Bus** and **Master** (listed below).

### `Glue` tab
- **Threshold** (`−40 to 0 dB`, default `−10 dB`, dial + canvas dot): the level where compression starts. Because Glue Compressor uses a fixed **`6 dB` soft knee**, gentle compression eases in starting `3 dB` below Threshold so transitions sound smooth rather than sudden. Lower **Threshold** until the needle moves as far as the track needs.
- **Range** (`1 to 24 dB`, default `24 dB`, dial): caps the maximum gain reduction the compressor is ever allowed to apply. Leave at **`24 dB`** for normal bus compression, or lower it to **`4–8 dB`** on a master bus so an unusually loud section or drum fill can never make the mix collapse.
- **Ratio** (`2:1`, `4:1`, `10:1`, menu; initial preset `2:1`, double-click/core default `4:1`): how strongly peaks above Threshold are held back:
  - **`2:1`**: open, invisible cohesion — the classic setting for mix buses, synth buses, and mastering.
  - **`4:1`**: firmer punch and body — the go-to choice for drum groups, backing vocals, and louder masters.
  - **`10:1`**: aggressive clamp — turns Glue Compressor into a tight peak tamer or a heavy parallel-compression smash.
- **Attack** (`0.1 ms`, `0.3 ms`, `1 ms`, `3 ms`, `10 ms`, `30 ms`, menu; initial preset `30 ms`): how quickly the compressor reacts once the signal crosses Threshold:
  - **`30 ms` / `10 ms`**: slow attacks that let kick clicks, snare cracks, and guitar picks pass through untouched before gently tightening the sustain behind them — key to punchy bus glue.
  - **`3 ms` / `1 ms`**: catches sharper spikes cleanly on vocals, dense synth stacks, and wild percussion.
  - **`0.3 ms` / `0.1 ms`**: grabs transients immediately to build thick, pumping parallel-compression layers.
- **Release** (`0.1 s`, `0.3 s`, `0.6 s`, `1.2 s`, `Auto`, menu; default **`Auto`**): how quickly gain returns to normal after a peak:
  - **`0.1 s`**: fast, lively recovery that makes drums breathe and bounce with the groove.
  - **`0.3 s` / `0.6 s`**: medium, musical recovery for vocal groups and melodic buses.
  - **`1.2 s`**: slow, steady smoothing for sustained layers where you want minimal movement.
  - **`Auto`**: a **dual-stage** console release that uses a fast **`0.1 s`** release after brief transients and blends in a slower **`0.4 s` / `1.6 s`** stage during sustained loud sections (whichever is deeper wins). Short hits stay snappy while full choruses glide smoothly without pumping.

### `Detector` tab
- **Detector HPF** (`20 to 300 Hz`, default `20 Hz` = off, dial): a `12 dB/oct` high-pass filter applied **only to what the compressor listens to** — your actual bass frequencies pass straight through untouched. At `20 Hz` the filter is bypassed; raising it to **`60–120 Hz`** stops deep sub-bass and kick thump from pulling down your snare, hi-hats, vocals, or stereo pads.

### `Output` tab
- **Make-up** (`0 to +24 dB`, default `0 dB` [initial preset `+1 dB`], dial): clean output gain added after compression (smoothed over `20 ms` for click-free automation). Use it to match bypassed and active volume so you judge tone and punch fairly. Applied *before* **Mix**, so `Mix 0%` always outputs the exact dry level regardless of Make-up.
- **Mix** (`0 to 100%`, default `100%`, dial): blends the compressed signal with the untouched original (smoothed over `20 ms`). Lowering **Mix** to **`25–55%`** gives built-in, zero-latency **parallel ("New York") compression** — all the natural attack of the dry track with thick, dense sustain underneath.
- **Soft clip** (`Off` / `On`, default `Off`, checkbox): gentle output peak rounding sitting after **Mix**. Audio passes cleanly up to **`−3.1 dBFS`**, then bends smoothly so peaks can never cross **`0 dBFS`**. Switch it on for extra analog-style density on loud drum buses or masters.

### Built-in presets (8)
- **Bus (6):**
  - **Gentle mix glue** *(initial preset)* — `−10 dB`, `2:1`, `30 ms`, `Auto`, `+1 dB` make-up. About 1 dB on a whole mix so parts hold together without sounding squeezed.
  - **Drum bus glue** — `−16 dB`, `4:1`, `10 ms`, `Auto`, `+3 dB`, `HPF 90 Hz`. 2 to 4 dB on a drum group while ignoring the kick's lowest sub notes.
  - **Drum punch (slow attack)** — `−18 dB`, `4:1`, `30 ms`, `0.1 s`, `+4 dB`, `HPF 60 Hz`. Slow attack lets every hit snap through while fast release adds rhythmic bounce.
  - **Drum slam (parallel)** — `−28 dB`, `10:1`, `0.3 ms`, `0.1 s`, `+10 dB`, `Mix 45%`, `Soft clip On`. Heavy New York parallel smash blended under the dry kit.
  - **Music bus** — `−12 dB`, `2:1`, `10 ms`, `0.6 s`, `+1.5 dB`, `HPF 60 Hz`. Smooths synths, guitars, and keys together on one bus.
  - **Vocal group** — `−14 dB`, `4:1`, `3 ms`, `0.3 s`, `+3 dB`, `HPF 120 Hz`. Holds backing vocals or stacked harmonies cleanly in place.
- **Master (2):**
  - **Master glue (1-2 dB)** — `−8 dB`, `2:1`, `30 ms`, `Auto`, `+1 dB`, `Range 6 dB`, `HPF 60 Hz`. The classic finishing touch before a limiter: 1 to 2 dB with a 6 dB safety ceiling.
  - **Loud master** — `−14 dB`, `4:1`, `10 ms`, `Auto`, `+3 dB`, `Range 8 dB`, `HPF 90 Hz`, `Soft clip On`. Firmer glue and soft-clipped peaks for loud club and electronic masters.

## Four quick recipes (starting points)

1. **Classic 2 dB master bus glue.** Place Glue Compressor before your [Limiter](limiter.md) on the master channel and load **Master > Master glue (1-2 dB)** (`Ratio 2:1`, `Attack 30 ms`, `Release Auto`, `Range 6 dB`, `Detector HPF 60 Hz`). Play the loudest chorus or drop and adjust **Threshold** until the needle gently ticks **`1` to `2 dB`** on the main beats. Open **Output** and set **Make-up** to **`+1` to `+2 dB`** so toggling the device off and on stays the same perceived loudness — the mix should simply feel tighter and more finished.
2. **Punchy drum bus without losing kick weight.** Put Glue Compressor on your Drums group and start from **Bus > Drum bus glue** (`Ratio 4:1`, `Attack 10 ms`, `Release Auto`, `Detector HPF 90 Hz`). Want even bigger snare and kick snap? Switch **Attack** to **`30 ms`** and **Release** to **`0.1 s`** (like **Drum punch**), aim for **`3` to `5 dB`** on the needle, and raise **Detector HPF** toward **`100–130 Hz`** if heavy 808s pull down the hi-hats.
3. **One-knob New York parallel drum smash.** Load **Bus > Drum slam (parallel)** (`Ratio 10:1`, `Attack 0.3 ms`, `Release 0.1 s`, `Make-up +10 dB`, `Mix 45%`, `Soft clip On`) on a drum bus or breakbeat loop. Lower **Threshold** until the needle swings deep (**`10–16 dB`**), then open the **Output** tab and ride **Mix** up from **`0%`** until the kit swells with fat, exciting sustain (usually **`25–50%`**) while every original transient stays crisp.
4. **Cohesive synth or vocal stack.** Route your pads, leads, and chords (or lead + harmony vocals) into a group and load **Bus > Music bus** (`2:1`, `10 ms`, `0.6 s`, `HPF 60 Hz`) or **Bus > Vocal group** (`4:1`, `3 ms`, `0.3 s`, `HPF 120 Hz`). Pull **Threshold** down for **`2` to `4 dB`** of steady needle movement so layered parts sit at one glued distance instead of poking out one by one.

## If it does not sound right
- **The needle never moves:** the incoming audio is quieter than **Threshold** (or **Detector HPF** is cutting out a pure sub-bass track). Drag the amber dot left to lower **Threshold** until the white dot moves past it, or lower **Detector HPF** back toward **`20 Hz`** on a bass-only track.
- **The whole mix or cymbals pump every time the kick hits:** open the **Detector** tab and raise **Detector HPF** to **`80–130 Hz`** so the kick's sub energy stops driving the detector, or switch **Release** to **`Auto`** and **Attack** to **`30 ms`**.
- **The track sounds louder (or quieter) when I toggle Glue Compressor on:** Glue Compressor has no automatic make-up gain. Open the **Output** tab and adjust **Make-up** until active and bypassed match in loudness (or lower **Threshold** / turn off **Soft clip** if peaks are distorting).
- **The needle stops moving past `6 dB` or `8 dB` even when I lower Threshold:** check the **Range** dial on the **Glue** tab — the **Master** presets cap **Range** at **`6 dB`** or **`8 dB`** on purpose. Turn **Range** back up toward **`24 dB`** if you want deeper compression.
- **I set Threshold to `0 dB`, but the amber dot on the curve jumped to `−10 dB`:** this is a display-only quirk at exact `0 dB`; the audio still uses `0 dB` (confirmed by the **Threshold** dial under **Glue**).
- **I want another track (like a kick) to trigger Glue Compressor:** Glue Compressor does not have an external sidechain input. Use [Compressor](compressor.md) (with its **Sidechain** selector) or [Ducker](ducker.md) instead.
