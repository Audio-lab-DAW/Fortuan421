# FX: a plain-language guide

FX is Fortuan's **curve-driven transitions and sound-effects synthesizer**: **25 built-in sound kinds** across **6 colour-coded families** (**Risers**, **Downers**, **Sweeps**, **Lasers**, **Impacts**, and **Percussion**), plus a **Multi** keyboard mode that puts 12 essential transitions on one octave. Every sound is shaped by two live draggable curves (**pitch/filter** and **amp**), **5 straightforward knobs**, and **67 ready-to-use presets**. It runs identically in both **421Thalamus** and the **web engine**, and lives under **FX & risers** in the **Instruments** browser.

*(For sci-fi alien lasers and talking transmissions, see [Proxima Centauri](proxima-centauri.md); for black-hole booms, chirps, and drones, see [Quasar](quasar.md); for rhythmic noise gates and chops, see [Fractal](fractal.md).)*

(Source of every sound kind, category, curve default, knob range, Multi key map, engine detail, and preset below: `PRESETS.sfx`, `SFC`, `SFK2`, `SFXN`, `SFP2`, `SFL2`, `sfCurve`, `sfLen`, `sfxPlay`, `sfDraw`, `sfxDev`, `PS2_FX`, `PS2_LEVELS`, and `IVT.reg.sfx2` in `index.html`, plus `al::inst::Sfx` in `native/instruments/sfx.cpp` and `SpaceRoom` in `native/instruments/space.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a family and sound kind on the left.** Click one of the 6 category tabs (**Risers**, **Downers**, **Sweeps**, **Lasers**, **Impacts**, **Percussion**) and choose any sound button — each button shows a tiny preview of its pitch/filter and volume curves and plays a quick `C4` preview when clicked.
2. **Draw long notes for risers and sweeps, short hits for impacts and lasers.** Eight "note-length" kinds (`Noise riser`, `Saw uplifter`, `Tension`, `Downlifter`, `Saw dive`, `Reverse crash`, `Filter sweep`, `Vowel sweep`) automatically stretch to match the exact length of your MIDI note (`1`, `4`, `8`, or `16` bars). The other 17 kinds have built-in one-shot durations that you scale with **`Length`**.
3. **Bend the sound on the live canvas.** Drag the **3 coloured dots** to reshape the pitch or filter sweep, and the **3 white dots** to reshape the loudness envelope — turn a smooth riser into a late-blooming drop build, or flip a falling laser into an upward zap. Double-click the canvas at any time to reset both curves.
4. **Use `Multi` when you want a whole song's transitions on one track.** Click **`Multi`** at the end of the category row so every key from `C` to `B` plays a different transition (`C` riser, `D` downlifter, `E` impact, `F` zap, `G` reverse crash, `B` sub boom, and more).

## The 6 families and all 25 sound kinds

### Risers (sky blue)
- **`Noise riser`** *(note length)* — Band-pass white noise (`250 Hz` → `12 kHz`) climbing smoothly over your held note, supported by a subtle filtered saw layer rising two octaves (`1×` → `4×` played note).
- **`Saw uplifter`** *(note length)* — Three-voice detuned sawtooth unison (`−14 / 0 / +14 ct`) climbing three octaves (`0.5×` → `4×` played note) through a resonant low-pass filter.
- **`Tension`** *(note length)* — High-pass white noise sweeping downward from `4 kHz` to `200 Hz` (thin and airy at first, rushing full-body by the end) with built-in tremolo wobble.
- **`Whoosh`** *(fixed `1.2 s`)* — Arching band-pass noise swell (`300 Hz` → `6 kHz` → `300 Hz`) that rises into the middle and vanishes smoothly.

### Downers (violet)
- **`Downlifter`** *(note length)* — Band-pass white noise sweeping smoothly down from `12 kHz` to `250 Hz` over the held note.
- **`Saw dive`** *(note length)* — Three-voice detuned saw unison diving four octaves (`4×` → `0.25×` played note) through a resonant low-pass filter.
- **`Reverse crash`** *(note length)* — Late-blooming high-pass noise swell (`9 kHz` → `2.5 kHz`) that stays quiet and rushes sharply to a peak right at the note's end, like a reversed cymbal.

### Sweeps (green)
- **`Filter sweep`** *(note length)* — Narrow, high-resonance band-pass white noise sweeping evenly from `200 Hz` to `12 kHz`.
- **`Vowel sweep`** *(note length)* — Sawtooth held at your played pitch through a resonant vocal band-pass filter arching from `300 Hz` up to `3.2 kHz` and back.
- **`Wind`** *(fixed `3.0 s`)* — Resonant band-pass noise drifting between `300 Hz` and `2.5 kHz` with gentle built-in gusting wobble.

### Lasers (pink)
- **`Laser zap`** *(fixed `0.4 s`)* — Sawtooth plunging four octaves (`8×` → `0.5×` played note) through a resonant low-pass filter.
- **`Pew`** *(fixed `0.25 s`)* — Snappy retro square wave dropping from `12×` down to `1×` played note.
- **`FM laser`** *(fixed `0.7 s`)* — Metallic two-sine FM pair (`1.5×` ratio) falling from `10×` to `1×` played note with built-in wobble.
- **`Blaster`** *(fixed `0.5 s`)* — Aggressive clangorous FM pair (`3.01×` ratio) diving five octaves (`16×` → `0.5×` played note) layered with a decaying low-pass noise blast.
- **`Bubble`** *(fixed `0.18 s`)* — Short sine pop sweeping upward (`1×` → `6×` played note) with a quick dip at the tail.

### Impacts (orange)
- **`Impact`** *(fixed `1.4 s`)* — Punchy sine body dropping from `170 Hz` to `42 Hz` layered with a decaying low-pass noise splash.
- **`Sub boom`** *(fixed `2.4 s`)* — Deep, sustained sine drop from `90 Hz` down to `30 Hz` for cinematic drops.
- **`Slam`** *(fixed `1.6 s`)* — Heavy low-pass noise crash (`9 kHz` → `120 Hz`) backed by a falling `70 → 30 Hz` sine sub.
- **`Thud`** *(fixed `0.6 s`)* — Short, weighty triangle drop (`120 Hz` → `45 Hz`) topped with a sharp `25 ms` attack click.

### Percussion (gold)
- **`Tom drop`** *(fixed `0.55 s`)* — Pitched sine tom falling two octaves (`2×` → `0.5×` played note) with a crisp attack click.
- **`Snap`** *(fixed `0.22 s`)* — Tight band-pass noise snap (`3.5 kHz` → `1.2 kHz`).
- **`Shaker`** *(fixed `0.14 s`)* — Short high-pass noise pulse (`5–7 kHz`) with an arching envelope.
- **`Rim`** *(fixed `0.07 s`)* — Ultra-tight pitched triangle knock (`2.2×` → `1.6×` played note) with a bright attack click.
- **`Metal hit`** *(fixed `0.8 s`)* — Inharmonic FM clang (`1.414×` ratio) around `2×` played note — stretch with **`Length`** for long breakdown bells.
- **`Cowbell`** *(fixed `0.4 s`)* — Classic dual-square metallic bell (`2×` and `2.96×` played note) through an `800 Hz` band-pass filter.

## `Multi` mode (one key per transition)

Click **`Multi`** (or load **`Sets > By note, a different effect on each key`**) to put 12 transitions across every octave of your keyboard or Piano Roll. Pitched sounds (`Saw uplifter`, `Saw dive`, `Laser zap`, `FM laser`, `Pew`, and the saw layer inside `Noise riser`) still shift pitch according to which octave you play:

| Key | Sound | Timing |
|---|---|---|
| **C** | `Noise riser` | Held note length |
| **C#** | `Saw uplifter` | Held note length |
| **D** | `Downlifter` | Held note length |
| **D#** | `Saw dive` | Held note length |
| **E** | `Impact` | Fixed `1.4 s × Length` |
| **F** | `Laser zap` | Fixed `0.4 s × Length` |
| **F#** | `FM laser` | Fixed `0.7 s × Length` |
| **G** | `Reverse crash` | Held note length |
| **G#** | `Pew` | Fixed `0.25 s × Length` |
| **A** | `Filter sweep` | Held note length |
| **A#** | `Snap` | Fixed `0.22 s × Length` |
| **B** | `Sub boom` | Fixed `2.4 s × Length` |

*(In `Multi` mode, custom curve edits are ignored so every key plays its own shape cleanly. Fortuan's **Build-up** tool and the Assistant's FX track also use `Multi` mode by default.)*

## Shaping curves on the live canvas

- **Coloured glowing curve (`Pitch / filter`):** sets how pitch (oscillator and FM sounds) or filter frequency (noise and vowel sounds) moves from start (`left`) to end (`right`).
- **White shaded curve (`Level` / `amp`):** sets how volume rises and falls over the hit (it always fades cleanly to silence at the very end so there is no click).
- **6 draggable dots:** each curve has a **start dot** (`left`), a **dashed middle bend dot** (moves both horizontally and vertically to curve the acceleration or bow it upward/downward), and an **end dot** (`right`). Hover any dot to see its exact percentage readout. Releasing a drag auditions a `C4` test note immediately.
- **Click empty space:** plays a `C4` test note (outside `Multi` mode) and animates the live playhead, glowing curve beads, and spark trail.
- **Double-click the canvas:** resets both curves to the current sound kind's default shape. Switching to another sound kind on the left also resets custom curves while keeping your 5 knobs where they are.

## Controls

*(Click the **sliders** button in FX's title bar to hide or show the 5 knobs when you only need the kind picker and curve canvas.)*

- **`Tone`** (`0%` to `100%`, default `60%`): overall brightness and bite. On noise kinds it opens the top sweep frequency (`0.5×` to `1.5×`, or shifts the low arrival frequency on **`Tension`** and **`Reverse crash`**); on pitched and vowel kinds it opens the filter cutoff; on FM kinds (**`FM laser`**, **`Blaster`**, **`Metal hit`**) it increases harmonic intensity; and it brightens the noise and saw layers. *(Pure unfiltered sine kinds — **`Bubble`** and **`Sub boom`** — have no filter for `Tone` to move.)*
- **`Length`** (`0.25×` to `4.0×`, default `1.0×`): time multiplier for every sound. Turn up to stretch short one-shots into long cinematic falls (`Laser zap` at `3×` becomes `1.2 s`, `Sub boom` at `3×` becomes `7.2 s`) or down to tighten impacts into crisp mid-phrase hits. For note-length risers and downers, leave **`Length`** at `1.0×` and simply draw the MIDI note as many bars long as you want.
- **`Wobble`** (`0%` to `100%`, default `0%`): adds a rhythmic sine tremolo from `3 Hz` (gentle flutter) up to `29 Hz` (fast rave/psytrance stutter), up to `45%` depth. Kinds with built-in wobble (**`Tension`**, **`Wind`**, **`FM laser`**) keep a subtle `25%` floor even at `0%`.
- **`Space`** (`0%` to `100%`, default `40%`): sends the hit into FX's built-in stereo chorus + room reverb. Pull to `0%` for tight, dry impacts and percussion; push to `60–90%` for stadium drops and breakdown bells.
- **`Level`** (`0%` to `100%`, default `50%`): output volume of the instrument (presets adjust `Level` automatically so gentle noise sweeps and loud FM lasers sit at comparable volume).

*(Engine note: in **421Thalamus**, FX runs with **8-voice polyphony**, its own per-track stereo chorus + `~1.5 s` FDN `SpaceRoom`, and click-free `6 ms` live knob glides — even moving **`Length`** or **`Space`** while a long riser or boom is sounding takes effect right away. Live-played note-length keys run `2 s × Length` and fade out over `40 ms` when you lift the key, while MIDI clip notes match their exact clip duration down to `0.15 s`. In the **web engine**, knobs are read when each note triggers and **`Space`** shares a `3 s` stereo chorus + convolver bus with Plant.)*

## Built-in presets (67)

### Init (1)
- **Noise riser** *(default)* — White noise through a rising band-pass with a soft saw layer; hold a note as long as you want the build to last.

- **28 more, added 23 December 2026:** longer, shorter, darker, brighter and wobbling versions across all six families, for example a sixteen bar riser, a quick dry whoosh, a deep slow dive, a long cinematic impact and a low tom drop in a room. They sit in the same groups in the preset menu.

### Risers (5)
- **Psy noise riser, even rise** — Even linear rise up to about `8 kHz` (`Tone 30%`, `Space 30%`); classic psytrance 8-bar build.
- **Bright riser, wobble, late rise** — Bright noise riser (`Tone 85%`) with fast `90%` **`Wobble`** that stays low and surges sharply in the final bars.
- **Saw uplifter** — Detuned unison saw rising across the held note through a resonant low-pass filter.
- **Tension** — Opening high-pass noise with built-in wobble for suspenseful builds.
- **Whoosh** — Short `1.2 s` noise swell rising and fading away smoothly.

### Downers (3)
- **Downlifter** — Falling band-pass noise over the held note for smooth drop exits.
- **Saw dive** — Detuned unison saw plunging four octaves over the held note (great held 1 bar into long reverb).
- **Reverse crash** — Backwards-cymbal noise rush peaking right on the note's end.

### Sweeps (5)
- **Filter sweep** — High-resonance noise sweep from low to high.
- **Vowel sweep** — Pitched saw through an opening-and-closing vocal filter.
- **Talking vowel, wobbling** — Bright (`Tone 70%`) vowel sweep with `50%` **`Wobble`** for psytrance and dubstep fills.
- **Wind** — Gusting `3 s` filtered noise wind.
- **Storm wind** — Darker (`Tone 30%`), twice as long (`Length 2×`), gusting wind (`Wobble 40%`) in a wide `60%` **`Space`**.

### Lasers (9)
- **Laser zap** — Fast four-octave falling saw zap (`0.4 s`).
- **Psy zap, short and dry** — Tight (`Length 0.5×`), bright (`Tone 75%`), dry (`Space 15%`) full-on psytrance zap.
- **Long laser fall** — Slowed-down (`Length 3×`) falling laser in a `55%` room for phrase transitions.
- **Pew** — Snappy retro `0.25 s` falling square pew.
- **Rising pew** — Flipped pitch curve so the square pew shoots **upward** instead of down.
- **FM laser** — Metallic falling FM laser (`0.7 s`) with built-in wobble.
- **FM laser, wobbling** — Twice as long (`Length 2×`) FM laser with strong `70%` **`Wobble`**.
- **Blaster** — Short, noisy FM sci-fi blast (`0.5 s`).
- **Bubble** — Quick `0.18 s` rising sine bubble pop.

### Impacts (8)
- **Impact** — Falling `170 → 42 Hz` sine punch layered with a noise splash.
- **Drop impact, big room** — Longer (`Length 1.5×`), brighter (`Tone 70%`) drop impact in a `70%` **`Space`**.
- **Impact, short and dry** — Tight (`Length 0.5×`, `Space 0%`) impact for mid-phrase accents.
- **Sub boom** — Long `2.4 s` sub drop (`90 → 30 Hz`).
- **Sub boom, long, in a room** — Huge `3×` (`7.2 s`) sub drop in a `60%` room for main drops.
- **Slam** — Heavy low-pass noise crash backed by a falling sub.
- **Dark slam, long room** — Ultra-dark (`Tone 5%`), `2×` longer slam swimming in a `90%` room.
- **Thud** — Tight `0.6 s` low triangle hit with an attack click.

### Percussion (7)
- **Tom drop** — Pitch-dropping sine tom with a click attack.
- **Snap** — Short band-passed noise snap (`0.22 s`).
- **Shaker** — Crisp `0.14 s` high-pass noise shaker.
- **Rim** — Tight `0.07 s` pitched triangle rim click.
- **Metal hit** — Clangorous `0.8 s` FM metal strike.
- **Metal bell, long ring** — Stretched `3×` (`2.4 s`) FM metal hit in a `50%` room for atmospheric breakdown bells.
- **Cowbell** — Classic dual-square metallic cowbell (`0.4 s`).

### Sets (1)
- **By note, a different effect on each key** — Activates **`Multi`** mode with all 12 transitions mapped across every octave (`C` to `B`).

## Three quick recipes (starting points)

1. **8-bar tension-to-drop transition on one `Multi` track.** Add **FX** and click **`Multi`**. Draw an 8-bar `C4` note (`Noise riser`) leading into your drop, layer a 2-bar `G4` note (`Reverse crash`) over the last 2 bars, then place a short `E4` (`Impact`) + `B3` (`Sub boom`) right on beat 1 of the drop and a 2-bar `D4` (`Downlifter`) right behind them. Set **`Space`** to `55–65%` so every hit blooms into the drop together.
2. **Whip-fast upward psytrance zap.** Pick **`Lasers > Laser zap`**, drag the **pink left dot** down near `0%`, drag the **pink right dot** up to `100%`, and pull the **dashed middle dot** down-right (`~70%` across, `15%` high) so it whips upward at the end. Set **`Length`** to `0.45×`, **`Tone`** to `80%`, **`Wobble`** to `35%`, and **`Space`** to `20%`, then dot `1/16` notes across `C4–C5` at the ends of bars.
3. **Hollow talking breakdown swell.** Pick **`Sweeps > Vowel sweep`** and draw a 4-bar note on your track's root note (`E2–A2`). Drag the **green middle dot** slightly right (`~65%` across, `100%` high) and pull the **white start dot** down to `15%` so the vowel swells out of silence. Set **`Tone`** to `70%`, **`Wobble`** to `45%`, and **`Space`** to `70%`.

## If it does not sound right
- **My riser stops too early or lasts too long:** note-length kinds (`Noise riser`, `Saw uplifter`, `Tension`, `Downlifter`, `Saw dive`, `Reverse crash`, `Filter sweep`, `Vowel sweep`) follow the length of the MIDI note multiplied by **`Length`**. Keep **`Length`** at `1.0×` and resize the MIDI note in the Piano Roll to match your `2`, `4`, or `8`-bar build.
- **Dragging the dots on the canvas doesn't work (and clicking the canvas is silent):** you are in **`Multi`** mode, where each key plays its own fixed curve. Pick a single sound kind from any of the 6 tabs on the left to edit curves and audition from the canvas.
- **Turning `Tone` on `Sub boom` or `Bubble` does nothing:** those two kinds use a pure unfiltered sine wave with no extra layer, so there are no upper harmonics for **`Tone`** to filter. Shape their pitch curve or **`Length`** instead, or switch to **`Impact`**, **`Slam`**, or **`Laser zap`** if you want filterable brightness.
- **Switching sound kinds wiped my custom curve:** clicking a sound kind button loads that kind's default pitch and amp curves (while keeping your 5 knobs). Use **Undo** (`⌘Z` / `Ctrl+Z`) to get your curve back, or duplicate the track when trying a second kind.
- **An `Impact` or `Blaster` noise splash feels cut short in the browser web engine:** the web engine's noise layer does not currently loop its 1-second noise buffer; turn on **421Thalamus** (desktop app) for consistent full-length noise splashes every hit.
