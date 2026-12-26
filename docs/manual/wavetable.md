# Wavetable: a plain-language guide

Wavetable is Fortuan's **scanning wavetable synthesizer** for modern leads, evolving pads, growling and rolling basses, glassy bells, organs, and risers. Instead of locking an oscillator to one fixed waveform, each wavetable holds **8 smoothly morphed frames** (255 harmonics per frame, automatically band-limited across 9 pitch levels so high notes stay clean without aliasing). You pick from **12 built-in wavetables** — or import audio files and draw your own custom tables in the built-in **Wavetable editor (`Tables…`)** — then animate **Position** with a built-in **Scan LFO** and **Env scan**, stack up to **5 detuned stereo unison voices**, add a pre-filter **Sub** and **Noise**, and shape the result through a resonant **Low-pass / High-pass / Band-pass** filter. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Synths** in the **Instruments** browser.

*(For black-hole sound design that shares the same 12 wavetables, see [Quasar](quasar.md); for a classic dual-oscillator supersaw, FM, and Space synth, see [Plant](plant.md); for six-operator FM pianos, bells, and leads, see [FM6](fm6.md); for dedicated sub or psytrance bass, see [Sub](sub.md), [Psy Bass](psy-bass.md), and [Acid](acid.md); for adding extra width, grit, or space after Wavetable, see [Chorus / Flanger](chorus.md), [Drive](drive.md), [Auto Filter](auto-filter.md), and [Hall](hall.md).)*

(Source of every name, range, default, table, editor tool, and preset below: `WTN`, `WTH`/`WTF`, `wtFrame`, `wtTab`, `wtMips`, `wtPlay`, `WTP`, `WTL`, `wt0`, `WTPRE`, `PS_LEVELS`, `PRESETS.wtab`, `wtDev`, `PL2.wt_main`, `wtu*`, `pvParams`, `al-poly`, `niWtuInst`, and `PRZDEF.wtab` in `index.html`, plus `al::inst::Wavetable` in `native/instruments/wtab.cpp` and `native/instruments/wt_tables.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a wavetable, then sweep `Position`.** A fresh Wavetable loads **`Init`** on **`Basic shapes`** at **`Position 20%`** (between triangle and saw). Drag the glowing dot **left and right** on the 3D waterfall display — or turn **`Position`** — to morph continuously from frame 1 to frame 8. Drag the same dot **up and down** to sweep **`Cutoff`** at the same time while hearing a live preview note (`C3`).
2. **Animate the wave automatically.** Turn up **`Scan depth`** (and tune **`Scan rate`**) to make a sine LFO rock **Position** back and forth on every note for living pads, wobbles, and vowel leads. Or turn **`Env scan`** positive (`+`) or negative (`−`) with **`Env time`** so every note sweeps through the wavetable on attack and settles back to your base **Position** — ideal for snappy plucks, bells, sync sweeps, and risers.
3. **Thicken and widen with unison, Sub, and Noise.** Raise **`Voices`** (`1` to `5`) and adjust **`Detune`** and **`Stereo`** to turn a single waveform into a wide supersaw or swirling Reese bass. Blend in **`Sub`** (a pure sine one octave down) for solid low-end weight and **`Noise`** for air or grit.
4. **Sculpt with the Filter and Amp ADSR.** Choose **`Low-pass`**, **`High-pass`**, or **`Band-pass`**, tune **`Cutoff`** and **`Reso`**, and add **`Filter env`** so each note opens the filter brightly on attack before settling back over **`Decay`**. Set **`Sustain`** to `0%` for plucks and bells, or raise **`Attack`** and **`Release`** for lush pads.
5. **Make your own wavetables in `Tables…`.** Click **`Tables…`** to import standard wavetable files or any audio recording, copy any built-in table to tweak it, draw waveforms freehand, or sculpt the first 64 harmonics bar by bar. Custom tables save directly inside your project and are shared with [Venom](venom.md).

## The 12 built-in wavetables
Every built-in table holds 8 frames of 255 harmonics, rendered with 4-point cubic interpolation across 9 anti-aliased mipmap levels:
- **`Basic shapes`** *(default)*: classic synth toolkit moving from pure sine → triangle → soft saw → square → 25% pulse → 12.5% pulse → full bright saw → spiky harmonic wave.
- **`Analog PWM`**: pulse wave narrowing continuously from a hollow 50% square (`0%`) down to an ultra-thin 5% nasal pulse (`100%`). Sweep with **Scan depth** for classic warm PWM leads and pads.
- **`Vowels`**: eight three-formant vocal shapes sweeping through vowel colours (`Ah` → `Eh` → `Ee` → `Oh` → `Oo` and in-between shades) for talking leads and formant choirs.
- **`Filter sweep`**: a resonant low-pass filter sweep baked right into the wavetable — dark and round at `0%`, bright and singing at `100%`. Great for acid lines, rolling bass, and risers even with the main filter wide open.
- **`Digital bells`**: bright clustered overtones (multiples of `2, 3, 5, 4, 7, 6, 9, 8`) for crystalline bells, electric pianos, and FM-style chimes.
- **`Drawbar organ`**: eight 9-drawbar organ registrations building from a single flute sine (`0%`) to a full bright jazz/rock organ (`100%`).
- **`Metal`**: clangorous, dense harmonic spreads built for metallic plucks, industrial hits, and dark drones.
- **`Growl`**: shifting dual-comb spectral notches that roar and talk like modern dubstep/neuro basses when scanned by the LFO.
- **`Glass`**: narrow, airy harmonic islands climbing from pure fundamental (`0%`) to sparkling high clusters (`100%`).
- **`Strings`**: warm bowed-string saw spectra opening smoothly in brightness with subtle formant ripples.
- **`Hard sync`**: classic tearing oscillator hard-sync sweep (sync ratio sweeping from `1×` to `6.5×`).
- **`Digital edge`**: sharp bit-patterned upper harmonics for aggressive leads, arps, and icy spectral pads.
- **`★ <Your table>`**: any custom wavetables you imported or drew in **`Tables…`** appear at the bottom of the **`Table`** menu with a star prefix.

## What each control does, in sound terms

### Interactive 3D Display (left)
- **3D wavetable waterfall (left 62%)**: shows all 8 frames stacked back-to-front. The frames nearest the current position glow cyan. The thin cyan bar along the top shows the full range swept by **`Scan depth`** + **`Env scan`** around **`Position`**.
- **White/blue draggable dot (`drag: position ↔ · cutoff ↕`)**:
  - Drag **left / right** to move **`Position`** (`0%` to `100%`).
  - Drag **up / down** to move **`Cutoff`** (`60 Hz` to `18 kHz`, logarithmic).
  - Clicking the display plays a live `C3` preview note so you immediately hear the timbre. While a note plays and modulation moves the scan head, a smaller cyan dot shows the live modulated position.
- **Live waveform (top-right)**: shows the exact morphed single-cycle waveform at the current scan position.
- **`HARMONICS` bars (bottom-right)**: shows the strength of the first 28 harmonics at the current position.

### Top selectors
- **`Table`**: picks one of the 12 built-in wavetables or any custom `★` table saved in your project.
- **`Tables…`**: opens the floating **Wavetable editor** window to import, copy, draw, or edit custom wavetables.
- **`Filter`** (`Low-pass` | `High-pass` | `Band-pass`, default `Low-pass`): selects the per-voice filter shape.
- **Preset** (`‹` / menu / `›`): chooses from **48 built-in presets** across 9 categories.
- **Change…**: opens the Instrument Browser to audition or swap Wavetable for another instrument.

### Wavetable & scan modulation
- **`Position`** (`0%` to `100%`, default `20%`): base scan position across the 8 frames of the selected wavetable, smoothly crossfading between neighbouring frames.
- **`Scan depth`** (`0%` to `100%`, default `0%`): how far the per-voice sine scan LFO sweeps **`Position`** above and below its knob setting (at `100%`, sweeps `±50%`, covering the full table from the middle).
- **`Scan rate`** (`0.05 Hz` to `20 Hz`, default `0.4 Hz`): speed of the scan LFO. Only audible when **`Scan depth`** is above `0%`.
- **`Env scan`** (`−100%` to `+100%`, default `0%`): bipolar per-note scan envelope. Rises rapidly (`3 ms`) on note-on, then decays back toward your base **`Position`** over **`Env time`**.
  - Positive (`+`) values start brighter/further forward in the table and settle back down (snappy plucks, rolling bass, sync hits, sweep risers when paired with a long **`Env time`** and long **`Attack`**).
  - Negative (`−`) values jump backward on attack and glide forward — or, when **`Position`** is high (e.g. `70–100%`), drop down from bright to dark (zaps, bells, downlifters).
- **`Env time`** (`0.02 s` to `4.0 s`, default `0.5 s`): how quickly **`Env scan`** settles back to **`Position`**. Only audible when **`Env scan`** is non-zero.

### Unison & stereo
- **`Voices`** (`1` to `5`, whole steps, default `1`): number of stacked unison oscillators per note. Automatically level-compensated (`1.1 / √Voices`) so turning voices up thickens the sound without huge volume jumps, with subtle `±1 ct` natural detune jitter on each oscillator.
- **`Detune`** (`0 ct` to `60 ct`, default `12 ct`): pitch spread across the unison voices (`±Detune` cents across the stack). Small values (`5–10 ct`) add subtle chorus shimmer; wider values (`18–35 ct`) build huge supersaws and swirling Reese basses. Only heard when **`Voices`** is `2` or higher.
- **`Stereo`** (`0%` to `100%`, default `70%`): how wide the unison voices are panned left to right (`0%` = stacked mono in the centre, `100%` = full stereo spread). Keep low (`0–20%`) for club-focused bass, or push to `80–100%` for wide pads and leads. Only heard when **`Voices`** is `2` or higher.
- **`Spread position`** (`−100%` to `+100%`, default `0%`): each unison voice reads the table at its own place around **`Position`**; at `100%` the voices cover the whole table. Rings in the picture show where they stand. Needs **`Voices`** above `1`.
- **`Spread cutoff`** (`−100%` to `+100%`, default `0%`): each unison voice has its own filter around **`Cutoff`**, at `100%` three octaves down and up.
- **`Steps in key`** (`0` to `7`, default `0`) and **`Way`** (`Around` | `Up` | `Down`): the unison voices play notes of the song's key instead of the same note. `2` is every second note, so one key gives a chord.

### Filter & extra sources
- **`Cutoff`** (`60 Hz` to `18 kHz`, default `6 kHz`): filter cutoff frequency (or centre frequency in **`Band-pass`** mode). Also mapped as Wavetable's default quick-automation lane in the Piano Roll.
- **`Reso`** (`0.1` to `15`, default `1`): filter resonance. In **`Low-pass`** and **`High-pass`** modes it adds a resonant peak around **`Cutoff`** (up to `+15 dB` bite); in **`Band-pass`** mode it narrows the passed frequency band (`Q`).
- **`Filter env`** (`0%` to `100%`, default `0%`): opens **`Cutoff`** upward on every note attack by up to **`5×`** (capped at `18 kHz`) and settles back to **`Cutoff`** over `40 ms + 0.3 × Decay`. Raise for punchy bass attacks, acid squelch, and crisp plucks.
- **`Sub`** (`0%` to `100%`, default `0%`): blends in a pure sine wave **one octave below** the played note, routed **before** the filter so it glues naturally into the sound.
- **`Noise`** (`0%` to `100%`, default `0%`): blends white noise before the filter — adds breathiness to choir/string pads, crisp attack to plucks, or top-end grit to basses.

### Amp envelope & output
- **`Attack`** (`1 ms` to `4.0 s`, default `10 ms`): fade-in time of each note. Notes always finish at least `Attack + 5 ms` before releasing so quick taps on slow pads still bloom smoothly.
- **`Decay`** (`10 ms` to `4.0 s`, default `300 ms`): time from peak volume down to **`Sustain`** (also controls how quickly **`Filter env`** settles).
- **`Sustain`** (`0%` to `100%`, default `70%`): level held while you keep a key down. Pull to `0%` for percussive plucks, bells, and zaps.
- **`Release`** (`10 ms` to `6.0 s`, default `300 ms`): fade-out tail after you let go of a key.
- **`Level`** (`0%` to `100%`, default `50%`): overall output volume of Wavetable before the track's effects and mixer fader.

*(Note: in **421Thalamus**, turning continuous knobs — including `Position`, `Scan rate`, `Scan depth`, `Env scan`, `Voices`, `Detune`, `Stereo`, `Cutoff`, `Reso`, `Filter env`, `Sub`, `Noise`, `Sustain`, and `Level` — glides smoothly in ~6 ms on already-sounding notes; `Attack`, `Decay`, `Release`, and `Env time` apply to the next note. The web engine glides `Position`, `Scan rate`, `Scan depth`, `Voices`, `Detune`, `Stereo`, `Cutoff`, `Reso`, `Sub`, `Noise`, `Sustain`, and `Level` live too, and uses a zero-delay-feedback State Variable Filter whenever project **High quality** is on, matching 421Thalamus's filter character.)*

## Custom wavetables (`Tables…` editor)

Click **`Tables…`** next to the **`Table`** dropdown to open the floating **Wavetable editor**. Every custom table holds **up to 16 frames** (255 sine and cosine harmonics per frame), saves directly inside your project file, and works in both **Wavetable** (which interpolates 8 frames along it) and **Venom** (which reads all 16 frames) in both **421Thalamus** and the **web engine**:

- **Project table menu**: switches between the custom tables saved in this project.
- **`Import audio…`**: loads any audio file (`WAV`, `AIFF`, `FLAC`, `MP3`, `OGG`, up to 60 s, summed to mono):
  - **Standard wavetable files** whose sample length is an exact multiple of `256`, `512`, `1024`, or `2048` samples (up to 512 frames) are imported cleanly cycle-by-cycle (picking up to 16 evenly spaced frames).
  - **Short single-cycle clips** (`≤ 6000` samples) become a 1-frame wavetable.
  - **Any longer audio recording** (a vocal note, synth chord, brass blast, or Foley hit) is automatically sliced into **16 pitch-tracked snapshots** evenly spaced along its length.
- **`Copy current table`**: makes an editable copy of whichever built-in or custom wavetable the track is currently playing, so you can reshape a favourite built-in table freely.
- **`Use on this device`**: loads the currently edited table onto this Wavetable track and plays a `C3` preview note.
- **`Delete`**: deletes the custom table from the project (any Wavetable track using it automatically switches back to **`Basic shapes`**).
- **Name box** (up to 28 characters) and **`Frame` slider** (`1/N` to `N/N`): rename your table and pick which frame to view and edit.
- **Frame tools**:
  - **`Add frame`**: duplicates the current frame right after it (up to 16 frames max) so you can build multi-frame morphs step by step.
  - **`Remove frame`**: deletes the current frame (at least 1 frame always remains).
  - **`Smooth`**: rolls off harsh high harmonics on the current frame and re-normalizes it.
  - **`Normalize`**: scales the current frame to match the energy of the other frames so `Position` sweeps stay even in volume.
  - **`Flip`**: turns the current frame upside down (phase invert).
  - **`Reverse frames`**: flips the order of all frames from last to first.
- **Wave drawing canvas (top)**: drag left-to-right to draw the single-cycle waveform of the current frame directly. Release the mouse to commit (with Undo support) and hear a `C3` preview.
- **Harmonics canvas (bottom)**: drag across the **first 64 harmonic bars** to boost, shape, or zero out individual overtones directly.

## Built-in presets (48)

### Init (1)
- **Init** *(default)* — First wave of **`Basic shapes`** (`Position 20%`), open `6 kHz` filter, 1 voice. Start here and sweep **`Position`** (`Any key`).

### Lead (8)
- **Wave supersaw lead** — 5 wide detuned voices (`22 ct`, `90%` stereo) on a bright **`Basic shapes`** wave with gentle scan drift (`C4–C6`).
- **Saw lead** — 3 slightly detuned saw voices (`8 ct`, `60%` stereo) from **`Basic shapes`** (`C4–C6`).
- **Square lead** — 2 lightly detuned square voices (`5 ct`) from **`Basic shapes`** (`C4–C6`).
- **PWM lead** — 3-voice **`Analog PWM`** lead sweeping pulse width slowly (`0.7 Hz`) for a living analog character (`C4–C6`).
- **Vowel lead (A to U)** — 3-voice **`Vowels`** lead slowly morphing through vocal formants (`C4–C5`).
- **Glass lead** — Clear, crystalline 2-voice **`Glass`** lead (`10 kHz` cutoff, `0.5 s` release, `C4–C6`).
- **Sync lead** — Tearing **`Hard sync`** lead combining both `Scan depth` (`50%`) and `Env scan` (`+30%`) (`C3–C5`).
- **Digital lead** — Crisp, hard 2-voice **`Digital edge`** lead with a quick attack wave sweep (`C4–C6`).

### Psytrance (7)
- **Full-on lead** — 3 tight saw voices (`6 ct`) through a resonant `700 Hz` low-pass (`Reso 5`, `Filter env 40%`) for classic full-on psytrance hooks (`C4–C6`).
- **Goa sync lead** — Fast-wobbling (`5.5 Hz`) 2-voice **`Hard sync`** lead with old-school Goa bite (`C4–C6`).
- **Psy rolling (sweep env)** — **`Filter sweep`** rolling bass (`Env scan +60%`, `120 ms` env time, `Sub 25%`) that snaps open on every 16th note (`F1–A2`).
- **Acid wave** — High-resonance (`Reso 9`) **`Filter sweep`** with `Env scan +80%` and `Filter env 70%` for squelchy acid lines (`C1–C3`).
- **Psy pluck** — Thin **`Analog PWM`** pluck with resonant `900 Hz` filter (`Reso 6`, `Filter env 80%`, `0%` sustain) for fast psy sequences (`C3–C5`).
- **Psy zap** — **`Filter sweep`** starting at `100%` and plummeting (`Env scan −100%`) in `150 ms` for laser zaps (`C3` and up).
- **Psy glass pad** — 4-voice wide **`Glass`** pad slowly scanning at `0.1 Hz` with `2 s` release for atmospheric breakdowns (`C3–C5`).

### Bass (8)
- **PWM bass** — Single-voice moving **`Analog PWM`** bass with resonant `900 Hz` filter envelope and `35%` **`Sub`** (`C1–C3`).
- **Growl bass** — **`Growl`** table scanned at `2.2 Hz` (`70%` depth) with `Reso 4` and `30%` **`Sub`** (`C1–C2`).
- **Growl wobble 1/8** — Faster (`4.6 Hz`, `90%` depth) 2-voice **`Growl`** wobble bass (`C1–C2`).
- **Reese wave** — 2 heavily detuned (`35 ct`), wide **`Basic shapes`** voices through a dark `700 Hz` filter with `40%` **`Sub`** (`C1–C2`).
- **Sub pulse** — Low **`Analog PWM`** pulse filtered at `500 Hz` with heavy `60%` **`Sub`** (`C1–C2`).
- **Sync bass** — **`Hard sync`** bass with an attack sync sweep (`Env scan +50%`, `250 ms`) and `30%` **`Sub`** (`C1–C3`).
- **Digital bass** — Aggressive **`Digital edge`** bass with `1.2 kHz` resonant filter envelope and `40%` **`Sub`** (`C1–C3`).
- **Wavetable sub** — Pure sine (`Basic shapes` at `0%`) reinforced with `50%` **`Sub`** through a smooth `400 Hz` low-pass (`C1–C2`).

### Pad (10)
- **Supersaw pad** — 5 wide detuned saw voices (`20 ct`, `100%` stereo) warmed at `2.6 kHz` with `0.4 s` attack and `1.5 s` release (`C3–C5`).
- **PWM pad** — 4-voice wide **`Analog PWM`** pad with slow `0.3 Hz` pulse-width movement (`C3–C5`).
- **Talking pad** — 4-voice **`Vowels`** pad sweeping deeply (`80%`) at `0.22 Hz` (`C3–C5`).
- **Formant choir** — Lush 5-voice **`Vowels`** choir with `0.5 s` attack and `1.8 s` release (`C3–C5`).
- **Glass pad** — Bright, airy 4-voice **`Glass`** pad scanning slowly (`0.12 Hz`) with `2 s` release (`C4–C6`).
- **Evolving pad** — 5-voice **`Filter sweep`** pad drifting across the table at `0.08 Hz` with `0.9 s` attack and `2.4 s` release (`C3–C5`).
- **Spectral pad** — Thin, crystalline 4-voice **`Digital edge`** pad with slow `0.1 Hz` scan and `2.2 s` release (`C3–C5`).
- **Digital pad** — Brighter 3-voice **`Digital edge`** pad sitting high in the wavetable (`70%`, `C3–C5`).
- **Wave strings** — Classic 5-voice wide **`Strings`** pad (`5 kHz` cutoff, `0.35 s` attack, `0.9 s` release, `C3–C5`).
- **Metal drone** — Dark, brooding 3-voice **`Metal`** drone detuned `20 ct` (`C2–C4`).

### Pluck (4)
- **Bell pluck** — Crisp **`Digital bells`** pluck with downward `Env scan −60%` over `350 ms` (`C4–C6`).
- **Metal pluck** — Tight **`Metal`** pluck (`Env scan −50%`, `0%` sustain, `C3–C5`).
- **Glass pluck** — Shiny, short **`Glass`** pluck (`Env scan −40%`, `300 ms` decay, `C4–C6`).
- **Sweep pluck** — Punchy **`Filter sweep`** pluck whose wave snaps open (`Env scan +70%`, `100 ms`) on every hit (`C3–C5`).

### Keys (4)
- **Digital bell** — Long ringing **`Digital bells`** chime (`1.4 s` decay, `1.6 s` release, `C4–C6`).
- **Wave electric piano** — Soft electric-piano tone built from **`Digital bells`** (`Position 10%`, gentle `Env scan −30%`, `C3–C5`).
- **Drawbar organ** — Classic held **`Drawbar organ`** (`Position 55%`, `100%` sustain, instant click-free release, `C3–C5`).
- **Organ sweep** — 2-voice **`Drawbar organ`** whose drawbars slowly pull in and out (`0.2 Hz`, `60%` depth, `C3–C5`).

### Arp (2)
- **Digital edge arp** — Short, hard **`Digital edge`** notes with a `150 ms` attack wave snap (`C4–C6`).
- **Sync arp** — Tight `100 ms` **`Hard sync`** blip tailored for 16th-note arpeggios (`C4–C6`).

### FX (4)
- **Sweep riser** — 4-voice **`Filter sweep`** build-up rising from `5%` over `3.5 s` (`Env scan +100%`, `1.5 s` attack). Hold one note into a drop.
- **High-pass shimmer** — 3-voice **`Glass`** texture through a `1.4 kHz` **`High-pass`** filter for airy top-end lift.
- **Downlifter** — 3-voice **`Filter sweep`** falling from `100%` down to dark over `2.5 s` (`Env scan −100%`) for post-drop transitions (`C3` and up).
- **Metal hit** — Resonant **`Metal`** impact sweeping down (`Env scan −80%`) with a `1.5 s` decay ring (`C3` and up).

## Four quick recipes (starting points)

1. **Lush evolving vocal/glass pad.** Load **`Init`**, set **`Table`** to **`Vowels`** (or **`Glass`**), **`Position`** to `35%`, **`Scan depth`** to `55%`, and **`Scan rate`** to `0.15 Hz`. Turn **`Voices`** up to `4` or `5`, **`Detune`** to `14 ct`, **`Stereo`** to `95%`, and **`Noise`** to `6%` for gentle air. Lower **`Cutoff`** to `3.5 kHz`, set **`Attack`** to `0.6 s`, **`Sustain`** to `85%`, and **`Release`** to `2.0 s`. Follow with [Hall](hall.md) (`30%` mix) for instant atmosphere.
2. **Festival supersaw lead.** Start from **`Init`**, set **`Table`** to **`Basic shapes`** and **`Position`** to `65%` (bright saw). Push **`Voices`** to `5`, **`Detune`** to `20–24 ct`, and **`Stereo`** to `95%`. Set **`Cutoff`** to `8–10 kHz`, **`Attack`** to `3 ms`, **`Sustain`** to `80%`, and **`Release`** to `250 ms`. Add a touch of **`Scan depth`** (`8%` at `0.5 Hz`) so the top harmonics shimmer subtly instead of staying static.
3. **Aggressive Reese or talking growl bass.** Pick **`Growl`** (for neuro/dubstep growls) or **`Basic shapes`** at `Position 40%` (for a classic Reese). Set **`Voices`** to `2`, **`Detune`** to `25–35 ct`, and **`Stereo`** to `0%` (mono for club punch — or keep stereo wide and add [Stereo Imager](stereo-imager.md) with **`Mono below`** at `120 Hz`). Blend **`Sub`** to `35–45%`, lower **`Cutoff`** to `700–1200 Hz` with **`Reso`** `3–4`, and for growls push **`Scan depth`** to `70%` at `1.5–4 Hz`. Add [Drive](drive.md) afterward for extra grit.
4. **Custom wavetable from your own vocal or synth clip.** Click **`Tables…`**, then **`Import audio…`**, and pick any `WAV`/`MP3`/`FLAC` vocal phrase, brass hit, or Serum/Vital wavetable file. Click **`Use on this device`**, scrub the **`Frame`** slider to inspect the 16 frames (click **`Smooth`** on any overly harsh frame or **`Normalize`** if one frame sounds quieter), then close the editor and drag the 3D display dot left and right to sweep through your custom sound!

## If it does not sound right
- **Turning `Detune` or `Stereo` does nothing:** unison spread only applies when **`Voices`** is **`2` or higher**. Raise **`Voices`** from `1` to `2–5`.
- **Turning `Scan rate` or `Env time` does nothing:** **`Scan rate`** only acts when **`Scan depth`** is above `0%`, and **`Env time`** only acts when **`Env scan`** is away from `0%`.
- **My custom wavetable sounds quieter or harsher on some frames than others:** open **`Tables…`**, step through the frames with the **`Frame`** slider, and click **`Normalize`** (to level each frame's energy) or **`Smooth`** (to soften bright upper harmonics) on the uneven frames.
- **High notes sound duller than low notes:** that is intentional anti-aliasing — Wavetable automatically picks the right band-limited harmonic mipmap level per note so overtones above Nyquist never fold back as harsh digital noise. If a bright lead needs more top end, raise **`Cutoff`** or pick a richer table like **`Hard sync`** or **`Digital edge`**.
- **My bass loses its punch when I switch the filter to `High-pass`:** **`Sub`** is routed **before** the filter, so a **`High-pass`** filter removes the sub sine along with the main wavetable lows. Switch **`Filter`** back to **`Low-pass`**, or layer a separate [Sub](sub.md) track underneath.
- **The 3D display stays still when no notes are playing:** the 3D waterfall rests on your base **`Position`** while idle and animates along **`Scan depth`** and **`Env scan`** as soon as you play or preview a note. The thin cyan bar along the top always previews how wide your current modulation range will sweep.
