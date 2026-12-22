# Venom: a plain-language guide

> **Venom is now called Ballistic.** This page describes the old web app's Venom and is kept as history. The current guide is [Ballistic](ballistic.md).

Venom is Fortuan's flagship **dual-oscillator wavetable synthesizer** built for dubstep growls, neuro reeses, wide supersaw leads, psytrance lines, acid squelches, plucks, pads, and sound effects. It pairs **two independent 16-frame scanning wavetable oscillators** (each with up to **16 stereo unison voices**, **9 warp modes**, and audio-rate **cross-FM**), a dedicated **Sub** and **Noise** generator, a **2× oversampled multimode Filter**, **4 ADSR envelopes**, **2 syncable LFOs**, a drawable **MSEG**, **4 auto-labelled Macros**, a **16-slot Mod Matrix**, and a built-in **2× oversampled Distortion, Chorus, Width, and Mono bass** effects rack. Venom runs with **zero latency** in both **421Thalamus** and the **web engine**, ships with **72 built-in presets**, and lives at the top of **Synths** in the **Instruments** browser.

*(For a streamlined single-oscillator wavetable synth that shares custom **`Tables…`** with Venom, see [Wavetable](wavetable.md); for a dedicated vowel-mouth bass synth, see [Growl](growl.md); for classic layered supersaws and pads, see [Plant](plant.md); for dedicated sub or psytrance bass, see [Sub](sub.md), [Psy Bass](psy-bass.md), and [Acid](acid.md); for extra space or rhythmic pumping after Venom, see [Hall](hall.md), [Echo delay](echo-delay.md), and [Ducker](ducker.md).)*

(Source of every wavetable, warp mode, filter, envelope, LFO, MSEG, mod matrix range, effect, knob spec, canvas control, custom table tool, and preset below: `VT`, `VND`, `VWL` (`al-venom`), `VNPRE`, `PS_VENOM`, `VNSRC`, `VNDST`, `VNWRP`, `VNFT`, `VNDT`, `VNLS`, `VNDIV`, `VNSUB`, `VNNZ`, `VNMONO`, `VNP`, `VNL`, `PZDEV.venom`, `vnWinHtml`, `vnStack`, `vnFlt`, `vnEnv`, `vnLfo`, `vnMseg`, `wtu*`, `ivtReg('vn_*')`, and `PRZDEF.venom` in `index.html`, plus `al::inst::Venom` in `native/instruments/venom.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Start from a preset — or scan the waves right in the strip.** Adding Venom loads **`Init`** (`Basic Shapes` at `50%`, open `Low-pass 12` filter). Drag the **left half** of the 3D waveform display to scan **OSC A**, drag the **right half** to scan **OSC B**, and drag the **cyan filter dot** left/right for **`Cutoff`** and up/down for **`Reso`** (every drag auditions an `E2` note).
2. **Use the four pink Macro knobs for instant movement.** Built-in presets wire the first three Macros automatically — **`Macro 1`** sweeps **`Cutoff`**, **`Macro 2`** scans **`A Position`**, and **`Macro 3`** widens **`Detune`** — and each knob renames itself to match its first Mod Matrix target.
3. **Click `EDITOR ▸` for full sound design.** The floating **Venom** editor window opens all ten sections at once: **OSC A**, **OSC B**, **SUB · NOISE & GLOBAL**, **FILTER**, **ENVELOPES 1 & 2**, **LFOs 1 & 2**, **MOD MATRIX**, **EFFECTS**, **ENVELOPES 3 & 4**, and **MSEG**.
4. **Bring sounds to life in the Mod Matrix.** Pick any of the **13 sources** (`LFO 1–2`, `Env 1–4`, `MSEG`, `Velocity`, `Key`, `Macro 1–4`), pick one of the **20 targets** (from `Cutoff` and `A Position` to `A Warp`, `Pitch`, `Pan`, or `A FM`), and dial the bipolar **`Amt`** knob.
5. **Finish with built-in grit, width, and club-safe bass.** Pick a **Distortion** curve (`Soft` to `Sine`), add stereo **Chorus** or **Width**, and turn up **`Mono bass`** (around `120–160 Hz`) so wide stereo growls and supersaws stay rock-solid in mono on big speakers.

## Compact strip vs. the full Venom Editor window

### Compact device strip (in the device rack)
Designed for quick browsing and live tweaking without opening a window:
- **Dual wavetable canvas (`OSC A` / `OSC B`):** drag the left half to sweep **`A pos`**, or the right half to sweep **`B pos`**. Below it: **`A`** table menu, **`B`** table menu, and **`Tables…`** (opens the custom Wavetable editor).
- **Filter canvas:** drag horizontally for **`Cutoff`** and vertically for **`Reso`**. Below it: **Filter type** menu and **`Dist`** (distortion type) menu.
- **12 quick knobs:** `A pos`, `B pos`, `Uni` (OSC A), `Detune` (OSC A), `Cutoff`, `Reso`, `Drive` (filter), `Drive` (distortion), `Atk` (Env 1), `Rel` (Env 1), `Chorus`, and `Volume`.
- **4 pink Macro knobs** (`Macro 1`–`Macro 4`, auto-labelled by their first matrix target) and the **`EDITOR ▸`** button to open or close the full Venom window.

### Full Venom Editor window (`EDITOR ▸`)
- **Top bar:** **`VENOM`**, a categorized **Preset** menu (all 72 presets), and a quick **`Mono`** switch.
- **Live telemetry:** while notes play in the web engine, glowing bars on **OSC A**, **OSC B**, **FILTER**, and **ENV 1 / ENV 2** trace the real-time modulated wavetable position, filter cutoff, and envelope level.
- **Direct canvas editing:** drag the **OSC A / OSC B** waterfalls to scan position, drag the **FILTER** dot for `Cutoff` & `Reso`, drag the three white dots on **ENV 1–4** (`Attack`, `Decay/Sustain`, `Release`), and click/drag inside the **MSEG** canvas to draw your own custom modulation curves.

## The 16 built-in wavetables (plus custom tables)

Every wavetable holds **16 frames** (`2048` samples each), automatically band-limited across **8 mipmap levels** and read with **4-point cubic interpolation** so high notes stay clean without harsh aliasing:

- **`Basic Shapes`** *(default)*: smooth morph from pure Sine (`0%`) → Triangle → Saw (`67%`) → Square (`100%`).
- **`Analog PWM`**: pulse wave narrowing continuously from a hollow 50% square down to a sharp 4% pulse with a touch of saw edge.
- **`Dubstep Growl`**: shifting vocal formants with emphasized odd harmonics for modern growls and riddim basses.
- **`Reese Comb`**: sweeping spectral comb notches across a saw wave for dark, phasing neuro reeses.
- **`Hoover Sync`**: hard-synced saw rising smoothly from `1×` to `7.5×` ratio for tearing hoovers and laser sweeps.
- **`FM Digital`**: 3:1 FM sweep from warm sine to glassy bells and electric pianos.
- **`Wavefold`**: sine folded progressively harder for buzzy, howling overtones.
- **`Metal Bell`**: dense, shimmering spectral clusters for metallic bells, glass plucks, and grinding bass.
- **`Vowels AEIOU`**: clean dual-formant vocal shapes sweeping across `Ah` → `Eh` → `Ee` → `Oh` → `Oo`.
- **`Saw Stack`**: stacks from 1 up to 8 harmonic saw layers for dense Goa leads and thick chords.
- **`Grit Noise`**: grainy, deterministic spectral noise textures for digital leads and risers.
- **`Screech`**: sharp, narrow harmonic spike climbing steeply across the spectrum for aggressive screeches.
- **`Bite`**: asymmetrically bent, saturated sawtooth built for snarling midrange growls.
- **`Talk Box`**: sharper, more vocal formant peaks with extra harmonic ripple for talking basses and choirs.
- **`Sub Bass`**: clean sine warming smoothly into round `tanh`-saturated sub harmonics.
- **`Square Pulse`**: odd-harmonic square brightening from a warm woody tone to a crisp hollow edge.
- **`★ <Your table>`**: any custom wavetables you import or draw via **`Tables…`** appear at the bottom of both the **OSC A** and **OSC B** menus.

## What each control does, in sound terms

### OSC A and OSC B
Both oscillators share the same layout. Setting **OSC B's `Level`** to **`0%`** mutes OSC B from the main mix, while still letting it act silently as an FM modulator for OSC A.

- **Wavetable menu** (default **`Basic Shapes`**) and **`Tables…`**: choose any of the 16 built-in wavetables or your own project tables (`★`).
- **Warp mode** (default **`Off`**) and **`Warp`** (`0%` to `100%`, default `0%`): reshapes the oscillator's phase readout before it looks up the wavetable:
  - **`Off`**: unmodified wavetable.
  - **`FM from B`** *(OSC A)*: phase-modulates OSC A with OSC B's centre voice (up to 3 cycles) for metallic wubs, bells, and alien textures — works even when OSC B `Level` is `0%`. *(To modulate OSC B from OSC A, use OSC B's dedicated **`FM from A`** knob below.)*
  - **`Sync`**: virtual oscillator hard-sync (`1×` to `8×` speed reset each cycle) for screaming sync leads and hi-tech lasers.
  - **`Bend +` / `Bend −`**: pinches the wave toward the right or left edge of each cycle, shifting harmonic balance smoothly.
  - **`PWM`**: shifts the cycle midpoint (narrowing down to `5%`) for pulse-width motion on *any* wavetable.
  - **`Asym`**: bends the first and second halves of each cycle in opposite directions for gritty, asymmetric overtones.
  - **`Flip`**: inverts the polarity of the trailing portion of each cycle for sharp, edgy harmonics.
  - **`Mirror`**: folds the cycle back on itself in reverse as **`Warp`** rises.
  - **`Quantize`**: steps the wavetable readout from `64` down to `4` coarse steps for lo-fi staircase crunch.
- **`A pos` / `B pos`** (`0%` to `100%`, default `50%` in `Init`): scans smoothly through the 16 frames of the wavetable.
- **`Level`** (`0%` to `100%`, default `80%` on A, `0%` on B): loudness of that oscillator.
- **`Stereo`** (`0%` to `100%`, default `60%`): stereo spread of the unison voices (`0%` = dead centre mono, `100%` = full left-to-right panorama).
- **`Octave`** (`−3` to `+3`, default `0`), **`Semi`** (`−12 st` to `+12 st`, default `0 st`), **`Fine`** (`−100 ct` to `+100 ct`, default `0 ct`): coarse and fine tuning.
- **`Uni`** (`1` to `16`, default `1`): number of stacked unison voices per note, automatically level-compensated so thickening a lead or bass will not clip the filter.
- **`Detune`** (`0%` to `100%`, default `30%`): pitch spread across the unison voices (up to `±70 cents`, curved gently near the centre so small amounts stay musical and high amounts turn into huge supersaws or swirling Reeses).
- **`FM from B`** (on OSC A) / **`FM from A`** (on OSC B) (`0%` to `100%`, default `0%`): dedicated audio-rate cross-FM (up to 3 full cycles of phase modulation) that runs **independently of Warp**, so you can layer cross-FM on top of `Sync`, `PWM`, or `Bend` at the same time.

### SUB · NOISE and GLOBAL
- **Sub wave** (`Sine`, `Triangle`, `Saw`, `Square`, default **`Sine`**): waveform of the mono sub oscillator.
- **`Sub`** (`0%` to `100%`, default `0%`): level of the sub oscillator.
- **`Sub oct`** (`−3` to `0`, default **`−1`**): octave offset of the sub oscillator (`−1` = one octave below the played note).
- **Noise type** (`White`, `Pink`, `Dark`, default **`White`**) and **`Noise`** (`0%` to `100%`, default `0%`): colour and level of the noise generator (`White` = bright fizz, `Pink` = balanced breath/air, `Dark` = low rumble for impacts and sub drops).
- **Mode** (`Poly`, `Mono`, `Legato`, default **`Poly`**):
  - **`Poly`**: plays chords up to **`Voices`**.
  - **`Mono`**: one note at a time; every new key re-triggers envelopes and slides pitch if **`Glide`** is above `0 s`.
  - **`Legato`**: one note at a time; overlapping keys glide smoothly to the new pitch **without** re-triggering the envelopes (ideal for 808 slides, acid lines, and singing leads).
- **`Glide`** (`0.00 s` to `1.00 s`, default `0.00 s`): portamento slide time between notes in **`Mono`** or **`Legato`** mode.
- **`Voices`** (`1` to `16`, default `12`): maximum simultaneous voices before the oldest voice makes room with a click-free `6 ms` fade.
- **`Volume`** (`0%` to `100%`, default `50%`): master output level before Venom's soft output ceiling (in addition to the device header's `Output` trim in dB).
- **`Macro 1`–`Macro 4`** (`0%` to `100%`, default `0%`): four performance knobs wired in the Mod Matrix. Every built-in preset pre-maps **`Macro 1` → `Cutoff`**, **`Macro 2` → `A Position`**, and **`Macro 3` → `Detune`** (leaving **`Macro 4`** ready for your own assignments).

### FILTER
- **Filter type** (`7` models; **`Low-pass 12`** on `Init`, **`Ladder 24`** on most basses):
  - **`Ladder 24`**: warm 24 dB/oct 4-pole `tanh` ladder low-pass running at **2× oversampling**, with automatic bass compensation when **`Reso`** is pushed high.
  - **`Low-pass 12`**, **`High-pass 12`**, **`Band-pass`**, **`Notch`**: 12 dB/oct state-variable filters preceded by a **2× oversampled** `tanh` drive stage.
  - **`Comb`**: pitched resonant delay line (`2–2046` samples) for metallic, robotic, and neuro textures.
  - **`Formant`**: dual-peak vocal filter that sweeps smoothly across `Ah` → `Eh` → `Ee` → `Oh` → `Oo` as **`Cutoff`** moves.
- **`On`** (default **on**): turn off to bypass the filter completely.
- **`Routing`** (`A`, `B`, `Sub`, `Noise`): choose which sound sources pass through the filter (defaults: **`A`**, **`B`**, and **`Noise`** **on**; **`Sub`** **off** so your sub stays clean and heavy underneath a moving filter — switch **`Sub`** on whenever you want the filter to shape the sub too).
- **`Cutoff`** (`20 Hz` to `20000 Hz`, default `12000 Hz` on `Init`, logarithmic): main filter frequency (or vowel position in `Formant` mode).
- **`Reso`** (`0%` to `100%`, default `10%` on `Init`): resonance peak around **`Cutoff`** (near self-oscillation at the top of `Ladder 24`, or feedback intensity in `Comb`).
- **`Drive`** (`0%` to `100%`, default `0%`): pushes the filter's 2× oversampled input saturation up to `10×` for warm grit and growl.
- **`Key trk`** (`0%` to `100%`, default `0%`): makes **`Cutoff`** follow the keyboard around `C3` (at `100%`, playing an octave higher opens the filter one octave higher).
- **`Env amt`** (`−100%` to `+100%`, default `0%`): bipolar amount of **Env 2** wired straight to **`Cutoff`** (up to `±5` octaves) without using a Mod Matrix slot.

### ENVELOPES (1, 2, 3, and 4)
Four full ADSR envelopes, each with a draggable curve display (`Attack` dot, `Decay/Sustain` dot, `Release` dot):
- **ENV 1 (amp):** controls voice volume (`Atk` `0.001–6 s`, default `0.003 s`; `Decay` `0.01–8 s`, default `0.3 s`; `Sustain` `0–100%`, default `80%`; `Rel` `0.005–8 s`, default `0.15 s`). Also available in the Mod Matrix.
- **ENV 2 (mod / filter):** directly feeds Filter **`Env amt`** and is available in the Mod Matrix (`Atk` `0.003 s`, `Decay` `0.3 s`, `Sustain` `0%`, `Rel` `0.2 s`).
- **ENV 3 & ENV 4 (mod):** two extra full ADSR envelopes (`ENVELOPES 3 · 4` panel) for Mod Matrix duties such as pitch drops, wavetable plucks, or slow FM swells.

### LFOs (1 and 2)
Two independent modulators shown with live curve previews:
- **Shape** (`8` waves): **`Sine`**, **`Triangle`**, **`Saw up`**, **`Saw down`**, **`Square`**, **`S&H`** (stepped random), **`Pluck`** (snappy exponential drop), and **`Abs`** (bouncing half-sine arches).
- **`Sync`** (default **off**) and **Division** (`1 bar`, `1/2`, `1/4`, `1/8`, `1/16`, `1/32`, `1/4 dot`, `1/8 dot`, `1/16 dot`, `1/4 trip`, `1/8 trip`, `1/16 trip`; defaults: LFO 1 `1/8`, LFO 2 `1/4`): locks LFO speed to your song's BPM for wobbles, trance gates, and rhythmic growls.
- **`Free`** (default **off**): when **off**, each new note restarts the LFO at **`Phase`**; when **on**, all notes share one free-running global clock.
- **`Rate`** (`0.05 Hz` to `30 Hz`, defaults `2 Hz` / `4 Hz`): free-running speed when **`Sync`** is off.
- **`Phase`** (`0°` to `360°`, default `0°`): starting angle of the LFO wave on note-on (used when **`Free`** is off).
- **`Fade in`** (`0.0 s` to `4.0 s`, default `0.0 s`): ramps LFO depth smoothly from zero after each note starts — ideal for delayed lead vibrato.
- **`Smooth`** (`0%` to `100%`, default `0%`): slews sharp steps on **`Square`**, **`Saw`**, and **`S&H`** waves so rhythmic gates and random steps glide without clicking.

### MSEG (Multi-Segment Envelope Generator)
A drawable multi-point modulation curve (`2` to `16` points) available as a Mod Matrix source:
- **Drawing controls:** drag any **white dot** to adjust its time and height; **click empty space** to insert a new point; **Shift-click** an interior dot to delete it; drag a **gold diamond** between two points to curve that segment smoothly up or down.
- **`Loop`** (default **off**): when **on**, repeats the gold-shaded region from **`Loop from`** to the final point while a key is held; when **off**, plays once and holds its last point's value.
- **`Sync`** (default **off**) and **Division** (`1 bar` to `1/16 trip`, default `1/4`): locks the full MSEG length to your song's tempo.
- **`Length`** (`0.05 s` to `16.0 s`, default `1.0 s`, logarithmic): total curve time when **`Sync`** is off.
- **`Loop from`** (`0` to `14`, default `0`): point index where the loop restarts when **`Loop`** is on.

### MOD MATRIX (16 slots)
Every slot connects **`Source` → `Target`** with a bipolar **`Amt`** knob (**`−100%` to `+100%`**; picking a new source sets **`Amt`** to `+50%` automatically if it was `0%`):
- **13 Sources:** `LFO 1`, `LFO 2`, `Env 2`, `Velocity`, `Key` (bipolar around `C3`, spanning `±3` octaves), `Macro 1`, `Macro 2`, `Macro 3`, `Macro 4`, `Env 1`, `Env 3`, `Env 4`, `MSEG`.
- **20 Targets and full-scale (`±100%`) ranges:**
  - **`Cutoff`**: sweeps filter frequency by **`±5` octaves**.
  - **`Resonance`**, **`Drive`**: shifts filter resonance or drive across its full range.
  - **`A Position`**, **`B Position`**, **`A Warp`**, **`B Warp`**: sweeps wavetable scan position or warp amount across `0–100%`.
  - **`A Pitch`**, **`B Pitch`**, **`Pitch`** (all oscillators + Sub): bends pitch by up to **`±24` semitones** (`±2` octaves). For subtle vibrato, keep **`Amt`** tiny (`±1%` to `±2%`).
  - **`A Level`**, **`B Level`**, **`Sub`**, **`Noise`**: scales oscillator, sub, or noise loudness.
  - **`Detune`**: widens or tightens unison detune on both OSC A and OSC B.
  - **`Amp`**: modulates voice volume (great with `LFO 1` Square for trance gates and riddim chops).
  - **`Pan`**: sweeps voice stereo position from hard left to hard right.
  - **`Blend`**: modulates stereo unison width (`Stereo`) on both OSC A and OSC B.
  - **`A FM`**, **`B FM`**: modulates cross-FM depth (`FM from B` / `FM from A`).

### EFFECTS (post-voice stereo chain)
- **Distortion type** (`Off`, `Soft`, `Hard clip`, `Fold`, `Crush`, `Rectify`, `Sine`, default **`Off`**): all six active modes run at **2× oversampling** to keep aliasing down:
  - **`Soft`**: warm asymmetric `tanh` saturation.
  - **`Hard clip`**: punchy flat-top clipping for aggressive saws and 808s.
  - **`Fold`**: multi-pass wavefolder that adds hollow, snarling harmonics.
  - **`Crush`**: bit-depth reduction (`10`-bit down to `2`-bit) for digital grit.
  - **`Rectify`**: gritty octave-style distortion.
  - **`Sine`**: sine-shaper folding for metallic tearout lasers.
- **`Drive`** (`0%` to `100%`, default `30%`): pushes distortion intensity (with automatic output compensation so loudness stays manageable).
- **`Mix`** (`0%` to `100%`, default `100%`): parallel blend between clean and distorted signal.
- **`Tone`** (`10%` to `100%`, default `100%`): post-distortion low-pass filter (`500 Hz` to `18 kHz`) to tame fizzy highs.
- **`Chorus`** (`0%` to `100%`, default `0%`), **`Rate`** (`0.05–4 Hz`, default `0.4 Hz`), **`Depth`** (`0–100%`, default `50%`), **`Feedback`** (`0–90%`, default `30%`): stereo modulated chorus for lush pads, plucks, and hoovers.
- **`Width`** (`0%` to `150%`, default `100%`): Mid/Side stereo width (`0%` = mono, `100%` = natural, `150%` = extra wide).
- **`Mono bass`** (`0 Hz` to `300 Hz`, default `0 Hz`): removes stereo side information below this frequency so your low end stays tight and mono-compatible even on huge detuned basses and supersaws.

### Custom wavetables (`Tables…`)
Click **`Tables…`** in either the strip or the full Editor window to open the **Wavetable editor**:
- **`Import audio…`**: load a single-cycle wavetable file (`256`, `512`, `1024`, or `2048` samples per cycle) or any ordinary audio file (`WAV`, `AIFF`, `FLAC`, `MP3`, `OGG`), which Fortuan automatically slices into up to **16 frames**.
- **`Copy current table`**: clones OSC A's active wavetable into an editable project table.
- **Frame & harmonic editing:** pick a frame (`1–16`), **`Add frame`** / **`Remove frame`**, **`Smooth`** top harmonics, **`Normalize`**, **`Flip`**, or **`Reverse frames`**, then draw directly on the waveform canvas or drag the first **64 harmonics** bar by bar.
- **`Use on A`** / **`Use on B`**: assigns your custom table straight to OSC A or OSC B. Custom tables are saved inside the project and shared with [Wavetable](wavetable.md).

*(Engine & expression note: in **421Thalamus**, every continuous knob glides smoothly (`5 ms`, and unison/level changes over `2 ms`) so live sweeps and automation never click, and voice notes respond to velocity, pitch bend, mod wheel, and pressure — defaulting to **`Cutoff`** — plus full per-knob track automation.)*

## Built-in presets (72)

### Init (1)
- **Init** *(default when added)* — Single `Basic Shapes` wave at `50%`, open `Low-pass 12` filter (`12 kHz`), Macros 1–3 pre-wired to `Cutoff`, `A Position`, and `Detune` (`Any key`).

### Bass (22)
- **Riddim Growl** — 1/8-synced `Dubstep Growl` + `Saw Stack` growl with `Sub`, `Soft` drive, and `Mono bass 150 Hz` (`C1–C2`).
- **Wobble 1/4** — Classic 1/4-note triangle wobble (`C1–C2`).
- **Wobble 1/8 Triplet** — Rolling 1/8-triplet growl wobble (`C1–C2`).
- **Riddim Gate** — 1/8 square-gated riddim bass with `Hard clip` (`C1–C2`).
- **Neuro Reese** — 5-voice wide `Reese Comb` + `Saw Stack` with `Fold` distortion and slow LFO scan (`C1–C2`).
- **Neuro Formant** — Talking `Formant` filter + `Bite` / `Dubstep Growl` bass (`C1–C2`).
- **Screech Sync** — Hard-synced `Screech` bass sweeping in 1/8 saw-down steps (`C1–C3`).
- **Hoover** — Thick 7+5-voice `Hoover Sync` + chorus bass (`C1–C2`).
- **Sub Heavy** — Clean, weighty `Sub Bass` + filtered `Sub` (`C1–C2`).
- **808 Slide** — `Legato` sub bass with `90 ms` glide and warm saturation (`C1–C2`).
- **FM Wub** — 1/4-synced `FM from B` wub (`C1–C2`).
- **Metal Grind** — `Metal Bell` + `Grit Noise` folded grind bass (`C1–C2`).
- **Hard Saw Dist** — Heavily `Hard clip`-driven saw bass (`C1–C2`).
- **Talking Bass** — `Talk Box` wavetable driven by dual synced LFOs (`C1–C2`).
- **Donk** — Snappy hard-house `Analog PWM` bounce (`C1–C3`).
- **Tearout Laser** — 1/16 `S&H` synced `Hoover Sync` laser with `Sine` distortion (`C1–C2`).
- **Midrange Roar** — 5-voice `Dubstep Growl` + `Bite` roaring midrange (`C1–C3`).
- **Pulse Rolling** — Snappy resonant `Analog PWM` rolling bass (`C1–C2`).
- **Dubstep Classic** — Wide 3-voice saw + octave-down saw classic wobble (`C1–C2`).
- **Trap 808 Dist** — `Legato` `Hard clip` trap 808 (`C1–C2`).
- **Wet Growl** — `Dubstep Growl` + `Talk Box` with chorus and dual LFO scan (`C1–C2`).
- **Howling Fold** — `Wavefold` + `Fold` distortion howling bass (`C1–C2`).

### Lead (11)
- **Hyper Supersaw** — 7 wide voices + 5-voice octave-up layer and chorus (`C4–C6`).
- **Screamer** — Distorted `Legato` `Screech` lead with vibrato (`C4–C6`).
- **Sync Sweep** — `Legato` `Hoover Sync` envelope-swept lead (`C3–C5`).
- **FM Bell** — Bright `FM Digital` + octave-up `Metal Bell` lead (`C4–C6`).
- **Trance Gate** — 5-voice saw lead chopped by a 1/16 smoothed square LFO (`C4–C6`).
- **Wavefold** — Buzzy `Wavefold` lead swept by Env 2 (`C3–C5`).
- **Digital Edge** — Sharp `Grit Noise` digital lead (`C4–C6`).
- **Formant Vox** — 5-voice `Vowels AEIOU` singing vocal lead (`C4–C5`).
- **Reese Lead** — `Legato` high-register `Reese Comb` lead (`C3–C5`).
- **Rave Stab** — 7-voice detuned `Hoover Sync` stab with chorus (`C3–C5`).
- **Warm PWM** — Classic LFO-swept `Analog PWM` lead (`C4–C6`).

### Psytrance (10)
- **Full-on Lead** — Narrow 3-voice saw lead through `Ladder 24` (`700 Hz`), drive, and delayed vibrato (`C4–C6`).
- **Electric Melody** — Uplifting saws + octave-down square with chorus (`C4–C6`).
- **Goa Saw Lead** — Resonant `Saw Stack` with 1/8 LFO filter motion (`C4–C6`).
- **Talking Mid** — 1/8-synced `Talk Box` through `Formant` filter (`C3–C5`).
- **Acid Squelch** — Mono acid line with `60 ms` glide, high `Ladder 24` resonance, and `Soft` drive (`C1–C3`).
- **Rolling Bass** — Tight `80 ms` K-B-B-B roller (`F1–A2`).
- **FM Arp** — Velocity-brightened `FM Digital` blips (`C4–C6`).
- **Zap** — Two-octave falling sine psy zap (`C3+`).
- **Hi-tech Laser** — Fast falling `Hoover Sync` laser zap (`C3+`).
- **Atmosphere** — Wide saws + octave-up glassy layer for breakdowns (`C3–C5`).

### Pad (7)
- **Wide Supersaw** — 7-voice supersaw pad with chorus and slow release (`C3–C5`).
- **Warm Analog** — Moving 80s `Analog PWM` pad with lush chorus (`C3–C5`).
- **Vowel Choir** — 5-voice `Vowels AEIOU` slowly morphing choir (`C3–C5`).
- **Evolving Glass** — Dual-LFO `Metal Bell` + `FM Digital` glass pad (`C4–C6`).
- **Dark Drone** — Deep `Reese Comb` + `Sub` brooding drone (`C2–C4`).
- **Choir Talk** — Slowly talking `Talk Box` pad (`C3–C5`).
- **Bell Cloud** — 5-voice shimmering `Metal Bell` cloud (`C4–C6`).

### Pluck (5) & Arp (2)
- **Poly Pluck**, **EDM Pluck**, **Trance Pluck** (`550 ms` decay + sub), **House Chord** (`8` saws, crisp `15 ms` release), **Glass Pluck** (`C3–C6`).
- **Saw Arp** and **Square Arp** — Tight 16th-note arpeggio voices (`C4–C6`).

### Keys (5) & Chord (2)
- **FM Piano**, **Soft E-Piano** (velocity-sensitive), **House Piano**, **Long Bell**, and **Digital Organ** (`C3–C6`).
- **Edm Stab** and **Future Pluck** — Wide 5-voice chord stabs and future-bass plucks (`C3–C5`).

### FX (7)
- **Riser** (3-second build-up), **Downlifter**, **Laser Zap**, **Sub Drop**, **Noise Sweep**, **Alien Modulator** (1/16 `S&H` FM), and **Impact Boom**.

## Three quick recipes (starting points)

1. **Club-ready 1/8 dubstep growl.** Start from **`Init`**, open **`EDITOR ▸`**, set **OSC A** to **`Dubstep Growl`** (`Uni 3`, `Detune 20%`, `Stereo 50%`), turn **`Sub`** up to **`50%`** (`Sine`, `Sub oct −1`, keeping `FILTER > Routing > Sub` **off**), and switch **GLOBAL** to **`Mono`**. On **FILTER**, pick **`Ladder 24`**, set **`Cutoff`** to `650 Hz`, **`Reso`** to `50%`, and **`Drive`** to `35%`. On **LFO 1**, turn **`Sync`** **on** (`1/8`), then in **MOD MATRIX** wire **`LFO 1 → Cutoff` (`+55%`)** and **`LFO 1 → A Position` (`+35%`)**. Finish in **EFFECTS** with **`Soft`** distortion (`Drive 50%`, `Tone 65%`) and **`Mono bass 140 Hz`**.
2. **Huge wide supersaw lead or chord stack.** Start from **`Init`**, set **OSC A** to **`Basic Shapes`** (`A pos 67%` = bright saw, `Uni 7`, `Detune 45%`, `Stereo 100%`), and turn **OSC B** on (`Level 45%`, `Basic Shapes` at `67%`, `Octave +1`, `Uni 5`, `Detune 35%`, `Stereo 90%`). Keep **FILTER** on **`Low-pass 12`** (`Cutoff 9000 Hz`, `Reso 10%`), add **`Chorus 35%`** and **`Mono bass 150 Hz`** in **EFFECTS**, and lengthen **ENV 1** **`Rel`** to `0.35 s`. Play chords with [Hall](hall.md) after Venom.
3. **Custom rhythmic MSEG filter-and-FM sequence.** Load **`Init`**, set **OSC A** to **`FM Digital`** (`A pos 25%`) and **OSC B** to **`Basic Shapes`** (`Level 0%`, `Octave +1`), then raise OSC A's **`FM from B`** to `20%`. In the **MSEG** panel, enable **`Loop`** and **`Sync`** (`1/2`), click empty space to add 3–4 peaks, and drag the gold diamonds to curve them into snappy swoops. In **MOD MATRIX**, route **`MSEG → Cutoff` (`+65%`)** and **`MSEG → A FM` (`+40%`)**, lower **`Cutoff`** to `400 Hz`, and hold a single bass note (`C2`) while your custom shape animates both brightness and metallic bite in time with the song.

## If it does not sound right
- **Turning OSC B's knobs makes no sound:** OSC B starts with **`Level 0%`** on **`Init`** (and on FM-only patches). Open **`EDITOR ▸`** and raise **OSC B `Level`** above `0%` — or leave it at `0%` if you only want OSC B to modulate OSC A via **`FM from B`**.
- **`Sub` is not affected by the filter (or disappears when the filter closes):** check **`FILTER > Routing > Sub`** inside **`EDITOR ▸`** — it defaults to **off** so the sub stays pure underneath heavy filter sweeps. Turn it **on** if you want the filter to sweep the sub too.
- **`Glide` does nothing when playing overlapping notes:** check **`GLOBAL > Mode`** — **`Glide`** only slides between notes in **`Mono`** or **`Legato`** mode (not **`Poly`**).
- **LFO wobbles are out of time with the beat (or restart awkwardly on each note):** in the **LFOs** panel, switch **`Sync`** **on** and pick a rhythmic division (`1/4`, `1/8`, `1/8 trip`, `1/16`), and toggle **`Free`** **on** if you want all notes to lock to one continuous song-wide phase.
- **A wide unison bass sounds thin or phasey in mono:** in **EFFECTS**, turn up **`Mono bass`** to **`120–160 Hz`** so the low end collapses cleanly to centre while keeping the upper growl wide.
- **Distortion sounds too harsh or fizzy on high notes:** lower **EFFECTS > `Tone`** (`50–75%`) or back off **`Mix`** (`50–80%`) to blend clean punch back underneath the grit.
- **I assigned a custom wavetable in `Tables…`, and the already-open Venom Editor dropdown still shows the old name:** close and re-open **`EDITOR ▸`** (the sound updates immediately; re-opening refreshes the table menu).
