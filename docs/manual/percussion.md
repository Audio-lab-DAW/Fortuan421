# Percussion: a plain-language guide

Percussion is Fortuan's **modal physical-modelling instrument** for struck bars, marimbas, bells, handpans, tuned drums, wood blocks, plucked strings, and snappy psytrance blips and pings. Instead of playing static recordings, every note strikes a virtual **resonating body** — choosing from **7 physical shapes** (**`Beam`**, **`Marimba`**, **`String`**, **`Membrane`**, **`Plate`**, **`Pipe`**, and **`Tube`**) — and rings **6 to 9 tuned overtone modes** shaped by where you hit it (**`Hit point`**), how hard the striker is (**`Mallet`**), whether the body behaves like soft wood or ringing metal (**`Material`**), and a short band-passed strike transient (**`Noise`**). It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Drums & percussion** in the **Instruments** browser.

*(For a deeper 64-mode physical synthesizer and audio resonator with bowing, nonlinear gong bloom, and stereo pick-ups in 421Thalamus, see [Resonant Matter](resonant-matter.md); for a 16-pad drum machine and beat slicer, see [Drum kit](drum-kit.md); for acoustic waveguide strings and tubes, see [Filament](filament.md); for shaping punch, reverb, or rhythmic delay after Percussion, see [Drum Bus](drum-bus.md), [Space reverb](space-reverb.md), and [Echo delay](echo-delay.md).)*

(Source of every name, range, default, body ratio table, canvas gesture, engine detail, and preset below: `PCT`, `PCN`, `PCP`, `PCL`, `PCPRE`, `percParams`, `percModes`, `percPlay`, `PRESETS.perc`, `percDev`, `drawIV` (`k==='perc'`), `fxin` pointer/click handlers, `PC` / `PCOLD` / `PS2_LEVELS().perc`, `IVT.reg.perc`, and `PRZDEF.perc` in `index.html`, plus `al::inst::Percussion` in `native/instruments/perc.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Click straight on the body to hear it vibrate.** Adding Percussion loads **`Marimba`** with a live animated body picture and a hovering mallet head. Click anywhere along the body to move **`Hit point`** and strike a preview note (`C4`) — watch the bar flex or the drumhead ripple as it rings.
2. **Switch the struck body along the bottom of the picture.** The 7 buttons (`Beam`, `Marimba`, `String`, `Membrane`, `Plate`, `Pipe`, `Tube`) change the overtone spacing of the object — from harmonic harp strings and tubular bells to woody arch-cut marimbas, hollow pipes, circular drumheads, and glassy plates.
3. **Drag the mallet head to sculpt the hit.** Drag left/right on the mallet head to move **`Hit point`** (centre = hollow and woody, edge = bright and overtone-rich) and up/down to change **`Mallet`** hardness (soft felt to hard steel).
4. **Move from wood to metal with `Material` and `Decay`.** Low **`Material`** (`0–35%`) damps high overtones quickly like rosewood or drum skin; high **`Material`** (`75–100%`) lets upper harmonics ring almost as long as the fundamental like bronze, steel, or crystal.
5. **Bend the overtones with `Inharmonic` and tame the top with `Bright`.** Leave **`Inharmonic`** near `0` for clean melodies, or push it positive (`+10` to `+35`) for shimmering bells, gamelan, and sci-fi metal pings — and sweep **`Bright`** (also Percussion's default Piano Roll quick-automation lane) to open or darken phrases.

## The interactive body picture & mallet

The display shows the vibrating object in real time (shifting colour from warm amber wood at **`Material 0%`** toward cool metallic blue at **`Material 100%`**) with the mallet head hovering above it and flashing a white shock ring on every strike:

- **Body buttons (bottom of the picture):** click **`Beam`**, **`Marimba`**, **`String`**, **`Membrane`**, **`Plate`**, **`Pipe`**, or **`Tube`** to switch resonator shapes and hear an instant preview strike.
- **Drag the mallet head left / right:** moves **`Hit point`** (`3%` to `97%`) — where along the body the strike lands. Hovering over the mallet highlights it and shows `Hit point <X>% · hardness <Y>%`.
- **Drag the mallet head up / down:** adjusts **`Mallet`** hardness (`0%` to `100%`). Releasing the drag strikes a `C4` preview hit.
- **Click anywhere else on the body:** jumps **`Hit point`** straight to that position and strikes a `C4` preview hit.

## What each control does, in sound terms

### Struck body shapes (`Beam` – `Tube`)
Each button picks a real physical set of partial ratios (`6` to `9` ringing modes per note):

- **`Beam`** *(6 modes: `1, 2.76, 5.40, 8.93, 13.34, 18.64`)*: free-hanging metal bar — classic vibraphone, glockenspiel, kalimba, music box, and bright psytrance metal pings.
- **`Marimba`** *(6 modes: `1, 3.99, 9.14, 14.8, 20.3, 26.4`; default)*: arch-cut wooden bar whose second mode sits two octaves up (`~4×`) — warm, musical marimbas and snappy xylophones.
- **`String`** *(9 harmonic modes: `1, 2, 3, 4, 5, 6, 7, 8, 9`)*: pure harmonic overtone series — plucked harp and orchestral pizzicato strings.
- **`Membrane`** *(8 circular drumhead modes: `1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.16, 3.50`)*: tightly clustered circular drum skin modes — tuned toms, tabla, and rubbery off-beat percussion.
- **`Plate`** *(8 dense plate modes: `1, 1.69, 2.51, 3.27, 4.22, 4.97, 6.03, 7.20`)*: shimmering metallic plate — steel drum, handpan, gamelan, and crystalline bells.
- **`Pipe`** *(6 odd-harmonic modes: `1, 3, 5, 7, 9, 11`)*: hollow closed resonator — wood blocks, claves, deep amapiano log drums, and crisp psytrance wood blips.
- **`Tube`** *(7 harmonic modes: `1, 2, 3, 4, 5, 6, 7`)*: open resonant cylinder — church tubular bells and long singing bowls.

### Strike controls (canvas & knobs)
- **`Hit point`** (`3%` to `97%`, default `30%`, `Marimba` `28%`, on the **body picture**): sets where the mallet strikes the body (`|sin(π × mode × pos)|`).
  - Near the **centre (`50%`)**: cancels every even-numbered overtone, giving a hollow, fundamental-heavy woody pop (`Wood block`, `Clave`).
  - Near the **edge (`10–22%`)**: excites rich upper overtones for bright, ringing attacks (`Harp pluck`, `Kalimba`, `Music box`, `Tabla`).
- **`Mallet`** (`0%` to `100%`, default `45%`, `Marimba` `42%`): hardness of the beater. Soft mallets (`0–35%`) roll off upper modes and darken the strike transient for felt-wrapped warmth (`Singing bowl`, `Vibraphone`, `Log drum`); hard mallets (`75–100%`) excite all upper modes brightly and raise the strike transient's band-pass centre frequency (from `800 Hz` at `0%` up to `6.8 kHz` at `100%`).
- **`Noise`** (`0%` to `100%`, default `10%`, `Marimba` `6%`): amount and length (`4 ms` to `34 ms`) of the band-passed strike click at the start of every hit. Low values (`2–8%`) keep bells and mallets pure; higher values (`15–30%`) add realistic skin slap and stick knock (`Tom`, `Wood block`, `Tabla`).

### Body tone, decay & output (knobs)
- **`Tune`** (`−24 st` to `+24 st`, whole semitones; default `0 st`): transposes the entire instrument by up to two octaves down (for deep toms and log drums) or two octaves up (for glockenspiels, claves, music boxes, and psy blips).
- **`Decay`** (`0.05 s` to `8.0 s`, logarithmic; default `1.2 s`, `Marimba` `1.0 s`): how long the lowest (fundamental) mode rings out (`T60`). Short values (`0.10–0.45 s`) make crisp percussion, blips, and drums; long values (`2.4–5.5 s`) make vibraphones, handpans, singing bowls, and church bells.
- **`Material`** (`0%` to `100%`, default `30%`, `Marimba` `22%`): controls how fast the upper overtones fade relative to the fundamental.
  - **`0–35%` (wood / skin):** upper overtones decay much faster than the fundamental, leaving a warm, round body.
  - **`70–100%` (metal / glass):** upper overtones sustain nearly as long as the fundamental, producing shimmering bells and metallic chimes.
- **`Inharmonic`** (`−50` to `+50`, default `0`): stretches or compresses the upper modes away from the body's base ratios while keeping the fundamental pitch anchored. Negative values (`−30` to `−10`) pull overtones closer together for rubbery, bendy percussion (`Rubber perc`, `Kalimba`, `Tabla`); positive values (`+10` to `+35`) fan them wider for exotic bells, gamelan, and glassy pings (`Gamelan`, `Crystal`, `Metal ping`).
- **`Bright`** (`300 Hz` to `18 kHz`, logarithmic; default `9000 Hz`, `Marimba` `8000 Hz`): low-pass filter over both the ringing modes and the strike noise. Pull down (`3–5 kHz`) for warm lo-fi toms, log drums, and muted plucks; open wide (`12–18 kHz`) for sparkling bells and cutting percussion. Also mapped as Percussion's default quick-automation lane in the Piano Roll.
- **`Level`** (`0%` to `100%`, default `60%`): overall output level before track effects and the mixer fader.

*(Note on playing & engines: hits always ring out to their natural **`Decay`** — letting go of a key does **not** cut a note short, and MIDI velocity scales each hit's loudness. In **421Thalamus** (16-voice polyphony; a 17th hit fades out the oldest in `3 ms`), **`Tune`**, **`Decay`**, **`Material`**, **`Hit point`**, **`Mallet`**, **`Inharmonic`**, **`Bright`**, and **`Level`** glide smoothly in `~5 ms` **even on already-ringing notes**, switching body shapes crossfades ringing voices phase-continuously, and pitch bend + mod wheel are supported. In the **web engine**, parameter changes apply to the next hit.)*

## Built-in presets (23)

### Init (1)
- **Plain bar** — Neutral **`Beam`** starting point (`0 st`, `1.2 s` decay, `Material 30%`, `Hit point 30%`, `Mallet 45%`, `Noise 10%`, `Bright 9 kHz`, `C3–C5`).

### Mallets (4)
- **Marimba** *(default)* — Soft wooden **`Marimba`** bar (`1.0 s` decay, `Material 22%`, `Mallet 42%`, `C3–C6`).
- **Xylophone** — Short, hard, bright wooden **`Marimba`** bar an octave up (`+12 st`, `0.45 s` decay, `Mallet 78%`, `C4–C6`).
- **Vibraphone** — Long, soft metallic **`Beam`** (`3.6 s` decay, `Material 86%`, `Mallet 30%`, `Inharmonic −8`, `C3–C6`).
- **Glockenspiel** — High, bright steel **`Beam`** two octaves up (`+24 st`, `2.6 s` decay, `Material 96%`, `Bright 16 kHz`, `C4–C6`).

### Bells (5)
- **Tubular bell** — Long church-like **`Tube`** bell (`5.5 s` decay, `Material 95%`, `Inharmonic +22`, `C3–C5`).
- **Crystal** — High, glassy **`Plate`** bell with wide overtones (`+12 st`, `4.0 s` decay, `Material 100%`, `Inharmonic +30`, `Bright 18 kHz`, `C4–C6`).
- **Music box** — Tiny, bright plucked **`Beam`** tine two octaves up (`+24 st`, `1.2 s` decay, `Material 98%`, `Hit point 15%`, `Mallet 90%`, `C4–C6`).
- **Gamelan** — Long-ringing metallic **`Plate`** with shimmering off-key overtones (`3.0 s` decay, `Material 90%`, `Inharmonic +25`, `C3–C5`).
- **Singing bowl** — Soft-struck **`Tube`** bowl that rings long for breakdowns and intros (`4.5 s` decay, `Material 100%`, `Mallet 25%`, `Bright 6 kHz`, `C3–C4`).

### Drums (7)
- **Steel drum** — Warm Caribbean **`Plate`** steel pan (`1.6 s` decay, `Material 80%`, `Hit point 40%`, `Inharmonic +12`, `C3–C5`).
- **Handpan** — Soft metallic **`Plate`** drum with a round melodic ring (`2.4 s` decay, `Material 75%`, `Mallet 40%`, `Inharmonic +8`, `C3–C5`).
- **Tom** — Tuned **`Membrane`** tom an octave down (`−12 st`, `0.55 s` decay, `Material 28%`, `Noise 22%`, `Bright 5 kHz`, `C3–C4`).
- **Log drum** — Deep, hollow woody **`Pipe`** drum like amapiano log drums (`−12 st`, `0.40 s` decay, `Material 15%`, `Mallet 30%`, `Bright 4 kHz`, `C2–C3`).
- **Tabla** — Edge-struck tuned **`Membrane`** hand drum (`0.35 s` decay, `Hit point 15%`, `Mallet 70%`, `Noise 18%`, `Inharmonic −10`, `C3–C4`).
- **Wood block** — Short, centre-struck **`Pipe`** wood block (`+12 st`, `0.16 s` decay, `Material 8%`, `Hit point 50%`, `Mallet 85%`, `Noise 25%`, `C4–C5`).
- **Clave** — Sharp, hard, centre-struck **`Pipe`** click two octaves up (`+24 st`, `0.25 s` decay, `Material 70%`, `Hit point 50%`, `Mallet 95%`).

### Plucked (3)
- **Kalimba** — Plucked metallic **`Beam`** thumb-piano tine an octave up (`+12 st`, `0.90 s` decay, `Material 62%`, `Hit point 12%`, `Inharmonic −15`, `C3–C5`).
- **Harp pluck** — Clean harmonic **`String`** pluck (`2.2 s` decay, `Material 50%`, `Hit point 12%`, `Bright 7 kHz`, `C3–C5`).
- **Pizzicato string** — Short, muted **`String`** pluck (`0.50 s` decay, `Material 30%`, `Hit point 18%`, `Bright 5 kHz`, `C3–C5`).

### Psytrance (3)
- **Wood blip** — Tiny, razor-short high **`Pipe`** blip for psytrance grooves and fills (`+24 st`, `0.12 s` decay, `Mallet 95%`, `Bright 12 kHz`, `C4–C6`).
- **Metal ping** — Bright, stretched **`Beam`** ping for psychedelic FX hits and echoes (`+24 st`, `0.60 s` decay, `Material 100%`, `Mallet 95%`, `Inharmonic +35`, `C4–C6`).
- **Rubber perc** — Short, tightly bunched **`Membrane`** hit for off-beat full-on grooves (`+12 st`, `0.18 s` decay, `Material 35%`, `Mallet 85%`, `Inharmonic −30`, `C3–C5`).

## Three quick recipes (starting points)

1. **Hypnotic handpan / melodic afro-house groove.** Load **`Drums > Handpan`** (`Plate`, `Decay 2.4 s`, `Material 75%`) and write a syncopated minor pentatonic pattern around `C3–C5` with varied MIDI velocities (`45–95%`). Pull **`Decay`** back to `1.1–1.6 s` so busy 16ths stay tidy, drag **`Hit point`** slightly toward the centre (`35–42%`) for a warmer fundamental, and add a dotted-eighth [Echo delay](echo-delay.md) (`Mix 20%`, `Ping-pong` on) plus gentle [Space reverb](space-reverb.md).
2. **Deep amapiano log drum or tribal tom bassline.** Load **`Drums > Log drum`** (`Pipe`, `Tune −12 st`, `Decay 0.40 s`, `Bright 4 kHz`) and play octave jumps and syncopated fills on `C2–C3`. Nudge **`Material`** (`10–25%`) and **`Noise`** (`10–18%`) for wooden knock, raise **`Mallet`** (`40–55%`) if it needs more cut on small speakers, and follow Percussion with subtle [Drive](drive.md) (`Tube` or `Tape`, `Mix 25%`) or [Drum Bus](drum-bus.md) for chesty weight.
3. **Psytrance metallic pings & rhythmic wood blips.** Start from **`Psytrance > Metal ping`** (`Beam`, `+24 st`, `Inharmonic +35`) or **`Wood blip`** (`Pipe`, `+24 st`, `Decay 0.12 s`). Program sparse off-beat hits on `C4–C6`, automate **`Bright`** (`2 kHz → 16 kHz`) or **`Decay`** (`0.08 s → 0.5 s`) across an 8-bar build, and feed the track into a `3/16` ping-pong [Echo delay](echo-delay.md) or [Timeless delay](timeless-delay.md) so every tiny ping splashes across the stereo field.

## If it does not sound right
- **Where is the `Hit point` knob?** **`Hit point`** lives directly on the interactive body picture — click anywhere along the body or drag the mallet head left/right to move it (`3%` to `97%`).
- **Short MIDI notes still ring out long:** by design, Percussion acts like a real struck bar, bell, or drum — releasing a key does **not** mute a ringing hit. Lower **`Decay`** for tighter, shorter hits (or follow Percussion with [Volume Shaper](volume-shaper.md) / [Gate](gate.md) for hard rhythmic chops).
- **The sound feels hollow or thin when I click near the middle:** striking near **`Hit point 50%`** naturally cancels every even overtone (`2nd, 4th, 6th…`). Drag the mallet toward **`15–30%`** to bring the upper overtones back.
- **Chords sound clashing or out of tune:** check **`Inharmonic`** and the body shape — **`Beam`**, **`Plate`**, and **`Membrane`** have naturally non-harmonic bell/drum overtones, and non-zero **`Inharmonic`** bends them further. Switch to **`String`**, **`Tube`**, or **`Marimba`** with **`Inharmonic 0`** for clean chords.
- **Even with `Noise` at `0%` I still hear a tiny click:** the physical striker always keeps a subtle `4 ms` contact click (`0.15×`) so hits stay articulate. Soften **`Mallet`** (`0–25%`) and lower **`Bright`** (`2–4 kHz`) if you want a completely smooth, felt-mallet attack.
- **Very high notes sound duller or quieter:** modes that climb close to Nyquist (`~20 kHz`) automatically fade out cleanly to prevent digital aliasing. Lower **`Tune`** by an octave (`−12 st`) or play an octave lower on the keyboard.
- **Turning knobs while a long bell is ringing only changes the next note:** in the **web engine**, parameter edits apply to new strikes; turn on **View > Play Through 421Thalamus** in the desktop app to glide **`Tune`**, **`Decay`**, **`Material`**, **`Hit point`**, **`Mallet`**, **`Inharmonic`**, **`Bright`**, and **`Level`** live on ringing tails.
