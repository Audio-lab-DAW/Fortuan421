# Saturate: a plain-language guide

Saturate is a three-band saturation and distortion effect with ten distinct waveshaping curves. Instead of distorting your whole sound the same way, it splits the audio into **Low**, **Mid**, and **High** bands so you can fatten a bass without fuzzing the hi-hats, add gritty crunch to the midrange while keeping the sub tight, or fold only the high end for metallic sparkle. It runs in both 421Thalamus and the web engine with zero extra latency, and sits in the **Colour & distortion** group.

(Source of every name, range, and default below: the Saturate panel, presets, display, and `al-snd-sat` core in `index.html`, and the native engine in `native/engine/core/dev_sat.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, each band has a bar for how hard it is driven into its curve. The white part stays below the point where the curve bends strongly, the amber part is above it.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or shape the three bands directly.** Open **Preset** for 11 starting points across **Warm**, **Aggressive**, and **Creative** — or drag the dots straight on the display to move the frequency splits and each band's drive.
2. **Read the three-band display:**
   - **Three coloured zones (left to right):** **Low** (pink-red), **Mid** (amber-orange), and **High** (gold) across the 20 Hz to 20 kHz spectrum, drawn over a live spectrum of your output sound.
   - **Curve box inside each band:** shows the exact waveshaping curve of that band's chosen **Model** bending in real time as you raise **Drive**, with the model name and drive percentage along the bottom (for example, `Tube 20%`).
3. **Blend and polish with the rail controls:** Saturate opens with its side rail visible (click the **eye** button on the right edge to collapse or reopen it). Pick a **Model** for each band, balance bands with **Low / Mid / High level**, push **Bias** for asymmetrical even harmonics, soften harsh top end with **Tone**, or dial back **Mix** for parallel warmth.

Tip: Fortuan's single-band [Drive](drive.md) effect uses the same saturation engine under the hood (with one band instead of three). Every curve keeps full-scale peaks level-matched and keeps saturating smoothly past 0 dBFS instead of suddenly hard-clipping, and built-in **3 Hz DC blockers** keep asymmetrical curves and **Bias** cleanly centred.

## Direct picture handles
You can adjust the two crossovers and all three drive amounts right on the display:
- **Left white dot (near top):** drag sideways to set **Low split** (`40 to 800 Hz`).
- **Right white dot (near top):** drag sideways to set **High split** (`800 to 12000 Hz`).
- **Pink-red dot (Low band):** drag up or down to set **Low drive** (`0 to 100 %`).
- **Amber-orange dot (Mid band):** drag up or down to set **Mid drive** (`0 to 100 %`).
- **Gold dot (High band):** drag up or down to set **High drive** (`0 to 100 %`).

## The ten saturation models
Each band (**Low**, **Mid**, and **High**) can use any of the ten curves independently, and switching models while audio plays glides smoothly without clicks:
- **Tube** *(default)*: warm and round, like a valve stage — smooth peak rounding with rich odd harmonics.
- **Tape**: soft and slightly lopsided, like analogue tape — gentle warmth with a touch of even harmonics.
- **Soft**: a gentle cubic bend that stays clean for longer before rounding off — ideal for subtle mix or master glue.
- **Rational**: smooth and open (the classic Fortuan **Drive** curve) — forgiving even when pushed hard.
- **Fuzz**: furry, dense, and rich in overtones.
- **Diode**: lopsided, like a diode clipper — strong even overtones and lively midrange bite.
- **Sine**: a smooth bend that curls over at the top for creamy, blooming colour.
- **Clip**: hard flat tops — bright, immediate, and aggressive clipping.
- **Fold**: folds loud peaks back on themselves — metallic, synth-like, and wild.
- **Rectify**: flips the bottom half of the wave upward — raw octave-up grit and sizzle.

## What each control does, in sound terms

### Band models and crossovers
- **Low / Mid / High** *(Model selectors, default `Tube`)*: chooses one of the ten curves above for each frequency band.
- **Low split** (`40 to 800 Hz`, default `150 Hz`): where the **Low** band ends and the **Mid** band begins. Lower it (`80–120 Hz`) to isolate sub-bass; raise it (`200–350 Hz`) to include warm bass body and kick punch.
- **High split** (`800 to 12000 Hz`, default `2500 Hz`): where the **Mid** band ends and the **High** band begins. Stays at least `1.2×` above **Low split**. Lower it (`1200–2000 Hz`) for wide top-end sheen; raise it (`4000–6000 Hz`) to target only air and cymbals. *(The phase-aligned Linkwitz-Riley crossover recombines flat, so bands add back cleanly with no dip or bump at the split frequencies.)*

### Per-band drive and level
- **Low drive** (`0 to 100 %`, default `20 %`): how hard the low band is pushed into its curve. Built-in automatic gain compensation keeps louder drive settings from jumping uncontrollably in volume.
- **Mid drive** (`0 to 100 %`, default `20 %`): how hard the mid band is pushed — this is where vocal presence, guitar crunch, and psytrance lead bite live.
- **High drive** (`0 to 100 %`, default `20 %`): how hard the high band is pushed — small amounts add crisp air; high amounts (especially with **Clip** or **Fold**) create sizzling top-end texture.
- **Low level** (`−24 to +12 dB`, default `0 dB`): trims the low band after saturation — handy for tightening boomy sub or boosting warm bass weight.
- **Mid level** (`−24 to +12 dB`, default `0 dB`): trims the mid band after saturation.
- **High level** (`−24 to +12 dB`, default `0 dB`): trims the high band after saturation — pull it down (`−4 to −8 dB`) when using aggressive high-band models like **Fold** or **Clip** so the top end adds sparkle without hurting your ears.

### Colour, blend, quality, and output
- **Bias** (`−100 to +100 %`, default `0 %`): shifts the audio off-centre before every band's curve so one half of the waveform saturates harder than the other. Adds rich **even harmonics** (warmth and subtle octave thickness) even on symmetrical models like **Tube** or **Soft**, while the built-in 3 Hz DC blocker keeps the output centred.
- **Tone** (`500 to 20000 Hz`, default `20000 Hz`): smooth low-pass filter on the **wet saturated signal only**. Pull it down (`3000–12000 Hz`) to shave harsh fuzz off heavy distortion while keeping your dry blend crisp. All the way up (`20000 Hz`) is completely off.
- **Mix** (`0 to 100 %`, default `100 %`): blends the saturated sound against the untouched dry sound. Lowering **Mix** gives instant **parallel saturation** (punchy dry transients plus thick harmonics underneath), kept phase-aligned with the dry path even when **High quality** is on.
- **Output** (`−24 to +24 dB`, default `0 dB`): final volume trim after the dry/wet mix for level-matching when comparing bypassed vs. active.
- **High quality** *(Quality switch in the side rail)*: runs every band at **2× oversampling with anti-aliasing (ADAA)** so hard drive, **Clip**, **Fold**, and **Rectify** stay clean and free of harsh digital fizz. Turning **High quality** off drops to 1× ADAA to save CPU on gentle settings.

### Presets (11 built-in)
- **Warm:** Warm tube *(default)*, Tape glue, Bass weight, Gentle master.
- **Aggressive:** Crunch, Psy bite, Fold highs, Octave grit.
- **Creative:** Even harmonics, Dark fuzz, Sine bloom.

## Four quick recipes (starting points)

1. **Thick, tight bass that translates on small speakers.** Start from **Warm > Bass weight** (**Low Tube 35 %**, **Mid Soft 10 %**, **High Soft 0 %**, **Mix 80 %**). Move **Low split** around **140–200 Hz**, raise **Mid drive** to **25–40 %** with **Diode** or **Tube** to give the bass audible midrange growl, and keep **High drive** at **0 %** so no hiss sneaks into the top end.
2. **Analogue drum bus or mix-bus glue.** Start from **Warm > Tape glue** (**Tape** on all three bands: **25 / 18 / 10 %**, **Tone 12000 Hz**, **Mix 70 %**) — or **Warm > Gentle master** (**Soft** at **8 / 8 / 8 %**, **Mix 60 %**) on the master bus. Turn **Bias** up slightly (**+10 to +20 %**) for subtle warm thickness, and adjust **Output** so active and bypassed sound equally loud.
3. **Aggressive psytrance lead or acid bite.** Start from **Aggressive > Psy bite** (**Low Soft 15 %**, **Mid Diode 50 %**, **High Fold 20 %**, **High level −6 dB**, **Bias +20 %**, **Mix 85 %**). Sweep **High split** between **2000 and 4500 Hz** to tune where the metallic folded overtones start, and pull **Tone** down around **9000–13000 Hz** if the folded highs get too sharp.
4. **Warm parallel fuzz on drums or synths.** Start from **Creative > Dark fuzz** (**Fuzz** on all three bands at **40 %**, **Tone 3500 Hz**) and pull **Mix** back to **25–40 %**. You keep all the crisp dry transients while the dark, furry distortion swells warmly underneath.

## If it does not sound right
- **The high end sounds harsh, fizzy, or brittle:** make sure **High quality** is switched on in the side rail, pull **Tone** down (`5000–12000 Hz`), lower **High drive**, or trim **High level** (`−3 to −8 dB`) — especially when using **Clip**, **Fold**, or **Rectify** on the high band.
- **The bass lost its punch or turned muddy:** lower **Low drive** (`0–20 %`), switch the **Low** model to **Soft** or **Tube**, or raise **Low split** slightly so you can distort the mid-bass while leaving the deep sub cleaner.
- **Heavy distortion feels too flat and squashed:** pull **Mix** down to **30–65 %** so the original dry attack punches through alongside the saturated body.
- **Turning Saturate on changes the loudness:** use **Output** (or Alt-click the device's power button to compare level-matched) so you judge tone rather than volume.
