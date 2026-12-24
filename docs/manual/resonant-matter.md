# Resonant Matter: a plain-language guide

Resonant Matter is a **physical modal synthesizer and resonator** built from the real vibrating frequencies (**modes**) of struck, plucked, or bowed objects — wood bars, bronze plates, church bells, singing glass bowls, drum skins, open tubes, or your own custom overtone ratios. Unlike a sample player, every strike position, listening position, velocity, material, and **Bloom** swell is calculated live from up to **64 ringing resonators per voice**. It has **zero latency**, runs in **421Thalamus** (the Fortuan desktop app's native engine), and lives under **Physical** in both the **Instruments** browser (short mixer name: **`ResMattr`**; Command Palette: **`Add a Resonant Matter track (the physical instrument)`**) and the **Effects** browser / **`＋ Add effect`** menu (short mixer name: **`ResMatr`**; Command Palette: **`Add Resonant Matter to the selected track`**).

*(For a lighter 7-body struck modal instrument, see [Percussion](percussion.md); for a dual modal-plus-waveguide modelling synth, see [Monolith](monolith.md); for mass-spring drum skins, metal sheets, and rattling snare wires/chains, see [Lattice](lattice.md); for waveguide strings, sympathetic sitars, and reed/flute tubes, see [Filament](filament.md); for dispersive laser chirps and all-pass smears, see [Prism](prism.md); for simple delay-line tuned comb and chord resonances, see [Comb and Resonator](comb.md).)*

(Source of every name, range, default, and preset below: `PHYK`, `PHYM`, `PHYMT`, `PHYMR`, `PHYPRESETS.rmat`, `phyRmatPaint`, `phiPanel`, `phiReg`, `phyReg`, `ivtReg('phi_rmat')`, and `PRZDEF.rmat` in `index.html`, `docs/physical-devices.md` sections 0 and 2, `docs/physical-dsp.md` section 2, `docs/physical-presets.json`, and `al::inst::ResonantMatter` in `native/instruments/rmat.cpp` + `native/instruments/phy_kit.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Start on an instrument track and pick a material.** Adding Resonant Matter from **Instruments > Physical** loads **Init > Default** — a free steel-like **`Bar`** (`32 modes`, `Material 50%`, `Decay 1.50 s`, `Mallet` at `Hardness 50%`, `Strike 36%`, `Pick-up 50%`, `Width 50%`). Open **Preset** for **14 built-in instrument presets** (**`Default`** + **13 more in groups by kind of sound** covering marimbas, bells, glass harps, gongs, drums, and metallic psy ticks), or press and hold the **Preview** play button next to the preset menu to hear middle C ring out.
2. **Follow the physical chain:** **`Exciter`** (`Mallet`, `Pluck`, `Bow`, or `Audio` input, optionally mixed with `Noise`) → **`Modal body`** (up to `64` tuned resonators shaped by `Shape`, `Modes`, `Size`, `Material`, `Decay`, `Inharmonic`, `Mute`, `Brightness`, `Strike`, and nonlinear **`Bloom`** energy flow) → **two stereo `Pick-ups`** (`Pick-up` and `Width`) → DC blocker & safety soft limiter → **`Output`** (with `Mix` in Effect mode).
3. **Move between the two tabs (Instrument panel):**
   - **Sound** ("What it is and how it rings"): **Body**, **Ring**, **Touch**, and (when **Shape** is **`Free`**) **Ratios**.
   - **Playing** ("How it is played, the voices and the output"): **Exciter**, **Where**, **Voice**, **Output** (including the one-click **Render** button), and (when **Mode** is **`Effect`**) **Effect pitch**.
   - *(In an FX slot, the same sections appear side by side as collapsible columns — click any section heading to fold or open it.)*
4. **Read and drag directly on the display:**
   - The screen draws the chosen **Shape** (bar/tube rectangle, square plate grid, church bell, glass bowl, or circular drum skin) with glowing **mode lines** that pulse and shimmer live as 421Thalamus reports up to 48 mode levels.
   - When **Bloom** is above `0%`, up to **8 amber dots** rise along the bottom to show energy flowing upward into higher overtones.
   - Top readouts show **`<Shape> · <N> modes`** on the left and **`Decay`** on the right.
   - On the instrument display, drag the **top gold handle** left/right to move **Strike**, the **bottom amber handle** left/right to move **Pick-up**, and the **right white handle** left/right to scale **Size**.
5. **Turn any patch into a one-shot audio clip:** click **Render** in the **Output** box (or run **`Resonant Matter: render middle C to a new audio track`** from the Command Palette). 421Thalamus renders middle C, trims silence below `−90 dB`, and places the clip on a new audio track right underneath.

Tips:
- **Real-world ring & hand damping:** struck and plucked notes keep ringing after you lift the key, just like a real bar or bell; bowed notes lift the bow on note-off and then ring down by **Decay**. Pressing harder on a held key or pad sends aftertouch directly into **Mute** in 421Thalamus (hand-damping the ring), while Fortuan's pad-pressure modulator defaults to **Bow pressure** (in `Bow` mode) or **Brightness** otherwise.
- **Volume stays steady as you explore:** moving **Strike** or **Pick-up** changes the overtone mix dramatically without sudden level jumps (the engine normalises pick-up energy automatically and finishes with a transparent soft limiter).

## What each control does, in sound terms

### Preset menu & Preview (top of device)
- **Preset**: **48 instrument presets** (**Init > Default** + **47 more in groups by kind of sound** listed below), or **24 effect presets** (listed below).
- **Preview** (`▶` button on the instrument preset bar): press and hold to play middle C (`C3`) in 421Thalamus for at least `0.35 s`; release to let the object ring out naturally.

### `Sound` tab — `Body`
- **Shape** (`Bar`, `Plate`, `Bell`, `Glass bowl`, `Membrane`, `Tube`, `Free`; default **`Bar`**): chooses the physical object and its natural overtone series:
  - **`Bar`**: free-free beam (`1 : 2.757 : 5.404 : 8.933 : 13.344 ...`) — xylophones, vibraphones, kalimbas, metal bars, wood blocks.
  - **`Plate`**: simply supported square plate (`1 : 2.5 : 2.5 : 4 : 5 : 5 : 6.5 ...`) — gongs, ride cymbals, gamelan, metallic sheets.
  - **`Bell`**: tuned church-bell series (`0.5` hum, `1` prime, `1.2` minor tierce, `1.5` quint, `2` nominal, `2.5, 2.667, 3, 4 ...`) — rich minor-tinted bell chords.
  - **`Glass bowl`**: singing wine-glass ring ratios in slightly detuned beating pairs (`+0.15%` per pair) — eerie bowed glass harps and crystal plucks.
  - **`Membrane`**: circular drum skin (`1 : 1.593 : 2.136 : 2.295 : 2.653 : 2.917 ...`) — toms, timpani, hand drums.
  - **`Tube`**: open-open air column (`1 : 2 : 3 : 4 ...`, purely harmonic) — organ-like pipes, tuned steel pans, clean chime tones.
  - **`Free`**: unlocks the **Ratios** section (`Ratio 1`–`Ratio 8`) so you can dial in any custom tuning (for example, `1 : 4 : 10 : 16` for a rosewood marimba).
- **Modes** (`4 to 64`, integer, default `32`): how many ringing tones the object has. Fewer modes (`4–12`) sound pure, woody, and light on CPU; more modes (`24–64`) build dense metallic shimmer and gong wash. Any mode above `0.45 × sample rate` is dropped automatically so nothing aliases.
- **Size** (`0.25 x to 4.00 x`, logarithmic, default `1.00 x`): scales every tone's frequency together — `2.00 x` shifts everything one octave up (smaller object), `0.50 x` one octave down (larger object). Also draggable via the right-hand white display handle.
- **Material** (`0 to 100%`, default `50%`): controls how much faster high overtones die compared to the lowest tone:
  - **`0–25%`** (wood, skin): high frequencies fade almost immediately, leaving a warm, thumpy fundamental.
  - **`40–70%`** (bronze, aluminium, steel): balanced metallic ring.
  - **`80–100%`** (glass, crystal): upper overtones ring almost as long as the fundamental.

### `Sound` tab — `Ring`
- **Decay** (`5 ms to 20.0 s`, logarithmic, default `1.50 s`): how long the lowest mode rings (`T60`). Short values (`50–250 ms`) make dry wood blocks, ticks, and percussion; long values (`4–12 s`) make bells, glass harps, and gongs.
- **Inharmonic** (`0 to 100%`, default `0%`): stretches all mode ratios above mode 1 further apart (`0%` keeps the shape's true physical ratios). Small values (`8–25%`) add lively kalimba or bronze detuning; high values (`40–100%`) push bars and plates into alien metallic territory.
- **Bloom** (`0 to 100%`, default `0%`): models the nonlinear swell of a real gong or cymbal. On a hard hit, energy flows smoothly upward from lower modes into higher neighbours so the shimmer **blooms after the strike** while soft hits stay calm and focused. Energy is strictly conserved, so **Bloom** never runs away or clips out of control.

### `Sound` tab — `Touch`
- **Mute** (`0 to 100%`, default `0%`): lays a virtual hand on the object, shortening every mode's decay down to roughly `11 ms` at `100%`. Great for automating palm-muted marimba/vibraphone phrasing or live choking.
- **Brightness** (`0 to 100%`, default `50%`): tilts the loudness balance across modes from `−6 dB/octave` at `0%` (dark, hollow) to `+6 dB/octave` at `100%` (crisp, airy, metallic).

### `Sound` tab — `Ratios` *(visible when `Shape` is `Free`)*
- **Ratio 1** to **Ratio 8** (`0.50 x to 16.00 x`, defaults `1.00 x` through `8.00 x`): sets the exact frequency multiples of modes 1 to 8 relative to the played note. When **Modes** is above `8`, the 8-ratio pattern repeats one octave higher for each next group of 8 modes.

### `Playing` tab — `Exciter`
- **Exciter** (`Mallet`, `Pluck`, `Bow`, `Audio`; default **`Mallet`** for Instrument, **`Audio`** for Effect): chooses what sets the object vibrating:
  - **`Mallet`**: a clean raised-cosine strike whose width tightens from `8 ms` (soft felt) down to `0.16 ms` (hard metal) as **Hardness** rises. Scaled to constant energy so a soft mallet sounds darker, never quieter.
  - **`Pluck`**: a `4 ms` filtered noise burst shaped by a strike-position comb — crisp, glassy, harp-like attacks.
  - **`Bow`**: continuous stick-slip friction against the body while a note is held, allowing slow swells and singing glass or bowed-metal drones.
  - **`Audio`**: uses incoming audio as the exciter (for ringing drums or vocals through a physical body).
- **Hardness** (`0 to 100%`, default `50%`): sets how sharp and bright `Mallet` and `Pluck` attacks are (soft felt to hard stick/plectrum).
- **Bow pressure** (`0 to 100%`, default `50%`): how firmly the bow presses into the body (`Bow` exciter only). Too little yields a quiet whistle; higher values dig in with gritty harmonic bite.
- **Bow speed** (`0 to 100%`, default `50%`): how fast the bow moves (`Bow` exciter only), shifting swell speed and sustained intensity.
- **Noise** (`off` / `−90 dB` to `0.0 dB`, default **`off`**): mixes white scrape or breath noise into the exciter while a note is held (`−90 dB` is completely off). Useful for gritty bow rosin, brushed metal, or airy percussion hits.

### `Playing` tab — `Where`
- **Strike** (`0 to 100%`, default `36%`): where along the body the hit, pluck, or bow touches. Any mode with a still point (node) at that spot drops out — moving **Strike** acts like an acoustic tone control. *(The `36%` default avoids a free bar's first nodes near `22.4%` and `77.6%`, which would silence the fundamental.)* Also draggable via the top gold display handle.
- **Pick-up** (`0 to 100%`, default `50%`): where along the body you listen. Moving it shifts the balance between warm fundamental and hollow/metallic overtones without changing overall volume. Also draggable via the bottom amber display handle.
- **Width** (`0 to 100%`, default `50%`): separates the left and right pick-ups around **Pick-up** (up to `±20%` of the body length, plus opposite angles on `Membrane`) for organic stereo imaging. Set to **`0%`** for focused mono bars or percussion.

### `Playing` tab — `Voice`
- **Voices** (`1 to 8`, integer, default `4`): how many notes can ring at the same time. When you exceed the limit, the oldest voice fades smoothly over `3 ms` with no click. Lowering **Voices** (`1–3`) saves CPU on dense 48- or 64-mode gong patches.
- **Level** (`-24 to +12 dB`, default `0 dB`): the output level ahead of the safety limiter. When chords or fast notes of a loud preset start to sound crushed, turn **Level** down a few dB and make it up on the track fader.
- **Glide** (`0 ms to 2000 ms`, default `0 ms`): how smoothly pitch slides from the previous note to the next note.
- **Tune** (`−36 to +36 st`, integer, default `0 st`): transposes the instrument in semitones.
- **Fine** (`−100 to +100 ct`, default `0 ct`): fine-tunes in cents (`±1` semitone).

### `Playing` tab — `Output`
- **Mix** (`0 to 100%`, default `100%`): blends the ringing body (`100%`) against the untouched dry input (`0%`) when **Mode** is **`Effect`**. The dry sound keeps its left and right.
- **Mode** (`Instrument`, `Effect`; default **`Instrument`** on instrument tracks, **`Effect`** in FX slots): switches between polyphonic MIDI-played instrument behaviour and single-voice audio-excited resonator behaviour.
- **Render** button (Instrument panel): renders middle C (`C3`) in 421Thalamus, trims below `−90 dB`, and drops the one-shot sample onto a new audio track directly below.

### `Playing` tab — `Effect pitch` *(visible when `Mode` is `Effect`)*
- **Pitch from** (`Fixed`, `Song key`, `MIDI track`; default **`Fixed`**): chooses what tunes the body in Effect mode.
  - **`Fixed`**: always **Note**.
  - **`Song key`**: the root of the song's key, in the octave of **Note**. Change the key and the body moves along.
  - **`MIDI track`**: the last note of the track picked in **Notes from**. **Glide** sets how it slides from one note to the next.
- **Notes from** (pale unless **Pitch from** is **`MIDI track`**): the track whose notes tune the body.
- **Note** (`C-1` to `G8`, default **`C3`**): the note in **`Fixed`**, and the octave in **`Song key`**. It is pale while the body follows a track.

### Built-in presets (48 instrument + 24 effect)
- **Instrument — Init (1):**
  - **Default** — `Bar`, `32 modes`, `Material 50%`, `Decay 1.50 s`, `Mallet` (`Hardness 50%`, `Strike 36%`). Clean, bright steel-like bar.
- **Instrument — the other 13, in the groups Mallets, Pad, Bell, Percussion, Psytrance, Pluck:**
  - **Marimba** — `Free` (`4 modes`, ratios `1 : 4 : 10 : 16`), `Material 12%`, `Decay 900 ms`, `Brightness 40%`, `Mallet` (`Hardness 55%`, `Strike 25%`, `Pick-up 60%`). Warm, woody rosewood bars with short decay.
  - **Vibraphone** — `Bar`, `6 modes`, `Material 65%`, `Decay 4.5 s`, `Brightness 45%`, `Mallet` (`Hardness 40%`). Long, smooth aluminium ring with light metallic shimmer.
  - **Kalimba** — `Bar`, `6 modes`, `Material 45%`, `Decay 1.8 s`, `Inharmonic 20%`, `Brightness 60%`, `Mallet` (`Hardness 70%`, `Strike 33%`). Snappy thumb-piano tines with mild inharmonic bite.
  - **Glass Harp** — `Glass bowl`, `16 modes`, `Material 100%`, `Decay 6.0 s`, `Brightness 40%`, `Bow` (`Pressure 35%`, `Speed 40%`, `Strike 10%`). Slow-swelling bowed wine glass with shimmering beating pairs.
  - **Church Bell** — `Bell`, `24 modes`, `Material 55%`, `Decay 9.0 s`, `Brightness 55%`, `Mallet` (`Hardness 65%`, `Strike 15%`). Full hum, prime, minor tierce, quint, and nominal bell ring.
  - **Gamelan** — `Plate`, `16 modes`, `Material 60%`, `Decay 5.0 s`, `Inharmonic 15%`, `Bloom 15%`, `Mallet` (`Hardness 60%`). Small bronze plate with gentle post-hit shimmer.
  - **Gong Bloom** — `Plate`, `48 modes`, `Material 75%`, `Decay 10.0 s`, `Inharmonic 25%`, `Bloom 80%`, `Mallet` (`Hardness 40%`). Soft hits stay deep; hard hits swell dramatically into bright cymbal/gong wash.
  - **Ride Swell** — `Plate`, `48 modes`, `Size 2.20 x`, `Material 85%`, `Decay 6.0 s`, `Bloom 100%`, `Brightness 75%`, `Mallet` (`Hardness 85%`). High, bright, full-bloom cymbal wash.
  - **Steel Drum** — `Tube`, `8 modes`, `Material 40%`, `Decay 1.4 s`, `Inharmonic 8%`, `Brightness 55%`, `Mallet` (`Hardness 60%`). Near-harmonic Caribbean pan with gentle beating.
  - **Wood Block** — `Bar`, `6 modes`, `Size 2.00 x`, `Material 0%`, `Decay 120 ms`, `Mallet` (`Hardness 90%`). Crisp, dry, high-pitched wooden knock.
  - **Tuned Tom** — `Membrane`, `12 modes`, `Material 20%`, `Decay 800 ms`, `Mallet` (`Hardness 80%`, `Strike 30%`). Resonant pitched drum skin struck off-centre.
  - **Psy Metal Tick** — `Plate`, `16 modes`, `Size 3.50 x`, `Material 80%`, `Decay 200 ms`, `Inharmonic 40%`, `Brightness 75%`, `Mallet` (`Hardness 100%`). Razor-sharp metallic tick for psytrance and techno percussion.
  - **Crystal Pluck** — `Glass bowl`, `12 modes`, `Material 100%`, `Decay 3.0 s`, `Brightness 70%`, `Pluck` (`Hardness 80%`). Sparkling plucked glass chimes.
- **34 more, added 23 December 2026:** **Mallets**: Xylophone, Glockenspiel, Soft felt vibes, Handpan, Log drum, Buzzing balafon; **Bell**: Tubular bells, Small bell tree, Singing bowl, struck; **Keys**: Celesta, Electric tine piano, Plucked metal keys; **Pluck**: Harp, Koto bar, Palm muted pluck; **Bass**: Plucked tube bass, Skin thump bass; **Pad**: Bowed bar, Bowed plate drone, Bowed bell choir; **Organ**: Bowed pipe organ; **Strings**: Bowed string; **Lead**: Blown bottle, Bowed glass lead, gliding; **Percussion**: Timpani, Bongo, Trash can lid, Thin metal sheet crash, Anvil, Cowbell, Rim click; **FX**: Alien metal; **Texture**: Wind through a bell, Scraped plate.
- **Effect (24).** Every one plays about as loud as the dry sound.
  - **Default** — `Bar`, `32 modes`, `Exciter: Audio`, `Mode: Effect`, `Mix 100%`. Rings incoming audio through a plain steel bar.
  - **Drum Loop to Bell** — `Bell`, `24 modes`, `Material 55%`, `Decay 5.0 s`, `Brightness 55%`, `Exciter: Audio`, `Mode: Effect`, `Pitch from: Song key`, `Note: C3`, `Mix 50%`. Turns percussive transients into a pitched bell tail.
  - **In the song key** (they follow the key by themselves): Drums ring in the key, A minor chord in the metal, A major chord in glass, Glass halo, Low drone, root and fifth.
  - **Drums**: Snare through a pipe, A skin under the kick, Hats on a metal sheet, A loop played on wood.
  - **Metal**: Trash can lid, Gong that blooms on loud hits, Anvil, Loose spring.
  - **Bells and glass**: Singing bowl under a pad, Voice inside a glass, Tiny bells above the hats.
  - **Tubes and skins**: Organ pipe behind a voice, Short tube, robot voice, Conga skin, Timpani behind the beat.
  - **Strange**: Alien metal, Only the ghost of the sound.

## Four quick recipes (starting points)

1. **Organic marimba or kalimba hook.** Add a Resonant Matter track and load **Mallets > Marimba** (or **Kalimba**). Drag the **Strike** handle on the display between `15%` and `45%` to move between hollow woody warmth and crisp attack, pull **Width** to `20–40%` for tight stereo focus, and automate **Mute** (`0–55%`) on short staccato notes for lifelike hand-damped phrasing.
2. **Velocity-responsive cinematic gong & cymbal swells.** Load **Percussion > Gong Bloom** (`Plate`, `48 modes`, `Bloom 80%`, `Decay 10 s`). Play one soft note (`velocity ~40`) followed by a hard accent (`velocity ~120`): the soft hit stays dark and brooding, while the hard hit blooms upward into metallic shimmer over the next second. Lower **Voices** to **`2`** if you layer rapid rolls so CPU stays low.
3. **Eerie bowed glass drone or pad.** Load **Pad > Glass Harp** (`Glass bowl`, `Bow`, `Material 100%`, `Decay 6 s`). Hold a slow minor chord — the `+0.15%` beating pairs create natural chorus without any extra effect. Add a touch of **Noise** (`−45` to `−30 dB`) for realistic bow rosin, raise **Glide** (`150–400 ms`) for ghostly pitch slides, and press into held pads or keys to swell **Bow pressure**.
4. **Custom psytrance metallic percussion one-shots.** Load **Psytrance > Psy Metal Tick** (`Plate`, `Size 3.50 x`, `Decay 200 ms`, `Inharmonic 40%`). Sweep **Size** (`2.0–4.0 x`), **Inharmonic** (`20–75%`), and **Strike** until a single hit snaps cleanly in your groove, then click **Render** in the **Output** box to print the one-shot straight onto an audio track for slicing, reversing, or layering into a drum kit.

## If it does not sound right
- **I do not hear any sound at all:** make sure **Mute** is not at `100%`, and as an effect that **Mix** is not at `0%`.
- **The effect does nothing in an older song:** until version 1.853 Resonant Matter as an effect let the sound through. A song saved then opens with **Mix** at `0%`, so that it sounds as it did. Turn **Mix** up to hear it.
- **The lowest note seems missing when I drag `Strike` near `22%` or `78%` on `Bar`:** that is real physics — a free-free bar has its fundamental's still points (nodes) at `22.4%` and `77.6%`, so hitting there cannot excite mode 1. Move **Strike** toward **`33–50%`** (or near **`0–10%`**) to bring the fundamental straight back.
- **Turning `Bow pressure` or `Bow speed` changes nothing:** those two controls only act when **Exciter** is set to **`Bow`**.
- **Turning `Ratio 1`–`Ratio 8` is hidden or does nothing:** the custom **Ratios** section applies only when **Shape** is set to **`Free`**.
- **My `Bloom` swell is barely audible on quiet MIDI notes:** **Bloom** is intentionally nonlinear — energy transfers upward much faster on strong hits (`P² / (P + 0.5)`). Raise your MIDI note velocities, increase **Hardness**, or choose a **Shape** with more **Modes** (`32–48`) and higher **Material** (`70–95%`).
- **A `Glass Harp` or `Gong Bloom` chord uses noticeably more CPU:** CPU scales with **`Voices × Modes`**. Keep **Modes** between `6` and `24` for chords, or drop **Voices** to **`2–4`** on `48–64`-mode patches.
