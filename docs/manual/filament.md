# Filament: a plain-language guide

Filament is a **physical waveguide synthesizer and resonator** that models vibrating **strings** and **wind tubes** from first principles. Instead of playing back samples, it runs live delay loops tuned to the exact wavelength of every note — complete with fractional-sample tuning, bridge damping, piano-style **Stiffness** dispersion, amplitude-driven **Tension mod** twang, up to **6 sympathetic strings**, acoustic **Resonator bodies** (including a buzzing **Sitar bridge**), impossible folded string **Lengths**, and reed or flute air columns. It has **zero latency**, runs in **421Thalamus** (the Fortuan desktop app's native engine), and lives under **Physical** in both the **Instruments** browser (short mixer name: **`Filament`**; Command Palette: **`Add a Filament track (the physical instrument)`**) and the **Effects** browser / **`＋ Add effect`** menu (short mixer name: **`Filamnt`**; Command Palette: **`Add Filament to the selected track`**).

*(Filament plays in **421Thalamus** only: turn on **View > Play Through 421Thalamus** in the desktop app. When 421Thalamus is off — or in the web version — the instrument stays silent and the effect lets audio pass through untouched, with a notice at the bottom of its screen. For a physically modelled 88-key acoustic piano, see [Piano](piano.md); for struck bars, bells, plates, and singing glass bowls, see [Resonant Matter](resonant-matter.md); for a dual modal-plus-waveguide modelling synth that also runs in the web engine, see [Monolith](monolith.md); for mass-spring drum skins, plates, and rattling snare wires/chains that also run in the web engine, see [Lattice](lattice.md); for dispersive laser chirps and smears, see [Prism](prism.md); for simple delay-line comb resonators that also run in the web engine, see [Comb and Resonator](comb.md).)*

(Source of every name, range, default, and preset below: `PHYK`, `PHYF`, `PHYFT`, `PHYFP`, `PHYFR`, `PHYPRESETS.fila`, `phyFilaPaint`, `phiPanel`, `phiReg`, `phyReg`, and `ivtReg('phi_fila')` in `index.html`, `docs/physical-devices.md` sections 0 and 3, `docs/physical-dsp.md` section 3, `docs/physical-presets.json`, and `al::inst::Filament` in `native/instruments/fila.cpp` + `native/instruments/phy_kit.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Start on an instrument track and pick a string or wind model.** Adding Filament from **Instruments > Physical** loads **Init > Default** — a warm plucked **`String`** (`Sustain 4.00 s`, `Brightness 60%`, `Pluck` at `Hardness 50%`, `Strike 23%`, `Pick-up 20%`, `Width 50%`). Open **Preset** for **12 built-in instrument presets** (**`Default`** + **11 more in groups by kind of sound** spanning nylon guitars, harps, sitars, bowed cellos, clarinets, flutes, impossible 100 m cables, and psy pluck basses), or press and hold the **Preview** play button next to the preset menu to hear middle C ring out.
2. **Follow the physical chain:**
   - **Strings (`String` and `Stiff string`):** **`Exciter`** (`Pluck`, `Mallet`, `Bow`, `Breath`, or `Audio` input + optional `Noise`) enters at the **`Strike`** junction between a neck delay line and a bridge delay line → bridge reflection (**`Brightness`** low-pass, **`Sustain`** loss, **`Sitar bridge`** jawari buzz, optional 32-stage **`Stiffness`** dispersion, fractional tuning all-pass, and **`Tension mod`** pitch stretch) → optional **`Sympathetic`** strings (up to 6 undamped loops fed from the bridge) → two stereo **`Pick-up`** combs (`Pick-up` and `Width`) → **`Resonator body`** → DC blocker & safety soft limiter → **`Output`**.
   - **Tubes (`Tube (reed)` and `Tube (jet)`):** breath envelope (**`Pressure`** + **`Noise`** turbulence, or **`Audio`** input in Effect mode) drives either a closed-open clarinet reed (`Tube (reed)`, odd harmonics) or an open-open saturating flute bore (`Tube (jet)`, all harmonics) → **`Resonator body`** → DC blocker & soft limiter → **`Output`**.
3. **Move between the two tabs (Instrument panel):**
   - **Sound** ("The string or tube, its twang, the sympathetic strings and the body"): **String**, **Twang**, **Sympathetic**, and **Body**.
   - **Playing** ("How it is played, the voices and the output"): **Exciter**, **Where**, **Voice**, **Output** (including the one-click **Render** button), and (when **Mode** is **`Effect`**) **Effect pitch**.
   - *(In an FX slot, the same sections appear side by side as collapsible columns — **Twang**, **Voice**, and **Effect pitch** start folded; click any section heading to open or fold it.)*
4. **Read and drag directly on the display:**
   - On string models, the screen shows the live vibrating string between nut and bridge (32 displacement points reported by 421Thalamus), with up to **6 shimmering background lines** when **Sympathetic** is active. On tube models, it draws the bore (closed at the left end for **`Tube (reed)`**, open at both ends for **`Tube (jet)`**) with the live standing wave inside.
   - Top readouts show the active **Model** on the left and **`Sustain`** on the right; when **Length** is not **`Real`**, the bottom-left shows **`Length <N> x`**.
   - On the instrument display, drag the **amber dot (`strike`)** left/right to move **Strike**, the **white dot** below it to move **Pick-up**, and the **light-blue dot** beside it to adjust stereo **Width**.
5. **Turn any patch into an audio clip:** click **Render** in the **Output** box (or run **`Filament: render middle C to a new audio track`** from the Command Palette). 421Thalamus renders middle C, trims silence below `−90 dB`, and places the clip on a new audio track directly underneath.

Tips:
- **Natural ring vs sustained playing:** plucked and mallet-struck strings keep ringing after you lift a key, just like a real guitar or harp; bowed strings lift the bow on note-off and ring down by **Sustain**; reed and jet tubes release their breath smoothly over `50 ms` and fade out.
- **Pad pressure modulation:** pressing into held keys or pads maps by default to **`Pressure`** when bowed, or **`Brightness`** otherwise.

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **43 instrument presets** (**Init > Default** + **42 more in groups by kind of sound** listed below), or **2 effect presets** (**Default** + **Kick Through String**).
- **Preview** (`▶` button on the instrument preset bar): press and hold to play middle C (`C3`) in 421Thalamus for at least `0.35 s`; release to let the string or tube decay naturally.

### `Sound` tab — `String`
- **Model** (`String`, `Stiff string`, `Tube (reed)`, `Tube (jet)`; default **`String`**): picks the physical waveguide structure:
  - **`String`**: classic flexible string with harmonic overtones — nylon/steel guitars, harps, sitars, cellos, bass plucks.
  - **`Stiff string`**: adds 32 cascaded all-pass dispersion stages inside the bridge reflection so upper harmonics stretch sharp like a real steel piano wire or glass string (controlled by **Stiffness**).
  - **`Tube (reed)`**: closed-open clarinet-like air column driven by a single-reed curve; suppresses even harmonics (`2nd` harmonic sits `34–57 dB` below the fundamental) for woody, hollow reed tones.
  - **`Tube (jet)`**: open-open flute-like air column with a saturating breath jet; produces all harmonics with airy breath attack and smooth overblowing as **Hardness** rises.
- **Sustain** (`50 ms to 60.0 s`, logarithmic, default `4.00 s`): how long the fundamental rings (`T60`). Short values (`150–600 ms`) make tight bass plucks and damped percussion; long values (`8–60 s`) make harp washes, sitar drones, and endless cables. *(At very low **Brightness** and long **Sustain**, the loop gain is capped at `1.0` so the string never blows up, which can slightly shorten decay.)*
- **Brightness** (`0 to 100%`, default `60%`): sets the damping filter inside the loop (both strings and tubes). Low values (`15–40%`) damp highs quickly for warm nylon, cello, or dark woody reeds; high values (`75–100%`) keep crisp metallic steel or glassy upper harmonics ringing.
- **Stiffness** (`0 to 100%`, default `0%`): controls how far upper overtones stretch sharp on **`Stiff string`** (`f_n = n · f0 · √(1 + B · n²)`). Around `15–45%` sounds like a real piano or dulcimer string; `60–100%` pushes into bell-like, glassy inharmonic shimmer. *(Active only when **Model** is **`Stiff string`**; ignored on plain **`String`** and tubes.)*
- **Length** (`Real`, `0.25 x`, `0.5 x`, `0.75 x`, `1.5 x`, `2 x`, `3 x`, `4 x`; default **`Real`**): scales the **Strike** and **Pick-up** positions along the string and folds them back and forth without changing the played pitch. **`Real`** behaves like a normal string; values like **`2 x`**, **`3 x`**, or **`4 x`** simulate an impossibly long folded cable with colder, hollow comb-filtered overtones.

### `Sound` tab — `Twang`
- **Tension mod** (`0 to 100%`, default `0%`): models how a hard pluck physically stretches the string and raises its tension. On loud attacks the pitch jumps sharp (around `+20` to `+30 cents` at `100%` on a hard pluck) and relaxes smoothly back down to pitch as the string decays — giving classic acoustic guitar twang, sitar pitch bends, or punchy psytrance pluck bass drops. Soft hits stay nearly in tune.

### `Sound` tab — `Sympathetic`
- **Sympathetic** (`off` / `−90 dB` to `0.0 dB`, default **`off`**): mixes up to **6 extra undamped strings** (`8 s` sustain each) excited by the main string's bridge output (`−90 dB` is completely off). Like a sitar's taraf strings or a concert harp, they bloom gently behind the notes and keep shimmering after the main string dies away. *(Applies to **`String`** and **`Stiff string`** models only; not fed back into the main loop, so it never builds runaway feedback.)*
- **Sympathetic tuning** (`Octaves`, `Fifths`, `Chord`, `Song key`; default **`Fifths`**): chooses the intervals of the 6 sympathetic strings relative to the played note:
  - **`Octaves`**: `2×`, `0.5×`, `4×`, `0.25×`, `8×`, and a subtly beating unison (`1.0007×`).
  - **`Fifths`**: fifths and octaves (`1.5×`, `3×`, `0.75×`, `2×`, `4.5×`, `6×`) — open, resonant, works over most keys.
  - **`Chord`**: major triad and octaves (`1.25×`, `1.5×`, `2×`, `2.5×`, `3×`, `4×`) — rich harp-like halo.
  - **`Song key`**: major triad folded into the octaves above the root. *(In the current 421Thalamus build, **`Song key`** aligns to the played note's root until host key-root sharing is wired.)*

### `Sound` tab — `Body`
- **Resonator body** (`None`, `Guitar`, `Violin`, `Sitar bridge`, `Box`; default **`None`**): adds a parallel bank of tuned acoustic body resonances on top of the raw string or tube:
  - **`None`**: direct electric-pickup or raw tube sound.
  - **`Guitar`**: four warm woody resonances (`98 Hz`, `205 Hz`, `410 Hz`, `1.1 kHz`).
  - **`Violin`**: five focused singing-wood formants (`280 Hz` to `1.5 kHz`).
  - **`Sitar bridge`**: four bright sitar body peaks (`160 Hz` to `1.8 kHz`) **plus** nonlinear **jawari** bridge contact inside the string loop — a curved-bridge buzz that blooms when the string vibrates hard and clears up as it fades.
  - **`Box`**: three hollow wooden-box resonances (`180 Hz`, `330 Hz`, `570 Hz`) for dulcimers, pianos, and folk instruments.

### `Playing` tab — `Exciter`
- **Exciter** (`Mallet`, `Pluck`, `Bow`, `Breath`, `Audio`; default **`Pluck`** for Instrument, **`Audio`** for Effect): chooses what puts energy into the string or tube:
  - **`Pluck`**: a `3 ms` filtered noise burst with constant energy — crisp, natural guitar, harp, and bass plucks.
  - **`Mallet`**: a clean raised-cosine hammer strike (`8 ms` soft felt down to `0.16 ms` hard hammer) — piano, dulcimer, and percussive struck cables.
  - **`Bow`**: continuous stick-slip friction against the string while a key is held — bowed cellos, violins, and eerie glass-like sustained drones.
  - **`Breath`**: smooth `40 ms` breath attack and `50 ms` release; drives **`Tube (reed)`** and **`Tube (jet)`**, and can also blow gentle turbulent air across a string for aeolian harp textures. *(Tube models always use the breath generator regardless of this menu, unless **`Audio`** or **`Effect`** mode is active.)*
  - **`Audio`**: feeds incoming audio directly into the string junction (or into the tube breath input) so drums, synths, or vocals excite the waveguide.
- **Hardness** (`0 to 100%`, default `50%`):
  - On **`Pluck`** and **`Mallet`**: shifts from soft, round finger/felt attacks (`0%`) to sharp, bright plectrum/hammer hits (`100%`) without changing overall volume.
  - On **`Tube (reed)`**: stiffens the reed curve for edgier, brighter woodwind bite.
  - On **`Tube (jet)`**: increases saturation drive inside the bore so the flute moves from pure, hollow sine-like tone (`0–30%`) to rich, overblown harmonics (`60–100%`).
- **Pressure** (`0 to 100%`, default `50%`): how firmly the bow presses into the string (**`Bow`**) or how strongly you blow (**`Breath`**, **`Tube (reed)`**, **`Tube (jet)`**). Low bow pressure makes airy, wispy harmonics; higher pressure digs in with full fundamental and grit.
- **Bow speed** (`0 to 100%`, default `50%`): how fast the bow moves across the string (**`Bow`** exciter on strings only), shaping swell speed, volume, and rosin bite.
- **Noise** (`off` / `−90 dB` to `0.0 dB`, default **`off`**): mixes white scrape or breath noise into the exciter (`−90 dB` is off on strings; tubes always keep a tiny `0.01` turbulence floor so the air column self-starts, and raising **Noise** toward `−35` to `−20 dB` makes an airy breath flute).

### `Playing` tab — `Where`
- **Strike** (`0 to 100%`, default `23%`): where along the string you pluck, strike, or bow (`0%` = nut, `100%` = bridge). Moving close to either end (`5–15%`) produces thin, nasal, bright bridge tone; moving toward the middle (`45–50%`) cancels even harmonics for a hollow, round acoustic pluck. Also draggable via the amber **`strike`** dot on the display.
- **Pick-up** (`0 to 100%`, default `20%`): where the virtual pick-ups listen along the string, acting like a comb filter that cancels partials with a node at that point. Also draggable via the white display dot.
- **Width** (`0 to 100%`, default `50%`): separates the left and right pick-ups symmetrically around **Pick-up** (up to `±20%` of the string length) for natural stereo width on string models. Set to **`0%`** for focused mono bass plucks. Also draggable via the light-blue display dot.

### `Playing` tab — `Voice`
- **Voices** (`1 to 8`, integer, default `4`): maximum simultaneous ringing notes. Exceeding the limit smoothly fades out the oldest voice over `3 ms` with no click.
- **Level** (`-24 to +12 dB`, default `0 dB`): the output level ahead of the safety limiter. When chords or fast notes of a loud preset start to sound crushed, turn **Level** down a few dB and make it up on the track fader.
- **Glide** (`0 ms to 2000 ms`, default `0 ms`): smooth pitch portamento time between consecutive notes.
- **Tune** (`−36 to +36 st`, integer, default `0 st`): transposes the waveguide in semitones.
- **Fine** (`−100 to +100 ct`, default `0 ct`): fine-tunes in cents (`±1` semitone).

### `Playing` tab — `Output`
- **Mix** (`0 to 100%`, default `100%`): dry/wet blend when **Mode** is **`Effect`**.
- **Mode** (`Instrument`, `Effect`; default **`Instrument`** on instrument tracks, **`Effect`** in FX slots): switches between polyphonic MIDI instrument playback and single-voice audio-excited resonator mode.
- **Render** button (Instrument panel): renders middle C (`C3`) in 421Thalamus, trims silence below `−90 dB`, and places the audio clip on a new audio track directly underneath.

### `Playing` tab — `Effect pitch` *(visible when `Mode` is `Effect`)*
- **Pitch from** (`Fixed`, `Song key`; default **`Fixed`**): chooses what tunes the waveguide in Effect mode. *(In the current 421Thalamus engine, **`Song key`** falls back to **Note**; playing MIDI notes on the track retunes the ringing voice live.)*
- **Note** (`C-1` to `G8`, default **`C3`**): fixed tuning note when **Pitch from** is **`Fixed`**.

### Built-in presets (43 instrument + 2 effect)
- **Instrument — Init (1):**
  - **Default** — `String`, `Sustain 4.00 s`, `Brightness 60%`, `Pluck` (`Hardness 50%`, `Strike 23%`, `Pick-up 20%`). Plain, warm plucked string.
- **Instrument — the other 11, in the groups Pluck, Keys, Strings, Pad, Lead, FX, Psytrance:**
  - **Nylon Pluck** — `String`, `Sustain 2.50 s`, `Brightness 35%`, `Body: Guitar`, `Pluck` (`Hardness 40%`). Soft classical nylon guitar string.
  - **Steel Harp** — `String` *(switch **Model** to **`Stiff string`** to hear its `Stiffness 15%`)*, `Sustain 6.00 s`, `Brightness 80%`, `Sympathetic −34.0 dB` (`Chord`), `Pluck` (`Hardness 70%`). Bright plucked steel strings with a shimmering chord halo.
  - **Hammered Dulcimer** — `String` *(switch **Model** to **`Stiff string`** for its `Stiffness 35%`)*, `Sustain 3.50 s`, `Brightness 70%`, `Sympathetic −34.0 dB` (`Fifths`), `Body: Box`, `Mallet` (`Hardness 60%`). Crisp struck strings inside a wooden soundbox.
  - **Stiff Piano String** — `String` *(switch **Model** to **`Stiff string`** for its `Stiffness 45%`)*, `Sustain 10.0 s`, `Brightness 55%`, `Body: Box`, `Mallet` (`Hardness 50%`). Long-ringing piano wire with stretched upper harmonics.
  - **Sitar Drone** — `String`, `Sustain 12.0 s`, `Brightness 75%`, `Tension mod 20%`, `Sympathetic −22.0 dB` (`Song key`), `Body: Sitar bridge`, `Pluck` (`Hardness 85%`). Buzzing jawari bridge, subtle pluck pitch bend, and ringing sympathetic strings.
  - **Bowed Cello** — `String`, `Sustain 3.00 s`, `Brightness 40%`, `Body: Violin`, `Bow` (`Pressure 55%`, `Bow speed 40%`). Warm, sustained cello tone.
  - **Glass Bow** — `String` *(switch **Model** to **`Stiff string`** for its `Stiffness 40%`)*, `Sustain 10.0 s`, `Brightness 90%`, `Bow` (`Pressure 25%`, `Bow speed 65%`). Lightly bowed, bright, inharmonic bowed-glass timbre.
  - **Clarinet-ish** — `Tube (reed)`, `Sustain 1.00 s`, `Brightness 55%`, `Breath` (`Pressure 55%`, `Hardness 50%`). Woody odd-harmonic reed tone.
  - **Breath Flute** — `Tube (jet)`, `Sustain 1.50 s`, `Brightness 70%`, `Breath` (`Pressure 50%`, `Hardness 30%`, `Noise −30.0 dB`). Airy, soft-attack open flute.
  - **100 m Cable** — `String` *(switch **Model** to **`Stiff string`** for its `Stiffness 25%`)*, `Sustain 20.0 s`, `Brightness 30%`, `Length 4 x`, `Tension mod 40%`, `Mallet` (`Hardness 30%`, `Pick-up 35%`). Impossibly long folded suspension cable with hollow comb harmonics and slow pitch sag.
  - **Psy Pluck Bass** — `String`, `Sustain 500 ms`, `Brightness 55%`, `Tension mod 70%`, `Pluck` (`Hardness 90%`, `Strike 12%`). Tight, aggressive pluck bass with a fast downward pitch drop on every hit.
- **31 more, added 23 December 2026:** **Pluck**: Steel string guitar, Banjo, Hollow pluck from the middle, Octave doubled strings, Pizzicato, Muted funk guitar, Twang pluck, pitch bends in; **Bass**: Electric bass, fingered, Slap bass, Upright bass, Fretless bass, gliding; **Keys**: Clavinet, Soft hammer piano, Harpsichord; **Bell**: Stiff string bells, Glass rod chime; **Strings**: Bowed violin, String section, Bowed near the bridge, Bowed double bass; **Lead**: Reed lead, rough, Bass clarinet, Pan flute, Whistle, Gliding bowed lead; **Pad**: Slow bowed pad, Breath choir pad; **Texture**: Struck string in a wash of strings, Scraped string; **FX**: Buzzing bowed drone, Long cable zap.
- **Effect — Basics & Starting points (2):**
  - **Default** — `String`, `Sustain 4.00 s`, `Brightness 60%`, `Exciter: Audio`, `Mode: Effect`, `Mix 100%`. Rings incoming audio through a plain string.
  - **Kick Through String** — `String`, `Sustain 2.50 s`, `Brightness 45%`, `Exciter: Audio`, `Mode: Effect`, `Note: C2`, `Mix 60%`. Lets low percussion excite a pitched bass string.

## Four quick recipes (starting points)

1. **Punchy organic psytrance or techno pluck bass.** Add a Filament track and load **Psytrance > Psy Pluck Bass** (`Sustain 500 ms`, `Tension mod 70%`, `Pluck`, `Hardness 90%`, `Strike 12%`). Pull **Width** down to **`0%`** so the low end sits dead centre, lower **Voices** to **`1`** for tight monophonic groove, and nudge **Tension mod** (`40–90%`) and **Brightness** (`40–70%`) to dial in the snap against your kick.
2. **Shimmering sitar or folk harp lead.** Load **Pluck > Sitar Drone** (`Body: Sitar bridge`, `Sympathetic −22 dB`). Try switching **Sympathetic tuning** to **`Fifths`** for drone melodies or **`Chord`** for bright major hooks, raise **Glide** (`60–140 ms`) for expressive pitch slides between notes, and drag the **Strike** dot toward the left (`10–18%`) for extra metallic bite or toward the middle (`40–50%`) for warmer resonance.
3. **Bell-like piano wire & eerie bowed glass.** Load **Keys > Stiff Piano String** (or **Glass Bow**), then set **Model** to **`Stiff string`** so the 32-stage dispersion engine activates. Sweep **Stiffness** between `25%` and `75%` to move from realistic concert-grand stretch to surreal crystal overtones, and add subtle **Sympathetic** (`−36` to `−26 dB`, **`Octaves`**) for a sustain-pedal halo.
4. **Expressive wind lead or ambient breath pad.** Load **Lead > Breath Flute** (`Tube (jet)`, `Noise −30 dB`) or **Clarinet-ish** (`Tube (reed)`). Raise **Glide** (`80–250 ms`) and **Voices** (`1` for solo woodwind, `4` for chords), automate **Pressure** (`30–80%`) for dynamic swells, and gently push **Hardness** (`25–65%`) to bring out overblown upper harmonics on held notes.

## If it does not sound right
- **I do not hear any sound at all:** Filament runs only in **421Thalamus** (the desktop app). Turn on **View > Play Through 421Thalamus**. On **`Bow`**, **`Breath`**, and **`Tube`** patches, make sure **Pressure** (and **Bow speed** for **`Bow`**) is not at `0%`.
- **Turning `Stiffness` changes nothing on `String` (or on `Stiff Piano String` / `Steel Harp` / `Glass Bow`):** the 32-stage dispersion chain only engages when **Model** is set to **`Stiff string`**. Those presets ship with **Model** set to **`String`** — simply switch **Model** to **`Stiff string`** to hear their stiffness values immediately.
- **Adding Filament in an audio track's FX chain passes the sound through unchanged:** Filament is currently wired in 421Thalamus as a native instrument (including monitored live input when **Mode** is **`Effect`** or **Exciter** is **`Audio`**), while FX-slot hosting (`fila` in a track's effect rack) is still pending engine registration. For an audio-track string/comb resonator right now, use [Comb and Resonator](comb.md) or [Prism](prism.md).
- **`Tube (reed)` or `Tube (jet)` ignores `Stiffness`, `Length`, `Tension mod`, `Sympathetic`, `Strike`, `Pick-up`, and `Width`:** those controls belong to the string waveguide model; tubes are shaped by **Sustain**, **Brightness**, **Resonator body**, **Hardness**, **Pressure**, **Noise**, and **Voice**.
- **The sympathetic lines disappear from the display at `Sympathetic 0.0 dB`:** that is a small display quirk at exact `0.0 dB` — the sympathetic strings still sound in 421Thalamus; nudging **Sympathetic** to `−0.1 dB` (or any typical level like `−34` to `−15 dB`) keeps the visual lines visible.
- **My string sounds much quieter or thinner when I switch `Length` to `2 x`–`4 x`:** folding the strike and pick-up positions multiple times creates overlapping comb notches by design (the "impossible cable" effect). Adjust **Strike** and **Pick-up** slightly on the display to move out of a deep cancellation notch.
