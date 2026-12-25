# Cortex: a plain-language guide

Cortex is Fortuan's **neural timbre instrument and effect** (built on DDSP — Differentiable Digital Signal Processing). Instead of asking you to program dozens of oscillator and filter envelopes by hand, Cortex uses a **small trained network** that steers ordinary real-time synth parts — a **64-harmonic additive bank**, **64-band filtered noise**, a **16-wave learned wavetable**, and a **learned waveshaper** — **250 times a second**, responding only to *pitch* and *loudness*. Sing, hum, or play an instrument into your microphone and Cortex reshapes your phrasing into a violin, flute, brass, voice, [Proxima Centauri](proxima-centauri.md), [Psy Bass](psy-bass.md), or a model you trained from your own recordings — or play it polyphonically from **MIDI notes** with a trained **Performer** network that adds natural vibrato, scoops, swells, and legato phrasing. You can blend up to **4 models** on an interactive 2-D **Map**, excite a built-in physical **Body** (`String`, `Bar`, `Bell`, `Glass`, `Plate`), and add each model's learned **Room** convolution reverb.

Cortex runs **only in 421Thalamus** (the desktop app, **View › Play Through 421Thalamus**; the browser web preview stays silent while keeping your panel and settings saved). It lives under **Voice** in the **Instruments** browser (Command Palette: **`Add a Cortex track (the physical instrument)`**) and is also listed under **Pitch & voice** in the **Effects** browser.

*(Want a pitch-tracker-free neural effect that reshapes drums, chords, noise, or vocals into Proxima Centauri, Quasar, or Drums? See [Synapse](synapse.md). Want to sing, whistle, or beatbox live into **any** other instrument or VST3 plug-in with automatic harmonies? See [Sing](sing.md). Want an all-in-one voice-driven dual-oscillator synth? See [Sing Synth](sing-synth.md). Want pure physical-modelling instruments with waveguides and modal bodies? See [Resonant Matter](resonant-matter.md), [Filament](filament.md), [Lattice](lattice.md), and [Monolith](monolith.md). For the original Fortuan synths Cortex learned from, see [Proxima Centauri](proxima-centauri.md) and [Psy Bass](psy-bass.md).)*

(Source of every model id, range, default, tooltip, layout tab, touch handle, download store rule, Train helper rule, and preset below: `task CX-U1`, `task CXS`, `task CX-U3`, `task CXM`, `task CXD`, `task CX-U2`, and `task CXL` in `index.html`, `docs/cortex-device.md`, `docs/cortex-engine.md`, `docs/cortex-panel.md`, `docs/cortex-models-store.md`, `tools/cortex-lab/store.json`, `desktop/cortex-models.js`, `desktop/cortex-train.js`, and `al::inst::Cortex` in `native/instruments/cortex.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Cortex track and play MIDI right away.** A fresh Cortex track loads **`Default`** (**`Proxima beam`**, played from **`Notes (MIDI)`**, 4 voices). Play your keyboard or hold **Preview** (`▶`) on the preset bar to hear middle C (`C3`). Switch **Model A** to **`Proxima beam v2`** or **`Psy bass v2`** (or open **Preset** for **7 built-in entries**) to unlock the full v2 engine: **Wavetable**, **Shaper**, learned **Room**, and the trained **Performer**.
2. **Or sing, hum, or play into your microphone.** Put on headphones, open the **`Sound`** tab, and look at the **`Microphone`** box on the far left:
   - Choose your **`Microphone`** input device and **`Channel`** (`Both (mono mix)`, `Left (input 1)`, or `Right (input 2)`).
   - Click **`Test`** to open the input for 8 seconds and verify the live level bar turns green (`Working: this input hears you`).
   - Click **`Listen`** — Cortex switches itself to microphone input and routes live audio through **421Thalamus** (automatically converting mismatched sample rates, such as a `48 kHz` USB mic into `44.1 kHz` Bluetooth headphones). Press **`Listening · press to stop`** when you want MIDI notes to play Cortex again.
3. **Download real acoustic instruments on demand.** Right beside **Model** on the **`Sound`** tab, the **`Real instruments`** box lists **5 downloadable NSynth v2 models** (**`Strings`**, **`Brass`**, **`Flute`**, **`Reed`**, **`Voice`**). Click **`Get`** — or simply pick one from any **Model A–D** menu — and the desktop app downloads it once (checksum-verified, offline-safe afterwards).
4. **Blend up to 4 models directly on the live display.** Pick a **Model B** (or click any dashed `+` corner **`B`**, **`C`**, **`D`** directly on the picture) and drag the amber blend dot. Cortex blends the models' *control frames* (harmonics, noise bands, wavetables, and shaper curves) rather than crossfading two audio streams — so half **`Proxima beam v2`**, half **`Strings`** becomes a single unified instrument.
5. **Train your own model on your computer.** Open the **`Train`** tab, drop **5 to 15 minutes** of monophonic `.wav` recordings of a single instrument or voice, name it, choose a training time (`5–60 min`) and closest starter sound, and press **`Train`**. Training runs in the background, pauses automatically whenever you press **Play**, lets you audition progress mid-run with **`Listen now`**, and saves the finished model under **`Mine`** inside your project file.

Tips:
- **Perceptual morphing, not audio crossfading:** blending models mixes harmonic shapes and noise bands logarithmically (preserving tone colour) and levels linearly, so hybrids stay solid and musical without phase cancellation.
- **Dimmed, never hidden:** controls that cannot act for the current model or engine (such as **Wavetable**, **Shaper**, **Wave offset**, **Shaper drive**, and **Room** on v1 models) dim cleanly instead of vanishing so the layout never jumps.
- **Intel Mac Light models:** on Intel Macs, **421Thalamus** automatically uses lighter `GRU-64` twin models (`-light`) for both built-in and downloaded models to keep CPU low, while Apple Silicon and Windows run the full `GRU-128` networks.
- **Zero idle CPU:** idle voices and quiet audio-in pipelines shut down cleanly after `1 s` of silence (and after any **Body** or **Room** tail fades out).

## The live touchable display
The left-hand canvas has two switchable views controlled by the **`Map`** and **`Harmonics`** pills at the top-right (saved with the project):

### `Map` view (default)
- **2-D model field (left 62 %):** corners **`A`** (top-left), **`B`** (top-right), **`C`** (bottom-left), and **`D`** (bottom-right). Loaded corners glow pink with three concentric contour rings and show each model's name and live weight percentage (`%`); empty corners show a dashed **`+`** circle.
  - **Click any corner (`A–D`)** to open a menu and assign, swap, or clear (`None`) that corner's model from any tab.
  - **Drag anywhere inside the field** (or click to jump) to move the amber blend dot: with 1–2 models (`A` and `B`) it moves **`Morph`** along the top edge; as soon as **`Model C`** or **`Model D`** is loaded, it moves **`Map X`** and **`Map Y`** across all four corners.
- **Live network units (right side):** 3 columns of 8 dots (`24` neural units) that light up and pulse with the real hidden activations of **Model A** while a voice is sounding, and go still when idle.

### `Harmonics` view
- **Top chart (`Harmonics`):** 64 vertical bars showing the live amplitude of each sine partial (`1` to `64`, alternating bright/soft pink) and the count currently active (`<n> in use`).
  - **Drag left or right across the harmonic bars** to set **`Harmonics`** (`8–64`) directly on the picture (shown by the dashed amber vertical line).
- **Bottom chart (`Noise`):** 16 amber bars showing the live filtered noise spectrum (each bar averages 4 of the 64 noise bands).

### Bottom status readout (both views)
- **Left:** active voice pitch in **`Hz`**, note name with cents (`e.g. f0 261.6 Hz  C3 +0c`), and loudness input in **`dB`**; underneath, live badges when active (**`v2`**, **`performer`**, **`wave <dB>`**, **`shaper <dB>`**).
- **Right:** live **`delay`** readout (`none (MIDI)`, or estimated/live tracking latency in `ms` when listening to audio).
- **Engine notice:** when opened in the web preview or an outdated desktop build without Cortex, a banner along the bottom explains why Cortex is silent.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **Basics › Default** plus **6 Starting points** (listed below).
- **Preview** (`▶`): press and hold to play middle C (`C3`); release to let the voice, body, and room ring out.

### `Sound` tab
Arranged in signal order from left to right: **Microphone › Model & Real instruments › Pitch & Tone › Output**.

#### `Microphone` box *(instrument panel)*
- **`Microphone`** (menu, shared with **Settings › Inputs**): chooses which audio input device Fortuan listens to and records from (`System default` or any connected audio interface/microphone).
- **`Listen`** / **`Listening · press to stop`** (large primary toggle): turns live microphone monitoring on in **421Thalamus** and switches **`Plays from`** to **`Microphone or track`** (`Audio`). Pressing it again stops monitoring and hands Cortex back to **`Notes (MIDI)`**. *(Per-session switch; not saved armed with the project.)*
- **Level bar & status line:** shows real-time input level during **`Test`**, and live diagnostics while **`Listen`** is active — including input level in `dB`, automatic sample-rate conversion (`converted 48 kHz → 44.1 kHz`), permission reminders, or silence warnings (such as microphone plugged into input 2 while `Channel` is set to Left).
- **`Channel`** (`Both (mono mix)`, `Left (input 1)`, `Right (input 2)`): picks which channel of your audio interface feeds Cortex (a single XLR mic on input 1 is **`Left (input 1)`**; input 2 is **`Right (input 2)`**).
- **`Test`** / **`Stop test`**: opens the selected microphone in the page for 8 seconds (prompting for mic permission if needed) and drives the green/amber/red level bar so you can verify signal before pressing **`Listen`**.

#### `Model` box
- **`Morph`** (`0 to 100 %`, default **`0 %`**, primary dial): blends **Model A** (`0 %`) into **Model B** (`100 %`) at the control-frame level when neither **Model C** nor **Model D** is set. *(When **Model C** or **Model D** is loaded, **Map X** / **Map Y** take over instead.)*
- **`Model A`** (menu, default **`Proxima beam`**): the primary trained model. Sets the active **Performer** (for MIDI), **Room** impulse (for v2 models), and **Map** top-left corner (`A`).
- **`Model B`** (menu, default **`None`**): optional second model to blend with **Model A** (top-right corner `B`).

#### `Real instruments` box *(instrument panel)*
Download manager for the **5 NSynth v2 acoustic models** (trained on Google Magenta's NSynth single notes, **CC BY 4.0**), each bundled with its own **Performer**:
- **`Strings`**: bowed strings (violin, viola, cello).
- **`Brass`**: trumpet, trombone, horn.
- **`Flute`**: flutes.
- **`Reed`**: saxophone, clarinet, oboe.
- **`Voice`**: sung vowels.
- Click **`Get`** (or pick the model in any **Model A–D** menu) to download with a live progress bar; once installed, **`✓`** confirms offline playback, **`×`** removes the download (projects keep the selection and re-download on next use), and **`Update`** appears whenever a newer model version is published.

#### `Pitch` box
- **`Octave`** (`−3 to +3 oct`, integer, default **`0 oct`**): shifts the pitch in whole octaves *before* the neural network hears it — changing both pitch and the model's register character (for example `−1 oct` on **`Psy bass`** puts it right in its sweet spot).
- **`Tune`** (`−12 to +12 st`, default **`0 st`**): shifts pitch in semitones before the model hears it.

#### `Tone` box
- **`Breath`** (`−24 to +12 dB`, default **`0 dB`**): trims the filtered noise layer (air, bow rosin, breath, consonants) up or down relative to the tonal layers.
- **`Brightness`** (`−100 to +100 %`, default **`0 %`**): tilts the **Harmonic** layer's 64 partials (`k^(Brightness/100)` while keeping overall level steady) — negative warms and darkens, positive lifts airy upper harmonics.
- **`Body`** (`0 to 100 %`, default **`0 %`**): crossfades the dry neural voice (`0 %`, zero CPU cost) into the built-in physical **Body** resonator (`100 %`, body only), configured on the **`Layers`** tab.
- **`Room`** (`0 to 100 %`, default **`25 %`**; v2 models only, dimmed on v1): blends in **Model A**'s learned zero-delay convolution reverb (`100 %` matches the training recording's room).

#### `Output` box
- **`Mix`** (`0 to 100 %`, default **`100 %`**, highlighted dial): dry/wet blend when following audio input (`0 %` = latency-aligned dry input; `100 %` = Cortex only). In MIDI mode, Cortex outputs `100 %` wet.
- **`Level`** (`−60 to +12 dB`, default **`0 dB`**): output level trim of Cortex's generated sound (in Audio mode, dry signal passes at unity while **`Level`** trims Cortex's wet path).
- **`Render`** button (also Command Palette: **`Cortex: render middle C to a new audio track`**): renders middle C (`C3`) offline through **421Thalamus**, trims trailing silence, and drops the audio clip on a new audio track directly underneath. *(Works when **`Plays from`** is **`Notes (MIDI)`**.)*

### `Playing` tab
Controls how Cortex follows your voice, audio input, or MIDI notes.

#### `Tracking` box *(audio input)*
- **`Plays from`** (menu, default **`Notes (MIDI)`** on instrument tracks; **`Microphone or track`** on effect slots):
  - **`Notes (MIDI)`**: played by MIDI keyboard, Piano Roll clips, and the **Performer**.
  - **`Microphone or track`** (`Audio`): follows live monitored microphone input (when **`Listen`** is on) or track audio; MIDI notes are ignored.
  - **`Sidechain`**: reserved for tracking another track's audio once instrument key inputs are wired in **421Thalamus** (currently follows the track's own input, same as **`Audio`**).
- **`Latency`** (`Live`, `Studio`; default **`Live`**):
  - **`Live`**: low-latency pitch tracking (`4.4 ms` fixed + two periods of the sung note — about `9 ms` at `400 Hz`, `14 ms` at `200 Hz`) for live singing and playing.
  - **`Studio`**: adds `40 ms` (`10` frames) of Viterbi look-ahead (`44.4 ms` fixed, reported to delay compensation) for steadier, glitch-free pitch tracking on recorded tracks.
- **`Low notes`** (`Off`, `On`; default **`Off`**): in **`Live`** mode, **`Off`** tracks pitches from `150 Hz` (`~D2`) upward so delay stays under `~15 ms`. Turn **`On`** to follow bass voices and low instruments down to `50 Hz` (`~G0`), at the cost of up to `~29 ms` delay at `80 Hz`.
- **`Sensitivity`** (`−80 to −20 dB`, default **`−55 dB`**, highlighted dial): noise gate threshold for audio input — anything quieter counts as silence (after `1 s` closed, the network resets cleanly to zero).
- **`Snap to key`** (`0 to 100 %`, default **`0 %`**): pulls tracked audio pitch smoothly toward discrete notes (`0 %` = free continuous pitch; `100 %` = quantized). *(Currently snaps to the nearest chromatic semitone in **421Thalamus** until song-scale forwarding is added.)*
- **`Glide`** (`0 to 500 ms`, default **`0 ms`**): smooths tracked audio pitch changes — and also sets mono-legato slide time when playing MIDI with **`Voices`** set to **`1`**.

#### `Loudness` box *(audio & MIDI)*
- **`Dynamics`** (`0 to 200 %`, default **`100 %`**): scales the loudness curve around `−10 dB`. Lower values (`30–70 %`) flatten quiet-to-loud swings; higher values (`120–200 %`) exaggerate dynamic contrast.
- **`Loudness shift`** (`−24 to +24 dB`, default **`0 dB`**): pushes the loudness *fed into the neural network*, making the model play *as if* bowed/blown softer (darker, breathier) or harder (brighter, edgier) — changing the timbre itself, not just volume.

#### `Performer` box *(MIDI mode)*
- **`Vibrato`** (`0 to 200 %`, default **`100 %`**): on models with a trained **Performer** (all built-in and downloadable models), scales the performer's learned pitch motion (vibrato, pitch falls, scoops); on models without a performer, sets plain vibrato depth (`15 cents` at `100 %`, growing in after `0.3 s` over `0.5 s`).
- **`Rate`** (`3.0 to 8.0 Hz`, default **`5.5 Hz`**): vibrato speed for models using plain curves (models with a trained **Performer** use their own learned vibrato speed).
- **`Scoop`** (`0 to 200 %`, default **`100 %`**): note-start pitch scoop (`up to 50 cents` over `60 ms`) for models using plain curves (models with a trained **Performer** use their own learned scoops).
- **`Humanize`** (`0 to 100 %`, default **`50 %`**): adds subtle per-note pitch (`±6 cents` at `100 %`) and loudness (`±2 dB` at `100 %`) variation so repeated MIDI notes feel played rather than robotic.

#### `Voices` box *(MIDI mode)*
- **`Voices`** (`1 to 8`, integer, default **`4`**): maximum simultaneous polyphonic MIDI notes. Set to **`1`** for monophonic playing with **legato** pitch glides (controlled by **`Glide`**) and performer legato transitions when overlapping notes.

### `Layers` tab
Fine-tune the four synthesis layers steered by the network, plus the physical **Body** and learned **Room**.

#### `Layers` box
- **`Harmonic`** (`Off` (`−90 dB`) to `+6 dB`, default **`0 dB`**): level of the 64-partial additive sine bank.
- **`Noise`** (`Off` (`−90 dB`) to `+6 dB`, default **`0 dB`**): level of the 64-band filtered noise layer (stacks with **`Sound › Tone › Breath`**).
- **`Wavetable`** (`Off` (`−90 dB`) to `+6 dB`, default **`0 dB`**; v2 models only, dimmed on v1): level of the model's 16 learned single-cycle waves, read phase-locked to the harmonic bank. Turning to **`Off`** (`−90 dB`) skips building the table to save CPU.
- **`Shaper`** (`Off` (`−90 dB`) to `+6 dB`, default **`0 dB`**; v2 models only, dimmed on v1): level of the neural waveshaper (two learned Chebyshev transfer curves per model, great for brass bite, bass growl, and synth edge). Turning to **`Off`** skips running it.

#### `Harmonics` box
- **`Harmonics`** (`8 to 64`, integer, default **`64`**): caps how many partials the harmonic bank computes (also draggable directly on the **`Harmonics`** display). Lower values warm the sound and reduce CPU.
- **`Odd / even`** (`−100 to +100 %`, default **`0 %`**): shifts harmonic balance while always keeping the fundamental (`1×`) intact — **`−100 %`** leaves only odd harmonics (hollow, clarinet/square-like), **`+100 %`** favours even harmonics (octave-rich, organ/bell-like).

#### `Wave and shaper` box *(v2 models only; dimmed on v1)*
- **`Wave offset`** (`−100 to +100 %`, default **`0 %`**): rotates the model's 16 learned wavetable weights by up to `±7.5` wave positions, smoothly shifting tonal character away from the trained default.
- **`Shaper drive`** (`−12 to +24 dB`, default **`0 dB`**): scales how hard the phase-locked carrier hits the learned waveshaping curves. Above `0 dB` it clips gently into gritty growl and brassy overtones.

#### `Space` box *(v2 models only; dimmed on v1)*
- **`Room size`** (`25 to 400 %`, default **`100 %`**): time-stretches **Model A**'s learned room impulse (`25 %` = tight booth, `100 %` = trained space, `400 %` = huge stretched hall) while keeping overall loudness balanced (`1 / √size`). Sweeps cleanly without clicks or NaNs.

#### `Body` box
A per-voice physical resonator inserted after the neural layers (blended by **`Sound › Tone › Body`**) that tracks every voice's pitch live and rings on naturally after a note ends:
- **`Body type`** (`String`, `Bar`, `Bell`, `Glass`, `Plate`; default **`String`**):
  - **`String`**: phase-compensated driven waveguide string tuned to the voice's pitch — turns sung or MIDI phrases into bowed/sympathetic strings.
  - **`Bar`**, **`Bell`**, **`Glass`**, **`Plate`**: up to 16 two-pole modal resonators tuned to classic acoustic overtone series (shared with [Resonant Matter](resonant-matter.md)).
- **`Body decay`** (`0.05 to 10.0 s`, logarithmic, default **`1.5 s`**): how long (`T60`) the body rings out.
- **`Body brightness`** (`0 to 100 %`, default **`50 %`**): controls high-frequency damping inside the body (`0 %` = dark wood/felt; `100 %` = bright steel/crystal).

### `Map` tab
Adds a 3rd and 4th corner model to turn the **`Map`** display into a full 2-D morphing pad (also clickable directly via the corners and blend dot on the display):
- **`Model C`** (menu, default **`None`**): bottom-left corner of the map.
- **`Model D`** (menu, default **`None`**): bottom-right corner of the map.
- **`Map X`** (`0 to 100 %`, default **`0 %`**): horizontal blend position (`A/C` on the left → `B/D` on the right).
- **`Map Y`** (`0 to 100 %`, default **`0 %`**): vertical blend position (`A/B` at the top → `C/D` at the bottom). *(When both **Model C** and **Model D** are `None`, **`Morph`** blends `A` and `B` instead.)*

### `Train` tab *(desktop app)*
Builds a brand-new `.cortex` model (and companion **Performer**) from your own recordings on Mac or Windows:
- **Drop zone & `Add recordings…`:** drag and drop or browse for one or more **`.wav`** files of a **single monophonic instrument or voice** (`5 to 15 minutes` total works best; non-`.wav` files are skipped). Click **`×`** on any file pill to remove it before starting.
- **`Name`** (text box, up to `40` characters): auto-fills from your first recording's filename; sets how your model appears under **`Mine`** in all **Model A–D** menus.
- **`Training time`** (`5 min`, `10 min`, `20 min`, `30 min`, `60 min`; default **`10 min`**): sets the training budget. Longer runs refine fine timbre and performer phrasing.
- **`Most like`** (menu, default **`A voice (sung, hummed, spoken)`**): picks the closest starter embedding inside the base model so training converges faster:
  - **`A voice (sung, hummed, spoken)`**
  - **`Bowed or held notes`**
  - **`Slow swells and pads`**
  - **`Bright, zappy leads`**
  - **`Brass, reed, saw-like`**
  - **`A bass`**
- **`Get helper and train`** / **`Train`** / **`Stop`**: on first use, downloads the standalone **`cortex-train`** helper once (`~200 MB`, SHA-256 verified), then runs fine-tuning in the background at low priority (using Apple Silicon GPU `mps` when available, or half your CPU cores) and **pauses automatically whenever Fortuan's transport plays**, resuming on **Stop**.
- **`Listen now`**: becomes active as soon as the first training snapshot lands — loads the newest snapshot right into **Model A** so you can play and judge your model while it is still training.
- **Project portability:** when training finishes, the model and its performer are added under **`Mine`** in **Model A–D** and embedded directly inside your saved project file (`S.crxModels`) so the project reopens identically on another computer.

## Models at a glance
- **Built into 421Thalamus (always ready offline):**
  - **Our devices:** **`Proxima beam`** (v1) & **`Proxima beam v2`** (glassy synth beam from [Proxima Centauri](proxima-centauri.md)), **`Psy bass`** (v1) & **`Psy bass v2`** (punchy rolling bass from [Psy Bass](psy-bass.md)).
  - **Shipped:** **`Base (all starter sounds)`** (v1) & **`Base v2 (all starter sounds)`** (the blended starter model that fine-tuning builds from).
- **Real instruments (one-click download in `Sound › Real instruments`, NSynth v2, CC BY 4.0):** **`Strings`**, **`Brass`**, **`Flute`**, **`Reed`**, **`Voice`**.
- **Mine:** any models you train on the **`Train`** tab (or open inside a shared project).

## Built-in presets (7 entries: Default + 6 Starting points)
- **Basics (1):**
  - **Default** — `Proxima beam` (v1), `Notes (MIDI)`, `4` voices, `Room 25%`, `Level 0 dB`. Clean glassy synth lead ready to play from MIDI.
- **Starting points (6):**
  - **Proxima beam** — `Proxima beam` (v1) solo lead.
  - **Psy bass** — `Psy bass` (v1) shifted down **`Octave −1`** for rolling basslines.
  - **Beam to bass** — **`Proxima beam`** + **`Psy bass`** at **`Morph 50 %`**: a single hybrid tone halfway between glassy lead and tight bass.
  - **Base model** — **`Base (all starter sounds)`** (v1), the averaged multi-instrument starter model.
  - **Proxima beam v2** — **`Proxima beam v2`** with **`Room 35 %`**, full **Wavetable** + **Shaper** layers, and the trained **Performer**'s vibrato and pitch drops.
  - **Psy bass v2** — **`Psy bass v2`** at **`Octave −1`** with **`Room 25 %`**, v2 wavetable/shaper punch, and learned performer dynamics.

## Four quick recipes (starting points)

1. **Sing or hum into a solo violin, flute, or trumpet.** Add a **Cortex** track on **Sound**, click **`Get`** next to **`Strings`** (or **`Flute`** / **`Brass`**) in **`Real instruments`**, and pick it in **`Model A`**. Put on headphones, select your **`Microphone`** and **`Channel`**, press **`Test`** to check signal, then press **`Listen`**. On **`Playing`**, keep **`Latency: Live`**, set **`Sensitivity`** just above your room noise (around `−50 dB`), raise **`Glide`** to **`20–45 ms`** for silky legato, and push **`Loudness shift`** to **`+6 to +12 dB`** to make quiet humming bow/blow with rich solo intensity.
2. **Four-corner hybrid instrument with a ringing glass body.** On the **`Map`** display, click corners **`A`**, **`B`**, **`C`**, and **`D`** to load **`Proxima beam v2`**, **`Psy bass v2`**, **`Strings`**, and **`Voice`**. Drag the amber blend dot toward the middle to hear all four models fuse into one timbre (or automate **`Map X`** and **`Map Y`**). On **`Sound › Tone`**, raise **`Body`** to **`35–55 %`** and **`Room`** to **`45 %`**; on **`Layers › Body`**, pick **`Glass`** (or **`String`**) with **`Body decay 3.5 s`** and **`Body brightness 65 %`**.
3. **Expressive monophonic MIDI lead with learned performer & growl.** Load **Starting points › Proxima beam v2** (or **`Brass`** / **`Reed`**). On **`Playing`**, set **`Voices`** to **`1`** for overlapping legato notes, dial **`Glide`** to **`40–80 ms`**, and push **`Vibrato`** to **`120–150 %`** to accent the performer's learned pitch phrasing. On **`Layers › Wave and shaper`**, sweep **`Wave offset`** (`−40 to +40 %`) and boost **`Shaper drive`** (`+6 to +14 dB`) for aggressive brassy bite; pull **`Harmonics`** down to **`24–36`** on the **`Harmonics`** display to keep the top end smooth.
4. **Capture your own instrument or voice as a playable Cortex model.** Record `5–15` minutes of clean, dry, single-note playing (scales, long notes, soft-to-loud swells, melodies — no chords or heavy reverb) as `.wav` files. Open **`Train`**, drop the files in, give your model a **`Name`**, pick the closest **`Most like`** category, choose **`10 min`** (or **`20–30 min`** for extra polish), and press **`Train`**. Keep arranging while it learns (training pauses automatically during playback), click **`Listen now`** once a snapshot appears, and enjoy your finished model under **`Mine`** in any **Model A–D** slot.

## If it does not sound right
- **Cortex is completely silent (and shows a notice along the bottom of the picture):** Cortex runs only in **421Thalamus** inside the Fortuan desktop app (**View › Play Through 421Thalamus**). If you are in the desktop app and the notice says your engine has no Cortex yet, update the app (**Fortuan menu › Check for Updates**, or download the latest release if using an older shell).
- **Microphone `Listen` is on, but Cortex hears silence (or warns about sample rate):** check the status line inside the **`Microphone`** box. If it reports **`Input level 0`**, try switching **`Channel`** (`Left (input 1)` vs `Right (input 2)`), verify Fortuan has microphone permission in **System Settings › Privacy & Security › Microphone**, and press **`Test`** to confirm the bar moves. Always wear headphones so playback does not feed back into your mic. If your mic and headphones run at different sample rates (for example `48 kHz` and `44.1 kHz`), **421Thalamus 1.57+** converts automatically (`converted 48 kHz → 44.1 kHz`); older engines require matching rates in **Audio MIDI Setup**.
- **`Wavetable`, `Shaper`, `Wave offset`, `Shaper drive`, `Room`, or `Room size` look dimmed and have no effect:** v1 models (**`Proxima beam`**, **`Psy bass`**, **`Base`**) contain only the harmonic and noise layers (no wavetable, shaper, or room impulse). Switch **Model A** to a **v2** model (**`Proxima beam v2`**, **`Psy bass v2`**, **`Base v2`**, any downloaded **Real instrument**, or a trained **Mine** model).
- **`Rate` and `Scoop` on the `Playing` tab do not change my MIDI notes:** all built-in and downloadable models include a trained **Performer** network that generates its own learned vibrato speed and note-start scoops (scaled by **`Vibrato`**). **`Rate`** and **`Scoop`** only apply to models that do not have a companion `.perf.cortex` performer.
- **Deep bass singing or bass guitar cuts out or tracks an octave high in `Live` mode:** **`Live`** mode ignores pitches below `150 Hz` by default to keep latency under `15 ms`. Open **`Playing › Tracking`** and set **`Low notes`** to **`On`** (tracks down to `50 Hz`, up to `~29 ms` delay), or switch **`Latency`** to **`Studio`** for recorded material.
- **`Render` says the render came back silent:** if **`Microphone › Listen`** is on (or **`Plays from`** is set to **`Microphone or track`** / **`Sidechain`**), Cortex ignores MIDI notes — including **`Render`**'s middle C. Turn **`Listen`** off first so **`Plays from`** returns to **`Notes (MIDI)`**, then press **`Render`**.
- **Adding Cortex from the Effects browser onto an audio track passes dry audio through unchanged (or `Sidechain` does not hear another track yet):** in the current **421Thalamus** engine, Cortex runs as an **instrument track** device (`Add a Cortex track` / **Instruments › Voice › Cortex**), and **`Sidechain`** / audio-effect slot hosting (`deviceRegistry()["cortex"]`) plus song-scale forwarding for **`Snap to key`** are still being wired in the engine. For live singing or playing into Cortex today, add Cortex on an **instrument track** and press **`Sound › Microphone › Listen`**.
