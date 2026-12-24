# Sampler: a plain-language guide

Sampler is Fortuan's **all-purpose sample player and granular instrument**. Load one of the **three built-in stereo samples** (`Choir "ahh"`, `Glass tone`, `Rain texture`), pick an audio clip already in your song, or drop any **`WAV`, `MP3`, `AIFF`, or `FLAC`** file straight onto the waveform — then play it across your keyboard in **Classic** (looped sustain), **One-shot** (full hit every time), or **Grains** (overlapping granular clouds, freezes, time-stretches, and stutters). Beyond single samples, Sampler also supports **multisample Zones & Round Robin** across keys and velocities, plus **64-slice keyboard chopping** directly from any audio clip. It has **zero latency**, supports the **High quality** quality switch for cleaner high-pitched playback, runs in both **421Thalamus** and the **web engine**, and lives under **Sampling** in the **Instruments** browser.

*(For a 16-pad drum machine with synthesized voices and 16-pad beat slicing, see [Drum kit](drum-kit.md); for launching granular particles across a sample's spectrogram, see [Emit](emit.md); for a physics particle-field granular looper, see [Vector Grain](vector-grain.md); for turning live audio tracks into granular clouds as an effect, see [Clouds](clouds.md); for shaping or widening a Sampler track further, see [Pro EQ](pro-eq.md) and [Hall](hall.md).)*

(Source of every name, range, default, and preset below: `PRESETS.sampler`, `SBUILT`, `SMP`, `SML`, `SMPRE`, `PS2_SAMP`, `sampParams`, `sampPlay`, `sampDev`, `sampLoad`/`sampFile`, `al-grain`/`gvPlay`, `SQ.DEV['inst:sampler']`, `ftSl*`/`ftF23n*`, `ftZn*`/`npZnInst`, `sbf`, and `pl_e` in `index.html`, plus `al::inst::Sampler` in `native/instruments/sampler.cpp` and `native/instruments/builtin_samples.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop your own sound — or start with a built-in one.** A fresh Sampler loads **Vocals > Choir pad, classic** using **`Choir "ahh"`**. To use your own sound, drag an audio file straight onto the waveform, pick **`Load a file…`** from the sample dropdown, or choose any audio clip already in your project (`Audio 1`, `Audio 2`, …). Right-click the waveform to run **Find similar samples** against your sample library.
2. **Pick how the sample plays (`Classic`, `One-shot`, or `Grains`).**
   - **`Classic`** plays from **Start** to **End** and loops while you hold a key (with **`Loop`** on by default) — great for pads, leads, vocals, and sustained instruments.
   - **`One-shot`** plays from **Start** to **End** once in full no matter how short the MIDI note is — built for drum hits, percussion, risers, and vocal chops.
   - **`Grains`** breaks the sample into overlapping windowed grains (`2–60 /s`) around **Position**, letting you freeze a single moment forever, slow-stretch a vocal without changing pitch, or scatter shimmering clouds across the stereo field.
3. **Six "Your sample" presets leave your loaded audio untouched.** Open the **Preset** menu: **Init > Plain: play your sample** and the five **Your sample** presets (`One-shot drum hit`, `Looped pad`, `Reversed swell`, `Granular freeze`, `Granular slow stretch`) reconfigure the playback mode, filter, and envelope *without* replacing the sample you dropped in.
4. **Shape tone and movement in seconds.** Use the **FILTER** column (`Off` / `LP` / `HP` / `BP`, **Frequency**, **Res**, **Env**, and **LFO**) to darken pads, carve plucks, or add filter wobble, then drag the dots directly on the **AMP** curve to sculpt **Attack**, **Decay**, **Sustain**, and **Release**. Middle C — **`C5` (MIDI `60`)** in Fortuan's Piano Roll — plays the sample at its original pitch (`Tune 0 st`).
5. **Scale up to multisamples or sliced loops whenever you need them.** Click **`Zones`** to map multiple samples across key and velocity ranges with automatic round-robin alternation, or right-click any audio clip in the arrangement and choose **Slice… > To Sampler** to map up to **64 slices** across your keyboard starting on **`C3` (MIDI `36`)**.

## What each control does, in sound terms

*(In the app the envelope has its own dials on the tab **`Source`**, and its points in the picture.)*

### Top bar
- **Preset** (`‹` / menu / `›`): chooses from **24 built-in presets** grouped into 8 categories. The first 6 presets (**Init** + **Your sample**) keep whatever sample you currently have loaded; the remaining 18 load one of Fortuan's three built-in stereo samples (`Choir "ahh"`, `Glass tone`, `Rain texture`).
- **Change…**: opens the Instrument Browser to audition or swap Sampler for another instrument.
- **High quality** *(device quality switch)*: in the web engine's **Grains** mode, switches grain playback from fast linear interpolation to band-limited Kaiser-windowed sinc interpolation so pitched-up grains stay smooth without harsh metallic aliasing. In **421Thalamus**, Sampler automatically uses band-limited sinc reading whenever pitched upward (and 4-point cubic reading otherwise, stepping to cubic when more than 64 grains sound simultaneously).

### SAMPLE (left)
- **Waveform display**: shows the loaded sample and a live playhead while notes play.
  - In **Classic** and **One-shot**: click or drag near the left or right yellow marker to move **`Start`** and **`End`** directly (shaded outer parts are skipped).
  - In **Grains**: click or drag horizontally anywhere to set **`Position`**; the translucent blue band shows your **`Spray`** range, and glowing grain dots animate while a note sounds.
  - **Drag and drop** any audio file (`WAV`, `MP3`, `AIFF`, `FLAC`) onto the waveform to load it immediately.
  - **Right-click** the waveform to open **Find similar samples** and search your loaded sample folders for matching sounds.
- **`Zones`** *(shows the active count, e.g. **`Zones 4`**, and lights up when zones are present)*: opens the **Sampler zones** window for multisample key/velocity mapping and round robin (details below).
- **Mode (`Classic` | `One-shot` | `Grains`)**: switches between sustained/looped playback, full-length one-shot playback, and granular synthesis.
- **`Rev`**: reverses the entire sample (and mirrors `Start`/`End` or `Position` to match). Great for reverse crashes, sucking vocal swells, and backwards bells.
- **`Loop`** *(active in **Classic** mode; hidden in **One-shot**)*: when lit (default in Classic), loops seamlessly between **`Start`** and **`End`** for as long as a key is held and throughout the Release tail. When off, playback stops once it reaches **`End`** (or when you release the key, whichever comes first). In **421Thalamus**, looped playback automatically adds up to a `10 ms` crossfade at the loop seam whenever **`Start`** is above `0%` so loops do not click.
- **Sample selector**: switches between Fortuan's three built-in stereo samples:
  - **`Choir "ahh"`**: a `2.6 s` stereo vocal vowel (`220 Hz` fundamental, three vocal formants, `5.2 Hz` vibrato, gentle stereo detune).
  - **`Glass tone`**: a `3.0 s` struck crystalline bell (`261.6 Hz` fundamental, six slightly inharmonic decaying partials).
  - **`Rain texture`**: a `3.0 s` stereo ambience of soft filtered noise and ~40 delicate droplets per second per side.
  - Plus any audio clips already in your project (**`Audio 1`**, **`Audio 2`**, …) or **`Load a file…`** to browse from disk.

#### Classic & One-shot sliders
- **`Start`** (`0%` to `100%`, default `0%`): sets where playback begins inside the sample. Pull forward to skip dead air, trim a kick's click, or isolate a single syllable of a vocal.
- **`End`** (`0%` to `100%`, default `100%`): sets where playback ends (or loops back to `Start` in Classic mode). If `Start` and `End` cross, Sampler cleanly plays between whichever is lower and higher (keeping at least a short loop window in 421Thalamus so it never stalls).

#### Grains sliders *(shown when Mode is **`Grains`**)*
- **`Position`** (`0%` to `100%`, default `30%`): where in the sample new grains begin reading.
- **`Grain size`** (`0.01 s` to `0.50 s` / `10–500 ms`, default `0.09 s`): duration of each Hann-windowed grain (each grain varies organically by `±10%`). Short sizes (`15–45 ms`) produce rhythmic stutters, buzzes, and glitchy sparkles; long sizes (`150–400 ms`) create lush, seamless pads.
- **`Density`** (`2 /s` to `60 /s`, default `18 /s`): how many grains launch every second (with slight natural timing jitter). Output gain is automatically scaled (`1 / √(Density × Grain size)`) so turning Density up thickens the cloud without blowing up volume.
- **`Spray`** (`0%` to `100%`, default `15%`): adds two kinds of scatter at once — randomises each grain's start position by up to `±20%` of the sample length, and spreads grains across the stereo field (reaching full left-to-right width at `60%`). Set `0%` for tight mono stutters; push to `30–80%` for wide, drifting clouds.
- **`Scan`** (`−100%` to `+100%`, default `+10%`): moves the playback head forward (`+`) or backward (`−`) through the sample while a note is held (`±10%` of the sample length per second at `±100%`). Set to **`0%`** to freeze on a single spot indefinitely; use **`+15%` to `+25%`** to time-stretch a vocal or melody slowly without changing its pitch.
- **`Pitch spray`** (`0 ct` to `100 ct`, default `5 ct`): randomly detunes each individual grain by up to `±100` cents (`±1` semitone). Low values (`3–15 ct`) add rich, liquid chorus shimmer; high values (`40–100 ct`) turn glass or percussive tones into sparkling, chaotic glitch dust.

### FILTER (middle)
- **Filter type (`Off` | `LP` | `HP` | `BP`)**: bypasses the filter (`Off`), or runs a per-voice resonant **Low-pass** (`LP`, default), **High-pass** (`HP`), or **Band-pass** (`BP`) filter.
- **`Frequency`** (`100 Hz` to `18 kHz`, default `12 kHz`): sets the filter's cutoff (or centre frequency in `BP` mode). Directly underneath, a live **filter curve** (`20 Hz–20 kHz`) displays the resulting shape.
- **`Res`** (`Resonance`, `0.1` to `20`, default `0.7`): boosts frequencies around the cutoff in `LP`/`HP` modes (creating pronounced resonant peaks at higher values) or narrows the passed frequency band in `BP` mode.
- **`Env`** (`Env amount`, `0%` to `100%`, default `0%`): opens the filter cutoff upward at the start of every note by up to **`+5` octaves** (capped at `18 kHz` for `LP`) and lets it glide back down to **`Frequency`** over the Amp envelope's **`Decay`** time — ideal for snappy plucks and brassy swells.
- **`Rate`** (`LFO rate`, `0.05 Hz` to `20 Hz`, default `4 Hz`): speed of the per-voice sine LFO modulating the filter. Slow values (`0.1–0.5 Hz`) make pads breathe; faster values (`3–8 Hz`) create rhythmic wobbles and vibrato-like shimmer.
- **`LFO`** (`LFO amount`, `0%` to `100%`, default `0%`): depth of filter LFO modulation, sweeping up and down by up to **`±2` octaves**.

### AMP (right)
- **Interactive ADSR envelope curve** *(header shows `A · D · S · R` live)*:
  - Drag the **first dot** horizontally to adjust **`Attack`** (`1 ms` to `4.0 s`, default `10 ms`).
  - Drag the **middle dot** horizontally for **`Decay`** (`10 ms` to `4.0 s`, default `300 ms`) and vertically for **`Sustain`** (`0%` to `100%`, default `100%`).
  - Drag the horizontal **Sustain** shelf up or down — or scroll the **mouse wheel** over the envelope — to change **`Sustain`** directly.
  - Drag the **last dot** horizontally for **`Release`** (`10 ms` to `6.0 s`, default `400 ms`).
  - Dragging any handle holds a live C-major preview chord so you immediately hear how the envelope breathes.
- **`Tune`** (`−24 st` to `+24 st`, 1-semitone steps, default `0 st`): transposes the instrument up or down by up to two octaves (also glides smoothly on sounding voices in 421Thalamus).
- **`Level`** (`0%` to `100%`, default `60%`): sets Sampler's overall output level before the track's effects and mixer fader.

## Multisample Zones & Round Robin

Click **`Zones`** in the Sample row (or run **`Sampler zones and round robin…`** from the Command Palette) to turn Sampler into a multisampled instrument:

- **Key × velocity map**: keys run left to right (`C2`–`C9`), velocity runs bottom (`1`) to top (`127`). Click anywhere on the map to select the zone underneath and audition it at that exact note and velocity.
- **`Add samples…`**: select multiple audio files at once. Sampler automatically reads note names (`C#3`, `F4`, `Bb2`) or MIDI numbers (`12–120`) in the file names — converting standard sample-pack `C4 = 60` naming to Fortuan's Piano Roll (`C5 = 60`) — and splits the keyboard halfway between roots (**`Spread keys`**). Files without a note name in their filename receive root **`C5` (`60`)** and automatically form a round-robin group.
- **`Add current sample`**: adds Sampler's currently loaded sample as a new zone so you can layer or split it with other files.
- **Per-zone row fields**: edit **`Name`**, **`Low`** note, **`High`** note, **`Root`** note (the pitch at which that sample plays at original speed), **`Vel lo`** (`1–127`), and **`Vel hi`** (`1–127`). Click **`◉`** to select, **`▶`** to audition at its root, **`=↑`** to match the exact key and velocity range of the zone above it (making them round-robin partners), or **`✕`** to delete the zone.
- **`Spread keys`**: automatically recalculates `Low` and `High` boundaries halfway between every zone's `Root` note across `0–127`.
- **`Same range` (`takes turns` | `random`)**: when two or more zones share the exact same `Low`, `High`, `Vel lo`, and `Vel hi`, the canvas marks the box with `×2`, `×3`, etc. and alternates between them on every hit — either cycling in order (**`takes turns`**) or picking randomly without playing the same sample twice in a row (**`random`**). Zones with *different* overlapping ranges layer together on the same note.
- **`Clear`**: deletes all zones so Sampler returns to playing its single main sample.
- Works in **Classic** and **One-shot** modes in both **421Thalamus** and the **web engine** (automatically ignored while in **Grains** mode).

## Slice Mode (chopping loops to the keyboard)

You can turn any audio clip in the arrangement into a keyboard-playable sliced Sampler track:

1. Right-click an audio clip and choose **Slice…** (or run **`Slice the selected audio clip…`** from the Command Palette, or click **To drum pads / Sampler…** inside **Slice & Rearrange**).
2. Choose how to place markers: **Hits** (automatic transient detection), **The beat grid** (`1/16`, `1/8`, `1/4`, `1/2`, or `1 bar`), or **Equal parts** (`2–64`). Click any slice to audition it; double-click to add a marker, drag to move one, or Alt-click / right-click to remove one.
3. Keep **Add a clip that plays them in order** ticked if you want a matching MIDI pattern, then click **`To Sampler`**.

Fortuan creates a new Sampler track holding up to **64 slices** mapped chromatically upward from **`C3` (MIDI `36`)** — `C3` plays Slice 1, `C#3` plays Slice 2, `D3` plays Slice 3, and notes outside the slice count wrap cleanly around so every key triggers a slice. Each slice has smooth `2 ms` fade-in and `6 ms` fade-out edges so chops never click, and **`Tune`** shifts all slices together.

*(Note: Slice mode runs in **One-shot** and **Classic** in both 421Thalamus and the web engine. If you add **Zones** or switch the Sampler to **Grains**, Zones or Grains take over instead of slices.)*

## Built-in presets (24)

### Init (1) *(keeps your loaded sample)*
- **Plain: play your sample** — Clean `Classic` start-to-end looped playback with wide-open filter (`18 kHz`) and crisp `3 ms` attack. Ideal starting point after dropping your own file.

### Your sample (5) *(all keep your loaded sample)*
- **One-shot drum hit** — `One-shot` mode, `1 ms` attack, `50 ms` release, open filter — built for kicks, snares, and vocal one-shots (`C5` = original pitch).
- **Looped pad** — `Classic` loop over the middle `20–80%` of your sample with `400 ms` attack, `1.5 s` release, and a gentle `9 kHz` low-pass.
- **Reversed swell** — `Classic` mode with **`Rev`** on and a slow `800 ms` fade-in for build-up swells before a drop.
- **Granular freeze** — `Grains` mode locked at `Position 50%` with `Scan 0%`, `Density 30 /s`, and `150 ms` grains: freezes one instant of any sample into an endless pad.
- **Granular slow stretch** — `Grains` mode starting at `5%` with `Scan +15%` and `0 ct` pitch spray: glides slowly through your sample at its original pitch.

### Vocals (4)
- **Choir pad, classic** *(default)* — `Choir "ahh"` looped across `5–95%` with `80 ms` attack, `500 ms` release, and `9 kHz` filter. Best around `C3–C5`.
- **Choir lead, filtered** — Snappy `20 ms` attack through a resonant `3.5 kHz` low-pass (`Res 3`) with a `5 Hz` filter wobble (`C4–C5`).
- **Reverse choir swell** — Backwards `Choir "ahh"` with a `600 ms` fade-in and `1.2 s` release (`C3–C5`).
- **Vocal chop, one-shot** — Short `20–35%` slice of `Choir "ahh"` in `One-shot` mode for rhythmic vocal call-outs (`C4–C6`).

### Pad (3)
- **Dark choir drone, octave down** — `Choir "ahh"` pitched `−12 st` through a dark `1.8 kHz` low-pass with `1 s` attack and `3 s` release (`C2–C4`).
- **Glass pad, long grains** — Long `400 ms` overlapping grains of `Glass tone` with `25%` spray and slow `3 s` release (`C3–C5`).
- **Rain wash, filtered** — `Rain texture` through a `2.5 kHz` low-pass slowly breathing with a `0.2 Hz` filter LFO (`Any key`).

### Granular (6)
- **Choir cloud** — Airy granular `Choir "ahh"` (`180 ms` grains, `30 /s`, `40%` spray, `12 ct` pitch spray, `2 s` release).
- **Choir shimmer, octave up** — Dense (`40 /s`) octave-up (`+12 st`) choir grains for a glistening top layer over pads (`C3–C5`).
- **Choir, slow time stretch** — Slow `Scan +20%` through `Choir "ahh"` so the vowel evolves slowly while pitch stays steady (`C3–C5`).
- **Glass, frozen** — Freezes a single shimmering moment (`Position 20%`, `Scan 0%`) of `Glass tone` (`C3–C5`).
- **Stutter vox** — Tight `40 ms` choir grains (`16 /s`, `0%` spray, `0%` scan) for crisp rhythmic vocal stutters (`C4–C5`).
- **Glass glitch, random pitch** — Tiny `20 ms` glass grains with maximum `100%` spray and `100 ct` pitch spray for sparkling glitch bursts (`Any key`).

### Keys (2)
- **Glass keys** — Full `Glass tone` in `One-shot` mode with crisp `2 ms` attack: bell-like keys (`C4–C6`).
- **Glass pluck, short** — First `25%` of `Glass tone` in `One-shot` mode with `0%` sustain, `150 ms` decay, and `60%` filter envelope (`3 kHz`, `Res 2`) for bright arps (`C4–C6`).

### Texture (1)
- **Rain texture** — Moving stereo granular cloud (`250 ms` grains, `80%` spray, `30%` scan, `40 ct` pitch spray) over `Rain texture` (`Any key`).

### FX (2)
- **Reversed glass bell** — Backwards `Glass tone` in `One-shot` mode for rising, ringing swells into a beat (`C4–C5`).
- **Choir wobble** — `Choir "ahh"` through a steep resonant low-pass (`1.2 kHz`, `Res 6`) swept deeply (`LFO 70%`) at `4 Hz` (`C3–C4`).

## Four quick recipes (starting points)

1. **Infinite frozen pad from a single vocal note or synth hit.** Drop a vocal or chord sample onto the waveform, then choose **Your sample > Granular freeze**. Drag the blue **`Position`** line on the waveform until you land on a sweet vowel or harmonic spot. Raise **`Spray`** to `30–45%` for instant stereo width, add **`Pitch spray`** `8–12 ct` for lush chorus movement, pull **`Frequency`** down to `4–6 kHz`, and set **Attack** to `0.6 s` and **Release** to `2.5 s` on the **AMP** curve.
2. **Playable pitched vocal chops or 808 one-shots.** Drop a clean vocal phrase or 808 bass sample onto the waveform and select **Your sample > One-shot drum hit**. Drag the yellow **`Start`** and **`End`** markers to isolate one crisp syllable or bass tail. For a punchy pluck, lower **`Frequency`** to `2.5 kHz`, raise **`Env`** to `50%`, and pull the **AMP** curve's middle dot down to `0%` Sustain with `200 ms` Decay. Play melodies around **`C5`** (original pitch).
3. **Human-sounding multisample with round-robin hits.** Record or collect 3–4 variations of a snare, guitar note, or percussive hit (or multi-note piano samples named like `Piano_C3.wav`, `Piano_F3.wav`, `Piano_C4.wav`). Click **`Zones`**, choose **`Add samples…`**, and select all files at once. Multi-note files split across the keyboard automatically; for alternate takes of the *same* hit, click **`=↑`** on each extra row so they share the exact same key and velocity range, then set **`Same range`** to **`random`** so consecutive hits never sound robotic.
4. **Chopped breakbeat or rearranged vocal hook.** Right-click an audio drum loop or vocal clip in the arrangement, choose **Slice…**, pick **Hits** (or **The beat grid > 1/8**), and click **`To Sampler`**. Open the newly created MIDI clip — notes start at **`C3`** for Slice 1, **`C#3`** for Slice 2, and so on — then rearrange notes, repeat a snare slice for stutter fills, or lower **`Tune`** by `−3 st` to drop the whole break into a heavier pocket. *(If you add [MIDI Toolkit](midi-toolkit.md) before a sliced Sampler, set its **Scale** to **No scale (off)** so it does not remap slice keys!)*

## If it does not sound right
- **My sample plays an octave too high or too low:** Sampler treats **`C5` (MIDI `60`)** in Fortuan's Piano Roll as the sample's original pitch (`Tune 0 st`), because Fortuan labels MIDI `60` as `C5` (some hardware and sample packs call MIDI `60` `C4` or `C3`). Play around `C5`, or offset **`Tune`** by `±12 st` to match your keyboard's octave.
- **I added Zones or Slices, and they stopped playing after I switched modes:** both **Zones** and **Slice mode** run only in **`Classic`** and **`One-shot`**. Switching the Sampler to **`Grains`** always plays the single main sample as a granular cloud. Switch back to **`Classic`** or **`One-shot`** to hear your zones or slices again.
- **Switching presets wiped out my dropped sample:** only **Init > Plain: play your sample** and the five **Your sample** presets keep your loaded sample. The other 18 presets switch the sample to `Choir "ahh"`, `Glass tone`, or `Rain texture`. Press Undo (`Cmd+Z` / `Ctrl+Z`) to bring your sample back, or re-select it from the Sample dropdown (`Audio 1`, `Audio 2`, …).
- **A looped Classic sample clicks when it wraps around:** in **421Thalamus**, looped playback automatically applies up to a `10 ms` loop crossfade — *as long as* **`Start`** is nudged slightly above **`0%`** (e.g. `2–5%`) so there is audio before the start marker to blend across. In the web engine, loops do not crossfade; switch to **Grains** with **`Scan 0%`** (or **Your sample > Granular freeze**) for a completely click-free sustain from any sound.
- **The `Loop` button does nothing in Grains mode:** **`Loop`** only applies to **`Classic`** mode (it is ignored in **`Grains`** and hidden in **`One-shot`**). To hold a sound forever in **`Grains`**, set **`Scan`** to **`0%`**.
- **My sliced Sampler ignores the Filter and Amp envelope in the web engine:** in the web engine, **Slice mode** plays each slice straight through with `2 ms` fade-in / `6 ms` fade-out and obeys only **`Tune`** and **`Level`**. In **421Thalamus**, slices pass through the full **Filter** and **Amp** envelope as well.
- **Pitched-up granular clouds sound grainy or metallic in the web engine:** turn on the **High quality** switch on Sampler's device strip to enable anti-aliased Kaiser-sinc grain interpolation (or run **421Thalamus**, which applies band-limited interpolation automatically on pitched-up playback).
