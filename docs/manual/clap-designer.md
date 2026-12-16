# Clap Designer: a plain-language guide

Clap Designer is Fortuan's **synthesized hand-clap drum instrument**. Instead of hunting for a sample whose flam timing or brightness never quite sits in your groove, you build the clap directly from the ground up — setting how many **Hands** strike, their **Spread** and **Burst** tightness, the dual-band palm **Tone** and **Focus**, the **Tail** length and **Room** air, auto-levelled **Drive**, velocity-sensitive darkening (**Vel to tone**), and 4-take **Variation** so repeated backbeats stay alive. Every hit is **auto-levelled** to a consistent peak (`−0.45 dBFS`) so sculpting the tone never causes sudden volume jumps. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, ships with **17 presets** across 9 groups, and lives under **Drums & percussion** in the **Instruments** browser.

*(Building a full drum groove? See [Snare Designer](snare-designer.md) for layering snares with claps, [Hat Designer](hat-designer.md) for synthesized hi-hats and cymbals, [Kick Designer](kick-designer.md) for standalone kicks, [Drum kit](drum-kit.md) for a 16-pad drum machine and beat slicer, and [Mouth Kit](mouth-kit.md) for triggering drums from your microphone. For lush stereo clap spaces or extra bus glue, see [Space reverb](space-reverb.md), [Hall](hall.md), [Drum Bus](drum-bus.md), and [Clipper](clipper.md).)*

(Source of every parameter range, default, synthesis formula, canvas handle, pressure mapping, and preset below: `PZR.clap`, `PZP.clap`, `PZL`, `PZI.clap`, `PZPRE.clap`, `pzBuf`, `pzPlay`, `PZDEV`, `PL2.pz_main`, `PS2_DRUMS`, `ivtReg('pz_main')`, and `PRZDEF.zclap` in `index.html`, plus `al::inst::PzDrum` (`ZClap`) in `native/instruments/pzdrums.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a starting clap from the preset menu.** Adding Clap Designer loads **`Classic machines › 909 clap`** — four hands spaced `11 ms` apart through a `1.5 kHz` band with a `180 ms` tail and light room air. Step through **17 presets** with **`‹`** / **`›`** across Init, Classic machines, House, Techno, Trance, Psytrance, EDM, Hip hop and trap, and Other.
2. **Audition and shape right on the waveform.** Click anywhere on the gold waveform display to hear the clap immediately. Drag the **white dot** on the left edge up or down to shift the palm frequency (**`Tone`**), and drag the **gold dot** on the right edge left or right to shorten or lengthen the decay (**`Tail`**).
3. **Sculpt the flam and the tail separately.** A classic drum-machine clap has two halves: the rapid pre-clap flam of staggered hands (**`Hands`**, **`Spread`**, **`Burst`**) and the sustained wash after the last hand (**`Tail`**, **`Room`**). Keep `Hands` low and `Spread` tight for sharp techno, psy, or finger-snap clicks; open them up for wide house, EDM stacks, and clapping crowds.
4. **Keep backbeats and fills organic.** Dial in **`Variation`** so consecutive hits rotate across four independent noise and micro-pitch takes (never repeating the exact same take twice in a row), and raise **`Vel to tone`** so quieter off-beat claps sound naturally darker.

## The live waveform display

- **Click to audition:** clicking anywhere on the waveform (away from the two edge handles) triggers a preview hit (`C3`, `90%` velocity).
- **Rendered length & time grid:** the top-left label shows **`Clap designer · <N> ms`** — the exact rendered length of the clap (`Hands × Spread + Tail × 1.5 + 100 ms`, from `170 ms` to `1.34 s`, `414 ms` on the default `909 clap`, with a smooth `4 ms` fade at the end) across millisecond gridlines. When a note fires, a white playhead sweeps across the waveform.
- **Direct waveform handles:** hover over either edge dot to light it up and see a live readout pill:
  - **Left white dot (`Tone`):** drag up or down to sweep the primary palm band logarithmically from `600 Hz` to `4.0 kHz`.
  - **Right gold dot (`Tail`):** drag left or right to shorten or extend `Tail` from `40 ms` to `700 ms`.

## What each control does, in sound terms

*(Defaults below are for a fresh Clap Designer track, which opens on **`909 clap`**.)*

### Hands & timing
- **`Hands`** (`2` to `8`, default `4`, rounded to whole hands): how many staggered hand strikes make up the clap. `2` creates a tight finger snap; `3–4` matches classic 808 and 909 hardware claps; `5–8` builds thick house stacks, stadium claps, and clapping crowds. A small built-in timing jitter (`±12%`) keeps the hands sounding human rather than robotic.
- **`Spread`** (`5 ms` to `24 ms`, default `11 ms`): average time gap between consecutive hands. Tight settings (`5–9 ms`) fuse into a crisp crack or finger snap; `10–13 ms` gives classic drum-machine flam; wide settings (`15–24 ms`) create loose, sluggish house claps and distinct crowd slaps.
- **`Burst`** (`2 ms` to `20 ms`, default `6 ms`): decay length of each individual hand burst before the final hand. Short values (`2–5 ms`) keep each hand strike dry and distinct; longer values (`8–20 ms`) blur the early hits together into a denser pre-clap flam.
- **`Tail`** (`40 ms` to `700 ms`, default `180 ms`): decay length of the final hand's filtered noise wash — and the main control over the total rendered hit duration (`Hands × Spread + Tail × 1.5 + 100 ms`). Short values (`40–100 ms`) give tight, gated, dry techno claps and finger snaps; long values (`300–700 ms`) give classic 808, trance, and big-room breakdown tails.

### Tone & room
- **`Tone`** (`600 Hz` to `4.0 kHz`, default `1.5 kHz`): centre frequency of the main palm-slap band-pass filter, automatically paired with a lighter upper slap band (`1.9× Tone`, `35%` mix) and a smooth ceiling low-pass (`3.5× Tone`) *(also the default destination for MIDI pad/key pressure)*. Lower settings (`600–1100 Hz`) sound warm, woody, and 808/lo-fi; middle settings (`1.3–1.8 kHz`) give classic 909 and house presence; high settings (`1.9–4.0 kHz`) cut crisply for psytrance, trap, and finger snaps.
- **`Focus`** (`0.4` to `6`, default `1.6`): resonance (`Q`) of the main `Tone` band-pass filter. Low settings (`0.4–1.2`) sound broad, natural, and wide-band; medium settings (`1.4–2.2`) deliver classic focused drum-machine punch; high settings (`2.5–6`) narrow the band into a tight, resonant trap clap or sharp finger snap.
- **`Room`** (`0%` to `100%`, default `30%`): blends a soft, bright, unfiltered ambient noise bed behind the clap starting at the last hand (added after `Drive`) that holds across the hit and fades cleanly at the end. Turn down (`0–15%`) for ultra-dry claps or when you plan to feed [Space reverb](space-reverb.md) / [Hall](hall.md); turn up (`45–100%`) for airy house, trance, and big-room shimmer.

### Character, level & expression
- **`Drive`** (`0%` to `100%`, default `12%`): warm, auto-levelled `tanh` saturation across the filtered hands and tail (leaving `Room` clean). Light amounts (`8–20%`) glue the bursts together with subtle weight; higher amounts (`35–70%+`) compress and crunch the flam into aggressive techno, trap, EDM, or lo-fi boom-bap grit.
- **`Level`** (`0%` to `100%`, default `80%`): overall output volume of the clap.
- **`Vel to tone`** (`0%` to `100%`, default `0%`): links note velocity to a smooth low-pass filter (`Q = 0.5`). At `0%`, soft hits are simply quieter copies of loud hits. Raise it so full-velocity backbeats snap brightly while quieter syncopated ghost claps darken naturally (down toward `~880 Hz` at `100%`).
- **`Variation`** (`0%` to `100%`, default `0%`): humanizes repeated hits by rotating across **4 independent noise renders** with subtle micro-speed shifts (`0%`, `+0.4%`, `−0.3%`, `+0.2%`, scaled by `Variation`), guaranteed never to pick the same take twice in a row. Raise to `35–75%` on steady backbeats, double-claps, and build-up rolls to eliminate stiff repetition.

*(Playback note: every MIDI note triggers the same tuned clap — Clap Designer is fixed-pitch rather than key-tracked — and overlapping hits ring out cleanly without cutting each other off, up to 8 voices in 421Thalamus. With **421Thalamus** active, turning any shaping knob while a clap is ringing smoothly crossfades the sounding hit into the updated render over `6 ms`.)*

## Built-in presets (17)

Grouped as shown in the device header's preset menu:

- **Init (1):** `Plain clap` (3 hands close together at `1.5 kHz`, zero room and zero drive).
- **Classic machines (2):** `808 clap` (3 quick hands at `1 kHz` with a `350 ms` roomy tail), `909 clap` *(default when added: 4 hands `11 ms` apart at `1.5 kHz`)*.
- **House (1):** `Wide hands` (6 hands spread `15 ms` apart at `1.3 kHz`, `50%` room).
- **Techno (2):** `Techno clap, dark` (dark `900 Hz`, `35%` drive), `Dry tight` (3 tight hands at `1.9 kHz`, almost no room).
- **Trance (1):** `Trance clap, long tail` (5 bright `1.8 kHz` hands with `450 ms` tail and `75%` room).
- **Psytrance (2):** `Psy clap, tight and bright` (`2.2 kHz`, `120 ms` tail, built to layer over a psy snare), `Psy clap, wide room` (`70%` room for breakdowns and second drops).
- **EDM (3):** `Breakdown clap, huge room` (6 hands, maximum `700 ms` tail and `100%` room), `Big room` (`400 ms` tail, `90%` room), `EDM stack` (7 driven hands with `60%` room).
- **Hip hop and trap (2):** `Lo-fi clap, crunchy` (dark `1 kHz`, `70%` drive crunch), `Trap clap` (bright, focused `2 kHz` / `Q 2.6` with `35%` drive).
- **Other (3):** `Crowd of hands` (8 hands spread `22 ms` apart), `Gated` (5 hands chopped to a short `70 ms` tail), `Finger snap` (2 ultra-tight `6 ms` hands at `2.8 kHz`, narrow `Q 3.5`).

## Three quick recipes (starting points)

1. **Crisp psytrance / club clap layered on a snare.** Load **`Psytrance › Psy clap, tight and bright`** (`Hands 3`, `Spread 8 ms`, `Burst 4 ms`, `Tail 120 ms`, `Tone 2.2 kHz`, `Focus 2.0`, `Room 15%`, `Drive 30%`) and raise **`Variation`** to `45%`. Play it on the exact same beats as a [Snare Designer](snare-designer.md) track (`Full-on 909 layer`), add a touch of short bright [Space reverb](space-reverb.md) (~`10%` mix), and optionally nudge the clap `10–15 ms` earlier with [Sample Delay](sample-delay.md) so the final hand lands right on the snare's peak.
2. **Classic swinging house clap.** Load **`House › Wide hands`** (`Hands 6`, `Spread 15 ms`, `Burst 8 ms`, `Tail 260 ms`, `Tone 1.3 kHz`, `Room 50%`), raise **`Vel to tone`** to `65%`, and **`Variation`** to `60%`. Put full-velocity hits on beats 2 and 4 and add soft `35%`-velocity skip claps on the last 16th of bar 2 or 4: the ghost hits automatically sound darker and tucked in behind the main backbeat.
3. **Massive breakdown & festival clap.** Load **`EDM › Breakdown clap, huge room`** (`Hands 6`, `Spread 16 ms`, `Tail 700 ms`, `Room 100%`), dial **`Drive`** up to `25%` for extra midrange body, and follow with [Hall](hall.md) (long lush hall, low-cut around `300 Hz`) and [Stereo Imager](stereo-imager.md) or [Chorus / Flanger](chorus.md) (subtle `Dimension` width) to turn a mono clap into a huge stereo arena hit.

## If it does not sound right
- **The clap feels slightly late behind your kick or snare:** Clap Designer starts the first pre-clap hand at beat `0`, so the loudest final hand lands `(Hands − 1) × Spread` ms later (about `33 ms` on `909 clap` or `75 ms` on `Wide hands`). Either reduce **`Hands`** / **`Spread`** for an instant transient, or add [Sample Delay](sample-delay.md) on the clap track with a small negative offset (for example `−15` to `−30 ms`) so the main hit locks right onto the beat.
- **You hear a faint airy hiss cut off at the end of a short clap:** **`Room`** adds a bright, steady ambient noise bed after the final hand that ends with the buffer's `4 ms` fade-out. On short-`Tail` claps, turn **`Room`** down toward `0–20%` (or lengthen **`Tail`**) and use [Space reverb](space-reverb.md) or [Hall](hall.md) when you want a decaying stereo room tail.
- **Backbeats or double-claps sound robotic and repetitive:** raise **`Variation`** to `45–75%` so consecutive hits rotate across four different noise takes and tiny pitch offsets, and turn **`Vel to tone`** up to `50–80%` with slight velocity variation in the Piano Roll.
- **The clap gets buried behind dense synths or guitars:** raise **`Tone`** into `1.8–2.6 kHz`, tighten **`Focus`** to `2.0–3.0` to concentrate energy in the upper midrange, and raise **`Drive`** to `30–50%` so the pre-clap bursts cut through.
- **Every note on the keyboard plays the same sound:** Clap Designer is intentionally fixed-pitch so any note reliably triggers your clap. Drag the white **`Tone`** dot on the waveform or automate **`Tone`** when you want pitch-sweeping build-up claps.
