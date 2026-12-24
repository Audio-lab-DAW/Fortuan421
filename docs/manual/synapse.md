# Synapse: a plain-language guide

Synapse is Fortuan's **real-time neural timbre-transfer effect** (built in the causal RAVE / BRAVE family). Drop it onto any audio track — drums, chords, noise, vocals, guitar, or synth lines — and a small trained autoencoder squeezes the incoming audio into **8 numbers every 256 samples** (`187.5 times a second` at `48 kHz`) and rebuilds it in real time as the sound its chosen **Model** learned: **Drums**, **[Proxima Centauri](proxima-centauri.md)**, **[Quasar](quasar.md)**, or **All three (base)**. Unlike [Cortex](cortex.md), Synapse uses **no pitch tracker**, so it reacts directly to rhythm, texture, chords, clicks, and breath just as easily as single notes: hums and thumps become kicks, taps and breaths become hats, and chords bloom into alien synth washes.

Synapse runs **only in 421Thalamus** (the desktop app, **View › Play Through 421Thalamus**; in the browser web preview the effect passes audio through unchanged while keeping your panel and settings saved). It lives under **Pitch & voice** in the **Effects** browser right beside **Cortex** (Command Palette: **`Add Synapse to the selected track`**).

*(Want a pitch-and-loudness neural instrument you can sing into or play from MIDI with 4-corner morphing, downloadable acoustic instruments, and in-app training? See [Cortex](cortex.md). For the original Fortuan devices Synapse learned from, see [Proxima Centauri](proxima-centauri.md), [Quasar](quasar.md), and [Drum kit](drum-kit.md).)*

(Source of every parameter id, range, default, tooltip, display detail, latency figure, and preset below: `task RV-U1` in `index.html` (`tools/edits/rvu1/rvu1_block.js`), `docs/synapse-panel.md`, `docs/synapse-dsp.md`, `docs/synapse-engine.md`, `native/engine/core/dev_synapse.h`, `native/instruments/synapse_dev.h`, and `native/instruments/synapse_nn.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Put Synapse on any track with sound.** Open the **Effects** browser (**Pitch & voice › Synapse**) or run **`Add Synapse to the selected track`**. A fresh Synapse loads **`Default`** (**`Proxima Centauri`**, **`Mix 100 %`**, **`Width 100 %`**, all **`Shape`** controls at `0.00`).
2. **Pick what Synapse turns your audio into.** Use **`Model`** (top right of the parameter area) — or try one of the **8 Starting points** in the **Preset** menu:
   - **`Drums`** turns hums, thumps, and vocal pops into kicks and snares, and clicks, snaps, or high-frequency chatter into hi-hats.
   - **`Proxima Centauri`** reshapes the track into metallic zaps, laser ticks, and talking synth leads.
   - **`Quasar`** turns incoming energy into dark resonant bells, spirals, and atmospheric pads.
   - **`All three (base)`** uses the shared multi-domain model that blends across all three worlds.
3. **Steer the character with `Shape 1–4` and `Width`.** Every model organizes its 8 internal numbers from strongest musical change (`Shape 1`) down to subtler tweaks (`Shape 4`):
   - Sweep **`Shape 1`** while the track plays — it shifts the model's main character most dramatically.
   - Lower **`Width`** toward **`0 %`** to keep the output calm and close to the model's average sound; push **`Width`** toward **`200 %`** to exaggerate every movement into wilder, busier gestures.
4. **Blend cleanly with `Mix`.** Synapse adds a fixed **`367`-sample delay (`7.6 ms` at `48 kHz`)** to *both* the wet network path and its internal dry path, and reports the same figure to Fortuan's delay compensation — so **`Mix 50 %`** layers a tight, time-aligned neural shadow right on top of your original track.

Tips:
- **Mono in, mono out:** the effect sums stereo tracks (`(L + R) / 2`) before feeding the network and outputs the same mono signal to both channels (including the dry path through Synapse). If you want a wide stereo original beside a Synapse texture, place Synapse on a parallel **Rack** chain or a send/return track rather than lowering **`Mix`** inline on a stereo track.
- **No third-party weights:** every built-in model is trained exclusively on renders of Fortuan's own devices and compiled directly into **421Thalamus**, so all four models work immediately offline with zero downloads.
- **Intel Mac Light models:** on Intel Macs, **421Thalamus** automatically uses lighter `-light` twin models (`~1–1.5 %` of a core instead of `~3–4.5 %`) to keep CPU low, while Apple Silicon and Windows run the full standard models.
- **Zero idle CPU:** after `1 second` of silent input (and quiet output below `−70 dB`), Synapse puts its neural stream to sleep automatically and wakes cleanly from zero state on the next non-zero sample.

## In Fortuan (the native app)
- The field shows where the sound is between the model's shapes: **Shape 1** from left to right, **Shape 2** from bottom to top, with **Shape 3** and **4** as two lanes beside it. While sound passes, a bright spot with a tail moves through it. It already counts **Width** and the four Shapes, so it is the place you hear.
- Drag the point in the field for Shape 1 and 2 together, the points in the lanes for 3 and 4, and the ring for **Width**.
- On the left is what goes in: drag its top for **Input**, the amber ring for **Gate** (at the foot it is off). On the right is what comes out, the sound as it came in white and the network's in colour: drag for **Level**, the small line below is **Mix**.
- The bars at the bottom are the sixteen bands it plays, with the noise in amber. Drag the amber point for **Noise**.
- While nothing plays the picture shows a made-up beat. Its numbers were measured on the four networks, and added up for the dials, so they are close and not exact.
- What follows below about the display was written for the old web app.

## The live display
The left-hand canvas updates directly from **421Thalamus** (at most 30 times a second, pausing completely while idle) and shows what the network is hearing and rebuilding:

- **Top header:** **`Synapse · <Model>`** on the left; live **`delay <ms>`** (`7.6 ms` at `48 kHz`) on the right while audio is running (or **`listening`** when **421Thalamus** has Synapse ready and idle).
- **8-neuron ring & synapses:** eight glowing nodes arranged in a circle — **`S1` to `S4`** in cyan (the four directions steered by **Shape 1–4**) and **`5` to `8`** in violet (the four remaining latent directions) — joined by synaptic lines. Each neuron grows and brightens, and its connections light up, the further the incoming audio pulls that direction away from the model's average.
- **Centre latent plane & trail:** two faint concentric rings (`1` and `2` standard deviations) with crosshairs and an amber cursor tracking **`S1`** (left/right) and **`S2`** (up/down), leaving an 18-frame cyan motion trail as the input evolves.
- **16-band rebuilt spectrum (bottom):** sixteen vertical bars spanning **`0 to 24 kHz`** (`1.5 kHz` per band, **`−80 to 0 dB`**, coloured cyan for lows, periwinkle for mids, and violet for highs) showing the decoder's live PQMF band energy, with **`in <dB> · out <dB>`** printed just above the left edge.
- **Engine notice:** when opened in the browser web preview — or in an older **421Thalamus** build before Synapse arrived — a banner along the bottom explains that the sound is passing through unchanged.

## What each control does, in sound terms

### Preset menu (top-left of the parameter side)
- **`Preset`**: **`Basics › Default`** plus **8 `Starting points`** (listed below).

### `Synapse` strip (top)
- **`Mix`** (`0 to 100 %`, default **`100 %`**, main dial): blends the latency-aligned dry signal (`0 %`) against Synapse's rebuilt output (`100 %`). Both paths share the exact same **`367`-sample** delay (`48 kHz`), so parallel blends stay in time.
- **`Level`** (`−60 to +12 dB`, default **`0 dB`**): trims the output level of Synapse's rebuilt (wet) signal without changing the dry level when **`Mix`** is below `100 %`.
- **`Model`** (menu, default **`Proxima Centauri`**): picks which trained network rebuilds the incoming audio. Switching models switches instantly on the audio thread with no dropouts (all built-in models are preloaded when the device loads):
  - **`Proxima Centauri`**: sharp metallic zaps, synth pulses, and talking sci-fi leads.
  - **`Quasar`**: resonant black-hole bells, dark drones, and glowing pad washes.
  - **`Drums`**: kicks, snares, clicks, and hi-hats driven by your track's rhythm and tone.
  - **`All three (base)`**: the shared foundation model trained on all three worlds together.

### `Input` box
- **`Input`** (`−24 to +24 dB`, default **`0 dB`**): gain applied *before* the signal enters the neural network. Driving **`Input`** hotter usually produces a busier, brighter, more animated response; pulling it down gives sparser, calmer phrasing.
- **`Gate`** (`off` (`−100 dB`) to `−20 dB`, default **`off`**): suppresses Synapse's rebuilt output whenever the post-`Input` signal stays below this level (instant attack, `~100 ms` hold/decay envelope, `~10 ms` smooth fade). Useful for silencing room hum, bleed, or quiet model chatter between drum hits or phrases. *(Tip: turn **`Gate`** all the way down to `−100 dB` to disable it completely — see "If it does not sound right" below.)*

### `Main shape` box
- **`Shape 1`** (`−3.00 to +3.00`, default **`0.00`**, boxed primary shape dial): shifts the **strongest** of the model's eight PCA directions (in standard deviations). This is the biggest single macro for reshaping the model's timbre while audio plays.
- **`Shape 2`** (`−3.00 to +3.00`, default **`0.00`**): shifts the **second-strongest** PCA direction, exploring a complementary tonal axis.

### `Fine shape` box
- **`Shape 3`** (`−3.00 to +3.00`, default **`0.00`**): nudges the **third** PCA direction for finer colour and movement changes.
- **`Shape 4`** (`−3.00 to +3.00`, default **`0.00`**): nudges the **fourth** PCA direction for subtle timbral detail.

### `Character` box
- **`Width`** (`0 to 200 %`, default **`100 %`**): scales how far the incoming audio is allowed to pull all eight internal numbers away from the model's average before **`Shape 1–4`** are added:
  - **`0 %`**: locks the decoder to the model's average (plus any manual **`Shape 1–4`** offsets) — very steady and minimal.
  - **`100 %`**: exact neutral response to the input.
  - **`150–200 %`**: exaggerates every movement in the input for wilder jumps, denser zaps, and dramatic contrasts.
- **`Noise`** (`−60 to +12 dB`, default **`0 dB`**): scales the decoder's built-in 16-band noise generator independently of its pitched/tonal wave head. Turn up (`+3 to +12 dB`) for crisp hi-hat sizzle, air, and gritty hiss; turn down (`−24 to −60 dB`) for cleaner, smoother purely tonal resynthesis.

## Built-in presets (9 entries: Default + 8 Starting points)
- **Basics (1):**
  - **Default** — `Proxima Centauri`, `Input 0 dB`, `Shape 1–4: 0.00`, `Width 100 %`, `Noise 0 dB`, `Gate off`, `Mix 100 %`, `Level 0 dB`. Rebuilds the track as Proxima Centauri straight as it hears it.
- **Starting points (8):**
  - **Anything to drums** — `Model: Drums`. Turns hums and lows into kicks and clicks/transients into hats.
  - **Proxima voice** — `Model: Proxima Centauri`. Reshapes vocals, loops, or synths into Proxima Centauri zaps and talking leads.
  - **Quasar haze** — `Model: Quasar`, **`Width 120 %`**. Rebuilds the track as animated Quasar pads and resonant bells.
  - **All three** — `Model: All three (base)`. Uses the shared foundation model that blends Drums, Proxima Centauri, and Quasar.
  - **Calm drums** — `Model: Drums`, **`Width 45 %`**. Keeps the drum output closer to the model's average for steadier, simpler grooves.
  - **Wild Proxima** — `Model: Proxima Centauri`, **`Width 180 %`**, **`Input +4 dB`**. Pushes input level and latent excursion high for busier, stranger zaps.
  - **Half ghost** — `Model: Quasar`, **`Mix 50 %`**. Layers a time-aligned Quasar shadow right underneath the original track.
  - **Bright hats** — `Model: Drums`, **`Noise +6 dB`**, **`Shape 1 +1.50`**. Lifts the decoder's noise layer and shifts the main shape for crisp, bright percussion.

## Four quick recipes (starting points)

1. **Turn humming, tapping, or a guitar riff into a drum groove.** Place **Synapse** on a recorded audio clip (or vocal/percussion loop) and load **Starting points › Anything to drums**. Adjust **`Input`** (`−6 to +6 dB`) until the spectrum bars dance strongly on every hit without constantly maxing out. Raise **`Gate`** to around **`−45 to −35 dB`** to tighten silence between hits, then sweep **`Shape 1`** (`−1.50 to +1.50`) to shift the balance between deep kicks and snappy tops.
2. **Parallel alien shadow on a synth chord or vocal.** Put **Synapse** inside a parallel **[Rack](rack.md)** chain (keeping a dry stereo chain alongside it) — or use **Starting points › Half ghost** directly on a mono source. Pick **`Model: Quasar`**, set **`Width`** to **`120–150 %`**, pull **`Noise`** down to **`−12 dB`** for glassy tonal bloom, and automate **`Shape 1`** and **`Shape 2`** slowly across a bar. Follow Synapse with **[Hall](hall.md)** or **[Space reverb](space-reverb.md)** on the wet chain to spread its mono output wide in stereo.
3. **Mutate a plain drum loop into sci-fi psy percussion.** Drop **Synapse** onto a drum loop and load **Starting points › Wild Proxima** (`Proxima Centauri`, `Width 180 %`, `Input +4 dB`). Automate **`Shape 1`** and **`Shape 2`** on alternate bars so kicks morph into talking laser drops and snares burst into metallic zaps. Pull **`Mix`** back to **`40–65 %`** (or blend in a **Rack**) to keep the original punch underneath.
4. **Minimalist steady texture or hi-hat topper.** Load **Starting points › Bright hats** (`Drums`, `Noise +6 dB`, `Shape 1 +1.50`) on a shaker, noise loop, or full drum bus, lower **`Width`** to **`30–50 %`** so the pattern stays locked and hypnotic, and nudge **`Shape 3`** and **`Shape 4`** until the top end sits cleanly in the groove. High-pass the track afterwards with **[Pro EQ](pro-eq.md)** if you want only the sizzling top layer.

## If it does not sound right
- **Synapse passes the dry sound through unchanged (and shows a banner at the bottom of the picture):** Synapse runs only in **421Thalamus** inside the Fortuan desktop app (**View › Play Through 421Thalamus**). If you are already in the desktop app and the banner says your engine has no Synapse yet, update the app (**Fortuan menu › Check for Updates**).
- **My stereo track collapses to mono — even with `Mix` at `0 %`:** Synapse processes in mono (`(L + R) / 2` in, identical signal on `L` and `R` out), and its internal dry delay buffer holds that mono sum. To preserve full stereo width on the dry track, place Synapse on a parallel chain inside a **[Rack](rack.md)** (at **`Mix 100 %`**) or on a send/return track.
- **Turning `Shape 1`, `Shape 2`, or `Width` changes the sound, but the amber dot on the display does not move:** the display currently plots the encoder's incoming PCA coordinates *before* **`Width`** and **`Shape 1–4`** are applied, so the ring and amber dot show what Synapse *hears* from your track while the 16-band spectrum at the bottom shows the *rebuilt* output responding to your knobs.
- **The sound still cuts out quietly when `Gate` reads `off`:** the readout prints **`off`** anywhere below **`−90 dB`**, while **421Thalamus** only disables the gate completely at **`−100 dB`** (all the way counter-clockwise). Drag **`Gate`** fully down to **`−100 dB`** if you want zero gating.
- **Very sharp drum transients sound slightly softer or smeared:** Synapse's first-generation models are compact, CPU-light causal autoencoders trained with multi-scale spectral loss (no heavy adversarial stage), trading razor-sharp click transients for low latency (`7.6 ms`) and `~3–4 %` CPU. Blend **`Mix`** around **`50–70 %`** (or parallel via **[Rack](rack.md)**) to keep crisp original attacks alongside Synapse's rebuilt tone.
- **Timing or latency check:** Synapse adds **`367` samples** (`7.6 ms` at `48 kHz`; `340` samples at `44.1 kHz`) to both dry and wet paths and reports the exact delay to Fortuan's automatic delay compensation, so tracks stay aligned during playback and export (and turning Synapse off drops its latency back to `0`).
