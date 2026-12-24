# Multiband Dynamics: a plain-language guide

Multiband Dynamics is a **three-band frequency-split or Mid / Side compressor** with live per-band gain-reduction meters. In **3-band** mode it splits your audio cleanly at two adjustable crossover frequencies (**Low**, **Mid**, **High**) using flat-summing Linkwitz–Riley 24 dB/octave filters, so you can tighten a booming sub without pumping the hi-hats, tame harsh upper mids without dulling the bass, or glue a full mix gently across the whole spectrum. Switch **Mode** to **Mid / Side** and it instead compresses the mono centre (**Mid**) and the stereo edges (**Side**) independently — ideal for locking a kick and bass down the middle while keeping wide pads and reverbs under control. It runs in both 421Thalamus and the web engine with **no delay** (**Look-ahead**, `0 to 10 ms`, catches the first milliseconds of a hit too; other tracks are kept in time) and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want a quick, single-band compressor with a transfer curve? Use [Compressor](compressor.md). Want aggressive three-band upward + downward electronic squash with a parallel Depth dial? Use [OTT](ott.md). Want a focused sibilance tamer between 2 and 14 kHz? Use [De-Esser](de-esser.md). Want to widen or narrow four stereo bands without compression? Use [Stereo Imager](stereo-imager.md). Want a brickwall peak ceiling? Use [Limiter](limiter.md).)*

(Source of every name, range, and default below: the Multiband Dynamics panel, presets, display, handles, and `al-snd-mb` worklet in `index.html`, and the native engine in `native/engine/core/dev_mb.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, each band has a white bar for its level, and a second one that shows how far the band is turned down (amber) or up (green) right now.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the display.** A newly added Multiband Dynamics loads **Mastering > Master glue (gentle)** (`3-band`, crossovers at `150 Hz` and `3 kHz`, gentle `1.4:1–1.6:1` ratios, `Output: −2.0 dB`). Open **Preset** for 17 level-matched starting points across four groups, or drag the threshold, ratio, and crossover dots straight on the picture.
2. **Read the split display and `GR dB` meters:**
   - **Main band area (left):** in **3-band** mode the horizontal axis spans `20 Hz` to `20 kHz` split into **LOW** (red), **MID** (yellow), and **HIGH** (cyan) regions by two dashed vertical crossover lines; in **Mid / Side** mode it splits into equal **MID** (green) and **SIDE** (purple) halves. Each band shows a glowing horizontal **threshold line** (`−60` to `0 dB`), its `threshold · ratio` readout at top left, a solid **level bar** rising from the bottom, a shaded **gain-reduction ribbon** hanging down from the top, and its live reduction at the bottom (`0 dB` or `-X.X dB`).
   - **`GR dB` meter column (right):** one narrow bar per band hanging from the top on the studio gain-reduction scale (`0` to `30 dB`, giving the first few dB the most visual room), each with a 2-second white peak-hold tick, numeric reduction readout, and band edge label (`<150`, `150-3k`, `>3k`, or `mid` / `side`).
3. **Open rail by default:** because Multiband Dynamics has 18 knobs and sliders plus **Mode**, **Listen**, **Preset**, and **Sidechain**, a newly added device opens with its full side rail expanded. Click the **eye** button in the top-right corner of the header whenever you want to tuck the rail away and work straight on the display.

Tips:
- **Solo a band while setting crossovers:** in **3-band** mode, switch **Listen** to **Band 1**, **Band 2**, or **Band 3** to hear that frequency range alone (the other two bands dim on the display) while you drag **Crossover 1** and **Crossover 2** to the exact frequencies you want to isolate. Remember to return **Listen** to **All bands** when finished.
- **Set a band's ratio to `1.0:1` to leave it untouched:** you do not have to compress all three bands. Leaving **Low** and **High** at `1.0:1` lets you use Multiband Dynamics as a targeted dynamic de-harsher on the **Mid** band only (or as a sub-only leveller on **Low**).
- **Automatic make-up is built in:** each band uses a smooth **6 dB soft knee** and automatic make-up gain (adding 60 % of the band's full-scale reduction), so lowering a threshold or raising a ratio keeps the band from getting quiet. Use **Output** (or per-band **gain**) to match loudness cleanly against bypass.

## Direct picture handles
You can dial in thresholds, ratios, and crossover frequencies straight on the canvas:
- **Coloured threshold dots** (red **Low**, yellow **Mid**, cyan **High** in 3-band mode; green **Mid**, purple **Side** in Mid / Side mode): drag **down** for a **lower** threshold (more compression, down to `−60 dB`) or **up** for a **higher** threshold (less compression, up to `0 dB`).
- **Small white Ratio dots** (positioned just to the right of each band's threshold dot): drag **down** away from the threshold line to raise the compression ratio (up to `20.0:1`), or **up** back toward the threshold line to reduce it toward `1.0:1` (no compression).
- **Small white Crossover 1 and Crossover 2 dots** (at the top of the dashed vertical lines, **3-band** mode only): drag **left or right** to move **Crossover 1** (`40 Hz` to `1000 Hz`) and **Crossover 2** (`600 Hz` to `12 kHz`). The two crossovers always keep at least a `1.5×` frequency gap between them so the Mid band never collapses.

## What each control does, in sound terms

### Presets, Mode, Listen, and Sidechain (top of rail)
- **Preset**: 17 level-matched starting points across **Mastering**, **Mix bus**, **Creative**, and **Psytrance**.
- **Mode** (`3-band` *(default)* or `Mid / Side`):
  - **`3-band`**: splits the audio into **Low** (`< X1`), **Mid** (`X1–X2`), and **High** (`> X2`) through phase-aligned 4th-order Linkwitz–Riley crossovers. Each band's stereo-linked detector reacts to whichever side (left or right) is louder.
  - **`Mid / Side`**: splits the audio into mono centre (**Mid**, controlled by Band 1's knobs and **A1 / L1**) and stereo difference (**Side**, controlled by Band 2's knobs and **A2 / L2**). Band 3 and the **X1 / X2** crossover sliders are unused in this mode.
- **Listen** (`All bands` *(default)*, `Band 1`, `Band 2`, `Band 3`): solos a single band in **3-band** mode so you can audition your crossover splits and listen closely to that band's attack, release, and gain reduction. *(In **Mid / Side** mode, **Listen** has no effect — both Mid and Side stay audible.)*
- **Sidechain** (`Own sound` *(default)* or another track): lets another track drive the band detectors instead of this track's own signal. The key signal is split through matching crossovers (in **3-band** mode) or a matching Mid / Side matrix (in **Mid / Side** mode), so a kick's sub punch triggers only Band 1 while a vocal or lead's midrange triggers only Band 2. Click **Sidechain** to pick a source track and tap point (**After its effects**, **After its fader**, **Before its effects**, or **After a device**), or drag a cable to this track in the Mixer and choose **`Multiband on <Track> listens to <Source>`**.

### Crossovers (horizontal sliders, 3-band mode)
- **X1** (`40 to 1000 Hz`, default `200 Hz`; `150 Hz` in the initial preset): sets the **Low / Mid** crossover frequency. Place it around **`80–120 Hz`** to isolate sub-bass from kick punch and bass harmonics, **`140–200 Hz`** for general mix-bus low-end control, or **`200–300 Hz`** to separate vocal chest boom from midrange presence.
- **X2** (`600 to 12000 Hz`, default `2500 Hz`; `3000 Hz` in the initial preset): sets the **Mid / High** crossover frequency. Place it around **`900–1200 Hz`** when isolating bass click, **`2.5–3.5 kHz`** for mastering and mix buses, or **`4–6 kHz`** when focusing on upper-mid harshness or vocal sibilance.

### Per-band dynamics knobs and timing sliders
The side rail places the ten rotary knobs (**Low / Mid / High threshold**, **ratio**, **gain**, and **Output**) at the top and the horizontal timing sliders (**A1–A3** attack and **L1–L3** release, along with **X1 / X2**) below them. In **Mid / Side** mode, **Low / A1 / L1** act on **Mid** and **Mid / A2 / L2** act on **Side**, while **High / A3 / L3** are unused.
- **Low threshold / Mid threshold / High threshold** (`−60.0 to 0.0 dB`, default `−24.0 dB`): level above which each band starts compressing. Lower the threshold (more negative) to catch more of the band; raise it toward `0 dB` so only the loudest peaks are touched.
- **Low ratio / Mid ratio / High ratio** (`1.0 to 20.0:1`, default `2.0:1`): how firmly peaks above the threshold are turned down. **`1.0:1`** turns compression off for that band; **`1.3:1–1.8:1`** gives transparent mastering glue; **`2.0:1–3.5:1`** tightens drums, vocals, and harsh bands; **`4.0:1–8.0:1`** clamps unruly sub-bass or creates heavy pumping.
- **Low gain / Mid gain / High gain** (`−12.0 to +12.0 dB`, default `0.0 dB`): post-compression level trim for each band. Use it like a broad three-band tilt EQ (or Mid/Side width balance in **Mid / Side** mode) after compression — for example, `+1 dB` on Low and High for drum-bus excitement, or `−1 dB` on Side to tighten an overly wide mix.
- **A1 / A2 / A3** (Band 1 / 2 / 3 attack, `1.0 to 200.0 ms`, defaults `20 ms`, `15 ms`, `8 ms`): how quickly each band clamps down once a peak crosses its threshold (time to 95 % of target reduction). Slower attack (**`15–40 ms`**) on **A1** preserves kick punch and bass weight; faster attack (**`3–10 ms`**) on **A2 / A3** catches sharp vocal esses, hi-hat spikes, and upper-mid bite.
- **L1 / L2 / L3** (Band 1 / 2 / 3 release, `20 to 1000 ms`, defaults `200 ms`, `160 ms`, `120 ms`): how quickly each band recovers after a peak passes. Slower release (**`150–300 ms`**) on **L1** keeps low bass smooth and distortion-free; quicker release (**`50–120 ms`**) on **L3** lets bright top-end transients breathe naturally without dulling the air.

### Output knob
- **Output** (`−12.0 to +12.0 dB`, default `0.0 dB`; `−2.0 dB` in the initial preset): final level trim applied after all bands (or Mid and Side) are summed back together, so you can match loudness cleanly when toggling the device on and off.

### Built-in presets (17)
- **Mastering (5):** Master glue (gentle) *(initial preset)*, Transparent leveller, Loud and dense, De-harsh high mids, Mid and side control.
- **Mix bus (6):** Drum bus tighten, Bass control, Vocal smoother, Synth and guitar bus, Sub tamer only, Tame the side.
- **Creative (3):** Pump low (slow), Squash everything, Fake dynamics (upward) *(flat `1.0:1` neutral starting point for building your own settings)*.
- **Psytrance (3):** Psy master, 120 Hz and 2.5 kHz; Kick and bass, low band steady; Lead, harsh band down.

## Four quick recipes (starting points)

1. **Clean psytrance or full-mix mastering glue.** On the Master bus (before your [Clipper](clipper.md) or [Limiter](limiter.md)), load **Psytrance > Psy master, 120 Hz and 2.5 kHz** (`X1: 120 Hz`, `X2: 2500 Hz`, ratios `1.6 / 1.4 / 1.6`, attacks `30 / 20 / 8 ms`, releases `200 / 100 / 50 ms`) or **Mastering > Master glue (gentle)**. Adjust the three coloured threshold dots so each band's right-hand `GR dB` bar kisses only **`1–2 dB`** on the loudest hits, then trim **Output** so bypass matches loudness. The mix feels tighter and more cohesive without audible pumping.
2. **Rock-solid sub and rolling bass without dulling the click.** On a bass track or kick-and-bass group, load **Psytrance > Kick and bass, low band steady** (`X1: 90 Hz`, `X2: 1200 Hz`, Low `−24 dB / 3.0:1 / 15 ms / 100 ms`, Mid `1.2:1`, High `1.0:1`) or **Mix bus > Sub tamer only** (`X1: 80 Hz`, Low `5.0:1`). Solo **Band 1** briefly with **Listen**, slide **X1** until you hear only the sub fundamental (`75–110 Hz`), return **Listen** to **All bands**, and tune **Low threshold** for **`2–4 dB`** of steady control. The bottom end stays anchored on every note while the upper-bass attack stays wide open.
3. **Tame harsh upper mids on a bright lead or vocal.** Load **Mastering > De-harsh high mids** (`X1: 200 Hz`, `X2: 3500 Hz`, Mid `−24 dB / 3.0:1 / 6 ms / 90 ms`, Low `1.0:1`) or **Mix bus > Vocal smoother** (`X1: 250 Hz`, `X2: 4500 Hz`). Drag **Crossover 1** up toward `800–1000 Hz` and **Crossover 2** around `3.5–5 kHz` (using **Listen > Band 2** to zero in on the harshness), then return to **All bands** and lower **Mid threshold** until harsh peaks pull back by `2–5 dB` only when the lead or voice gets aggressive.
4. **Control wide stereo sides without touching the punchy centre.** On a synth bus, wide pad group, or master bus, load **Mix bus > Tame the side** (`Mode: Mid / Side`, Mid `1.0:1`, Side `−24 dB / 3.2:1 / 10 ms / 150 ms`, `Mid gain: −1 dB`) or **Mastering > Mid and side control**. Lower the purple **Side** threshold dot until stereo reverb swells and supersaw edges sit calmly around the centre without collapsing mono compatibility, and nudge **Mid gain** (which adjusts the **Side** level in **Mid / Side** mode) to fine-tune overall width.

## If it does not sound right
- **Only one frequency range is playing (everything sounds muffled or thin):** check the **Listen** selector at the top of the side rail and switch it back to **All bands**.
- **Switching Listen to Band 1 or Band 2 does nothing in Mid / Side mode:** **Listen** soloing only applies in **3-band** mode; in **Mid / Side** mode both Mid and Side stay active.
- **The track gets louder when I lower a threshold or turn up a ratio:** Multiband Dynamics adds built-in automatic make-up gain per band (`60 %` of the band's full-scale reduction). Trim **Output** (or the band's **gain** knob) down a few dB so A/B bypass matches loudness.
- **In Mid / Side mode, the knobs still say "Low", "Mid", and "High":** Band 1 (**Low** knobs + **A1 / L1**) always controls **Mid**, Band 2 (**Mid** knobs + **A2 / L2**) controls **Side**, and Band 3 (**High** knobs + **A3 / L3**) plus **X1 / X2** are inactive in **Mid / Side** mode.
- **The canvas tooltip says "drag up for a lower threshold", but dragging up makes compression stop:** the threshold axis runs from `−60 dB` at the bottom to `0 dB` at the top, so drag a coloured band dot **down** for a lower threshold (more compression) and **up** for a higher threshold; drag the small white dots at the top of the dashed lines sideways to move the crossovers.
- **"Fake dynamics (upward)" does not change the sound:** that preset sets all three ratios to `1.0:1` as a flat, neutral starting point for your own settings. For true upward + downward multiband compression, use [OTT](ott.md).
- **"Psytrance > Lead, harsh band down" compresses lower than 2 kHz:** the **X1** crossover caps at `1000 Hz` in the engine, so that preset's Mid band spans `1 kHz` to `6 kHz` (if you want surgical control strictly above `2 kHz`, use [De-Esser](de-esser.md) or a dynamic band in [Pro EQ](pro-eq.md)).
