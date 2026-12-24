# Plant: a plain-language guide

Plant is Fortuan's **layered hybrid synthesizer** for lush pads, huge supersaw leads, rolling psytrance basses, Reese and wobble basses, chord stabs, glassy FM bells, and atmospheric FX. Every voice blends **two classic oscillators (`OSC A` and `OSC B`)** with **`Morph`**, stacks up to **7 detuned stereo unison `Voices`**, adds **sine `FM`**, a **post-filter `Sub`** sine one octave down, and **pre-filter `Noise`**, then shapes the whole stack through a resonant stereo low-pass **`FILTER`** with a **`Bloom`** envelope and **`LFO → TONE`** motion, an interactive **`AMP`** envelope, and a built-in stereo **`Space`** room (chorus + reverb). It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Synths** in the **Instruments** browser.

*(For Fortuan's 9 lightweight classic synths — Saw lead, Square lead, Soft pad, Strings, Pluck, Soft keys, Sub bass, Square bass, and Reese bass — see [Analog synths](analog-synths.md); for scanning 8-frame wavetables and custom wave drawing, see [Wavetable](wavetable.md); for deeper six-operator FM pianos, bells, and bass, see [FM6](fm6.md); for dedicated sub-bass or rolling psytrance bass, see [Sub](sub.md), [Psy Bass](psy-bass.md), and [Acid](acid.md); for adding extra pump, grit, or rhythmic delay after Plant, see [Sidechain](sidechain.md), [Drive](drive.md), [Echo delay](echo-delay.md), and [Hall](hall.md).)*

(Source of every name, range, default, card gesture, engine detail, and preset below: `PLP`, `PLL`, `PLPRE`, `plantParams`, `plantPlay`, `plantBus0`, `PRESETS.plant`, `PL2.pl_*`, `plGen`, `plEnvPts`, `plantDev2`, `pvParams`, `al-poly`, `PS_REST`, `IVT.reg`, and `PRZDEF.plant` in `index.html`, plus `al::inst::Plant` in `native/instruments/plant.cpp` and `al::inst::SpaceRoom` in `native/instruments/space.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Sculpt straight on the five glowing cards.** Plant opens on **`Lush pad`** with five live interactive displays: **`OSC A`** (cyan), **`OSC B`** (pink), **`FILTER`** (green), **`LFO → TONE`** (purple), and **`AMP`** (amber). Clicking and dragging any card holds a live **C major chord** so you hear every move immediately.
2. **Blend two waveforms and stack unison.** Pick `sine`, `triangle`, `sawtooth`, or `square` under **`OSC A`** and **`OSC B`** (or double-click either card to cycle shapes), drag up/down to **`Morph`** between them, drag left/right to widen detune (**`Width`**), and scroll the mouse wheel to stack **`1` to `7` `Voices`**.
3. **Open the filter with `Bloom` and `Motion`.** Drag the **`FILTER`** dot left/right for **`Tone`** and up/down for **`Reso`**, and scroll the wheel over **`FILTER`** for **`Bloom`** (how brightly each note pops open before settling back to **`Tone`**). Drag **`LFO → TONE`** to add slow breathing movement or fast bass wobble.
4. **Shape the punch or swell on `AMP`.** Drag the three dots on the **`AMP`** curve to turn any patch from an instant pluck (`Attack 2 ms`, `Sustain 0%`) into a slow-blooming pad (`Attack 0.7 s`, `Release 2.2 s`).
5. **Add `FM`, `Sub`, `Noise`, and `Space` in the rail.** Use the 12 sliders on the right (toggleable with the slider icon button) to dial in glassy **`FM`** bells, rock-solid post-filter **`Sub`**, airy **`Noise`**, and built-in **`Space`** chorus/reverb.

## The five interactive cards

Clicking and dragging any card plays a held `C4–E4–G4` preview chord until you let go, and hovering over a handle shows its exact live value:

- **`OSC A` (top-left, cyan) & `OSC B` (bottom-left, pink)**:
  - Shows all active unison voices stacked, a vertical level bar on the right edge (`100% − Morph` for **A**, `Morph` for **B**), and the active **`FM`** ratio badge at the bottom-left of **`OSC A`** whenever **`FM`** is above `0%`.
  - **Waveform menu** below each card: choose `sine`, `triangle`, `sawtooth`, or `square`.
  - **Double-click** either card: cycles that oscillator through `sine → triangle → sawtooth → square` and plays a preview note.
  - **Drag up / down**: raises or lowers that oscillator's share (**`Morph`**).
  - **Drag left / right**: adjusts unison detune (**`Width`**, `0–60 ct`).
  - **Scroll wheel**: steps unison **`Voices`** up or down (`1–7`).
- **`FILTER` (middle-top, green)**:
  - Shows the static low-pass response ghost, the live moving filter curve (animated by **`Bloom`** and **`Motion`**), a bottom bar previewing how high **`Bloom`** kicks the cutoff, and a glowing handle at `(Tone, Reso)`.
  - **Drag left / right**: sweeps **`Tone`** (`60 Hz–18 kHz`).
  - **Drag up / down**: adjusts **`Reso`** (`0.1–15`).
  - **Scroll wheel**: adjusts **`Bloom`** (`0–100%`).
- **`LFO → TONE` (middle-bottom, purple)**:
  - Shows the live sine LFO sweeping **`Tone`**, with `Rate (Hz) · Depth (%)`.
  - **Drag left / right**: adjusts **`LFO rate`** (`0.05–12 Hz`).
  - **Drag up / down** (or **scroll wheel**): adjusts **`Motion`** (`0–100%`).
- **`AMP` (right card, amber)**:
  - Displays the ADSR loudness curve with three draggable dots (**Attack**, **Decay/Sustain**, **Release**) and a glowing playhead tracing live notes.
  - **Drag the first dot** left/right: adjusts **`Attack`** (`1 ms–4.0 s`).
  - **Drag the middle dot** left/right for **`Decay`** (`10 ms–4.0 s`) and up/down for **`Sustain`** (`0–100%`) — or drag the flat Sustain line up/down directly.
  - **Drag the last dot** left/right: adjusts **`Release`** (`10 ms–6.0 s`).
  - **Scroll wheel**: adjusts **`Sustain`** (`0–100%`).

## What each control does, in sound terms

*(In the app everything is on one page beside the five pictures: oscillators, mix, unison, filter, envelope, motion and output. A control that does nothing with the others as they are, such as `FM ratio` while `FM` is `0%`, is drawn pale and still works.)*

*(The parameter rail on the right shows the 12 core sliders — **`Morph`**, **`Bloom`**, **`Space`**, **`Level`**, **`Voices`**, **`Width`**, **`Stereo`**, **`Sub`**, **`Noise`**, **`FM`**, **`FM ratio`**, and **`Reso`** — while **`Tone`**, **`Attack`**, **`Decay`**, **`Sustain`**, **`Release`**, **`LFO rate`**, and **`Motion`** are sculpted directly on the **`FILTER`**, **`AMP`**, and **`LFO → TONE`** cards. Click the slider icon on the far right to fold or open the rail.)*

### Oscillators, unison & FM
- **`Wave A` / `Wave B`** (`sine` | `triangle` | `sawtooth` | `square`; **`Lush pad`** default `sawtooth` + `triangle`): raw waveforms for **`OSC A`** and **`OSC B`**.
- **`Morph`** (`0%` to `100%`, default `30%`, `Lush pad` `35%`): crossfades from 100% **`OSC A`** (`0%`) to 100% **`OSC B`** (`100%`). When both oscillators use the same waveform, Plant combines them into one unified wave so morphing stays level. Also mapped as Plant's default quick-automation lane in the Piano Roll.
- **`Voices`** (`1` to `7`, whole steps; default `5`, `Lush pad` `7`): number of unison oscillators stacked per note, automatically level-compensated (`0.7 / √Voices`) with subtle `±1 ct` organic detune drift. Use `1` for punchy mono basses and acid lines, `2–3` for Reese basses and keys, and `5–7` for huge supersaws and pads.
- **`Width`** (`0 ct` to `60 ct`, default `18 ct`, `Lush pad` `22 ct`): pitch detune spread across the unison voices (`±Width` cents). Gentle values (`5–12 ct`) add subtle warmth; wider values (`20–48 ct`) create festival supersaws, hoovers, and beating Reese basses. Only heard when **`Voices`** is `2` or higher.
- **`Stereo`** (`0%` to `100%`, default `70%`, `Lush pad` `90%`): stereo spread of the unison voices (`0%` = dead centre mono, `100%` = wide stereo). Pull low (`0–30%`) for club-focused bass, or push to `80–100%` for wide leads and pads. Only heard when **`Voices`** is `2` or higher.
- **`FM`** (`0%` to `100%`, default `0%`): audio-rate sine frequency modulation applied to the main oscillators. Every note opens with a bright **`4×`** modulation burst that settles smoothly to **`1.2×`** over `0.3 s` — ideal for glassy bells, electric-piano tines, plucked mallets, and growling basses.
- **`FM ratio`** (`0.5×` to `8×`, default `2×`): pitch multiplier of the sine FM modulator relative to the note played. Integer ratios (`1×`, `2×`, `3×`, `4×`) sound bright and musical; `0.5×` adds sub-octave roar (`Hoover`, `Impact boom`); non-integer ratios (`1.4×`, `3.5×`) create shimmering metallic bells (`Chowning bell`, `FM glass bell`). Only audible when **`FM`** is above `0%`.

### Extra layers: Sub & Noise
- **`Sub`** (`0%` to `100%`, default `20%`, `Lush pad` `0%`): pure sine oscillator **one octave below** the played note. Routed **after the filter** (and before the Amp envelope), so it keeps a clean, heavy low end even when **`Tone`** is closed down dark.
- **`Noise`** (`0%` to `100%`, default `0%`, `Lush pad` `4%`): white noise routed **before the filter**, letting **`Tone`**, **`Reso`**, **`Bloom`**, and **`Motion`** turn it into gentle pad breath (`3–12%`), wind gusts, or huge build-up risers (`50–100%`).

### Filter & LFO modulation
- **`Tone`** (`60 Hz` to `18 kHz`, logarithmic; default `2400 Hz`, `Lush pad` `1800 Hz`, on **`FILTER`** card): base cutoff frequency of the resonant stereo low-pass filter.
- **`Reso`** (`0.1` to `15`, default `1.2`, `Lush pad` `1`): emphasizes frequencies right at **`Tone`** — subtle colour at `1–3`, singing psytrance bite at `5–9`, and whistling acid/laser resonance at `11–15`.
- **`Bloom`** (`0%` to `100%`, default `40%`, `Lush pad` `20%`): positive filter envelope. At the start of each note it snaps the cutoff upward by up to **5 octaves** (capped at `18 kHz`) and settles back to **`Tone`** over `30 ms + 0.35 × Decay`. High **`Bloom`** + short **`Decay`** makes plucks, rolling bass, and filter zaps snap.
- **`LFO rate`** (`0.05 Hz` to `12 Hz`, default `0.3 Hz`, `Lush pad` `0.2 Hz`, on **`LFO → TONE`** card): speed of the per-voice sine LFO modulating **`Tone`**. Slow rates (`0.05–0.3 Hz`) breathe gently across pads and drones; medium rates (`2–6 Hz`) create bass wobbles and subtle shimmer.
- **`Motion`** (`0%` to `100%`, default `15%`, `Lush pad` `18%`, on **`LFO → TONE`** card): depth of the LFO sweeping **`Tone`** (up to `±90%` of the cutoff frequency). Set to `0%` for completely steady filter tone.

### Amp envelope, Space & output
- **`Attack`** (`1 ms` to `4.0 s`, default `20 ms`, `Lush pad` `0.7 s`, on **`AMP`** card): note fade-in time. Every note runs at least `Attack + 5 ms` before releasing so quick hits on slow pads still swell cleanly.
- **`Decay`** (`10 ms` to `4.0 s`, default `0.4 s`, `Lush pad` `1.0 s`, on **`AMP`** card): time from peak loudness down to **`Sustain`** (and scales **`Bloom`** sweep length).
- **`Sustain`** (`0%` to `100%`, default `70%`, `Lush pad` `85%`, on **`AMP`** card): volume held while a note is down. Pull to `0%` for plucks, arps, bells, and rolling psy basses.
- **`Release`** (`10 ms` to `6.0 s`, default `0.5 s`, `Lush pad` `2.2 s`, on **`AMP`** card): fade-out time after letting go of a key.
- **`Space`** (`0%` to `100%`, default `35%`, `Lush pad` `65%`): sends Plant's output into its built-in stereo chorus doubling (`12 ms / 17 ms` drifting at `0.35 Hz`) and reverb room (`~1.5 s` 8-line FDN per track in **421Thalamus**, or a shared `3 s` convolution hall in the web engine). Set to `0%` for tight dry basses, or `45–85%` for instant wide pads and plucks.
- **`Level`** (`0%` to `100%`, default `50%`, `Lush pad` `42%`): overall output level of Plant before track effects and the mixer fader.

*(Note: in **421Thalamus** (16-voice polyphony), all 16 continuous controls glide smoothly in ~6 ms on already-sounding notes, while `Attack`, `Decay`, and `Release` apply to the next note; pitch bend and mod wheel are supported automatically. In the **web engine** (`al-poly` 32-voice worklet), turning knobs also glides sounding voices smoothly in ~4 ms, and enabling project **High quality** upgrades Plant's oscillators to 8-tap band-limited BLEP/BLAMP and its filter to a zero-delay-feedback State Variable Filter.)*

## Built-in presets (68)

### Init (1)
- **Init** — One sawtooth, filter wide open (`18 kHz`), `0%` Space/FM/Sub/Noise, `3 ms` attack, `100%` sustain. Clean blank canvas (`Any key`).

### Lead (8)
- **Supersaw lead** — 7 detuned saws (`28 ct`, `85%` stereo) with a touch of **`Sub`** (`10%`) and **`Space`** (`32%`) for big EDM leads (`C4–C6`).
- **Trance anthem lead** — 7 wide saws (`30 ct`, `100%` stereo) with `12 ms` attack, `93%` sustain, `90 ms` release, and `37%` **`Space`** (`C4–C6`).
- **Big room lead** — Bright 5-voice saw + square stack (`7 kHz` cutoff, `10%` **`Sub`**) for festival drops (`C4–C5`).
- **Space lead** — Soft 3-voice saw/triangle lead with `0.8 s` release and `60%` **`Space`** for breakdowns (`C4–C6`).
- **Hollow duo lead** — 2-voice saw + square blend (`3 kHz` cutoff) for a classic hollow synth lead (`C3–C5`).
- **Hoover** — Classic 90s rave hoover: 7 heavily detuned saws (`40 ct`, `100%` stereo) with sub-octave `0.5×` **`FM`** (`30%`, `C2–C4`).
- **Soft sine lead** — Gentle 2-voice sine/triangle melody lead with subtle `12%` **`FM`** warmth (`C5–C7`).
- **FM bright lead** — Sharp 2-voice saw/sine lead with `40%` **`FM`** (`2×` ratio) bite (`C4–C6`).

### Psytrance (12)
- **Psy lead** — 3-voice resonant saw lead (`Reso 6`, `Bloom 55%`) with a fast `5.5 Hz` shimmer (`C4–C6`).
- **Full-on lead, narrow** — 3 tightly detuned saws (`6 ct`) through a resonant `650 Hz` filter (`Reso 6`, `75%` sustain, `C4–C6`).
- **Melodic full-on lead** — Brighter 4-voice saw/square lead (`1.6 kHz` cutoff) built for uplifting full-on melodies; pair with a `3/16` ping-pong [Echo delay](echo-delay.md) (`C4–C6`).
- **Squelch mid** — Single-voice saw/square with `Reso 11` and `70%` **`Bloom`** for squelchy full-on mid phrases (`C3–C5`).
- **Goa acid lead** — Single-voice 303-style acid lead (`Reso 12`, `Bloom 70%`, `10%` **`Sub`**, `C3–C5`).
- **Hi-tech scream** — Fast, aggressive 2-voice saw lead (`Reso 9`, `30%` **`FM`** at `3×`) for hi-tech psytrance (`C4–C6`).
- **Psy FM blip** — Short `100 ms` metallic sine **`FM`** blip (`70%` at `3.5×`) for psychedelic fills (`C4–C6`).
- **Filter zap** — Extreme `Reso 14` + `100%` **`Bloom`** dropping fast into `150 Hz` for laser zaps (`C3` and up).
- **Psy pluck arp** — Tight `100 ms` single-voice square/saw pluck (`Reso 8`, `Bloom 80%`) for fast arpeggios (`C3–C5`).
- **Psy bass** — Single-voice saw/square rolling bass (`420 Hz`, `Reso 7`, `Bloom 75%`, `110 ms` decay, `45%` **`Sub`**) for 16th-note patterns (`F1–A2`).
- **Square rolling bass** — Ultra-tight `70 ms` square K-B-B-B roller (`520 Hz`, `Reso 5`, `F1–A2`).
- **Psy atmosphere** — 3-voice saws (`6 ct` detune) through a slowly drifting `1.2 kHz` filter with `350 ms` attack and `60%` **`Space`** (`C3–C5`).

### Pad (12)
- **Lush pad** *(default)* — Wide 7-voice saw/triangle pad (`1.8 kHz`, `0.7 s` attack, `2.2 s` release, `65%` **`Space`**) with gentle `0.2 Hz` motion (`C3–C5`).
- **Supersaw pad** — 7 wide saws (`20 ct`, `100%` stereo) with `220 ms` attack and `370 ms` release (`C3–C5`).
- **Warm analog pad** — 3-voice saw + square pad with `30%` **`Sub`** and slow `0.3 Hz` movement (`C3–C5`).
- **Dream pad** — Slow-swelling (`1.2 s` attack, `3 s` release) 7-voice wide pad bathed in `80%` **`Space`** (`C3–C5`).
- **Vocal pad** — Soft, breathy 5-voice triangle/sine choir pad with gentle `22%` **`FM`** and `6%` **`Noise`** (`C3–C5`).
- **Glass pad** — Clear, shimmering 3-voice sine pad using `45%` **`FM`** at `3.5×` (`C4–C6`).
- **Bell pad** — Chiming `3×` **`FM`** bell attack (`38%`) fading into a `3 s` pad tail (`C4–C6`).
- **String ensemble** — Classic 6-voice wide saw string section (`0.4 s` attack, `1.2 s` release, `C3–C5`).
- **PWM strings** — Hollow 5-voice square/saw string pad (`3 kHz` cutoff, `C3–C5`).
- **Ambient drone** — Very slow (`2.4 s` attack, `4 s` release) 7-voice drone with `85%` **`Space`** and `12%` **`Noise`** (`C2–C4`).
- **Dark drone** — Low, brooding 5-voice saw/square drone at `700 Hz` with `40%` **`Sub`** (`C1–C3`).
- **Noise sweep pad** — Atmospheric 4-voice pad blending `50%` **`Noise`** through a deep-sweeping `Reso 4` filter (`C3–C5`).

### Pluck (7)
- **Future pluck** — Wide 5-voice saw/square chord pluck (`Bloom 85%`, `260 ms` decay, `42%` **`Space`**) for future bass and EDM (`C3–C5`).
- **Trance pluck** — Bright 5-voice saw/triangle pluck (`3.2 kHz`, `400 ms` decay); pair with a `1/4` [Echo delay](echo-delay.md) (`C4–C6`).
- **House chord pluck** — 7 tightly detuned saws (`7 ct`) with `210 ms` decay and instant `20 ms` stop (`C3–C5`).
- **Long trance pluck** — Resonant triangle pluck with `45%` **`FM`** (`1×`), `35%` **`Sub`**, and `550 ms` decay (`C4–C6`).
- **Pizzicato** — Short, dry `120 ms` plucked triangle/saw strings (`C3–C5`).
- **Koto pluck** — Twangy, nasal square/triangle pluck with `20%` **`FM`** (`3×`) and `Reso 6` (`C3–C5`).
- **Marimba** — Warm wooden mallet pluck built from pure sine **`FM`** (`30%` at `4×`, `C3–C5`).

### Arp (3)
- **Arp pluck** — Crisp `150 ms` 2-voice square/saw pluck for fast arpeggios (`C4–C6`).
- **Resonant sequence** — Squelchy `90 ms` single-saw sequence patch (`Reso 10`, `Bloom 85%`, `C3–C5`).
- **Bright 16th arp** — Tiny, snappy `60 ms` 2-voice square blips (`4 kHz` cutoff, `C4–C6`).

### Keys (8)
- **Shimmer keys** — Soft 3-voice triangle/sine keys with `16%` **`FM`** (`2×`) and `50%` **`Space`** (`C3–C5`).
- **Soft keys** — Gentle electric-piano-like sine/triangle keys (`30%` **`FM`** at `2×`, `1.2 s` decay, `C3–C5`).
- **FM electric piano** — Bright digital 2-voice sine **`FM`** electric piano (`28%` at `1×`, `C3–C5`).
- **Organ** — Held 2-voice square/sine organ (`95%` sustain, `20%` **`Sub`**, `6 Hz` motion, `C3–C5`).
- **House organ** — Classic 90s deep-house triangle/square organ (`2.5 kHz`, `C2–C4`).
- **FM glass bell** — Sparkling 2-voice sine **`FM`** bell (`62%` at `3.5×`, `1.8 s` decay, `C4–C6`).
- **Chowning bell** — Classic 1973 Chowning FM bell (`60%` **`FM`** at `1.4×`, `3 s` decay and release, `C4–C6`).
- **Chime** — Delicate, bright high chimes (`55%` **`FM`** at `4×`, `C5–C7`).

### Bass (9)
- **Reese bass** — 3 heavily detuned saws (`30 ct`, `40%` stereo) at `520 Hz` with `45%` **`Sub`** (`C1–C2`).
- **Wobble reese** — 3 wide beating saws (`42 ct`) modulated by a `2.4 Hz` (`60%` **`Motion`**) filter LFO (`C1–C2`).
- **Wobble bass** — Resonant (`Reso 8`) 2-voice saw/square wobble at `2 Hz` (`70%` **`Motion`**) with `50%` **`Sub`** (`C1–C2`).
- **Sub growl** — Growling `Reso 9` square/saw bass with `25%` **`FM`** (`1×`), `4 Hz` motion, and `60%` **`Sub`** (`C1–C2`).
- **Analog bass** — Warm, punchy single-voice saw/square bass (`650 Hz`, `Bloom 60%`, `40%` **`Sub`**, `C1–C3`).
- **FM bass** — Tight digital bass built from sine/saw + `45%` **`FM`** (`1×`) and `40%` **`Sub`** (`C1–C3`).
- **Pluck bass** — Short plucked square/saw bass (`300 Hz`, `0%` sustain, `50%` **`Sub`**, `C1–C3`).
- **Offbeat bass** — Crisp `150 ms` 2-voice trance/house offbeat bass (`900 Hz`, `20%` **`Sub`**, `C1–C3`).
- **Sub sine** — Clean single-voice sine sub reinforced with `60%` **`Sub`** (`300 Hz` cutoff, `C1–C2`).

### Stab (3)
- **Chord stab** — Bright 5-voice saw/square chord hit (`2.6 kHz`, `Bloom 60%`, `20%` sustain, `C3–C5`).
- **Brass stab** — 4-voice saw synth-brass hit with a `30 ms` swell (`Bloom 70%`, `C3–C5`).
- **Rave stab** — Huge 7-voice detuned (`40 ct`, `90%` stereo) 90s rave chord stab (`C3–C5`).

### FX (5)
- **Air texture** — Breathy `60%` **`Noise`** pad floating in `75%` **`Space`** (hold one note).
- **Noise riser** — `80%` **`Noise`** + 5 detuned saws fading in over `3 s` with deep `80%` **`Motion`** (hold into a drop).
- **Impact boom** — Huge low sub-boom (`100%` **`Sub`**, `50%` **`FM`** at `0.5×`, `1.5 s` decay, `C1–C2`).
- **Laser sweep** — Maximum `Reso 15` + `100%` **`Bloom`** diving rapidly into `100 Hz` (`C3` and up).
- **Wind** — `100%` **`Noise`** sculpted by a resonant `800 Hz` (`Reso 8`) moving filter in `60%` **`Space`** (hold one note).

## Three quick recipes (starting points)

1. **Wide supersaw festival lead or chord stack.** Start from **`Init`**, keep **`Wave A`** and **`Wave B`** on `sawtooth`, raise **`Voices`** to `7`, **`Width`** to `26–30 ct`, and **`Stereo`** to `90–100%`. Drag **`FILTER`** **`Tone`** to `6–8 kHz` (`Reso 1.3`, **`Bloom`** `20%`), keep **`Attack`** fast (`5–10 ms`), **`Sustain`** high (`85%`), **`Release`** around `250 ms`, and add **`Space`** `30–40%`. Add `10%` **`Sub`** if you want extra body underneath.
2. **Dark club Reese bass with clean mono low end.** Start from **`Init`**, set **`Voices`** to `3`, **`Width`** to `32–42 ct`, and pull **`Stereo`** down to `25–40%` (or keep it wide and follow Plant with [Stereo Imager](stereo-imager.md) set to **`Mono below`** `120 Hz`). Drag **`FILTER`** **`Tone`** down to `500–750 Hz` (`Reso 3.5`), add **`Sub`** `45–55%` (which bypasses the filter so the sub stays huge and pure), set **`Space`** to `0%`, and drag **`LFO → TONE`** to `0.4–2.4 Hz` with `20–50%` **`Motion`** for classic slow movement or wobble.
3. **Crystalline FM bell pluck or keys.** Load **`Init`**, double-click **`OSC A`** and **`OSC B`** to **`sine`**, set **`Voices`** to `2`, **`Width`** to `6 ct`, and **`Stereo`** to `65%`. Turn **`FM`** up to `45–62%` and **`FM ratio`** to `3.5×` (for glass bells) or `1.4×` (for classic Chowning bells). On **`AMP`**, set **`Attack`** to `2 ms`, **`Decay`** to `1.4–2.0 s`, **`Sustain`** to `0%`, and **`Release`** to `1.2–1.8 s`, then add **`Space`** `50%`.

## If it does not sound right
- **Turning `Width` or `Stereo` does nothing:** unison detune and panning only apply when **`Voices`** is **`2` or higher**. Raise **`Voices`** in the rail or scroll the mouse wheel over **`OSC A`** / **`OSC B`**.
- **Turning `FM ratio` does nothing:** **`FM ratio`** only changes the sound when **`FM`** is above `0%`.
- **Turning `LFO rate` does nothing:** **`LFO rate`** only modulates the filter when **`Motion`** is above `0%`. Drag up on **`LFO → TONE`** to hear the sweep.
- **Turning `Morph` does not change the colour:** **`OSC A`** and **`OSC B`** are set to the **same waveform**. Change one of the wave dropdowns (or double-click **`OSC B`**) so the two oscillators have different shapes to blend between.
- **My bass still has lots of low end even with `Tone` all the way down:** **`Sub`** is injected **after the filter** by design, so lowering **`Tone`** only darkens the upper oscillators and **`Noise`** while keeping your sub-octave clean. Pull **`Sub`** down if you want a filtered, thin sound.
- **My bass sounds muddy or washed out in the club:** check **`Space`** — many pad and lead presets sit at `35–85%` **`Space`**, which adds stereo chorus and reverb. Pull **`Space`** down to `0%` for dry, tight basslines.
- **Where are `Tone`, `Attack`, `Decay`, `Sustain`, `Release`, and `LFO` sliders?** Those controls live directly on the **`FILTER`**, **`AMP`**, and **`LFO → TONE`** interactive cards so you can see and drag the shapes live; the parameter rail holds the remaining 12 controls.
