# Lattice: a plain-language guide

Lattice is a **physical mass-spring synthesizer and resonator** built from a live grid of tiny virtual weights connected by springs. Instead of playing samples or static oscillators, it simulates a real vibrating **drum skin**, **metal plate**, **hanging sheet**, or **1D string** sample by sample — complete with physical **collisions** where parts of the surface slam into **snare wires**, a **loose plate**, a **sitar bridge**, or a **rattling chain** whenever they swing past a chosen **Gap**. Because the rattle comes straight out of the moving surface itself, every hit responds naturally to velocity, strike point, and pitch.

Lattice runs identically (sample-for-sample) in both **421Thalamus** and the **web engine**, adds **zero latency**, and lives under **Physical** in both the **Instruments** browser (Command Palette: **`Add a Lattice track (the physical instrument)`**) and the **Effects** browser / **`＋ Add effect`** menu (Command Palette: **`Add Lattice to the selected track`**).

*(Want pitched struck bars, bells, and singing bowls? See [Resonant Matter](resonant-matter.md). Want a dual modal-plus-waveguide modelling synth with series/parallel routing? See [Monolith](monolith.md). Want waveguide strings, sympathetic sitars, and flutes/reeds? See [Filament](filament.md). Want wave-terrain and scanned water-surface synthesis? See [Topograph](topograph.md). Want dispersive all-pass laser chirps? See [Prism](prism.md). Want synthesized snare drums with fast drum-style knobs? See [Snare Designer](snare-designer.md).)*

(Source of every name, range, default, and preset below: `task LTC` in `index.html`, `tools/edits/lat/lat_page.js`, `lat_core.js`, `lat_presets.json`, `docs/lattice.md`, and `al::latt::Core` in `native/engine/core/latt_core.h` + `native/instruments/latt.cpp` + `native/engine/core/dev_latt.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Start on an instrument track or drop it in an FX slot.**
   - Adding Lattice from **Instruments > Physical** loads **Init > Default** — a clean **`Square`** **`12 x 12`** **`Fixed`** skin struck by a **`Mallet`** (`Tension 50%`, `Stiffness 20%`, `Decay 800 ms`, `High damping 40%`, `Rattle 0%`). Open **Preset** for **13 instrument presets** (**`Default`** + **12 more in groups by kind of sound** covering tight snares, brush snares, toms, frame drums, thunder sheets, spring plates, buzzing sitars, chains, clangs, and bowed metal drones), or press and hold the **Preview** play button on the preset bar to hear middle C ring out.
   - Adding Lattice from **Effects > Physical** (or **`＋ Add effect > Physical`**) opens **Basics > Default** in Effect mode, feeding your track's sound into a tuned **`Square`** skin. Open **Preset** for **4 effect presets** (**`Default`** + **3 Starting points**: `Loop Through Snare Wires`, `Metal Room`, `Tuned Skin`).
2. **Follow the physical chain:** **`Exciter`** (`Mallet`, `Pluck`, `Bow`, or track `Audio` in Effect mode, plus optional held **`Noise`** in Instrument mode) pushes the surface at **`Strike x / y`** → the **`Grid`** (`Square`, `Rectangle 2:1`, `Circle`, or `String (1D)` with **`Fixed`**, **`Free`**, or **`Clamped one side`** edges) vibrates according to **`Tension`**, **`Stiffness`**, **`Decay`**, and **`High damping`** → optional **`Rattle`** collisions against **`Snare wires`**, **`Loose plate`**, **`Sitar buzz`**, or **`Chain`** add physical bounce and high-passed sizzle → two stereo **`Pick-ups`** (`Pick-up x / y`, `Width`) read the surface motion → optional 2× **`Hi-Fi`** downsampling → DC blocker & safety soft limiter → **`Volume`** (and **`Mix`** in Effect mode).
3. **Navigate the panel:**
   - **Instrument panel (3 tabs):**
     - **Surface** ("What it is: the shape, the grid, how it rings and what rattles under it"): **Surface**, **Edge**, **Decay**, and **Rattle**.
     - **Playing** ("How it is hit and where you listen"): **Exciter**, **Strike**, and **Pick-up**.
     - **Voice** ("The voices, the tuning and the output"): **Voice** and **Output** (with **`Volume`** and the one-click **`Render`** button).
   - **Effect panel (collapsible columns):** **Lattice** (`Mix`, `Volume`, `Hi-Fi`, pinned open) followed by **Surface**, **Edge**, **Decay**, **Rattle**, **Pick-up**, and **Pitch** (`Pitch from`, `Notes from`, `Note`). Click any column heading to fold or open it.
4. **Read the live 3D surface display:**
   - **Top-left:** shows the active **`Shape · Grid · Edge`** (for `String (1D)`, the grid reads `1 x 16` up to `1 x 48`, twice the chosen grid side).
   - **Top-right:** while ringing, shows the actual fundamental frequency in **`Hz`**; at rest, shows **`Rings at <Note>`** (Effect mode) or the active **`Exciter`** (Instrument mode).
   - **The surface:** drawn as a tilted vibrating mesh (or 1D string) with its edge style shown clearly — a **solid rim** for **`Fixed`**, a **dashed rim** for **`Free`**, or a thick **clamped bar on the left** for **`Clamped one side`**.
   - **Strike & Pick-ups:** the amber dot with its stick marks **`Strike x / y`** (hidden in Effect mode); the two hollow rings labelled **`L`** and **`R`** mark the stereo pick-ups (`Pick-up x / y` and `Width`).
   - **Rattle underneath:** whenever **Rattle** is above `0%`, wires, a second dashed plate, a `bridge` bar, or chain links appear beneath the surface (closer when **Gap** is small) and flash **bright gold** with **`· rattling`** at the bottom-left whenever collisions occur.
   - **Bottom-right:** at rest, labels the stiffness character (**`Skin`**, **`Stiff skin`**, or **`Plate`**); while ringing, warns **`Note lowered: the grid cannot ring this high`** in gold if a very high note hits the grid's physical speed limit.

Tips:
- **Primary boxed dials:** **Tension** is boxed as the primary dial, with **Decay** and **Volume** (Instrument) or **Mix** (Effect) boxed alongside it.
- **Zero idle CPU:** Lattice automatically sleeps after `0.25 s` of silence in Instrument mode (`3 s` of silent input in Effect mode), so idle instances cost almost nothing.
- **Automatic note-lowering protection:** finite-difference grids have a maximum pitch they can vibrate cleanly without blowing up. If you play higher than the chosen grid allows, Lattice automatically caps the pitch safely and displays **`Note lowered: the grid cannot ring this high`** — turn on **Hi-Fi** (doubles the ceiling) or pick a coarser grid (`8 x 8` / `12 x 12`) to reach higher notes.
- **Stereo note in Effect mode:** the audio-excited surface sums incoming left and right channels to mono before exciting the grid (the wet output is still stereo via the **`L`**/`R` pick-ups, while the dry blend in **`Mix`** passes that mono sum).

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **35 instrument presets** (**Init > Default** + **34 more in groups by kind of sound** listed below), or **4 effect presets** (**Basics > Default** + **3 Starting points**).
- **Preview** (`▶` button on the instrument preset bar): press and hold to play middle C (`C4`) for at least `0.35 s`; release to let the surface ring out naturally.

### `Surface` box (`Surface` tab / Effect column)
- **Tension** (`0 to 100 %`, default `50 %`): how tightly the skin, plate, or string is pulled. At **`50 %`**, the lowest resonant mode rings at the exact note you play (or **Note** in Effect mode). Turning up to **`100 %`** tunes up by **one full octave** (`+12 st`); turning down to **`0 %`** tunes down by **one full octave** (`−12 st`).
- **Stiffness** (`0 to 100 %`, default `20 %`): shifts the surface from a flexible membrane (**`0–25 %`** — drum skin, warm and close-packed overtones) through a **`Stiff skin`** (**`26–60 %`**) to a rigid metal **`Plate`** (**`61–100 %`** — bright, bell-like, widely spread inharmonic partials).
- **Shape** (`Square`, `Rectangle 2:1`, `Circle`, `String (1D)`; default **`Square`**): chooses the physical geometry of the grid:
  - **`Square`**: symmetric drum head or square metal sheet.
  - **`Rectangle 2:1`**: twice as wide as deep — splits modes into two distinct directions, great for thunder sheets, industrial clang plates, and metallic rooms.
  - **`Circle`**: classic round drum head (points outside the circular rim stay fixed) — natural snare, tom, and frame-drum overtones.
  - **`String (1D)`**: a single row of `2 × N` masses (`16` to `48` points) — plucked sitar strings, buzzing basses, and hanging chains.
- **Grid** (`8 x 8`, `12 x 12`, `16 x 16`, `24 x 24`; default **`12 x 12`**): how many masses make up the surface. Finer grids hold more high overtones and richer metallic detail, at higher CPU cost (`8 x 8` is lightest and punchiest for fast snares; `12 x 12` is the balanced default; `16 x 16` adds lush plate detail; `24 x 24` takes roughly `4×` the CPU of `12 x 12` and lowers the highest playable note unless **Hi-Fi** is on).

### `Edge` box (`Surface` tab / Effect column)
- **Edge** (`Fixed`, `Free`, `Clamped one side`; default **`Fixed`**): sets how the rim of the surface is held:
  - **`Fixed`**: rim locked tightly all around, like a drum head bolted to a shell or a string pinned at both ends — focused pitch and clean punch.
  - **`Free`**: the entire rim swings freely, like a metal plate hanging on a cord — open, shimmering, gong-like overtones with a very weak virtual anchor so it never drifts away.
  - **`Clamped one side`**: held only along the left edge (like a ruler on a table or a hanging chain) — deep, floppy low pitch with dark swaying overtones.

### `Decay` box (`Surface` tab / Effect column)
- **Decay** (`10 ms to 10.0 s`, logarithmic, default `800 ms`): how long the lowest resonant mode rings (`T60`). Use **`150–450 ms`** for tight snares and clicks, **`0.8–1.5 s`** for toms and frame drums, and **`2.5–10 s`** for thunder sheets, spring plates, and bowed drones.
- **High damping** (`0 to 100 %`, default `40 %`): controls how much faster upper overtones die away compared to the fundamental (up to `1000×` faster at `100 %`). Low values (**`0–30 %`**) keep glassy, metallic steel ring; high values (**`50–85 %`**) damp highs quickly like felt, leather, or a muffled drum head.

### `Rattle` box (`Surface` tab / Effect column)
- **Rattle** (`0 to 100 %`, default `0 %`): chooses what fraction of the surface points (up to half the grid, shuffled evenly across the surface) can collide with the obstacle underneath when they swing past **Gap**. At **`0 %`**, the surface vibrates cleanly with no collisions.
- **Gap** (`0 to 100 %`, default `30 %`): how far a point can move before hitting the obstacle. Small values (**`5–20 %`**) trigger a tight buzz even on soft hits and tails; medium values (**`25–45 %`**) rattle on normal hits and clear up as the note decays; large values (**`50–100 %`**) stay clean until you strike hard.
- **Rattle type** (`Snare wires`, `Loose plate`, `Sitar buzz`, `Chain`; default **`Snare wires`**): chooses the physical collision behaviour:
  - **`Snare wires`**: one-sided stop underneath the skin that bounces back and adds a crisp high-passed (`>2.5 kHz`) wire sizzle on every contact.
  - **`Loose plate`**: two-sided knock on both upward and downward swings with metallic bounce and light chatter — thunder sheets, industrial plates, and rattling bass.
  - **`Sitar buzz`**: soft one-sided curved-bridge stop underneath with no added noise burst — pure, woody jawari buzz as the string or skin brushes the bridge.
  - **`Chain`**: two-sided collisions where every rattling point gets its own random link length (`0.5× to 1.5×` **Gap**) plus heavier clatter noise — loose metallic chains and chaotic percussion.

### `Exciter` box (`Playing` tab — Instrument only)
- **Exciter** (`Mallet`, `Pluck`, `Bow`; default **`Mallet`**): chooses how each note puts energy into the surface:
  - **`Mallet`**: a smooth raised-cosine strike (`6.4 ms` soft felt down to `0.4 ms` hard stick, also tightened by higher velocity).
  - **`Pluck`**: a `3 ms` filtered noise burst — crisp string plucks and brushed skin attacks.
  - **`Bow`**: continuous stick-slip friction at the strike point for as long as you hold the key (`20 ms` swell in, `30 ms` release when lifted) — eerie bowed plates, singing metal sheets, and drones.
- **Hardness** (`0 to 100 %`, default `50 %`): shapes strike sharpness and contact spread. Low values spread the push gently across neighbouring grid points for a soft, warm thump; high values focus a narrow, bright click onto the exact strike point (and brighten **`Pluck`**).
- **Pressure** (`0 to 100 %`, default `50 %`; **`Bow`** only): how firmly the virtual bow presses against the surface. Higher pressure digs in harder for louder, grittier sustain.
- **Bow speed** (`0 to 100 %`, default `50 %`; **`Bow`** only): how fast the bow moves across the surface, changing harmonic brightness, swell character, and bite.
- **Noise** (`off` / `−90 dB` to `0.0 dB`, default **`off`**): injects continuous white breath/brush noise into the strike point for as long as a key is held (`10 ms` attack, `50 ms` release; completely off below `−89.5 dB`). Great for brushed snare textures or airy drones.

### `Strike` box (`Playing` tab — Instrument only)
- **Strike x** (`0 to 100 %`, default `30 %`): horizontal strike position across the surface (`0 %` = left edge, `100 %` = right edge).
- **Strike y** (`0 to 100 %`, default `40 %`): front-to-back strike position (`0 %` = back edge, `100 %` = front edge; centred automatically on **`String (1D)`**). Striking near the middle (**`50 % / 50 %`**) brings out the fattest fundamental; moving near the rim excites thinner, brighter upper overtones.

### `Pick-up` box (`Playing` tab / Effect column)
- **Pick-up x** (`0 to 100 %`, default `70 %`): horizontal centre point where the virtual pick-ups listen to the surface's velocity.
- **Pick-up y** (`0 to 100 %`, default `60 %`): front-to-back pick-up position (centred automatically on **`String (1D)`**).
- **Width** (`0 to 100 %`, default `50 %`): pulls the **`L`** and **`R`** pick-ups symmetrically left and right around **Pick-up x** (up to `±30 %` of the surface width). Set to **`0 %`** for centred mono punch (snares, sub bass); raise to **`40–100 %`** for natural stereo plate and drum-room width.

### `Voice` box (`Voice` tab — Instrument only)
- **Voices** (`1 to 4`, integer, default `2`): maximum simultaneous ringing surfaces. Because each voice simulates its own full grid, keeping **Voices** at `1` or `2` saves CPU on drums and bass; exceeding the limit fades out the oldest voice smoothly over `3 ms` with no click.
- **Tune** (`−36 to +36 st`, integer, default `0 st`): transposes the surface in semitones.
- **Fine** (`−100 to +100 ct`, default `0 ct`): fine-tunes in cents (`±1` semitone).
- **Hi-Fi** (`Off` or `On`, default **`Off`**): runs the entire mass-spring grid at **twice the sample rate** (`2×`) and downsamples cleanly through a 7-tap half-band filter. Produces cleaner rattle collisions, smoother high overtones, and doubles the highest note the grid can play before lowering — at **`2×` the CPU**.

### `Output` box (`Voice` tab — Instrument) / `Lattice` column (Effect)
- **Volume** (`−24 to +12 dB`, default `0 dB`): output level after the surface (passes through a gentle safety soft limiter at `0.9–1.0` so extreme rattles never clip harshly).
- **Mix** (`0 to 100 %`, default `100 %`; Effect only): blends the ringing surface (`100 %`) against the dry track (`0 %`).
- **Hi-Fi** (`Off` or `On`, default **`Off`**; Effect global column): same `2×` internal rate option as on the Instrument **Voice** tab.
- **Render** button (`Voice` tab — Instrument only; also **`Lattice: render middle C to a new audio track`** in Command Palette): asks **421Thalamus** to render middle C (`C4`), trims silence below `−90 dB`, and places the resulting audio clip on a new audio track directly underneath. *(Requires **View > Play Through 421Thalamus** in the desktop app.)*

### `Pitch` box (Effect only)
- **Pitch from** (`Fixed`, `Song key`, `MIDI track`; default **`Fixed`**): chooses what tunes the ringing surface on an audio or bus track:
  - **`Fixed`**: rings at the chosen **Note** (shifted ±1 octave by **Tension**).
  - **`Song key`**: locks the surface to your project's key note (keeping the octave of **Note**). Changing the project key updates the surface automatically in both the web engine and 421Thalamus.
  - **`MIDI track`**: retunes the ringing surface immediately to the newest note played on the track chosen in **Notes from**. *(In **421Thalamus**, follows recorded MIDI clips on that track automatically; in the **web engine**, follows live played notes on that track.)*
- **Notes from** (`Pick a track` + instrument tracks; active when **Pitch from** is **`MIDI track`**): selects which instrument track sets the surface's pitch.
- **Note** (`C-1` to `G8`, default **`C3`**; dimmed when **Pitch from** is **`Song key`** or **`MIDI track`**): sets the fixed tuning note in **`Fixed`** mode (and provides the starting octave in **`Song key`** mode).

### Built-in presets (35 instrument + 4 effect)
- **Instrument — Init (1):**
  - **Default** — `Square`, `12 x 12`, `Fixed`, `Tension 50%`, `Stiffness 20%`, `Decay 800 ms`, `High damping 40%`, `Mallet` (`Hardness 50%`). Clean, short mallet-struck square skin.
- **Instrument — the other 12, in the groups Drums, Percussion, Pluck, Bass, Texture, Psytrance:**
  - **Tight Snare** — `Circle`, `12 x 12`, `Fixed`, `Tension 62%`, `Stiffness 10%`, `Decay 350 ms`, `Rattle 55%` (`Snare wires`, `Gap 18%`), `Hardness 75%`. Small tight skin over snare wires with crisp crack and sizzle; play around `D2`.
  - **Brush Snare** — `Circle`, `12 x 12`, `Fixed`, `Tension 55%`, `Stiffness 8%`, `Decay 400 ms`, `High damping 60%`, `Rattle 45%` (`Snare wires`, `Gap 28%`), `Pluck` (`Hardness 20%`, `Noise −24 dB`). Breathy brushed snare with loose wires.
  - **Tom Skin** — `Circle`, `12 x 12`, `Fixed`, `Tension 45%`, `Stiffness 5%`, `Decay 900 ms`, `High damping 55%`, `Hardness 45%`. Round acoustic tom head with warm body.
  - **Frame Drum** — `Circle`, `16 x 16`, `Fixed`, `Tension 40%`, `Stiffness 3%`, `Decay 1.4 s`, `Strike x 15%`, `Hardness 30%`. Wide rim-struck frame drum — warm, airy, and long.
  - **Thunder Sheet** — `Rectangle 2:1`, `16 x 16`, `Free`, `Tension 30%`, `Stiffness 70%`, `Decay 4.0 s`, `High damping 25%`, `Rattle 12%` (`Loose plate`, `Gap 45%`). Big hanging metal sheet with a deep blooming roar and rattle.
  - **Spring Plate** — `Square`, `12 x 12`, `Free`, `Tension 50%`, `Stiffness 85%`, `Decay 3.0 s`, `High damping 30%`, `Hardness 85%`. Bright, long, inharmonic steel plate like a playable plate reverb.
  - **Sitar Buzz** — `String (1D)`, `16 x 16` (`1 x 32`), `Fixed`, `Tension 50%`, `Stiffness 15%`, `Decay 2.5 s`, `Rattle 25%` (`Sitar buzz`, `Gap 35%`), `Pluck` (`Hardness 70%`), `Voices 3`. Plucked string buzzing smoothly against a flat bridge.
  - **Rattle Bass** — `Square`, `12 x 12`, `Fixed`, `Tension 35%`, `Stiffness 15%`, `Decay 800 ms`, `Rattle 30%` (`Loose plate`, `Gap 30%`), `Voices 1`. Slack mono bass skin with percussive top rattle.
  - **Chain Hit** — `String (1D)`, `8 x 8` (`1 x 16`), `Clamped one side`, `Tension 60%`, `Stiffness 40%`, `Decay 1.2 s`, `Rattle 70%` (`Chain`, `Gap 15%`), `Hardness 90%`, `Strike x 70%`. Hanging chain hit hard so individual links clatter together.
  - **Clang Plate** — `Rectangle 2:1`, `12 x 12`, `Free`, `Tension 60%`, `Stiffness 100%`, `Decay 1.5 s`, `Hardness 100%`, `Rattle 8%` (`Loose plate`, `Gap 50%`). Bright industrial steel clang.
  - **Bowed Sheet** — `Square`, `12 x 12`, `Clamped one side`, `Tension 50%`, `Stiffness 60%`, `Decay 3.0 s`, `Bow` (`Pressure 65%`, `Bow speed 45%`, `Strike x 90%`, `Strike y 20%`), `Voices 1`. Metal sheet bowed near the free corner — hold a key for an eerie evolving drone.
  - **Psy Snare** — `Circle`, `8 x 8`, `Fixed`, `Tension 70%`, `Stiffness 20%`, `Decay 200 ms`, `Rattle 60%` (`Snare wires`, `Gap 12%`), `Hardness 95%`. Short, bright, ultra-tight snare with a sharp attack for fast psytrance and techno patterns.
- **22 more, added 23 December 2026:** **Drums**: Skin kick, Floor tom, High roto tom, Rim shot snare, Loose trashy snare, Timbale, Conga, Cajon; **Percussion**: Sheet cymbal, Bell plate, Tambourine; **Pluck**: Plucked wire, Plucked plate harp; **Keys**: Stiff piano wire; **Bass**: Wire bass, Slapped skin bass; **Strings**: Bowed wire; **Texture**: Bowed drum skin, Bowed cymbal, Brushed skin, held; **FX**: Bowed chain, Buzzing plucked plate.
- **Effect — Basics (1):**
  - **Default** — `Square`, `12 x 12`, `Fixed`, `Note C3`, `Decay 800 ms`, `Mix 100%`. Rings the track's audio through a plain square skin.
- **Effect — Starting points (3):**
  - **Loop Through Snare Wires** — `Circle`, `12 x 12`, `Fixed`, `Note D2`, `Stiffness 10%`, `Decay 400 ms`, `Rattle 55%` (`Snare wires`, `Gap 20%`), `Mix 45%`. Sends your drum loop into a snare head so every kick and perc hit excites live wire sizzle.
  - **Metal Room** — `Rectangle 2:1`, `16 x 16`, `Free`, `Note A1`, `Stiffness 75%`, `Decay 2.5 s`, `High damping 30%`, `Mix 35%`. Puts a large ringing steel sheet behind drums, vocals, or synths.
  - **Tuned Skin** — `Circle`, `12 x 12`, `Fixed`, `Note G2`, `Stiffness 5%`, `Decay 900 ms`, `High damping 50%`, `Mix 50%`. Resonates incoming audio through a tuned tom skin.

## Four quick recipes (starting points)

1. **Velocity-reactive acoustic or psytrance snare.** Add a Lattice track and load **Drums > Tight Snare** (or **Psy Snare** for fast electronic grooves). Play notes around **`D2`**, pull **Pick-up > Width** down toward **`15–25 %`** for punchy centre weight, and automate or tweak **Gap** (`12–30 %`): lower **Gap** makes ghost notes sizzle softly while higher **Gap** keeps quiet hits clean and lets only accented hits snap the wires.
2. **Organic industrial clang or bowed horror drone.** Load **Texture > Bowed Sheet** (`Square`, `Clamped one side`, `Bow`) or **Thunder Sheet** (`Rectangle 2:1`, `Free`). Hold a low note (`C1–G2`) and slowly sweep **Tension** (`25–65 %`), **Bow speed** (`30–75 %`), and **Rattle** (`10–35 %` on **`Loose plate`** or **`Chain`**) to shift from smooth singing metal into roaring, rattling chaos.
3. **Add live snare-wire grit to a dry drum bus.** Insert Lattice as an effect on a drum loop or kick/perc bus and load **Starting points > Loop Through Snare Wires** (`Mix 45%`). Pull **Mix** back to **`15–30 %`** for subtle live acoustic bleed whenever the kick hits, and tune **Note** (or switch **Pitch from** to **`Song key`**) so the skin resonance sits cleanly in key with your track.
4. **Chord-following metallic shadow on synths or vocals.** Insert Lattice as an effect and load **Starting points > Metal Room** (`Rectangle 2:1`, `Free`, `Stiffness 75%`, `Decay 2.5 s`). In the **Pitch** box, set **Pitch from** to **`MIDI track`** and pick your chord or bass track in **Notes from** (in **421Thalamus**, it follows recorded MIDI clips automatically). Pull **Mix** to **`20–35 %`** and turn **Hi-Fi** **`On`** for a sparkling tuned metal tail that shifts pitch with your song.

## If it does not sound right
- **The display warns `Note lowered: the grid cannot ring this high`:** the played pitch (plus **Tension** and **Tune**) exceeded the stability ceiling of the current grid. Turn **Hi-Fi** **`On`** (doubles the ceiling), choose a smaller **Grid** (`8 x 8` or `12 x 12`), or lower **Tension** / **Stiffness** / octave.
- **CPU spikes when playing chords:** each voice runs an entire mass-spring grid, and `24 x 24` costs roughly `4×` as much as `12 x 12` (and **Hi-Fi** doubles it again). Keep **Grid** at **`12 x 12`** or **`8 x 8`**, set **Voices** to **`1`** or **`2`** for drums and bass, and save `24 x 24` + **Hi-Fi** for solo hits or render them to audio with **Render**.
- **`Pressure` and `Bow speed` do not seem to change the sound:** those two dials only act when **Exciter** is set to **`Bow`**. Switch **Exciter** to **`Bow`** and hold a note to hear the bow swell in.
- **`Rattle` is turned up, but I hear no buzz or sizzle:** **Gap** may be set too wide for the current velocity or input level. Lower **Gap** toward **`10–25 %`** or strike harder until the obstacle underneath flashes bright gold (`· rattling`).
- **`Pitch from: MIDI track` in Effect mode does not follow my clip notes in the browser:** in the **web engine**, **`MIDI track`** follows live played notes on that track; turn on **View > Play Through 421Thalamus** in the desktop app to follow recorded MIDI clips automatically (or use **`Song key`** / **`Fixed`**).
- **`Render` says it needs 421Thalamus:** although Lattice plays in both engines, the one-click **Render** button uses 421Thalamus's offline renderer. Turn on **View > Play Through 421Thalamus** in the desktop app to render middle C straight to an audio track.
