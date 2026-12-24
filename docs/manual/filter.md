# Filter: a plain-language guide

Filter is Fortuan's main character and utility filter effect, packing **seven filter models** — from warm Moog-style **Ladder 24**, squelchy 303-style **Diode 24**, and screaming **MS-20 12** circuits to surgical **SVF 12 / 24** shapes, pitched **Comb** resonators, and talking **Formant** vowels — with built-in **Drive**, smooth zipper-free sweeps, and **2× oversampling**. It runs in both 421Thalamus and the web engine with zero extra latency, and sits in **EQ & filter** (in the track Add Effect menu) and **Tone & colour** (in the Effects browser).

*(Looking for a simpler or self-moving filter? Fortuan also has the two-knob [Low-pass filter](low-pass-filter.md) for quick cuts, and [Auto Filter](auto-filter.md) when you want an LFO or envelope follower sweeping the same filter engine automatically.)*

(Source of every name, range, and default below: the Filter panel, presets, tooltips, display, and `al-snd-filter` core in `index.html`, and the native engine in `native/engine/core/dev_filt.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or choose a Model.** Open **Preset** for 14 starting points across **Low-pass**, **Other shapes**, and **Comb and vowels** — or switch **Model** in the side rail to jump straight between analogue warmth, clean surgical filtering, metallic comb ringing, and vocal formants.
2. **Read the live frequency picture:**
   - **Gold curve (`20 Hz` to `20 kHz`):** shows the filter's exact tonal shape across a `−48` to `+24 dB` grid (including **Mix** and **Output**), drawn over a live spectrum of the filtered output. *(Internal saturation from **Drive** is heard in the audio rather than bent into the curve.)*
   - **Top-right status line:** shows the active **Model** name, plus `· drive <n>%` whenever **Drive** is raised and `· 2x` whenever **Oversampling** is on.
3. **Drag the gold dot straight on the graph, or dial in details in the side rail.** Filter opens with its side rail visible; click the **eye** button at the top right whenever you want to collapse or reopen the controls.

Tips:
- **Zero-comb parallel blending:** when **Oversampling** is set to **2x**, the untouched dry signal passes through the exact same oversampling path as the wet filter — so pulling **Mix** below `100 %` blends cleanly with zero hollow phase cancellation.
- **Smooth automation & sweeps:** every knob glides smoothly per sample so fast **Cutoff**, **Resonance**, or **Vowel** sweeps never click or step. In 421Thalamus, resonance also tapers gently above `12 kHz` so sweeping all the way to the top of the audible range stays musical instead of screeching.

## Direct picture handle
- **Gold dot (on the curve):** drag **sideways** to sweep **Cutoff** (`20 to 20000 Hz`), and **up or down** to raise or lower **Resonance** (`0 to 100 %`).

## The seven filter models
- **Ladder 24 (Moog style)** *(default)*: warm, creamy 4-pole (`24 dB/oct`) low-pass ladder with smooth saturation inside every filter stage. Automatically preserves low-end weight as **Resonance** climbs, and begins to self-oscillate (whistle on its own) at `100 %`. Always low-pass.
- **Diode 24 (303 style)**: 4-pole (`24 dB/oct`) diode ladder with uneven pole spacing and a tight, squelchy acid resonance (self-oscillates at `100 %`). Pushes nicely into gritty acid character when **Drive** is raised. Always low-pass.
- **MS-20 12 (Sallen-Key)**: raw, aggressive 2-pole (`12 dB/oct`) Sallen-Key circuit whose resonant feedback is soft-saturated so high **Resonance** screams loudly without blowing up; self-oscillates at `100 %`. Supports **Low-pass** and **Band-pass** in **Shape**.
- **SVF 12**: clean, open 2-pole (`12 dB/oct`) state-variable filter for natural tone shaping, gentle sweeps, and utility filtering. Supports all five **Shape** choices.
- **SVF 24**: clean, steep 4-pole (`24 dB/oct`) state-variable filter — a true flat Butterworth response at `0 %` **Resonance** (no bump at the cutoff corner), great for tight DJ-style high-pass builds or steep low-pass cuts. Supports all five **Shape** choices.
- **Comb**: a tuned short feedback delay with gentle high-frequency damping (`12 kHz`) that rings at the **Cutoff** frequency like a metallic tube, spring, or plucked string. Pick **Notch** in **Shape** for a hollow, clarinet-like (negative) comb; any other **Shape** gives the bright positive comb.
- **Formant (vowels)**: five parallel band-pass filters tuned to human vocal formants (**A**, **E**, **I**, **O**, **U**). Turn **Vowel** to make synths, basses, or drums talk, and move **Cutoff** to shift the vocal tract smaller or larger.

## What each control does, in sound terms

### Filter type and quality
- **Model** *(default `Ladder 24 (Moog style)`)*: selects one of the seven filter circuits described above.
- **Shape** (`Low-pass` *(default)*, `Band-pass`, `High-pass`, `Notch`, `Peak`): sets the pass/cut shape of the filter.
  - **SVF 12** and **SVF 24** use all five shapes.
  - **MS-20 12** uses **Low-pass** and **Band-pass** (other choices act as Low-pass).
  - **Comb** uses **Notch** for the hollow (negative-feedback) comb and any other choice for the bright (positive-feedback) comb.
  - **Ladder 24**, **Diode 24**, and **Formant** ignore **Shape** (the ladders are always low-pass, and Formant is always its five-band vowel bank).
- **Oversampling** (`2x` *(default)* or `Off`): **2x** runs the filter at twice the sample rate with zero extra latency so **Drive** and screaming **Resonance** stay smooth and free of harsh digital fold-back tones. Switch to **Off** (`1x`) to save CPU on clean, low-resonance tracks.

### Tone, character, and output knobs
- **Cutoff** (`20 to 20000 Hz`, default `1200 Hz`): the main frequency point of the filter.
  - On **Low-pass**, **High-pass**, **Band-pass**, **Notch**, and **Peak**, it sets where the filter cuts or focuses.
  - On **Comb**, it sets the resonant pitch in Hz (for example, `110 Hz` = A1, `220 Hz` = A2, `440 Hz` = A3).
  - On **Formant**, it shifts all five vocal formants together (`1000 Hz` is natural human voice scale; lower sounds deeper and larger, higher sounds smaller and brighter).
- **Resonance** (`0 to 100 %`, default `25 %`): boosts and rings the frequencies right around **Cutoff**. At `0 %`, **SVF 24** rolls off cleanly with no peak; `40–80 %` adds analog bite, acid squelch, or metallic comb sustain; at `100 %`, **Ladder 24**, **Diode 24**, and **MS-20 12** whistle on their own even with quiet input. *(Has no effect on the **Formant** model.)*
- **Drive** (`0 to 100 %`, default `0 %`): pushes the signal into smooth saturation inside the filter circuit (**Ladder 24**, **Diode 24**, **MS-20 12**) or right into the filter input (**SVF**, **Comb**, **Formant**). `0 %` is completely clean; raising **Drive** rounds loud peaks, thickens bass, and makes resonance grittier, with automatic level compensation so the filter does not suddenly drop in volume.
- **Vowel** (`0.0 to 4.0`, default `0.0`): used only by **Formant (vowels)**. Smoothly morphs across the five vowels — `0.0` = **A**, `1.0` = **E**, `2.0` = **I**, `3.0` = **O**, `4.0` = **U** — and every vocal shade in between.
- **Mix** (`0 to 100 %`, default `100 %`): blends the filtered sound against the untouched dry signal. Great for layering a screaming resonant band-pass, pitched **Comb**, or **Formant** voice gently underneath the original track.
- **Output** (`−24 to +24 dB`, default `0 dB`): final volume trim after the dry/wet mix for level-matching when comparing bypassed vs. active or taming high resonance.

### Presets (14 built-in)
- **Low-pass:** Ladder low-pass *(default)*, Warm ladder, driven, Diode acid squelch, MS-20 scream, Clean 24 dB low-pass, Soft 12 dB low-pass.
- **Other shapes:** Clean 24 dB high-pass, Resonant band-pass, MS-20 band-pass, Notch.
- **Comb and vowels:** Comb tone, Hollow comb, Vowel a, Vowel o, driven.

## Four quick recipes (starting points)

1. **Warm analogue low-pass sweep on synths or bass.** Start from **Low-pass > Warm ladder, driven** (**Ladder 24**, **Cutoff 800 Hz**, **Resonance 45 %**, **Drive 40 %**, **Oversampling 2x**). Automate **Cutoff** from `250 Hz` up to `6000 Hz` into a drop — the internal drive thickens the midrange as the filter opens while keeping the low end solid.
2. **Screaming acid or psytrance mid-lead.** Start from **Low-pass > Diode acid squelch** (**Diode 24**, **Cutoff 600 Hz**, **Resonance 80 %**, **Drive 35 %**) — or switch to **Low-pass > MS-20 scream** (**MS-20 12**, **Resonance 90 %**, **Drive 50 %**) for rawer, wilder edge. Pull **Mix** back to `70–85 %` or trim **Output** by `−3 to −6 dB` if the resonant peak jumps above the rest of your mix.
3. **Clean DJ high-pass build-up on drums or full mix.** Start from **Other shapes > Clean 24 dB high-pass** (**SVF 24**, **Shape High-pass**, **Cutoff 150 Hz**, **Resonance 0 %**). Automate **Cutoff** smoothly from `20 Hz` up to `800–1500 Hz` over 4 or 8 bars, then drop it straight back to `20 Hz` on the downbeat for a crisp, punchy drop with zero resonant bump.
4. **Talking neuro bass or metallic comb percussion.**
   - *Talking bass:* start from **Comb and vowels > Vowel o, driven** (**Formant**, **Cutoff 1000 Hz**, **Drive 30 %**, **Vowel 3.0**). Automate **Vowel** slowly between `0.0` (**A**), `2.0` (**I**), and `3.5` (**O–U**) on a saw or growl bass, and blend **Mix** around `65–85 %` to keep the sub weight strong.
   - *Metallic comb texture:* start from **Comb and vowels > Hollow comb** (**Comb**, **Shape Notch**, **Cutoff 400 Hz**, **Resonance 70 %**), tune **Cutoff** to a note in your song's key (such as `220 Hz` for A or `262 Hz` for C), and pull **Mix** down to `25–45 %` on hats or perc loops.

## If it does not sound right
- **Changing Shape does nothing:** **Ladder 24** and **Diode 24** are always low-pass, and **Formant** is always a vowel bank. Switch **Model** to **SVF 12** or **SVF 24** for all five shapes (or **MS-20 12** for Low-pass / Band-pass, **Comb** for positive vs. Notch negative comb).
- **Turning Vowel does nothing:** **Vowel** only applies when **Model** is set to **Formant (vowels)**.
- **High-pitched whistling even when little audio is playing:** **Resonance** is near `100 %` on **Ladder 24**, **Diode 24**, or **MS-20 12**, which self-oscillate by design. Lower **Resonance** below `90 %` (or switch to **SVF 12 / 24**) to stop self-oscillation.
- **High Drive or Resonance sounds harsh or fizzy on bright notes:** check that **Oversampling** is set to **2x** in the side rail so upper harmonics do not fold back as digital aliasing.
- **Filter makes a bass or pad noticeably louder or quieter:** pull **Output** up or down to level-match against bypass, or reduce **Mix** to bring back the dry low end on **Band-pass**, **Comb**, or **Formant** settings.
