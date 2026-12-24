# Topograph: a plain-language guide

Topograph is a **wave-terrain and scanned-synthesis instrument** where sound is born from geography in motion. Imagine a miniature probe flying along an **orbit** over a seamless 2-D **landscape** of hills, ridges, craters, dunes, or fractals at the frequency of the note you play: as the probe rises over peaks and dips into valleys, the ground height beneath it becomes your audio waveform. On top of that terrain sits a live virtual **water surface** that **ripples** whenever you press a key (**Push**), hold or lean into a note (**Press**), or let random **Rain** drops fall — gently lifting and twisting the landscape so every note breathes and shimmers like a living instrument.

Topograph runs identically (sample-for-sample) in both **421Thalamus** and the **web engine**, adds **zero latency** in **`Standard`** mode (under `0.5 ms` in **`Hi-Fi`**), and lives under **Physical** in the **Instruments** browser (Command Palette: **`Add a Topograph track (the physical instrument)`**).

*(Want a physical drum skin, metal plate, or rattling string/resonator? See [Lattice](lattice.md), [Monolith](monolith.md), [Filament](filament.md), or [Resonant Matter](resonant-matter.md). Want gravitational multi-ball FM orbits? See [Orbit](orbit.md). Want classic frame-by-frame wavetable scanning? See [Wavetable](wavetable.md) or [Venom](venom.md). Want alien sci-fi transmissions and bass? See [Proxima Centauri](proxima-centauri.md).)*

(Source of every name, range, default, handle, and preset below: `task TPG` in `index.html`, `tools/edits/tpg/tpg_page.js`, `tpg_core.js`, `tpg_presets.json`, `docs/topograph.md`, and `al::inst::Topograph` in `native/instruments/topo.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Topograph track and sweep the map.** A fresh Topograph loads **Init > Default** (matching **Keys > Rolling Hills**): a clean **`Ellipse`** orbit (`Size 55%`) circling over soft **`Hills`** (`Detail 40%`, `Ripple 25%`, `Push 50%`) through a warm `9000 Hz` low-pass filter. Open **Preset** at the top of the panel for **18 entries** (**Init > Default** + **17 more in groups by kind of sound** covering glassy leads, tide pads, struck crater bells, chaotic Rössler growls, morphing basses, rain gardens, and breathy flutes), or press and hold the **Preview** (`▶`) button on the preset bar to hear middle C (`C3`).
2. **Follow the signal path:** **Terrain A** & **Terrain B** (`64 × 64` seamless wrapping landscapes shaped by **Detail**, blended by **Morph** + **Env > Morph**) + **Water** (`16 × 16` rippling surface excited by **Push**, **Press**, and **Rain** with **Tension** and **Damping**, scaled by **Ripple**) → scanned at the note's pitch by the **Orbit** (`Ellipse`, `Lissajous`, `Rose`, `Epicycle`, or chaotic Rössler `Attractor`, steered by **Centre X / Y**, **Size**, **Tilt**, and **Drift**) → `8 Hz` DC blocker → soft-saturating **Drive** → state-variable **Filter** (`Low-pass`, `Band-pass`, `High-pass`, or `Off` with **Key track** and **Mod envelope**) → **Amp envelope** (`ADSR` + **Velocity**) → stereo **Spread** across up to 8 voices → optional `2×` **Hi-Fi** downsampler → **Volume** & safety soft limiter.
3. **Read the live 3D topographic map:**
   - **Top-left:** shows the active terrain (`Terrain A`, `Terrain B`, or `Terrain A → Terrain B <N>%` while morphing) and the active **Orbit** shape.
   - **Top-right:** while a note plays, shows the newest voice's pitch in **`Hz`**; at rest, shows **`Chaos <N>%`** (for `Attractor`) or **`Ratio <a:b>`** (for `Lissajous`, `Rose`, `Epicycle`), plus **`Hi-Fi`** when **Quality** is **`Hi-Fi`**.
   - **Contour lines:** seven lifted height contours drawn cool slate-blue in valleys and warm amber-gold on peaks inside one seamless tile (any orbit crossing an edge wraps smoothly onto the opposite side with no click or seam).
   - **Water glints:** cyan-blue shimmer dots dance across the map whenever **Ripple** is above `0%` (showing live wave motion while playing, or a preview sprinkle at rest).
   - **Orbit & comet:** the orbit curve is draped over the hills in warm gold (expanding or shrinking live with **Env > Size**), and the newest active voice flies along it as a bright white **comet** with a glowing trail.
   - **Bottom strip:** summarises **`Ripple <N>%`** (plus **`· rain`** when **Rain** is active) and **`· size <N>%`** on the left, and live **`Filter <Hz>`** on the right while playing.
4. **Navigate the five parameter tabs** (Fortuan remembers your last open tab per track):
   - **Orbit** ("Where and how the orbit flies over the landscape"): **Orbit** and **Shape**.
   - **Terrain** ("The two landscapes and the water that ripples on them"): **Landscape**, **Water**, and **Touch**.
   - **Tone** ("The filter and the loudness of each note"): **Filter** and **Amp envelope**.
   - **Motion** ("An envelope that moves the cutoff, the orbit's size and the morph with each note"): **Mod envelope**.
   - **Voice** ("Voices, tuning and the output"): **Voice** and **Output** (with **Volume**, **Quality**, and one-click **Render**).

Tips:
- **Direct map touch handles:** drag the **gold centre dot** on the contour map to sweep **Centre X** and **Centre Y** (`Centre <x>, <y>`), or drag the **cyan-blue edge dot** left and right to resize the orbit (**Size**, `Size <N>%`).
- **Primary boxed dials:** **Centre X**, **Centre Y**, and **Morph** are boxed as primary dials, with **Size**, **Ripple**, **Cutoff**, and **Volume** highlighted alongside them.
- **MIDI Key Pressure (Aftertouch):** Topograph automatically maps key pressure to **Press** (`50%` by default), so leaning into held keys on a pressure-sensitive keyboard presses into the water right under the orbit for organic expression.
- **Zero idle CPU:** when no notes are sounding, the water simulation pauses automatically and the web engine skips all audio maths after `0.25 s` of silence.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **Init > Default** plus **46 more in groups by kind of sound** (listed below).
- **Preview** (`▶` button on the preset bar): press and hold to play middle C (`C3`); release to let the note ring through its **Release** tail.

### `Orbit` tab

#### `Orbit` box
- **Size** (`0 to 100 %`, default `55 %`): how wide the orbit flies across the landscape. Small sizes (`10–35 %`) stay inside a single gentle hill for soft, flute- or sine-like tones; large sizes (`65–100 %`) sweep across multiple ridges and edges for brighter, louder, harmonically rich tones. *(Can also be dragged horizontally via the cyan-blue edge dot on the map, or modulated up to `150 %` by **Env > Size**.)*
- **Centre X** (`−100 to 100 %`, default `25 %`): horizontal position of the orbit across the seamless landscape. This is Topograph's main timbral sweep — turning or automating it travels smoothly across peaks and valleys.
- **Centre Y** (`−100 to 100 %`, default `−15 %`): front-to-back position of the orbit on the landscape. Pair with **Centre X** (or drag the gold centre dot on the map) to explore the full 2-D surface.
- **Orbit** (`Ellipse`, `Lissajous`, `Rose`, `Epicycle`, `Attractor`; default **`Ellipse`**): chooses the path shape that scans the terrain:
  - **`Ellipse`**: smooth circle or flattened line (controlled by **Squash**) — purest pitch and cleanest harmonic sweeps.
  - **`Lissajous`**: harmonic figure-eight / knot curve shaped by **Ratio** (`a:b`) — rich, vocal, and resonant overtones.
  - **`Rose`**: flower-petal loop (`r = cos(a·φ)`, using the first number `a` of **Ratio**) — crisp, glassy, bell-like and sci-fi partials.
  - **`Epicycle`**: planet-and-moon spirograph (combining the fundamental circle with a counter-spinning loop at `a + b` from **Ratio**) — shimmering keys, sparkling plucks, and layered harmonics.
  - **`Attractor`**: a live **Rössler chaotic orbit** tuned to the note — controlled by **Chaos**, morphing smoothly from a steady tone through sub-octave **period doubling** into growling bass and stormy noise.
- **Ratio** (`1:1`, `1:2`, `2:1`, `2:3`, `3:2`, `3:4`, `3:5`, `4:5`, `5:4`, `5:7`, `7:5`; default **`2:3`**; acts on **`Lissajous`**, **`Rose`**, and **`Epicycle`**): sets the figure's proportion. Simple ratios (`1:1`, `1:2`, `2:3`) stay warm and musical; larger odd ratios (`4:5`, `5:7`, `7:5`) create crystalline, metallic, or alien textures. *(On **`Rose`**, only the first number sets the petal count; on **`Epicycle`**, the two numbers add together.)*

#### `Shape` box
- **Tilt** (`−180° to 180°`, default `0°`): rotates the orbit around its centre. Especially expressive on directional landscapes (`Waves`, `Ridges`, `Dunes`, `Organ`) or when **Squash** flattens an **`Ellipse`**.
- **Squash** (`0 to 100 %`, default `0 %`; acts on **`Ellipse`** only): flattens the circular **`Ellipse`** (up to `95 %` flat) into a tight back-and-forth line, mimicking classic 1-D scanned-string synthesis for punchy, hollow basses and focused leads.
- **Chaos** (`0 to 100 %`, default `40 %`; acts on **`Attractor`** only): steers the Rössler attractor from a clean single loop (**`0 %`**), into **period doubling** where sub-octaves split out (**`25–60 %`**), all the way to full turbulent noise (**`75–100 %`**).
- **Drift** (`0 to 100 %`, default `0 %`): lets each voice's orbit centre wander slowly toward a new random target roughly twice per second (up to `±45 %` of the map). Adds gentle analog-like drift at **`15–35 %`** or dramatic evolving sweeps at **`50–100 %`**.

### `Terrain` tab

#### `Landscape` box
- **Morph** (`0 to 100 %`, default `0 %`): blends continuously height-by-height from **Terrain A** (`0 %`) to **Terrain B** (`100 %`). Automate it or drive it per note with **Env > Morph** on the **Motion** tab.
- **Detail** (`0 to 100 %`, default `40 %`): adds finer secondary hills, sharper edges, or extra high harmonics onto both landscapes. Low settings (`0–20 %`) stay smooth, round, and flute-like; high settings (`60–100 %`) turn bright, buzzy, and intricate.
- **Terrain A** (10 landscapes, default **`Hills`**) and **Terrain B** (10 landscapes, default **`Crater`**): choose the two seamless wrapping landscapes blended by **Morph**:
  - **`Hills`**: gentle rolling hills with smooth secondary contours — warm, round, versatile starting point.
  - **`Waves`**: diagonal rolling swells with steeper upper wave layers — fluid pads and punchy basses.
  - **`Ridges`**: sharp V-creased mountain ridges — bright, buzzy, saw-like bite for growls and sweeps.
  - **`Crater`**: circular basin with a recessed ring — ringing, metallic, bell-like overtones.
  - **`Saddle`**: hollow hyperbolic valley — woody, rounded, hollow bass and reed tones.
  - **`Dunes`**: leaning phase-bent sand ridges — nasal, formant-like vocal sweeps.
  - **`Plateaus`**: flat-topped clipped terraces (sharper as **Detail** rises) — hollow square-wave and retro synth tones.
  - **`Organ`**: 8 additive harmonics across `X` softened gently along `Y` — clean flutes (at low **Detail**), glassy leads, and drawbar organs.
  - **`Noise`**: 24 seamless band-limited random waves — dusty, organic, eerie textures.
  - **`Fractal`**: 5-octave self-similar fractal terrain — sparkling high-harmonic detail (shines in **`Hi-Fi`**) and wild static storms.

#### `Water` box
- **Ripple** (`0 to 100 %`, default `25 %`): how strongly the `16 × 16` rippling water surface lifts and lowers the terrain under the orbit. At **`0 %`**, the ground is static; turning it up brings the scanned-synthesis shimmer and pitch-living wobble to life.
- **Tension** (`0 to 100 %`, default `50 %`): how fast ripples travel across the water surface. Low settings (**`15–35 %`**) roll like slow ocean swells; high settings (**`65–90 %`**) produce quick, bright, shimmering motion.
- **Damping** (`0 to 100 %`, default `40 %`): how quickly waves settle back to calm. Low settings (**`10–25 %`**) let ripples keep sloshing long after each note; high settings (**`60–100 %`**) calm the surface rapidly.

#### `Touch` box
- **Push** (`0 to 100 %`, default `50 %`): every note you press drops a virtual stone into the water at **Centre X / Y**, splashing harder at higher velocity. Creates lively, woody attacks and decaying wobble on keys and bells.
- **Press** (`0 to 100 %`, default `0 %`): while a key stays held, the flying orbit continuously presses down into the water along its path (stronger while the note is loud). MIDI **Key Pressure** (aftertouch) routes here by default (`50 %`) so you can stir the water with finger pressure.
- **Rain** (`0 to 100 %`, default `0 %`): sprinkles random drops across the landscape while notes play (up to ~40 drops per second at `100 %`) for glittering, never-still ambient pads and chaotic textures.

### `Tone` tab

#### `Filter` box
- **Cutoff** (`20 to 20000 Hz`, logarithmic, default `9000 Hz`): corner frequency of the per-voice state-variable filter.
- **Resonance** (`0 to 100 %`, default `15 %`): boosts frequencies right around **Cutoff** for glassy emphasis, acid squelch, or vocal peaks (stays controlled even at `100 %`).
- **Key track** (`0 to 100 %`, default `50 %`): how closely **Cutoff** follows your played pitch around middle C (`C3`). At **`100 %`**, higher notes stay just as bright as low notes.
- **Env amount** (`−100 to 100 %`, default `0 %`): routes the **Mod envelope** (**Motion** tab) to **Cutoff** by up to **`±7 octaves`** — positive opens the filter on attack, negative sweeps it closed.
- **Drive** (`0 to 100 %`, default `0 %`): level-compensated `tanh` soft saturation *before* the filter — thickens thin orbits and makes resonant basses growl warmly.
- **Filter** (`Low-pass`, `Band-pass`, `High-pass`, `Off`; default **`Low-pass`**): selects the filter response, or **`Off`** to hear the raw scanned terrain straight out of **Drive**.

#### `Amp envelope` box
- **Attack** (`0 to 5000 ms`, logarithmic, default `6 ms`): fade-in time for each note.
- **Decay** (`1 to 10000 ms`, logarithmic, default `600 ms`): time from peak down to **Sustain**.
- **Sustain** (`0 to 100 %`, default `80 %`): level held while the key remains down.
- **Release** (`1 to 10000 ms`, logarithmic, default `500 ms`): fade-out time after releasing the key.
- **Velocity** (`0 to 100 %`, default `50 %`): how strongly MIDI key velocity affects note loudness (`0 %` = constant volume, `100 %` = full dynamic expression).

### `Motion` tab

#### `Mod envelope` box
A dedicated per-voice ADSR envelope that animates **Filter > Env amount**, **Env > Size**, and **Env > Morph** simultaneously on every note:
- **Attack** (`0 to 5000 ms`, logarithmic, default `0 ms`): rise time of the modulation envelope.
- **Decay** (`1 to 10000 ms`, logarithmic, default `800 ms`): fall time to **Sustain**.
- **Sustain** (`0 to 100 %`, default `0 %`): held modulation level while the key stays down.
- **Release** (`1 to 10000 ms`, logarithmic, default `600 ms`): fade-out time after key release.
- **Env > Size** (`−100 to 100 %`, default `0 %`): grows the orbit larger (up to `150 %` at positive values — great for brightening swells) or shrinks it smaller (negative values — great for plucks that mellow quickly).
- **Env > Morph** (`−100 to 100 %`, default `0 %`): pushes **Morph** toward **Terrain B** (positive) or back toward **Terrain A** (negative) over the life of each note — effortless vowel sweeps and shape-shifting basses.

### `Voice` tab

#### `Voice` box
- **Voices** (`1 to 8`, integer, default `6`; applies in **`Poly`** mode): maximum simultaneous voices. Exceeding the limit smoothly fades out the oldest voice over `3 ms`.
- **Glide** (`0 to 2000 ms`, logarithmic, default `0 ms`): pitch-slide time between consecutive notes (works in **`Poly`**, **`Mono`**, and **`Legato`**).
- **Tune** (`−36 to +36 st`, integer, default `0 st`): transposes the instrument in semitones (`−12` for instant octave-down bass).
- **Fine** (`−100 to +100 ct`, default `0 ct`): fine pitch adjustment in cents (`±1` semitone).
- **Spread** (`0 to 100 %`, default `40 %`): fans active voices alternately left and right across stereo (wider as chords stack; set to **`0 %`** for dead-centre mono bass).
- **Voice mode** (`Poly`, `Mono`, `Legato`; default **`Poly`**):
  - **`Poly`**: plays chords up to **Voices**.
  - **`Mono`**: single voice with 16-note last-note priority; each new note retriggers both envelopes and drops a **Push** ripple while keeping the orbit phase and filter continuous.
  - **`Legato`**: single voice; overlapping notes glide smoothly to the new pitch without retriggering envelopes or dropping a new **Push** stone.

#### `Output` box
- **Volume** (`−24 to +12 dB`, default `0 dB`): master output trim before the gentle safety soft limiter (`0.9–1.0`).
- **Quality** (`Standard`, `Hi-Fi`; default **`Standard`**): **`Hi-Fi`** runs the entire voice engine at **twice the sample rate** (`2×`) and downsamples through a 47-tap Kaiser-8 half-band filter (`−84 dB` stopband). Keeps highs silky-clean on bright terrains (`Fractal`, `Noise`, `Ridges`, `Plateaus`) and wide orbits at roughly **`2×` CPU**.
- **Render** button (also Command Palette: **`Topograph: render middle C to a new audio track`**): asks **421Thalamus** to render middle C (`C3`), trims trailing silence, and places the audio clip on a new audio track directly underneath. *(Requires **View > Play Through 421Thalamus** in the desktop app.)*

### Built-in presets (47 menu entries: Default + 46 more in groups)
- **Init (1):**
  - **Default** — `Hills`, `Ellipse`, `Detail 40%`, `Size 55%`, `Centre X 25%`, `Centre Y −15%`, `Ripple 25%`, `Push 50%`, `Cutoff 9000 Hz`. Warm, round circling orbit with gentle ground ripples.
- **The other 17, in the groups Keys, Lead, Pad, Bell, Bass, FX:**
  - **Rolling Hills** — matches **Default**: soft rolling hills with subtle water shimmer.
  - **Glass Lead** — `Organ`, `Detail 70%`, `Size 70%`, `Cutoff 14000 Hz`, `Mono`, `Glide 40 ms`, `Ripple 10%`. Clear, glassy mono lead; push **Size** for extra bite.
  - **Tide Pad** — `Waves → Dunes`, `Morph 20%`, `Env > Morph +60%` (3 s attack), `Ripple 60%`, `Tension 30%`, `Damping 20%`, `Rain 30%`, `Drift 40%`, `Spread 80%`. Slow evolving pad where waves roll into dunes under falling rain.
  - **Crater Bell** — `Crater`, `Detail 60%`, `Rose` (`3:2`), `Decay 2.5 s`, `Sustain 0%`, `Ripple 40%`, `Push 90%`, `Tension 70%`. Struck metallic bell whose water keeps shimmering after the hit.
  - **Rossler Growl** — `Attractor` (`Chaos 55%`), `Ridges`, `Cutoff 1800 Hz`, `Resonance 50%`, `Env amount +50%`, `Drive 40%`, `Mono`, `Glide 60 ms`, `Tune −12 st`. Growling chaotic mono bass that splits into sub-octaves.
  - **Saddle Bass** — `Saddle`, `Squash 60%`, `Size 80%`, `Cutoff 900 Hz`, `Resonance 30%`, `Env amount +60%`, `Drive 30%`, `Mono`, `Tune −12 st`. Squashed scanned-line orbit for a hollow, punchy, round bass.
  - **Dune Choir** — `Dunes → Hills`, `Lissajous` (`2:3`), `Env > Morph +80%`, `Cutoff 3500 Hz`, `Resonance 45%`, `Key track 80%`, `Drift 30%`, `Ripple 30%`. Slow formant-like vocal sweep across leaning dunes.
  - **Rain Garden** — `Plateaus`, `Detail 30%`, `Size 40%`, `Ripple 90%`, `Tension 60%`, `Damping 15%`, `Rain 80%`, `Spread 100%`. Glittering ambient pad animated continuously by rain drops.
  - **Ripple Keys** — `Hills`, `Detail 50%`, `Epicycle` (`1:2`), `Push 100%`, `Ripple 70%`, `Tension 85%`, `Damping 50%`. Expressive keys where every note drops a heavy stone that wobbles as it decays.
  - **Period Doubling** — `Attractor` (`Chaos 30%`), `Organ`, `Detail 60%`, `Cutoff 8000 Hz`. Perched at the edge of chaos — turn **Chaos** slowly to hear the tone split into sub-octaves.
  - **Static Storm** — `Attractor` (`Chaos 100%`), `Fractal`, `Detail 100%`, `Ripple 50%`, `Rain 60%`, `Band-pass` (`2500 Hz`, `Resonance 60%`). Alien noisy storm texture through a sweeping band-pass.
  - **Morph Bass** — `Waves → Plateaus`, `Env > Morph +100%` (`Decay 600 ms`), `Cutoff 1500 Hz`, `Env amount +40%`, `Squash 30%`, `Mono`, `Tune −12 st`. Punchy mono bass that morphs from smooth waves to buzzy plateaus and back on every note.
  - **Alien Signal** — `Rose` (`7:5`), `Noise`, `Detail 80%`, `Drift 70%`, `Tilt 45°`, `Ripple 30%`, `Rain 20%`. Drifting, eerie sci-fi signal — pairs naturally with [Proxima Centauri](proxima-centauri.md).
  - **Breath Flute** — `Organ`, `Detail 5%`, `Size 30%`, `Drift 15%`, `Press 60%`, `Ripple 35%`, `Tension 70%`, `Push 10%`. Small orbit on the Organ's fundamental; leaning into keys (or raising **Press**) stirs breath-like shimmer.
  - **Crystal Hi-Fi** — `Hi-Fi`, `Fractal`, `Detail 90%`, `Size 85%`, `Epicycle` (`5:4`), `Cutoff 20000 Hz`, `Decay 1.8 s`, `Sustain 0%`. Bright, sparkling, alias-free crystalline pluck.
  - **Plateau Square** — `Plateaus`, `Detail 100%`, `Size 70%`, `Cutoff 4000 Hz`, `Resonance 25%`, `Ripple 0%`. Clean, static retro square-like poly synth from terraced hills.
  - **Ridge Sweep** — `Ridges`, `Size 20%`, `Env > Size +80%` (`Attack 2.5 s`, `Sustain 100%`), `Cutoff 7000 Hz`, `Spread 70%`. Orbit expands slowly across sharp ridges as you hold a chord for a brightening swell.
- **29 more, added 23 December 2026:** **Sub bass**: Smooth hill sub; **Bass**: Drifting reese, Terrain acid, Size envelope growl, Crater donk, Rose metal bass; **Lead**: Ridge lead, wide, Size sweep lead, Sine whistle, Attractor scream, Thin high-pass lead; **Pluck**: Dune pluck, Rippling pluck, Band-pass pluck; **Stab**: Plateau stab; **Keys**: Soft terrain piano; **Organ**: Drawbar terrain; **Pad**: Warm saddle pad, Glass fractal pad, Slow morph, hills to noise, Epicycle motion pad; **Strings**: Ridge strings; **Bell**: Rose bell, Lissajous tine; **FX**: Size riser, Falling attractor, Rain on water; **Texture**: Tilted noise wind, Slow chaos bed.

## Four quick recipes (starting points)

1. **Living ambient pad that never repeats.** Add a Topograph track and load **Pad > Tide Pad** (or **Rain Garden**). Hold a slow minor-9th chord (`C3–D4`), drag the **gold centre dot** slowly across the map to find your favourite harmonic sweet spot, and raise **Terrain > Water > Ripple** (`55–80 %`) with low **Damping** (`15–25 %`) and a touch of **Rain** (`25–50 %`) so the water glints keep reshaping the tone under your hands.
2. **Shape-shifting psytrance or club bass.** Load **Bass > Morph Bass** (or **Saddle Bass**). On **Voice**, keep **Voice mode** on **`Mono`**, **Tune** at **`−12 st`**, and pull **Spread** to **`0 %`** for rock-solid mono sub weight. On **Terrain**, try **`Waves`** into **`Ridges`** or **`Plateaus`**, then shape the punch with **Motion > Mod envelope > Decay** (`180–450 ms`), **Env > Morph** (`+70 to +100 %`), and **Tone > Filter > Drive** (`25–45 %`).
3. **Sub-octave Rössler growl lead or bass.** Load **Bass > Period Doubling** or **Rossler Growl** (`Orbit: Attractor`). Hold a note around `A1–E3` and slowly automate **Orbit > Shape > Chaos** from **`15 %` up to `65 %`** — listen as the pitch cleanly splits down into gritty sub-octaves before breaking into textured noise, then sculpt the growl with **Tone > Filter > Cutoff** and **Resonance** (`40–65 %`).
4. **Sparkling plucked bell with velocity ripples.** Load **Bell > Crater Bell** (`Rose`, `3:2`) or **Crystal Hi-Fi** (`Epicycle`, `5:4`). Turn **Voice > Output > Quality** to **`Hi-Fi`** so the high harmonics stay glassy and alias-free, raise **Terrain > Touch > Push** to **`80–100 %`** and **Ripple** to **`40–60 %`**, and vary note velocities in the Piano Roll so accented notes splash harder and shimmer longer than soft notes.

## If it does not sound right
- **`Squash`, `Ratio`, `Chaos`, or `Voices` does not change the sound:** Topograph keeps every knob visible across modes, so check which mode is active: **Squash** acts only on **`Ellipse`**, **Ratio** acts only on **`Lissajous`**, **`Rose`**, and **`Epicycle`**, **Chaos** acts only on **`Attractor`**, and **Voices** acts only when **Voice mode** is **`Poly`**.
- **Changing `Ratio` on `Rose` gives the same sound for `2:1` and `2:3` (or `3:2` and `3:5`):** **`Rose`** uses only the first number of **Ratio** to set its petal count (and **`Epicycle`** adds both numbers together). Switch **Orbit** to **`Lissajous`** if you want both numbers of **Ratio** to shape X and Y independently.
- **High notes sound slightly gritty or metallic on bright landscapes (`Fractal`, `Noise`, `Ridges`, `Plateaus`):** open the **Voice** tab and switch **Output > Quality** from **`Standard`** to **`Hi-Fi`** (`2×` oversampling with a 47-tap half-band filter) — it cleans up high-frequency aliasing immediately.
- **Turning up `Push`, `Press`, or `Rain` has no effect:** check **Terrain > Water > Ripple** — if **Ripple** is at **`0 %`**, the water surface is muted and paused. Raise **Ripple** to **`20–70 %`** to hear the water move the terrain.
- **Dragging the cyan-blue `Size` dot on the map feels sideways when `Tilt` is turned:** the **Size** handle responds to **left/right** horizontal drag regardless of **Tilt** angle. Drag left/right (or turn the **Size** knob directly on the **Orbit** tab).
- **`Render` says it needs 421Thalamus:** although Topograph plays identically in both engines, the one-click **Render** button uses 421Thalamus's offline renderer. Turn on **View > Play Through 421Thalamus** in the desktop app to bounce middle C directly onto a new audio track.
