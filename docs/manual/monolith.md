# Monolith: a plain-language guide

Monolith is a **dual-resonator physical-modelling synthesizer** built around a classic acoustic idea: an **Exciter** (a struck mallet **Impact** plus a shaped **Noise** source with its own envelope and delay) sets two very different physical bodies ringing — an 8-band tuned **Modal** resonator (bells, tines, marimba bars, glass, gongs, or your own custom overtones) and a waveguide **Object** (**String**, closed **Tube**, **Plate**, **Membrane**, **Box**, or **Spring**) — either side by side (**`Parallel`**) or wired one into the other (**`Modal → Object`**, like a metal bar mounted on a wooden box, or **`Object → Modal`**, like a plucked string singing through glass chimes).

Monolith runs identically (sample-for-sample) in both **421Thalamus** and the **web engine**, adds **zero latency**, and lives under **Physical** in the **Instruments** browser (Command Palette: **`Add a Monolith track (the physical instrument)`**).

*(Want a physically modelled 88-key acoustic grand or upright piano? See [Piano](piano.md). Want a 64-mode single-body synthesizer and audio resonator with gong bloom? See [Resonant Matter](resonant-matter.md). Want waveguide strings, sympathetic sitars, and flute/reed tubes? See [Filament](filament.md). Want a 2-D mass-spring drum skin or plate with physical snare-wire rattle? See [Lattice](lattice.md). Want wave-terrain and scanned water-surface synthesis? See [Topograph](topograph.md). Want a quick 7-body struck percussion synth? See [Percussion](percussion.md).)*

(Source of every name, range, default, template, object, and preset below: `task MLT` in `index.html`, `tools/edits/mlt/mlt_page.js`, `mlt_core.js`, `mlt_presets.json`, `docs/monolith.md`, and `al::inst::Monolith` in `native/instruments/mlth.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Add a Monolith track and pick a starting sound.** A fresh Monolith loads **Init > Default** (matching **Percussion > Struck Plate**): a crisp **`Metal bar`** struck over a ringing **`Plate`** in **`Parallel`**. Open **Preset** at the top of the panel for **17 entries** (**Init > Default** + **16 more in groups by kind of sound** covering struck plates, rain on a drum skin, hollow breath tubes, temple bells, glass chimes, electric tines, harps, marimbas, gong swells, rattling springs, buzzing strings, frozen pads, kalimbas, and gliding mono bass bars), or press and hold **Preview** (`▶`) on the preset bar to hear middle C (`C4`).
2. **Follow the signal path:** **Exciter** (**Impact** mallet strike with **Hardness** & **Diffuse** + **Noise** `White`/`Coloured`/`Crackle`/`Pulse` with its own **Delay** & **ADSR** envelope, both scaled by **Velocity**) → **Modal** (8 tuned two-pole bands from a **Template** or your own **Custom** ratios, with **Decay**, **Tilt**, and **Pick-up**) and **Object** (`1`, `2`, or `4` phase-compensated delay loops for `String`, `Tube`, `Plate`, `Membrane`, `Box`, or `Spring`, with **Size**, 3-band **Decay**/**Low decay**/**High decay**, 4-stage **Dispersion**, orthogonal **Coupling**, **Collision** stop, **Position**, and **Pitch mod**) wired as **`Parallel`**, **`Modal → Object`**, or **`Object → Modal`** → **Mix** (**Exciter** direct level + **Modal** + **Object**, stereo **Spread**, **Release mute**) → `3.8 Hz` DC blocker → **Volume** & safety soft limiter (`0.9–1.0`).
3. **Read the live schematic display (left):**
   - **Top-left:** shows the active **Template** and **Object** (for example `Metal bar · Plate`, or `Custom bands · Box`).
   - **Top-right:** while a note plays, shows the newest voice's pitch in **`Hz`**; at rest, shows the active **Routing** (`Parallel`, `Modal → Object`, or `Object → Modal`).
   - **Left column (`Exciter`):** the struck **Impact** mallet sits at the top (its head shrinks as **Hardness** goes up, flashes bright on each hit, and sprinkles scatter dots as **Diffuse** rises); below it sits the **Noise** ADSR + **Delay** outline with a live moving level dot while playing (or `No noise` when **Noise** is `0%`).
   - **Top-right (`Modal`):** 8 hanging chime bars whose lengths match each partial's ratio (longer for low partials, shorter for high ones), labelled with their exact ratio underneath and glowing brighter as each band rings.
   - **Bottom-right (`Object`):** an outline of the chosen **Object** (string with end posts, closed tube, tilted plate, round membrane, 3-D box, or coiled spring) showing the live wave moving inside its first delay loop. When **Collision** is above `0%`, two horizontal dashed lines mark the stop walls where the wave bounces and rattles.
   - **Routing arrows:** draw the exact audio path from **Exciter** to **Modal** and **Object**, including the vertical arrow between them in **`Modal → Object`** and **`Object → Modal`**.
4. **Navigate the four parameter tabs** (Fortuan remembers your last open tab per track):
   - **Exciter** ("What sets it ringing: a hit and a noise with its own envelope"): **Impact**, **Noise**, and **Envelope**.
   - **Resonators** ("The tuned bands and the modelled object"): **Modal**, **Object**, **Material**, and **Motion**.
   - **Bands** ("The 8 bands of the Modal resonator. Choosing a template fills them in; turning one makes the template Custom."): **Band tuning** and **Band levels**.
   - **Mix** ("Routing, levels and the voices"): **Mix**, **Voice**, and **Output** (with **Volume** and one-click **Render**).

Tips:
- **Primary boxed dials:** **Impact** and **Modal** are enlarged main dials, with **Object**, **Exciter**, and **Volume** highlighted in boxes alongside them.
- **Live template-to-custom workflow:** picking any of the 8 named **Templates** immediately fills all 16 knobs on the **Bands** tab so you always see the exact ratios and levels that are sounding. Nudging any ratio or level knob automatically switches **Template** to **`Custom`** without cutting off your sound.
- **Series routing trick:** in **`Modal → Object`** or **`Object → Modal`**, the first resonator always feeds the second resonator *before* its own output level knob (**Modal** or **Object**). That means you can pull the first resonator's output level down to `0%` and hear *only* the second body being excited by the first!
- **Zero idle CPU:** ringing voices stop cleanly once they fall below `−120 dB`, and the web engine skips all audio maths after `0.25 s` of silence.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **Init > Default** plus **47 more in groups by kind of sound** (listed below).
- **Preview** (`▶` button on the preset bar): press and hold to strike middle C (`C4`, held for at least `0.35 s`); release to let the note ring through its **Release mute** tail.

### `Exciter` tab

#### `Impact` box
- **Impact** (`0 to 100 %`, default `80 %`): loudness of the short mallet strike that launches each note. Turn to **`0 %`** when you want pure bowed, blown, or rain-driven textures from **Noise** alone.
- **Hardness** (`0 to 100 %`, default `50 %`): mallet stiffness, from a soft felt beat (`0 %`, wide `6 ms` dark thump) to a hard acrylic or metal click (`100 %`, crisp `0.18 ms` snap). Higher note velocity also makes the hit harder (controlled by **Velocity**).
- **Diffuse** (`0 to 100 %`, default `0 %`): smears the clean mallet hit out by up to `25 ms` with bursts of noise, turning a tight click into a rough stick scrape, wire brush, or pick scratch.

#### `Noise` box
- **Noise** (`0 to 100 %`, default `0 %`): how much continuous or enveloped noise feeds the resonators (breath, bow rosin, raindrops, or bowed reed pulse). Auto-scales gently with long decay times so lush pads do not overload.
- **Noise type** (`White`, `Coloured`, `Crackle`, `Pulse`; default **`White`**):
  - **`White`**: full-spectrum hiss — bright air, bowing, and shimmering excitation across every partial. *(Ignores **Colour** and **Rate**.)*
  - **`Coloured`**: low-pass filtered hiss shaped by **Colour** — warm breath, wind, and soft bow friction. *(Ignores **Rate**.)*
  - **`Crackle`**: random bipolar pops occurring at **Rate** times per second, smoothed by **Colour** — raindrops on a drum skin, vinyl grit, or gravel rattling on a plate.
  - **`Pulse`**: a band-limited saw-like buzz pitched to the note you play and softened by **Colour** — mimics a clarinet reed, brass lip buzz, or rosined cello bow for sustained melodic leads. *(Ignores **Rate**.)*
- **Colour** (`0 to 100 %`, default `50 %`; acts on **`Coloured`**, **`Crackle`**, and **`Pulse`**): brightness of the noise filter, sweeping logarithmically from a dark `100 Hz` rumble up to a crisp `~15.8 kHz` hiss.
- **Rate** (`1 to 2000 Hz`, logarithmic, default `30 Hz`; acts on **`Crackle`** only): average number of random pops per second, from sparse single droplets (`1–15 Hz`) to dense rain or buzzing static (`60–2000 Hz`).

#### `Envelope` box
Shapes the **Noise** source on every note (plus global **Velocity**):
- **Attack** (`0 to 2000 ms`, default `2 ms`): how slowly the noise swells in (short for breathy flute attacks, `250–900 ms` for bowed glass or frozen pads).
- **Decay** (`1 to 5000 ms`, logarithmic, default `300 ms`): how fast the noise falls from peak down to **Sustain**.
- **Sustain** (`0 to 100 %`, default `0 %`): held noise level while you keep the key down. Leave at **`0 %`** for a one-shot scrape/burst; raise to **`60–90 %`** for sustained bowing, blowing, or rain.
- **Release** (`1 to 5000 ms`, logarithmic, default `200 ms`): fade-out time of the noise after you let the key go.
- **Delay** (`0 to 500 ms`, default `0 ms`): waits this many milliseconds after the **Impact** strike before starting the noise envelope — great for a clean struck attack followed by a delayed swell or rattle.
- **Velocity** (`0 to 100 %`, default `50 %`): how strongly MIDI key velocity changes both exciter loudness (impact + noise) and strike **Hardness** (`0 %` = constant hit, `100 %` = dramatic soft-to-bright dynamics).

### `Resonators` tab

#### `Modal` box
Eight parallel two-pole resonant filters tuned to multiples of the played note:
- **Modal** (`0 to 100 %`, default `70 %`): output level of the 8 tuned bands. Set to **`0 %`** to hear the **Object** alone (or, in **`Modal → Object`**, to use the hidden modal bands purely to colour what strikes the object).
- **Template** (`Bells`, `Chimes`, `Tines`, `Harp`, `Metal bar`, `Marimba`, `Glass`, `Gong`, `Custom`; default **`Metal bar`**): fills all 8 ratios and levels on the **Bands** tab with a classic acoustic spectrum:
  - **`Bells`**: church-bell overtones (`0.5×` low hum tone, `1×`, minor third `1.183×`, fifth `1.506×`, `2×`, and upper shimmer).
  - **`Chimes`**: tubular free-bar harmonics (`1, 2.756, 5.404, 8.933, 13.345`) layered over `2×, 3×, 4×` body tones.
  - **`Tines`**: electric-piano tine (`1–5×` warm body plus bell-like bark around `7×` and `14×`).
  - **`Harp`**: pure harmonic series (`1×` through `8×`) rolling off smoothly.
  - **`Metal bar`** (default): paired slightly detuned bar partials (`1/1.003`, `2.756/2.765`, `5.404/5.42`, `8.933`, `13.345`) that shimmer and beat naturally.
  - **`Marimba`**: tuned wooden arch-cut bar (`1 : 4 : 10 : 16` main peaks with soft filler partials).
  - **`Glass`**: crystal bowl / wine-glass partials with close beating pairs (`1/1.002` and `2.32/2.325`).
  - **`Gong`**: dense inharmonic metal cluster (`1, 1.52, 1.97, 2.43, 2.98, 3.43, 4.12, 5.27`).
  - **`Custom`**: uses whatever you dial into **Band tuning** and **Band levels** on the **Bands** tab.
- **Decay** (`0.01 to 20 s`, logarithmic, default `2 s`): base ring-out time of the modal bands (`T60` at ratio `1×`).
- **Tilt** (`−100 to 100 %`, default `0 %`): shifts decay time by frequency (`Decay × ratio^Tilt`). Negative (**left**) damps high overtones faster like wood, felt, or warm electric tines; positive (**right**) lets high partials ring longer like thin glass or shimmering metal.
- **Pick-up** (`0 to 100 %`, default `0 %`): applies a comb-like pick-up profile across the 8 bands (dipping certain partials and emphasizing others as if listening through a magnetic or piezo pick-up placed along a bar).

#### `Object` box
A phase-compensated waveguide built from `1`, `2`, or `4` tuned delay loops (automatically compensating for the damping and dispersion filters' phase delay so pitches stay dead in tune):
- **Object** (`0 to 100 %`, default `50 %`): output level of the waveguide object. Set to **`0 %`** to hear **Modal** alone (or, in **`Object → Modal`**, to excite the modal bands purely from the hidden waveguide).
- **Object** selector (`String`, `Tube`, `Plate`, `Membrane`, `Box`, `Spring`; default **`Plate`**):
  - **`String`** (`1` loop): plucked or bowed string with all harmonics.
  - **`Tube`** (`1` loop, inverted reflection): closed-end air column producing hollow, clarinet-like **odd harmonics** (`1×, 3×, 5×…`).
  - **`Plate`** (`4` loops at `1 : 1.581 : 2 : 2.236`): dense metallic sheet and cymbal/gong body.
  - **`Membrane`** (`4` loops at `1 : 1.593 : 2.136 : 2.296`): circular drum skin — pairs naturally with **Pitch mod** and **`Crackle`** rain.
  - **`Box`** (`4` loops at `1 : 1.414 : 1.732 : 2`): hollow wooden cavity or resonator box for acoustic knocks and kalimbas.
  - **`Spring`** (`2` detuned loops at `1 : 1.003`, with built-in `+60 %` extra **Dispersion**): twangy, chirpy metallic spring that rattles wildly with **Collision**.
- **Decay** (`0.01 to 20 s`, logarithmic, default `1.2 s`): mid-frequency ring-out time of the waveguide loops.
- **Size** (`0.25 to 4 ×`, logarithmic, default `1 ×`): scales the object's pitch relative to your played note (`0.5 ×` = one octave lower / twice as big; `2 ×` = one octave higher / half as big; `1.5 ×` = a musical fifth up). Great for pairing a small **`Box`** (`1.5 ×`) under a kalimba tine or a huge **`Plate`** (`0.5 ×`) behind a temple bell.

#### `Material` box
Shapes the damping and stiffness inside the **Object**'s feedback loops:
- **Low decay** (`−100 to 100 %`, default `0 %`): makes low frequencies (below `250 Hz`) ring shorter (`−100 %` = `1/8×` mid decay, tight and dry) or longer (`+100 %` = `8×` mid decay, warm booming box or sub tail).
- **High decay** (`−100 to 100 %`, default `−40 %`): makes high frequencies (above `3 kHz`) die out quickly (`−90 to −50 %` = wood, skin, or felt) or ring brightly (`0 to +100 %` = glass, steel, or bright cymbals).
- **Dispersion** (`0 to 100 %`, default `0 %`): passes each loop through 4 all-pass stages so high frequencies travel faster than lows, stretching upper harmonics sharp like a stiff piano string or coiled spring. *(**`Spring`** already adds `+60 %` extra dispersion underneath this dial.)*

#### `Motion` box
Adds interaction, rattle, strike colour, and pitch weight inside the **Object**:
- **Coupling** (`0 to 100 %`, default `30 %`; acts on multi-loop objects **`Plate`**, **`Membrane`**, **`Box`**, and **`Spring`**): energy-preserving orthogonal mixing between loops. Higher values weave the loops into a denser, wider, shimmering wash without boosting volume or causing runaway feedback.
- **Collision** (`0 to 100 %`, default `0 %`): sets a physical stop wall inside the waveguide (shown by the dashed lines on the display). Whenever the vibration swings past the wall, it bounces back inward — creating sitar/fret buzz, loose snare rattle, or slammed spring chatter that cleans up naturally as the note gets quieter.
- **Position** (`0 to 100 %`, default `20 %`): where the exciter strikes along the object (`0 %` = bright, full-harmonic hit near the bridge/rim; `100 %` = dead-centre hit that cancels even harmonics for a hollow, woody tone).
- **Pitch mod** (`0 to 100 %`, default `0 %`): raises the object's pitch by up to about half a semitone when loud and lets it settle down as the sound decays — classic kettle-drum / spring / taut-string tension sag.

### `Bands` tab
Direct access to all 8 bands of the **Modal** resonator. Selecting a **Template** on **Resonators** populates all 16 knobs immediately; turning any knob here automatically switches **Template** to **`Custom`**:

#### `Band tuning` box
- **Ratio 1** through **Ratio 8** (`0.25 to 16 ×`, logarithmic): frequency multiple of each band relative to your played note (`1` = fundamental, `0.5` = sub-octave hum, `2` = octave, `1.5` = fifth, close pairs like `1` and `1.003` = rich beating). Any band pushed above `45 %` of the sample rate mutes cleanly to prevent aliasing.

#### `Band levels` box
- **Level 1** through **Level 8** (`0 to 100 %`): loudness of each band (`0 %` turns that band completely off).

### `Mix` tab

#### `Mix` box
- **Routing** (`Parallel`, `Modal → Object`, `Object → Modal`; default **`Parallel`**):
  - **`Parallel`**: the exciter hits both **Modal** and **Object** at the same time — clean layering (like a harp pluck plus its strings, or a bell plus a plate).
  - **`Modal → Object`**: the exciter strikes **Modal** first, and the ringing modal bands drive **Object** — models an acoustic bar or kalimba tine mounted on a resonating wooden box or plate.
  - **`Object → Modal`**: the exciter drives **Object** first, and the vibrating string/tube/plate rings the 8 **Modal** bands — great for bowed strings singing through glass or bell overtones.
- **Exciter** (`0 to 100 %`, default `0 %`): blends the raw **Impact** click and **Noise** straight to the output for extra transient snap, mechanical key knock, or breathy air.
- **Spread** (`0 to 100 %`, default `50 %`): stereo width. Fans the 8 **Modal** bands alternating left and right (wider for higher partials), pans multi-loop **Objects** across stereo, and taps a second offset pick-up for the right channel on 1-loop **`String`** and **`Tube`** objects. Set to **`0 %`** for centred mono bass.
- **Release mute** (`0 to 100 %`, default `30 %`): simulates laying a hand on the instrument when you lift a key, shortening both **Modal** and **Object** decay times (all the way down to `3 %` of normal at `100 %`). Set to **`0 %`** so bells, gongs, and pads ring out freely after release.

#### `Voice` box
- **Voice mode** (`Poly`, `Mono`, `Legato`; default **`Poly`**):
  - **`Poly`**: plays chords up to **Voices**.
  - **`Mono`**: single voice with a 16-note held stack; each new key strikes the exciter again while keeping the resonators' ongoing vibration smooth.
  - **`Legato`**: single voice; overlapping notes glide smoothly to the new pitch *without* re-striking **Impact** or restarting the **Noise** envelope (ideal for bowed strings and wind tubes).
- **Voices** (`1 to 8`, integer, default `4`; applies in **`Poly`** mode): maximum simultaneous voices. Exceeding the limit smoothly fades out the oldest voice over `3 ms`.
- **Glide** (`0 to 2000 ms`, default `0 ms`): pitch-slide time between notes (works in **`Poly`**, **`Mono`**, and **`Legato`**).
- **Tune** (`−36 to +36 st`, integer, default `0 st`): transposes the whole instrument in semitones (`−12` for instant octave-down bass).
- **Fine** (`−100 to +100 ct`, default `0 ct`): fine tuning in cents (`±1` semitone).

#### `Output` box
- **Volume** (`−24 to +12 dB`, default `0 dB`): master output trim before the gentle safety soft limiter (`0.9–1.0`).
- **Render** button (also Command Palette: **`Monolith: render middle C to a new audio track`**): asks **421Thalamus** to render middle C (`C4`), trims trailing silence, and drops the audio clip onto a new audio track directly underneath. *(Requires **View > Play Through 421Thalamus** in the desktop app.)*

### Built-in presets (48 menu entries: Default + 47 more in groups)
- **Init (1):**
  - **Default** — `Metal bar` + `Plate`, `Parallel`, `Impact 80%`, `Hardness 50%`, `Modal 70%` (`2 s`), `Object 50%` (`1.2 s`, `High decay −40%`), `Spread 50%`, `Release mute 30%`. Bright, clean struck bar over a ringing plate.
- **The other 16, in the groups Percussion, Texture, Lead, Bell, Keys, Pluck, Mallets, Pad, Bass:**
  - **Struck Plate** — matches **Default**: crisp metal bar on a ringing plate.
  - **Rain on Skin** — `Crackle` (`60 Hz`, `Colour 70%`, `Sustain 60%`) + soft `Impact 40%` on a `Membrane` (`Coupling 70%`, `Decay 0.6 s`, `High decay −60%`). Raindrops pattering across a pitched drum skin.
  - **Breath Tube** — `Coloured` noise (`Colour 45%`, `Attack 60 ms`, `Sustain 85%`, `Impact 0%`) blowing into a closed `Tube` (`Decay 6 s`, `Position 30%`, `Release mute 60%`). Hollow, sustained clarinet-like wind tone.
  - **Temple Bell** — `Bells` (`Decay 9 s`, `Tilt −25%`) + large octave-down `Plate` (`Size 0.5×`, `Object 25%`, `Coupling 60%`), soft mallet (`Hardness 35%`), `Release mute 0%`. Deep ceremonial bell with hum tone and beating overtones.
  - **Glass Chimes** — `Glass` (`Decay 4 s`, `Tilt +20%`, `Object 0%`), hard mallet (`Hardness 85%`), `Spread 80%`, `8` voices. Shimmering thin-glass chimes with beating pairs.
  - **Tine Piano** — `Tines` (`Decay 3 s`, `Tilt −40%`, `Velocity 80%`) + soft `String` (`Object 20%`, `High decay −70%`), `Release mute 70%`. Warm electric piano with velocity-driven bell bark.
  - **Harp Pluck** — `Harp` (`Modal 35%`, `Decay 2.5 s`) + `String` (`Object 70%`, `Decay 3 s`, `Position 12%`, `Release mute 20%`). Clean plucked strings with harmonic sparkle.
  - **Marimba** — `Marimba` (`Decay 0.9 s`, `Tilt −60%`, `Hardness 40%`) + short hollow `Tube` (`Object 30%`, `Decay 0.5 s`, `Release mute 60%`). Warm, woody bar over its resonator tube.
  - **Gong Swell** — `Gong` (`Decay 12 s`) + soft brushed mallet (`Hardness 20%`, `Diffuse 20%`) over an octave-down `Plate` (`Size 0.5×`, `Decay 8 s`, `Coupling 90%`, `Dispersion 30%`, `Release mute 0%`). Huge blooming ceremonial gong.
  - **Wooden Box** — pure `Box` (`Modal 0%`, `Object 90%`, `Decay 0.35 s`, `Low decay +40%`, `High decay −90%`, `Coupling 50%`). Tight hollow wooden knock and cajón-like body.
  - **Spring Rattle** — hard strike (`Hardness 90%`) into `Spring` (`Object 80%`, `Dispersion 50%`, `Collision 70%`, `Pitch mod 40%`) + subtle `Metal bar` (`15%`). Wild twanging spring slamming against its stop.
  - **Bowed Glass** — slow `White` noise (`Attack 250 ms`, `Sustain 90%`, `Impact 10%`) singing into `Glass` bands (`Decay 8 s`, `Object 0%`, `Spread 90%`, `Release mute 10%`). Ethereal glass-harmonica pad.
  - **Buzz String** — `Pulse` noise (`Colour 60%`, `Sustain 80%`) bowing a `String` (`Collision 45%`, `Position 15%`, `Legato`, `Glide 60 ms`). Expressive solo sitar/hurdy-gurdy lead that buzzes on its fret.
  - **Frozen Pad** — slow `Coloured` noise (`Attack 900 ms`, `Release 2.5 s`, `Impact 0%`) wired **`Modal → Object`**: `Chimes` (`Decay 14 s`) feeding a `Plate` (`Decay 10 s`, `Coupling 80%`), `Spread 100%`, `Release mute 0%`. Vast, cold, evolving ice pad.
  - **Kalimba** — **`Custom`** 8-band thumb-piano tuning (`1, 5.4, 2, 7.6, 3.01, 11.2, 0.5, 14.9`) wired **`Modal → Object`** into a small `Box` (`Size 1.5×`, `Decay 0.3 s`, `High decay −80%`). Intimate thumb piano over a wooden soundbox.
  - **Mono Bass Bar** — `Metal bar` (`Tilt −70%`, soft `Hardness 30%`) + dark `String` (`High decay −70%`), `Tune −12 st`, `Mono`, `Glide 80 ms`. Deep, woody gliding acoustic bass.
- **31 more, added 23 December 2026:** **Bass**: Plucked string bass, Tube sub bass, Rattling string bass, Deep skin bass; **Keys**: Bell piano, String clav, Music box; **Mallets**: Vibraphone, Xylophone, Steel pan; **Bell**: Tubular bells, Small cup bells, Gamelan; **Pluck**: Koto, Nylon string, Spring pluck; **Lead**: Overblown tube, Pulse reed lead, Bowed string lead; **Pad**: Air through bells, Bowed plate pad; **Organ**: Reed pipe organ; **Drums**: Wire snare, Skin kick, Metal hat, Washy cymbal; **Percussion**: Claves; **Texture**: Wind chimes, Ticks in a spring; **FX**: Thunder box, Slammed spring.

## Four quick recipes (starting points)

1. **Custom thumb piano or metallic mallet in a wooden room.** Load **Mallets > Kalimba** (or start from **Default** and switch **Mix > Routing** to **`Modal → Object`**). On **Resonators**, set **Object** to **`Box`** with a short **Decay** (`0.25–0.5 s`), **Size** around **`1.2–1.8 ×`**, and **Material > High decay** around **`−75 %`** so the box sounds wooden. Then open the **Bands** tab and tweak **Ratio 2** or **Ratio 3** by ear — **Template** flips to **`Custom`** automatically as you tune your own instrument.
2. **Expressive bowed solo lead with fret buzz.** Load **Lead > Buzz String** (`Noise type: Pulse`, `Object: String`, `Voice mode: Legato`). Hold overlapping melody notes so they slide seamlessly along **Glide** (`50–90 ms`) without re-striking. Sweep **Exciter > Noise > Colour** (`35–75 %`) for bow brightness, raise **Resonators > Motion > Collision** (`35–65 %`) for sitar-like fret sizzle, and try **Mix > Routing: `Object → Modal`** with a touch of **`Glass`** (`Modal 20–35 %`) for haunting singing overtones.
3. **Rain-driven ambient pad.** Load **Texture > Rain on Skin** or **Frozen Pad**. On **Exciter**, set **Impact** to **`0–20 %`**, **Noise** to **`80–100 %`**, **Noise type** to **`Crackle`** (`Rate 20–80 Hz`, `Colour 55–80 %`), **Attack** to **`300–800 ms`**, **Sustain** to **`75 %`**, and **Release** to **`1500 ms`**. On **Resonators**, pick **`Plate`** or **`Glass`** with long **Decay** (`6–14 s`), high **Coupling** (`70–90 %`), **Mix > Spread** at **`90–100 %`**, and **Release mute** at **`0 %`** so every chord shimmers on.
4. **Punchy acoustic bass or tuned percussive hit.** Load **Bass > Mono Bass Bar** (or **Wooden Box**). Pull **Mix > Spread** down to **`0 %`** for centred low-end weight, dial **Exciter > Impact > Hardness** (`25–45 %`) and **Diffuse** (`10–25 %`) for a fingertip pluck feel, and add **Resonators > Motion > Pitch mod** (`20–45 %`) on **`Membrane`** or **`String`** for that natural pitch drop on hard attacks.

## If it does not sound right
- **`Colour`, `Rate`, `Coupling`, or `Voices` does not seem to change the sound:** Monolith keeps every knob visible across modes, so check which mode is active: **Colour** has no effect when **Noise type** is **`White`**; **Rate** only acts when **Noise type** is **`Crackle`**; **Coupling** only mixes multiple loops (**`Plate`**, **`Membrane`**, **`Box`**, **`Spring`** — single-loop **`String`** and **`Tube`** ignore it); and **Voices** only applies in **`Poly`** mode.
- **Turning up `Noise` while holding a note makes no sound:** if **Noise** was at **`0 %`** when the note started, Monolith skipped launching the noise envelope for that voice. Play a new note (or keep **Noise** slightly above `0 %` before automating it upward).
- **In `Modal → Object` (or `Object → Modal`), muting the first resonator (`Modal 0%` or `Object 0%`) still produces sound:** that is by design — the first resonator feeds the second resonator *before* its output level knob, so turning the first knob to `0 %` lets you hear only the second body excited through the first. To bypass a resonator in **`Parallel`**, turn its level to `0 %`.
- **Notes keep ringing far too long (or cut off too fast when I let go of the key):** adjust **Mix > Release mute**. Raising it toward **`60–100 %`** damps both **Modal** and **Object** rapidly on key release; setting it to **`0 %`** lets bells, gongs, and pads ring through their full **Decay** time.
- **Choosing a `Template` wiped my `Custom` bands and Undo did not bring them back:** picking a named **Template** fills all 16 knobs on the **Bands** tab right away. Before switching away from a **`Custom`** band tuning you like, save it as a preset first (or note your ratios).
- **`Render` says it needs 421Thalamus (or trims a very long gong/pad tail early):** although Monolith plays identically in both engines, the one-click **Render** button uses **421Thalamus**'s offline renderer (**View > Play Through 421Thalamus** in the desktop app), and its fixed tail window is roughly `4 s` — for `8–14 s` bell, gong, or frozen-pad tails, record or bounce a clip on the track instead.
