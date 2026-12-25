# Vector FM: a plain-language guide

Vector FM is Fortuan's **particle-field FM synthesizer**. Up to **16 glowing particles** move inside a physics box — attracting or repelling one another by gravity and magnetism, orbiting the centre, or drifting through a swirling **Flow** stream — and **every particle is an FM oscillator** (or a complete modulator + carrier pair). Five live properties of each particle (**`X`**, **`Y`**, **`Distance`**, **`Speed`**, and **`Mass`**) can modulate **`Ratio`**, **`Index`**, **`Pan`**, **`Gain`**, **`Detune`**, **`Cutoff`**, or **`Pitch`** (free, chromatic, or snapped to 11 scales). You can also **drag the X and Y range bars** right inside the live display to confine the particles to any part of the box, or **click the field** to audition a note. Vector FM runs with **zero latency** (up to **24 voices**, or **16** in **`One per key`** mode) in both **421Thalamus** and the **web engine**, ships with **27 built-in presets**, and lives under **Synths** in the **Instruments** browser.

*(For an orbital gravity FM synth with crackle, transits, and interactive ball throwing, see [Orbit](orbit.md); for classic 6-operator FM with 8 fixed algorithms, see [FM6](fm6.md); for applying the same particle field to a granular looper or 16-tap delay, see [Vector Grain](vector-grain.md) and [Vector Delay](vector-delay.md); for adding hall space or tape echo after Vector FM, see [Hall](hall.md), [Space reverb](space-reverb.md), and [Timeless delay](timeless-delay.md).)*

(Source of every physics rule, wave table, knob range, default, tooltip, range-bar gesture, and preset below: `vfCore`, `vfmCore`, `VFMWLB` (`al-vfm`), `VFMP`, `VFML`, `VFMTIP`, `VFMTG`, `VFMWV`, `VFMFT`, `VFMAL`, `vfmPar`, `vfmDraw`, `vfmDev`, `vfmInit`, `VFMPRE`, `PS_PARTICLE`, `PBSC`, and `PRZDEF.vfm` in `index.html`, plus `al::inst::VectorFM` (`ParticleFM<VecPhys, false>`) in `native/instruments/particle_fm.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play a chord (`C4–C6`) — or click the picture to audition.** Adding Vector FM loads **`Bells > Glass bells`** (`5` particles circling the centre): each particle's left-right **`X`** position pans it across stereo, its height **`Y`** shifts FM brightness (**`Index`**), and each particle's **`Mass`** adds gentle **`Detune`** shimmer. Clicking anywhere inside the particle field plays a **`C3`** preview note.
2. **Read the particle field and overtone strip.** Every glowing dot is a particle whose size reflects its **`Mass`**; **white rings** mark the **carriers** (the oscillators you hear). In 1-operator pair mode, a second **coloured ring** grows around each dot as its FM **`Index`** rises. In **`2`–`4` Operators** mode, faint **white lines** connect each modulator dot to the carrier(s) it bends. The strip across the bottom shows each carrier's live FM overtones (`30 Hz–16 kHz`).
3. **Box the particles in with the X and Y range bars.** Drag the round white handles on the **bottom horizontal bar** (`X`) and **left vertical bar** (`Y`) to shrink the dashed purple boundary box where particles bounce — or drag the **middle** of either bar to slide the whole box to one corner (for example, panned right or high-index bright).
4. **Choose `Forces` or `Flow` motion on the `Particles` tab.** **`Forces`** lets particles pull or push one another via **`Gravity`** and **`Magnet`** while **`Center`** pulls them inward; **`Flow`** sweeps them along a shifting invisible current controlled by **`Flow`**, **`Detail`**, and **`Drift`**.
5. **Deterministic playback.** All notes on a track share one particle field, which resets cleanly to **`Seed`** whenever a note begins after silence — so a passage sounds the same live and in exports.

## The interactive particle display

- **Field and range box:** concentric reference rings (`.25`, `.50`, `.75`, `1.0`) and crosshairs mark the field (`−1` to `+1`), while the **dashed purple rectangle** shows the active X/Y range scaled by **`Scale`**. Particles bounce elastically off the edges of their range box.
- **Carriers, modulators, and trails:**
  - Every active particle leaves a short fading trail and grows in dot size with its mass.
  - **Carriers** wear a crisp **white outer ring**.
  - In **1-operator pair mode** (`Operators = 1` or **`One per key`** on), each dot also wears a **coloured halo ring** that expands as its FM **`Index`** rises.
  - In **chain mode** (`Operators = 2, 3, or 4`), faint **white lines** connect every modulator to the oscillator(s) it modulates (brighter when **`Index`** is higher).
- **Live overtone strip (bottom):** plots the carrier frequency and FM Bessel sidebands from `30 Hz` to `16 kHz` (with reference lines at `100 Hz`, `1 kHz`, and `10 kHz`). When no note is held, Vector FM runs a live preview simulation at `C3` (using `3` particles in **`One per key`** mode, or **`Voices`** particles otherwise) so you can watch how your physics and FM settings behave before playing.
- **Direct gestures on the display:**
  - **Drag either white circle on the bottom bar (`X`) or left bar (`Y`):** adjusts the left/right or bottom/top boundary of the particle box (down to a minimum 4% span).
  - **Drag the coloured middle section of either bar:** slides the entire X or Y range window without changing its width.
  - **Click anywhere inside the particle field:** plays a **`C3`** test note.

## What each control does, in sound terms

### Always-visible top row
- **`Scale`** (`0%` to `200%`, default `100%`): zooms how strongly particle positions count toward **`Vectors`** modulation (above `100%`, particles reach full modulation swing before hitting the walls; at `0%`, position modulation stops).
- **`Speed`** (`0%` to `400%`, default `100%`): master speed multiplier for particle motion. At **`0%`**, all particles freeze in place and hold a steady timbre.
- **`Gain`** (`0%` to `100%`, default `60%`): overall instrument loudness before the device header's `Output` trim in dB.
- **`Voices`** (`1` to `16`, default `6`; `5` in **`Glass bells`**): how many particles live in the field (`1` to `16`). When **`One per key`** is **on**, each held key gets one particle instead (up to `16` simultaneous keys).
- **`Attack`** (`0.001 s` to `5 s`, default `0.01 s`), **`Decay`** (`0.005 s` to `8 s`, default `0.6 s`), **`Sustain`** (`0%` to `100%`, default `80%`), **`Release`** (`0.01 s` to `8 s`, default `0.5 s`): voice amplitude envelope (also shapes FM brightness when **`Env > Index`** is above `0%`).

### `Operators` tab (FM synthesis core)
- **`One per key`** (default **off**): when **on**, each held key gets **one single particle** of its own (up to `16` held keys, always in 1-operator pair mode) — ideal for FM electric pianos and chords where every note pans and shimmers independently. When **off**, every note plays **all** active **`Voices`** particles together.
- **`Operators`** (`1`, `2`, `3`, `4`, default **`1`**):
  - **`1`:** every particle is a complete **modulator + carrier pair**.
  - **`2`, `3`, or `4`:** every particle is a single oscillator, grouped into chains of that length (`12` voices with `3` operators = `4` chains). Locked to `1` while **`One per key`** is on.
- **Algorithm** (shown when **`Operators`** is `2–4` and **`One per key`** is off):
  - **`Stack`** *(default)*: series FM — each modulator bends the next oscillator down the chain and only the single carrier at the end of the chain (white ring) is heard.
  - **`Fan in`**: all modulators in the chain bend the single carrier particle in parallel.
  - **`Fan out`**: one modulator particle bends all the remaining carrier particles in the chain simultaneously.
- **`Pitch`** (`−24 st` to `+24 st`, default `0 st`) and **`Fine`** (`−50 ct` to `+50 ct`, default `0 ct`): coarse and fine transpose for all oscillators.
- **`Carrier:`** and **`Mod:`** wave menus (`Sine`, `Triangle`, `Saw`, `Square`, default **`Sine`**): waveforms for heard carriers and modulators (automatically band-limited across three harmonic tiers for clean high notes).
- **`Ratio`** (`0.25×` to `16×`, default `2×`) and **`N`** toggle (default **off**): modulator-to-carrier frequency multiplier. Whole numbers (`1×`, `2×`, `3×`, `7×`, `14×`) stay musical and harmonic; fractional ratios (`1.4×`, `2.76×`, `3.5×`) produce glass bells, church bells, wood mallets, and metallic textures. Turning **`N`** **on** snaps the ratio (including vector modulation) to `0.5×` or whole integers.
- **`Index`** (`0.0` to `10.0`, default `2.0`) and **`x10`** toggle (default **off**): FM modulation depth — `0.0` is the raw carrier waveform; higher values pack in bright FM sidebands. Switching **`x10`** **on** multiplies **`Index`** by `10×` (up to `80`) for extreme metallic and noisy textures.
- **`Env > Index`** (`0%` to `100%`, default `0%`): routes the voice envelope into FM **`Index`** so notes strike bright and mellow as they decay — the secret behind FM bells, plucks, brass swells, and electric pianos.

### `Vectors` tab (motion-to-sound routing)
Five live measurements of every particle, each with a bipolar amount knob (**`−100%` to `+100%`**) and a destination menu:
- **Five sources:**
  - **`X`** (default `+100%` → **`Pan`**): left-to-right position (`−1` left to `+1` right; centre is `0`).
  - **`Y`** (default `+30%` → **`Index`**; `+25%` in **`Glass bells`**): bottom-to-top position (`−1` bottom to `+1` top; centre is `0`).
  - **`Distance`** (default `0%`): distance from the centre of the box (`0` at centre to `1` at the edge).
  - **`Speed`** (default `0%`): how fast the particle is moving right now.
  - **`Mass`** (default `0%`; `+12%` → **`Detune`** in **`Glass bells`**): each particle's individual mass spread (requires **`Rnd > Mass`** above `0%` on the **`Particles`** tab, otherwise every particle has identical mass).
- **Eight destinations (at `±100%`):** **`Nothing`**, **`Ratio`** (`±2` octaves), **`Index`** (`±6` before `x10`), **`Pan`** (full left/right), **`Gain`** (`0×` to `2×`), **`Detune`** (`±100` cents), **`Cutoff`** (`±4` octaves, when a filter is chosen on **`Output`**), and **`Pitch`** (`±24` semitones, snapped to **`Pitch steps`** on **`Output`**).

### `Particles` tab (box physics)
- **`Motion`** (`Forces`, `Flow` or `Flock`, default **`Forces`**): switches between pairwise particle forces and a smooth swirling flow stream.
  - **`Flock`** — the particles fly like birds, each following its nearest neighbours: **`Gravity`** keeps them close, **`Magnet`** apart, **`Detail`** makes them fly alike, **`Drift`** makes them restless, **`Flow`** is their speed and **`Center`** how firmly they circle the middle.
- **Always shown on `Particles`:**
  - **`Mass`** (`0.2` to `5.0`, default `1.0`): base mass of the particles — heavier particles exert stronger **`Gravity`**, resist **`Magnet`** repulsion, and are harder for **`Flow`** currents to push around.
  - **`Rnd > Mass`** (`0%` to `100%`, default `30%`; `80%` in **`Glass bells`**): spreads individual particle masses around **`Mass`** (`0%` = all identical; `100%` = wide mix of light and heavy particles).
  - **`Drag`** (`0%` to `100%`, default `0%`): air friction that slows particles down over time. At `0%` in **`Forces`** mode, particles keep circling indefinitely.
  - **`Start speed`** (`0%` to `100%`, default `50%`; `60%` in **`Glass bells`**): initial launch velocity (a mix of tangential swirl and random kick) when particles spawn.
  - **`Seed`** (`1` to `99`, default `1`): starting random number for particle positions, velocities, masses, and flow phases — the same seed always reproduces the same motion.
- **Shown when `Motion` is `Forces`:**
  - **`Gravity`** (`−100%` to `+100%`, default `30%`; `10%` in **`Glass bells`**): positive values pull particles toward one another by mass; **negative values push particles apart** toward the walls of the box.
  - **`Magnet`** (`0%` to `100%`, default `0%`): gives alternating particles opposite magnetic poles — opposite poles attract while like poles repel, creating lively fluttering clusters.
  - **`Center`** (`0%` to `100%`, default `40%`; `45%` in **`Glass bells`**): spring-like pull toward the middle of the current X/Y range box. With zero **`Drag`**, particles orbit smoothly around the centre.
- **Shown when `Motion` is `Flow`:**
  - **`Flow`** (`0%` to `100%`, default `50%`): strength of the swirling invisible stream carrying the particles.
  - **`Detail`** (`0%` to `100%`, default `30%`): how fine and turbulent the swirls are (low = wide gentle waves; high = tight eddies).
  - **`Drift`** (`0%` to `100%`, default `30%`): how quickly the flow pattern itself shifts and evolves over time.

### `Output` tab (feedback, pitch steps, filter, and mixing)
- **`Feedback`** (`0%` to `100%`, default `0%`): lets each modulator phase-modulate itself in **1-operator pair mode** (`Operators = 1` or **`One per key`** on), shifting smooth sine FM toward a bright saw edge and gritty noise. *(In the web engine, High quality mode also runs pair synthesis at 2× rate for cleaner high-index FM.)*
- **`Keys change pitch`** (default **on**): when **off**, every MIDI key plays `C3` so a clip controls rhythm and phrasing without changing pitch.
- **`Lock`** (default **off**): when **on**, live keys played by hand only sound while the song transport is playing (MIDI clip notes always play).
- **`Pitch steps`** (default **`Free`**): quantizes **`Pitch`** vector modulation to **`Free`** (smooth glide), **`Semitones`** (chromatic), or **11 scales** rooted on the key you play (**`Major`**, **`Minor`**, **`Dorian`**, **`Phrygian`**, **`Lydian`**, **`Mixolydian`**, **`Harmonic minor`**, **`Major pentatonic`**, **`Minor pentatonic`**, **`Blues`**, **`Whole tone`**).
- **Filter type** (`No filter`, `Low pass`, `Band pass`, `High pass`, `Notch`, default **`No filter`**), **`Cutoff`** (`40 Hz` to `18000 Hz`, default `4000 Hz`), and **`Q`** (`0.5` to `12.0`, default `0.8`): independent 12 dB/oct state-variable filter on **every carrier** (smoothly crossfaded in if turned on during a held note).
- **`Pan`** (`−1.0` to `+1.0`, default `0.0`): baseline stereo balance before **`Vectors`** panning.
- **`Gain`** (`0%` to `100%`, default `80%`): per-oscillator baseline level before **`Vectors`** gain modulation.

*(Engine & expression note: in **421Thalamus**, every continuous knob glides smoothly (`6 ms` per tick) so live tweaks and track automation never click, and Vector FM responds to velocity, pitch bend, mod wheel, and channel pressure — defaulting to **`Index`** — alongside full per-knob automation.)*

## Built-in presets (27)

### Init (1)
- **Init** — One stationary particle (`Speed 0%`, plain `1:1` FM pair): clean starting point before turning **`Ratio`**, **`Index`**, or **`Voices`** (`Any key`).

### Bells (4)
- **Glass bells** *(default when added)* — Five shimmering `3.5×` glass bells drifting across the stereo field (`C4–C6`).
- **Tower bell** — Big `1.41×` tower bell an octave down (`−12 st`) with `3.5 s` decay (`C3–C5`).
- **Chowning bell** — Classic single-pair `1:1.4` FM bell (`Chowning, 1973`) (`C4–C6`).
- **Scale chimes** — Six fast `4×` chimes picking notes from a **`Major pentatonic`** scale (`C5–C7`).

### Keys (5)
- **One particle per key** — **`One per key`** mode where every held note gets its own panning, shimmering FM pair (`C3–C5`).
- **Electric piano** — Soft **`One per key`** `2×` FM electric piano (`C3–C5`).
- **Tine piano** — Bright **`One per key`** `14×` metallic tine electric piano (`C3–C5`).
- **Stacked organ** — Twelve particles wired as four **`3`-operator `Stack`** chains forming a rich moving organ (`C3–C5`).
- **Bright organ** — Six particles wired as three **`2`-operator `Fan out`** chains with moving drawbar overtones (`C3–C5`).

### Lead (3)
- **FM brass** — Classic `60 ms` attack FM brass whose brightness swells with the envelope (`C3–C5`).
- **Reed lead** — Odd-harmonic `3:2` (`0.667×`) clarinet-like lead (`C3–C5`).
- **Soft sine lead** — Smooth, lightly detuned near-pure lead (`C4–C6`).

### Pluck (2)
- **FM pluck** — Bright, snappy `2×` stereo FM pluck (`C4–C6`).
- **Wood mallet** — Classic `16:11` (`0.6875×`) hollow wooden mallet strike (`C3–C5`).

### Pad (3)
- **Moving pad** — Eight `Low pass` filtered particles gliding across stereo and brightness (`C3–C5`).
- **Overtone drift** — Six particles carried by **`Flow`** currents through integer **`Ratio`** harmonics (`C3–C5`).
- **Slow drone** — Dark `Band pass` **`Flow`** drone (`−12 st`, `2`-operator `Fan out`, `3.5 s` release) (`C2–C4`).

### Bass (3)
- **Wobble bass** — Fast-moving resonant `Low pass` FM wobble bass (`C2–C3`, plays two octaves lower).
- **FM bass** — Clean, centred single-particle `1:1` FM bass (`C3–C4`, plays two octaves lower).
- **Punchy FM bass** — Tight single-particle FM bass with a crisp `7:1` attack click (`C3–C4`, plays two octaves lower).

### Psytrance (4)
- **Psy FM lead** — Resonant `Low pass` (`Q 3.0`) moving FM lead (`C4–C6`).
- **Psy FM blips** — Short `3.5×` metallic FM blips for psy fills and arps (`C4–C6`).
- **Zap swarm** — Six fast (`Speed 300%`) high-octave falling pitch zaps (`One note now and then, from C3`).
- **Psy shimmer pad** — Eight gently drifting `Low pass` harmonic particles for breakdowns (`C3–C5`).

### FX (2)
- **Metal swarm** — Twelve magnetic (`Magnet 65%`) particles wired as three **`4`-operator `Fan in`** metallic chains (`Any key`).
- **Metallic riser** — Ten **`3`-operator `Fan in`** `High pass` particles sweeping up over a `2.5 s` attack (`Hold one note`).

## Three quick recipes (starting points)

1. **Swirling Flow-field harmonic pad.** Load **`Init`**, raise **`Voices`** to **`8`**, **`Speed`** to **`65%`**, **`Attack`** to **`0.8 s`**, **`Sustain`** to **`90%`**, and **`Release`** to **`2.4 s`**. On **`Operators`**, set **`Ratio`** to **`2×`** with **`N`** **on**, and **`Index`** to **`1.5`**. On **`Vectors`**, route **`X → Pan (+100%)`**, **`Y → Ratio (+45%)`**, **`Distance → Index (+35%)`**, and **`Mass → Detune (+12%)`**. On **`Particles`**, switch **`Motion`** to **`Flow`**, raise **`Rnd > Mass`** to **`70%`**, **`Flow`** to **`45%`**, **`Detail`** to **`35%`**, **`Drift`** to **`30%`**, and **`Drag`** to **`40%`**. Hold slow chords (`C3–C5`) and add [Hall](hall.md) afterwards.
2. **Tight mono-centred punchy FM bass with upper-box brightness.** Start from **`Bass > Punchy FM bass`** (`1` particle), raise **`Voices`** to **`2`**, **`Speed`** to **`120%`**, and on **`Vectors`** route **`Y → Index (+40%)`** while keeping **`X`** at **`0%`** so the bass stays dead centre. On **`Output`**, raise **`Feedback`** to **`25%`** for a subtle sawtooth bite, and turn on **`Low pass`** (`Cutoff 1400 Hz`, `Q 1.5`). Drag the **left vertical (`Y`) range bar** handles closer together in the upper half of the box to lock the bass into a tight, consistent bright pocket without wild volume dips.
3. **Sparkling pentatonic music-box chimes.** Load **`Bells > Scale chimes`**, open **`Output`**, and switch **`Pitch steps`** from **`Major pentatonic`** to **`Minor pentatonic`** (or **`Lydian`** for a dreamy sci-fi colour). On **`Particles`**, raise **`Magnet`** to **`45%`** and lower **`Gravity`** to **`−15%`** so the six particles flutter unpredictably around the box instead of clumping together. Drag the **bottom (`X`) range bar** narrower if you want a tighter stereo image, or leave it full width for twinkling chimes across both speakers.

## If it does not sound right
- **Live keys make no sound, even though MIDI clips play:** open the **`Output`** tab and check whether **`Lock`** is **on** — when **`Lock`** is active, keys played by hand only sound while the song transport is running.
- **`Mass` modulation on the `Vectors` tab does nothing:** open the **`Particles`** tab and raise **`Rnd > Mass`** above **`0%`**. When **`Rnd > Mass`** is `0%`, every particle has the exact same mass, so the **`Mass`** vector stays flat.
- **`Feedback` on the `Output` tab does not change the sound:** **`Feedback`** only applies in **1-operator pair mode** (`Operators = 1` or **`One per key`** on). Switch **`Operators`** back to **`1`** on the **`Operators`** tab to hear modulator self-feedback.
- **`Cutoff` and `Q` on the `Output` tab (or `Vectors → Cutoff`) do nothing:** check the **Filter type** dropdown beneath **`Cutoff`** on the **`Output`** tab — it defaults to **`No filter`**. Pick **`Low pass`**, **`Band pass`**, **`High pass`**, or **`Notch`** to activate the per-carrier filters.
- **Pitch modulation glides out of tune instead of landing on musical notes:** open **`Output > Pitch steps`** and change **`Free`** to **`Semitones`** or a scale such as **`Major pentatonic`**, **`Minor pentatonic`**, or **`Dorian`**.
- **The sound keeps changing too wildly across the stereo field or brightness range:** drag the round white handles on the **bottom (`X`)** and **left (`Y`) range bars** closer together (or lower **`Scale`** on the top row) to shrink the particles' movement zone without redoing your **`Vectors`** routings.
