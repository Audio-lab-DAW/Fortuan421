# Orbit: a plain-language guide

Orbit is Fortuan's **gravitational FM synthesizer** built around real Newtonian orbital physics. Up to **16 coloured balls** circle a central star under inverse-square gravity — on circular or elliptical Kepler orbits that can precess like Mercury, tug on one another, spiral through an atmosphere, crackle with **space dust**, and chime on **`0°` transits**. Every ball is an FM oscillator (or carrier/modulator pair), and five live properties of each ball (**`X`**, **`Y`**, **`Distance`**, **`Speed`**, and **`Mass`**) can modulate **`Ratio`**, **`Index`**, **`Pan`**, **`Gain`**, **`Detune`**, **`Cutoff`**, or **`Pitch`** (free, chromatic, or snapped to 11 scales). You can also **click to drop**, **drag to throw**, **right-click to remove**, **scroll to resize**, or **drag the star** directly inside its live scientific orbit chart. Orbit runs with **zero latency** (up to **24 voices**, or **16** in **`One per key`** mode) in both **421Thalamus** and the **web engine**, ships with **40 built-in presets**, and lives under **Synths** in the **Instruments** browser.

*(For wave-terrain and scanned-synthesis orbits over rippling 2-D landscapes, see [Topograph](topograph.md); for box-physics FM synthesis with `Forces`/`Flow` currents and X/Y range bars, see [Vector FM](vector-fm.md); for classic 6-operator FM with fixed algorithms, see [FM6](fm6.md); for particle-driven granular looping and delay, see [Vector Grain](vector-grain.md) and [Vector Delay](vector-delay.md); for black-hole one-shots and space textures, see [Quasar](quasar.md) and [Black Hole](black-hole.md); for adding hall space or delay after Orbit, see [Hall](hall.md), [Space reverb](space-reverb.md), and [Echo delay](echo-delay.md).)*

(Source of every physics rule, wave table, hit generator, knob range, default, tooltip, chart gesture, and preset below: `orbPhys`, `orbCore`, `ORBWLB` (`al-orb`), `ORBP`, `ORBL`, `ORBTIP`, `ORBTG`, `ORBWV`, `ORBFT`, `ORBAL`, `orbPar`, `orbDraw`, `orbDev`, `orbInit`, `ORBPRE`, `orbThrowEnd`, `orbHit`, `tfInit`, `PBSC`, `PS_ORB`, and `PRZDEF.orb` in `index.html`, plus `al::inst::Orbit` (`ParticleFM<OrbPhys, true>`) in `native/instruments/particle_fm.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play a chord (`C3–C5`) to launch the solar system.** Adding Orbit loads **`Keys > Solar system`** (`6` balls on circular orbits): each ball's left-right **`X`** position pans it across stereo, its **`Distance`** picks a note on a **`Major pentatonic`** scale rooted on the key you play, and its **`Speed`** drives FM brightness (**`Index`**).
2. **Play the orbit chart directly.** **Click** anywhere inside the circular chart to drop a new ball into orbit; **click and drag** to throw a ball with custom speed and direction (a dashed line previews its ellipse before you let go); **right-click** a ball to remove it; **scroll** over a ball to make it heavier or lighter; or **drag the central star up and down** to change its gravity.
3. **Read the orbit chart and overtone strip.** Each ball shows its live **Kepler ellipse** (with a tiny square marking its **near point**), a fading trail, a short **velocity arrow**, and white hit sparks. On wide screens, the table on the left lists every ball's **`a`** (half its long axis), **`e`** (stretch: `0.00` = circle), and **`T`** (seconds per orbit). The strip across the bottom shows each carrier's live FM overtones (`30 Hz–16 kHz`).
4. **Add crackle, pings, and polyrhythms on the `Texture` tab.** Raise **`Dust`** for vinyl-like cosmic crackles and close-pass clicks, raise **`Transit`** to trigger a hit every time a ball crosses the dashed amber **`0°`** line, add **`Ping`** to ring each ball's own pitch on impact, and pull **`Steady`** down toward **`0%`** to leave only the hits.
5. **Deterministic playback.** All notes share one orbital field, which resets cleanly to **`Seed`** whenever a note begins after silence — so a clip sounds the same live and in exports.

## The interactive orbit chart

- **Polar chart (`0°`, `90°`, `180°`, `270°`):** range rings at `.25`, `.50`, `.75`, and `1.0` with `30°` spokes and `10°` rim ticks. Wide ellipses can fly past the `1.0` rim and curve back by themselves (only escaping balls are turned around far out).
- **Central star:** drawn as a warm disc whose size grows with **`Centre`**. When **`Drag`** is above `0%`, a glowing **atmosphere shell** appears around it.
- **Balls, halos, and links:**
  - Every ball's size reflects its mass (scaled by **`Rnd > Mass`** and per-ball scroll tweaks).
  - **Carriers** (oscillators you hear) wear a **white ring**. In 1-operator pair mode, a second **coloured ring** grows around each ball as its FM **`Index`** rises. In **`2`–`4` Operators** mode, faint **white lines** connect each modulator ball to the carrier(s) it bends.
  - A **4-ray white spark** flashes on any ball whenever a **Dust** impact, **close pass**, **atmosphere burn-up**, or **`0°` Transit** occurs.
- **Direct chart gestures:**
  - **Drag the star up / down:** raises or lowers **`Centre`** mass (`5%–100%`).
  - **Click empty space inside the `1.0` ring:** drops a new ball at that point on a natural orbit and plays a `C3` preview (up to `16` balls; requires **`One per key`** off).
  - **Click and drag inside the `1.0` ring:** throws a new ball with a custom velocity vector — a dashed preview draws its resulting ellipse and `speed` readout while you aim.
  - **Right-click a ball:** removes that ball (down to `1` remaining ball; requires **`One per key`** off).
  - **Scroll wheel over a ball:** scales that ball's individual mass from **`0.25×` to `4.00×`** (shown briefly as `mass x…`).
  - **Click outside the `1.0` ring** (or anywhere when **`One per key`** is on): previews a `C3` note.
- *(Performance note: in **Lightest** and **Live** modes, Orbit automatically omits the background stars, star halo, and fading trails while keeping all orbits, balls, sparks, and audio identical.)*

## What each control does, in sound terms

### Always-visible top row
- **`Scale`** (`0%` to `200%`, default `100%`): zooms how strongly ball positions count toward the **`Vectors`** modulation (above `100%`, balls reach full swing sooner; at `0%`, positions stop modulating).
- **`Orbit speed`** (`0%` to `400%`, default `100%`): master time multiplier for orbital motion. At **`0%`**, every ball freezes in place and holds its current timbre (though **`Dust`** can still crackle in real time).
- **`Gain`** (`0%` to `100%`, default `60%`): overall instrument loudness before the device header's `Output` trim in dB.
- **`Balls`** (`1` to `16`, default `5`; `6` in **`Solar system`**): how many balls orbit the star (`1` to `16`). Clicking the chart adds balls up to `16`; turning **`One per key`** on assigns one ball per held key instead.
- **`Attack`** (`0.001 s` to `5 s`, default `0.01 s`), **`Decay`** (`0.005 s` to `8 s`, default `0.6 s`), **`Sustain`** (`0%` to `100%`, default `80%`), **`Release`** (`0.01 s` to `8 s`, default `0.5 s`): voice amplitude envelope (also shapes FM brightness when **`Env > Index`** is above `0%`).

### `Operators` tab (FM synthesis core)
- **`One per key`** (default **off**): when **on**, each held key gets **one single orbiting ball** of its own (up to `16` simultaneous keys, always in 1-operator pair mode) — great for electric pianos and chords where every note drifts along its own path. When **off**, every note plays **all** active **`Balls`**.
- **`Operators`** (`1`, `2`, `3`, `4`, default **`1`**):
  - **`1`:** every ball is a complete **modulator + carrier pair**.
  - **`2`, `3`, or `4`:** every ball is a single oscillator, grouped into chains of that length (`12` balls with `3` operators = `4` chains). Locked to `1` while **`One per key`** is on.
- **Algorithm** (shown when **`Operators`** is `2–4` and **`One per key`** is off):
  - **`Stack`** *(default)*: series FM — each ball modulates the next down the chain and only the first ball is heard.
  - **`Fan in`**: all modulators in the chain bend the single carrier ball in parallel.
  - **`Fan out`**: one modulator ball bends all the remaining carrier balls in the chain simultaneously.
- **`Pitch`** (`−24 st` to `+24 st`, default `0 st`) and **`Fine`** (`−50 ct` to `+50 ct`, default `0 ct`): coarse and fine transpose for all oscillators.
- **`Carrier:`** and **`Mod:`** wave menus (`Sine`, `Triangle`, `Saw`, `Square`, `Grit`, default **`Sine`**): waveforms for heard carriers and hidden modulators (band-limited automatically across three harmonic tiers for clean high notes). **`Grit`** packs every harmonic at fixed randomized levels and phases — ideal for bowed metal, worn tape, noisy textures, and gritty bass.
- **`Ratio`** (`0.25×` to `16×`, default `2×`) and **`N`** toggle (default **off**): modulator-to-carrier frequency multiplier. Whole numbers (`1×`, `2×`, `3×`) stay musical and in tune; fractional ratios (`1.4×`, `2.76×`, `3.5×`) create metallic bells and chimes. Switching **`N`** **on** snaps the ratio (including vector modulation) to `0.5×` or whole integers.
- **`Index`** (`0.0` to `10.0`, default `2.0`) and **`x10`** toggle (default **off**): FM modulation depth — `0.0` is the raw carrier wave; higher values bloom with bright FM sidebands. Switching **`x10`** **on** multiplies **`Index`** by `10×` (up to `80`) for extreme metallic, noisy, and solar-wind textures.
- **`Env > Index`** (`0%` to `100%`, default `0%`): routes the voice envelope into FM **`Index`** so notes strike bright and mellow as they decay — essential for bells, chimes, plucks, and FM electric pianos.

### `Vectors` tab (motion-to-sound routing)
Five sources from every ball, each with a bipolar amount knob (**`−100%` to `+100%`**) and a destination menu:
- **Five sources:**
  - **`X`** (default `+100%` → **`Pan`**): left-to-right position (`−1` left to `+1` right; centre is `0`).
  - **`Y`** (default `+30%` → **`Index`** in defaults; `0%` in **`Solar system`**): bottom-to-top position (`−1` bottom to `+1` top; centre is `0`).
  - **`Distance`** (default `0%`; `+60%` → **`Pitch`** in **`Solar system`**): distance from the star (`0` at centre to `1` at the rim).
  - **`Speed`** (default `0%`; `+60%` → **`Index`** in **`Solar system`**): how fast the ball is currently flying (peaks sharply at periapsis when diving close to the star!).
  - **`Mass`** (default `0%`): each ball's individual mass spread (set by **`Rnd > Mass`** and per-ball scroll adjustments).
- **Eight destinations (at `±100%`):** **`Nothing`**, **`Ratio`** (`±2` octaves), **`Index`** (`±6` before `x10`), **`Pan`** (full left/right), **`Gain`** (`0×` to `2×`), **`Detune`** (`±100` cents), **`Cutoff`** (`±4` octaves, when a filter is chosen on **`Output`**), and **`Pitch`** (`±24` semitones, snapped to **`Pitch steps`** on **`Output`**).

### `Orbits` tab (gravity and physics)
- **`Clockwise`** (default **off**): flips orbital direction from counter-clockwise to clockwise.
- **`Clear dropped balls`**: clears every ball you dropped, threw, or right-click-removed, plus scrolled per-ball masses, returning to the clean **`Seed`** arrangement.
- **`Seed`** (`1` to `99`, default `1`): starting random number for ball positions and masses — the same seed always reproduces the same orbital choreography.
- **`Centre`** (`5%` to `100%`, default `50%`): mass and radius of the central star. Heavier stars pull harder and speed up every orbit. (Also adjustable by dragging the star vertically in the chart.)
- **`Gravity`** (`0%` to `100%`, default `50%`): overall gravitational pull toward the star. Together with **`Centre`** it sets `GM` (shown in the chart table).
- **`Shape`** (`0%` to `100%`, default `50%`): starting eccentricity of orbits:
  - **`50%`:** clean circular orbits.
  - **Below `50%`:** balls start at their far point and **dive inward** toward the star (at `0%`, skimming the star's surface for huge periapsis speed bursts).
  - **Above `50%`:** balls start at their near point and **swing wide outward**, even sailing past the `1.0` rim and looping back.
- **`Precession`** (`0%` to `100%`, default `0%`): slowly rotates every elliptical orbit around the star (as Mercury's orbit precesses around the Sun) without distorting its shape, causing diving leads and pads to evolve over many bars.
- **`Ball mass`** (`0.2` to `5.0`, default `1.0`): base mass of the balls — heavier balls tug harder under **`Ball pull`** and hold out longer against **`Drag`**.
- **`Rnd > Mass`** (`0%` to `100%`, default `30%`): spreads individual ball masses around **`Ball mass`** (`0%` = identical masses; high = mix of heavy planets and light moons).
- **`Ball pull`** (`0%` to `100%`, default `0%`): turns on mutual gravity between balls so heavy balls perturb their neighbours into shifting, chaotic trajectories.
- **`Drag`** (`0%` to `100%`, default `0%`): surrounds the star with an atmosphere (dense near the star, thin far out). Orbits round out and spiral inward; any ball that falls into the star **burns up** (firing a full hit if **`Dust`** or **`Transit`** is active) and **respawns** on a fresh outer orbit.

### `Texture` tab (crackle, pings, transits, and feedback)
- **`Dust`** (`0%` to `100%`, default `0%`): triggers random space-dust hits at each ball's stereo position — faster balls are struck more often, and **two balls passing very close together** trigger a full-strength click as well. Runs in real time even when **`Orbit speed`** is `0%`.
- **`Transit`** (`0%` to `100%`, default `0%`): lights up the dashed amber **`0°`** line to the right of the star and strikes each ball once every time it crosses that line. Because inner orbits finish faster than outer orbits, **`Transit`** turns any solar system into an organic polyrhythmic clock.
- **`Grain`** (`0%` to `100%`, default `30%`): controls hit length and colour — low values produce razor-sharp vinyl/Geiger ticks and ultra-short pings (`~4 ms`), while high values soften clicks into warm, longer bursts and ringing pings (`~240 ms`).
- **`Click`** (`0%` to `100%`, default `60%`): loudness of the panned filtered-noise click on every hit. Set to **`0%`** when you only want clean **`Ping`** notes without noise.
- **`Ping`** (`0%` to `100%`, default `0%`): rings the struck ball's own FM pitch briefly on every hit. Combine with **`Steady 0%`** for sparkling showers, rain, and pulsar rhythms.
- **`Steady`** (`0%` to `100%`, default `100%`): level of the continuous sustained FM tone between hits (`100%` = normal held synth; `0%` = silent between hits so you hear only **`Click`** and **`Ping`**).
- **`Feedback`** (`0%` to `100%`, default `0%`): lets each modulator phase-modulate itself in 1-operator pair mode (`Operators = 1` or `One per key`), shifting smooth sine FM toward a buzzy saw edge and noisy grit.

### `Output` tab (pitch, filter, and mixing)
- **`Keys change pitch`** (default **on**): when **off**, every MIDI key plays `C3` so a clip's notes trigger rhythm and phrasing without shifting pitch (handy for pure crackle or SFX textures).
- **`Lock`** (default **off**): when **on**, live keys played by hand only sound while the song transport is playing (MIDI clip notes always play).
- **`Pitch steps`** (default **`Free`**): quantizes **`Pitch`** vector modulation to **`Free`** (smooth glide), **`Semitones`** (chromatic), or **11 scales** rooted on the key you play (**`Major`**, **`Minor`**, **`Dorian`**, **`Phrygian`**, **`Lydian`**, **`Mixolydian`**, **`Harmonic minor`**, **`Major pentatonic`**, **`Minor pentatonic`**, **`Blues`**, **`Whole tone`**).
- **Filter type** (`No filter`, `Low pass`, `Band pass`, `High pass`, `Notch`, default **`No filter`**), **`Cutoff`** (`40 Hz` to `18000 Hz`, default `4000 Hz`), and **`Q`** (`0.5` to `12.0`, default `0.8`): independent 12 dB/oct state-variable filter on **every carrier** (smoothly crossfaded in if turned on mid-note).
- **`Pan`** (`−1.0` to `+1.0`, default `0.0`): baseline stereo balance before **`Vectors`** panning.
- **`Gain`** (`0%` to `100%`, default `80%`): per-oscillator baseline level before **`Vectors`** gain modulation.

*(Engine & expression note: in **421Thalamus**, every continuous knob glides smoothly (`6 ms` per tick) so live tweaks and track automation never click, and Orbit responds to velocity, pitch bend, mod wheel, and channel pressure — defaulting to **`Index`** — alongside full per-knob automation.)*

## Built-in presets (40)

### Init (1)
- **Init** — One stationary ball (`Orbit speed 0%`, plain `1:1` FM pair): clean starting point before adding balls (`Any key`).

### Keys (6)
- **Solar system** *(default when added)* — Six planets on a **`Major pentatonic`** scale whose distance sets the pitch and speed sets brightness (`C3–C5`).
- **Ring of moons (organ)** — Twelve evenly spaced moons forming a shimmering organ chord (`C3–C5`).
- **One moon per key** — **`One per key`** mode where every held note gets its own orbiting FM pair (`C3–C5`).
- **Moon piano** — Soft **`One per key`** FM electric piano (`C3–C5`).
- **Orbit bells** — `3.5×` metallic bells whose brightness and level follow each orbit (`C4–C6`).
- **Ringing moons** — Three long-decay moons tuned at `1:1.4` (`C4–C6`).

### Crackle (8)
- **Geiger counter** — Pure clicks (`Steady 0%`, `Click 100%`, `Grain 4%`) accelerating whenever balls dive past the star (`Any key`).
- **Campfire** — Low warm drone (`−12 st`) beneath wide crackling embers (`C3–C4`).
- **Embers** — Soft pentatonic pad whose balls pop and softly **`Ping`** on dust strikes (`C3–C5`).
- **Dusty record keys** — **`One per key`** electric piano dusted with gentle vinyl crackle (`C3–C5`).
- **Spark shower** — Zero sustained tone (`Steady 0%`), only bright **`Major pentatonic`** pings (`C3–C5`).
- **Hail on glass** — Twelve fast high-ratio (`7.1×`) balls raining tiny glassy pings (`C3–C5`).
- **Pulsar clock** — Five moons on circular orbits firing **`Minor pentatonic`** pings every time they cross the dashed **`0°` Transit** line (`C3–C5`).
- **Solar wind** — Harsh **`Grit`**-on-**`Grit`** `x10` FM noise bed covered in crisp static (`Any key`).

### Texture (7)
- **Rusted strings** — Gritty bowed strings (`Saw` carrier bent by `Grit` modulator with `Feedback 30%` and `Precession 30%`) (`C3–C5`).
- **Worn tape choir** — Grainy `Triangle` + `Grit` choir pad with soft pops on precessing orbits (`C3–C5`).
- **Glass shards** — Twelve balls wired as four **`3`-operator `Fan out`** metallic chains, re-struck on **`0°` Transits** (`C4–C6`).
- **Gravel bass** — Rough **`Grit`** bass (`−24 st`) with subtle crackle (`C3–C4`, plays two octaves down).
- **Mercury lead** — Three highly stretched (`Shape 12%`) precessing orbits whose filter snaps open on every dive past the star (`C4–C6`).
- **Magnetic storm** — Twelve mutually pulling (`Ball pull 60%`) chromatic balls clicking on close passes (`Any key`).
- **Falling satellites** — Six balls sinking through **`Drag 50%`**, rising in pitch as they spiral inward until they burn up with a click and respawn (`C3–C5`).

### Pad (3)
- **Slow planets (pad)** — Eight slow planets sweeping a warm `Low pass` filter (`C3–C5`).
- **Nebula pad** — Ten slow, wide, dark filtered planets (`C3–C5`).
- **Glass planets** — Six glassy `3×` FM planets (`C4–C6`).

### Lead (2), Arp (2) & Pluck (1)
- **Orbiting lead** (`C4–C6`) and **Planet brass** (`C3–C5`) — Expressive leads driven by orbital speed and distance.
- **Comets** (`Shape 22%`, diving **`Minor pentatonic`**) and **Planet arp** (`6` fast **`Minor pentatonic`** balls) (`C4–C6`).
- **Moon pluck** — Snappy `2×` FM pluck (`C4–C6`).

### Bass (3)
- **Double star (bass)** — Heavy two-ball binary bass (`C3–C4`, plays two octaves down).
- **Moon bass** — Clean single-ball FM bass (`C3–C4`, plays two octaves down).
- **Orbit growl** — Resonant low-pass moving growl bass (`C3–C4`, plays two octaves down).

### Psytrance (4)
- **Psy orbit lead** — Resonant `Low pass` lead opening with orbit distance and speed (`C4–C6`).
- **Phrygian orbit arp** — Fast five-ball **`Phrygian`** arpeggio (`C4–C6`).
- **Falling moons** — High-speed diving **`Slingshot`** psy zaps (`C3+`).
- **Psy orbit pad** — Slowly drifting eight-ball breakdown pad (`C3–C5`).

### FX (3)
- **Asteroid swarm** — Sixteen mutually pulling chromatic asteroids (`Any key`).
- **Slingshot** — Five wide **`Whole tone`** slingshot orbits (`C4–C6`).
- **Black hole riser** — Twelve balls sweeping up over a `3 s` attack (`Hold one note`).

## Three quick recipes (starting points)

1. **Polyrhythmic ambient chime clock.** Load **`Init`**, raise **`Balls`** to **`6`**, **`Orbit speed`** to **`140%`**, and **`Release`** to **`1.8 s`**. On **`Operators`**, set **`Ratio`** to **`2×`** with **`N`** **on** and **`Index`** to **`1.5`**. On **`Vectors`**, route **`X → Pan (+100%)`** and **`Distance → Pitch (+75%)`**, then on **`Output`** set **`Pitch steps`** to **`Minor pentatonic`**. Finally, open **`Texture`**, set **`Transit`** to **`100%`**, **`Ping`** to **`100%`**, **`Grain`** to **`55%`**, **`Click`** to **`10%`**, and **`Steady`** to **`0%`**. Hold a single `C3` note and listen to six interlocking orbital clocks — then **drag the star** up or down to speed up or slow down the whole polyrhythm.
2. **Vinyl-dusted bowed sci-fi pad.** Start from **`Texture > Rusted strings`**, raise **`Attack`** to **`0.9 s`** and **`Release`** to **`2.5 s`**, and on **`Texture`** raise **`Dust`** to **`28%`**, **`Grain`** to **`35%`**, and **`Click`** to **`45%`**. On **`Orbits`**, raise **`Precession`** to **`45%`** and **`Ball pull`** to **`20%`** so the six stretched ellipses gradually twist around the star. Hold wide chords (`C3–C5`) and add [Hall](hall.md) afterwards.
3. **Custom hand-thrown FM arpeggio.** Load **`Keys > Solar system`**, open **`Orbits`**, click **`Clear dropped balls`**, and lower **`Balls`** to **`1`**. Now **click and drag** three or four times at different distances inside the orbit chart to **throw** your own custom ellipses — aim one close and fast for rapid high-energy notes, and one wide and slow for drifting bass counter-notes. **Scroll** over your favourite ball to adjust its mass, or **right-click** any ball you do not like to remove it immediately.

## If it does not sound right
- **I hear nothing (only silence) even when holding keys:** check two places — first, on the **`Texture`** tab, if **`Steady`** is at **`0%`** while both **`Dust`** and **`Transit`** are at **`0%`**, there is neither held tone nor hits; raise **`Steady`** or add **`Dust`/`Transit`**. Second, on the **`Output`** tab, check if **`Lock`** is **on** (live keys only sound while the song transport is playing).
- **Clicking or right-clicking the chart does not add or remove balls:** check **`Operators > One per key`** — when **`One per key`** is **on**, Orbit automatically creates one ball per held MIDI note instead of using manual balls. Turn **`One per key`** **off** to drop, throw, or remove balls freely.
- **Pitch modulation glides out of tune instead of playing musical notes:** open **`Output > Pitch steps`** and switch from **`Free`** to **`Semitones`** or a scale such as **`Minor pentatonic`** or **`Major`**.
- **My custom thrown orbits got messy and I want to start fresh:** open the **`Orbits`** tab and click **`Clear dropped balls`** to reset all dropped, thrown, removed, and scrolled balls back to the clean **`Seed`** layout.
- **`Feedback` on the `Texture` tab does not change the sound:** **`Feedback`** applies in **1-operator pair mode** (`Operators = 1` or **`One per key`** on). Switch **`Operators`** back to **`1`** on the **`Operators`** tab to hear modulator feedback.
- **`Cutoff` and `Q` on the `Output` tab (or `Vectors → Cutoff`) do nothing:** check the **Filter type** dropdown beneath **`Cutoff`** on the **`Output`** tab — it defaults to **`No filter`**. Pick **`Low pass`**, **`Band pass`**, **`High pass`**, or **`Notch`** to activate the per-carrier filters.
