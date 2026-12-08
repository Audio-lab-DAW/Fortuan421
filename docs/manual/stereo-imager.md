# Stereo Imager: a plain-language guide

Stereo Imager splits a sound into four frequency bands and lets you narrow, centre, or widen each band on its own — so you can lock the sub and kick dead-centre in mono for club systems while opening up synth mids, guitars, pads, and shimmering highs across the stereo field. Under the hood, phase-aligned Linkwitz–Riley crossovers split the signal into four clean bands, separate each band into **Mid** (what sits in the centre) and **Side** (what sits out left and right), scale the width and Mid/Side balance, and recombine them with **zero latency** in both 421Thalamus and the web engine (with smooth 10 ms knob gliding and 20 ms crossover gliding in 421Thalamus). It sits in **Stereo & utility** in the Effects browser, **Utility** in the track **＋ Add effect** menu, and as a one-click **Stereo Imager** button on [Fractal](fractal.md)'s `After` tab, and can be placed on any track, group, return, or the **Master** chain.

*(Want to adjust the width of an entire track with one control? Use the **Width** slider and **Mono** button right on the track strip. Want to turn a pure mono synth or vocal into stereo first? Place [Chorus / Flanger](chorus.md), [Echo Tape](echo-tape.md), or [Hall](hall.md) **before** Stereo Imager — Stereo Imager widens existing stereo differences rather than inventing new ones from mono.)*

(Source of every name, range, and default below: the Stereo Imager panel, presets, display, handles, and `al-imager` worklet in `index.html`, and the native engine in `native/engine/core/dev_modulation.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or start from the default gentle lift.** A newly added Stereo Imager loads **Widen > Natural wide** (`X1: 120 Hz`, `X2: 1000 Hz`, `X3: 6000 Hz`; widths `100% / 110% / 130% / 150%`), which keeps the bass untouched and gently opens the upper bands right away. Open **Preset** in the top header bar for 20 starting points across four groups, or drag straight on the display. *(To start completely neutral, double-click each width knob so all four sit at `100%`.)*
2. **Read the four-band display (`20 Hz` to `20 kHz`):**
   - **Four colour-coded bands:** **B1** Low (red, `20 Hz` to **X1**), **B2** Low-mid (yellow, **X1** to **X2**), **B3** High-mid (green, **X2** to **X3**), and **B4** High (cyan, **X3** to `20 kHz`).
   - **Glowing horizontal bars (`0%` to `200%`):** show each band's width against the horizontal reference lines (`0%` = mono at the bottom, `100%` = unchanged stereo across the middle, `200%` = doubled stereo sides at the top). Checking **Mono below crossover 1** drops Band 1's line straight to `0%`.
   - **Live spectrum and Mid/Side bars:** a faint output spectrum runs behind the bands, while each band shows a softer left bar for **live mid energy**, a bright right bar for **live side energy**, and a per-band correlation readout (`r`) at the bottom.
   - **Vectorscope and correlation meter (right panel):** the circular scope (`L`, `R`, `M`) shows your output stereo image — a thin upright line is mono, a balanced vertical cloud is healthy stereo, and wide horizontal sprawl warns of phase trouble. Below it, the **`corr` (`−1` to `+1`)** bar turns **green** (`+0.30` to `+1.00`, mono-safe), **yellow** (`0.00` to `+0.30`, very wide — check in mono), or **red** (below `0.00`, phase cancellation risk).
3. **Side rail open by default:** because Stereo Imager has ten continuous controls, it opens with its side rail visible. Click the **eye** button (or **Params**) in the top bar whenever you want to collapse the controls and focus on the display.

Tips:
- **Lock bass in mono with one click:** tick **Mono below crossover 1** (or pick **Psytrance > Psy master, mono under 150 Hz** / **Focus > Mono bass**). Band 1 collapses cleanly to mono — and stays strictly mono even if you turn up **Side gain**.
- **Solo a band while setting crossovers:** set **Listen** to **Band 1 only** and drag the first white crossover dot until you hear only the kick weight and sub bass, then switch **Listen** back to **All bands**.
- **Check your mix in mono anytime:** load **Focus > Mono (check)** on the Master chain (or pull all four bands to `0%`) to hear immediately if widened leads, pads, or reverbs vanish when summed to mono.

## Direct picture handles
You can adjust all four band widths and all three crossovers directly on the graph:
- **Four coloured band dots (red, yellow, green, cyan — centred in each band):** drag **up or down** to set **Band 1 width** through **Band 4 width** (`0% to 200%`, snapping in `5%` steps). Dragging the red Band 1 dot automatically unchecks **Mono below crossover 1** if it was ticked.
- **Three white crossover dots (top of the dashed vertical lines):** drag **left or right** to move **Crossover 1** (`40 to 400 Hz`), **Crossover 2** (`200 to 4000 Hz`), and **Crossover 3** (`1500 to 16000 Hz`). Adjacent crossovers automatically stay at least `1.3×` apart so bands never collide.

## What each control does, in sound terms

### Presets and toolbar (top of device)
- **Preset**: 20 built-in starting points grouped into **Widen**, **Focus**, **Mastering**, and **Psytrance**.
- **Mono below crossover 1** *(checkbox, default off)*: forces everything in Band 1 (below **X1**) to pure mono (`0%` width) without erasing your **Low width** dial setting. Uncheck it to return Band 1 to your **Low width** knob value.
- **Listen** (`All bands`, `Band 1 only`, `Band 2 only`, `Band 3 only`, `Band 4 only`, default `All bands`): solos one frequency band at a time and dims the other three bands on the display so you can check crossover boundaries and hear exactly which frequencies carry unwanted stereo mud or harshness. Always switch back to **All bands** when finished.

### Band width knobs (side rail)
Each band knob scales only that band's **Side** (`L − R`) energy while leaving its **Mid** (`L + R`) centre intact:
- **Low width** (`0 to 200%`, neutral `100%`, initial preset `100%`): stereo width of Band 1 (`20 Hz` to **X1**). Set to **`0%`** (or tick **Mono below crossover 1**) on mixes, masters, and basses so sub energy hits evenly on both speakers and club subwoofers.
- **Low-mid width** (`0 to 200%`, neutral `100%`, initial preset `110%`): stereo width of Band 2 (**X1** to **X2**). Pulling this slightly inward (**`50–90%`**) tightens muddy reverb tails and gives vocals, kicks, and snares a punchier centre; pushing it upward (**`120–160%`**) makes warm synth pads and pianos wrap around the listener.
- **High-mid width** (`0 to 200%`, neutral `100%`, initial preset `130%`): stereo width of Band 3 (**X2** to **X3**). This is the main "size and excitement" zone for leads, guitars, claps, and stereo synths. **`115–140%`** adds noticeable openness without hollowing out the centre; **`160–200%`** creates huge, dramatic stereo spread.
- **High width** (`0 to 200%`, neutral `100%`, initial preset `150%`): stereo width of Band 4 (**X3** to `20 kHz`). Widening the top air (**`130–200%`**) adds sparkle to hi-hats, rides, reverb shimmer, and synth breath without making the mix feel unstable or phasey.

### Global Mid/Side & output knobs (side rail)
- **Mid gain** (`−12 to +12 dB`, default `0 dB`): turns the mono centre louder or quieter across all four bands at once. A gentle **`+1 to +2 dB`** lift brings kick, snare, bass, and lead vocals forward; pulling it down **`−1 to −3 dB`** on an instrument or pad bus carves out a pocket in the centre for the vocal or lead.
- **Side gain** (`−12 to +12 dB`, default `0 dB`): turns the stereo sides louder or quieter across all four bands at once, multiplying on top of each band's width. Because it multiplies each band's width, any band set to `0%` (or locked by **Mono below crossover 1**) stays completely mono even when **Side gain** is boosted.
- **Output** (`−12 to +12 dB`, default `0 dB`): trims the overall level leaving Stereo Imager so you can match loudness cleanly when turning the device on and off.

### Crossover sliders (side rail)
*(Shown as **X1**, **X2**, **X3** in the side rail, and as **Crossover 1**, **Crossover 2**, **Crossover 3** when dragging the white dots on the display.)*
- **X1** (`40 to 400 Hz`, logarithmic, default `120 Hz`): split between Low (Band 1) and Low-mid (Band 2). Set around **`120–150 Hz`** for mastering and club bass mono, **`180–200 Hz`** to centre full drum/bass warmth, or **`250–300 Hz`** on synth leads to strip all low-end side clutter.
- **X2** (`200 to 4000 Hz`, logarithmic, default `1000 Hz`): split between Low-mid (Band 2) and High-mid (Band 3). Around **`800–1200 Hz`** separates body/warmth from presence; **`1500–2000 Hz`** keeps vocal fundamentals and snare body grouped together.
- **X3** (`1500 to 16000 Hz`, logarithmic, default `6000 Hz`): split between High-mid (Band 3) and High (Band 4). Around **`5–7 kHz`** isolates top-end air, hi-hats, and reverb sparkle so you can widen the sheen without pulling bright lead mids too far apart.

### Built-in presets (20)
- **Widen (6):** Natural wide *(initial preset)*, Big stereo, Airy highs, Very wide mix, Wide pad, Headphone friendly.
- **Focus (7):** Mono bass, Mono bass 200 Hz, Mix tighten, Vocal focus, Narrow, Mono (check), Centred kick and vocal.
- **Mastering (4):** Master subtle widen, Master mid-heavy, Master side lift, Fix phasey stereo.
- **Psytrance (3):** Club: mono sub, wide top; Psy master, mono under 150 Hz; Lead, no side under 300 Hz.

## Four quick recipes (starting points)

1. **Club-ready master with rock-solid mono sub.** Place Stereo Imager on the **Master** chain *before* your final [Limiter](limiter.md) or [Clipper](clipper.md). Load **Psytrance > Psy master, mono under 150 Hz** (`X1: 150 Hz`, **Mono below crossover 1** on, widths `0% / 100% / 115% / 130%`) or **Mastering > Master subtle widen** (`0% / 105% / 115% / 125%`). Check that the **corr** bar (or the Master correlation meter in the Mixer) stays comfortably positive (green) during the loudest drop.
2. **Wide psytrance lead or [Acid](acid.md) synth without muddy bass sides.** Place Stereo Imager after your stereo reverb, delay, or [Chorus / Flanger](chorus.md) on a lead track and load **Psytrance > Lead, no side under 300 Hz** (`X1: 300 Hz`, `X2: 2000 Hz`, `X3: 7000 Hz`, widths `0% / 100% / 130% / 150%`). All stereo bleed below `300 Hz` collapses cleanly out of the way of your kick and bass while the upper harmonics and echo tails spread wide.
3. **Clear space in the centre for a lead vocal or punchy kick.** On a dense synth, guitar, or backing bus, load **Focus > Vocal focus** (`0% / 60% / 100% / 120%`) or **Widen > Wide pad** (`100% / 160% / 190% / 200%`, then tick **Mono below crossover 1**) and pull **Mid gain** down **`−1.5 to −3 dB`**. The pads and chords step out to the sides so the centre vocal and kick punch straight through without needing to push their volume.
4. **Tame an over-wide, phasey stereo sample or reverb return.** If a stereo synth loop or reverb sounds hollow, makes your ears feel pressurized on headphones, or drops its correlation meter toward red, add Stereo Imager and load **Mastering > Fix phasey stereo** (`X1: 200 Hz`, `X2: 1200 Hz`, `X3: 6000 Hz`, widths `0% / 70% / 70% / 70%`). Toggle **Focus > Mono (check)** briefly to verify the main tone stays solid in mono, then dial **High-mid** and **High width** back up just until it feels natural.

## If it does not sound right
- **Turning width up to `200%` does nothing on my synth or vocal:** Stereo Imager multiplies the *existing* stereo difference (`Left − Right`). If a track is pure mono (`Left = Right`), there is no Side signal to boost. Add unison/stereo spread inside the synth, or place [Chorus / Flanger](chorus.md), [Echo Tape](echo-tape.md), or [Hall](hall.md) *before* Stereo Imager.
- **Turning the `Low width` knob does not widen the bass:** check whether **Mono below crossover 1** is ticked in the top toolbar — when checked, it locks Band 1 to `0%` regardless of the **Low width** knob. Uncheck it (or drag the red Band 1 dot on the display, which unchecks it automatically).
- **The mix suddenly sounds thin or muffled like a filter is on:** check the **Listen** menu in the toolbar — it may still be set to **Band 1 only**..**Band 4 only**. Switch it back to **All bands**.
- **The sound gets loud on stereo speakers but disappears on a phone or club rig:** too much width (`160–200%`) or **Side gain** on lower mids (`200–1000 Hz`) can push phase correlation into yellow or red. Pull **Low-mid width** back toward **`80–110%`**, keep **Mono below crossover 1** on, and test with **Focus > Mono (check)**.
- **The side rail says `X1`, `X2`, `X3` while the dots say `Crossover 1`, `Crossover 2`, `Crossover 3`:** they are the exact same three crossover controls. If you drag a rail slider past a neighbouring crossover, the audio engine automatically keeps the crossovers at least `1.3×` apart so the bands stay valid.
- **The vectorscope and band bars are not moving while my song plays in 421Thalamus:** 421Thalamus runs the full four-band stereo processing (with smooth knob and crossover glides), while the device's own vectorscope and per-band bar telemetry currently animate in the web engine only. To watch live stereo width and phase correlation while playing in 421Thalamus, open the Mixer and switch a channel (or Master) view to **Stereo field**.
