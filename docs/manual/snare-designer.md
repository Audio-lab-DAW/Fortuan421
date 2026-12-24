# Snare Designer: a plain-language guide

Snare Designer is Fortuan's **synthesized snare drum instrument**. Instead of digging through folders of fixed snare samples and struggling to re-tune the shell or shorten the wires, you sculpt every part of the hit directly — the two-tone drum **Body** and **Pitch drop**, the snare-wire **Snap** and **Rattle**, the stick **Click**, warm **Drive**, velocity-sensitive darkening (**Vel to tone**), and 4-take **Variation** so fast rolls stay alive. Every hit is **auto-levelled** to a consistent peak (`−0.45 dBFS`) so shaping the tone never blasts your meters. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, ships with **23 presets** across 9 groups, and lives under **Drums & percussion** in the **Instruments** browser.

*(Building a full drum groove? See [Clap Designer](clap-designer.md) for layering synthesized claps, [Kick Designer](kick-designer.md) for standalone kicks, [Drum kit](drum-kit.md) for a 16-pad drum machine and beat slicer, and [Mouth Kit](mouth-kit.md) for triggering drums from your microphone. For adding punch, weight, and glue to your drum bus, see [Drum Bus](drum-bus.md), [Transient Shaper](transient-shaper.md), and [Glue Compressor](glue-compressor.md).)*

(Source of every parameter range, default, synthesis formula, canvas handle, pressure mapping, and preset below: `PZR.snare`, `PZP.snare`, `PZL`, `PZI.snare`, `PZPRE.snare`, `pzBuf`, `pzPlay`, `PZDEV`, `PL2.pz_main`, `PS2_DRUMS`, `ivtReg('pz_main')`, and `PRZDEF.zsnare` in `index.html`, plus `al::inst::PzDrum` (`ZSnare`) in `native/instruments/pzdrums.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a starting snare from the preset menu.** Adding Snare Designer loads **`Classic machines › 909 snare, tight`** — a punchy `190 Hz` body with a brisk pitch drop and bright snare wires. Step through **23 presets** with **`‹`** / **`›`** across Init, Classic machines, Techno, Trance, Psytrance, Drum and bass, EDM, Hip hop and trap, and Other.
2. **Audition and shape right on the waveform.** Click anywhere on the amber waveform display to hear the snare immediately. Drag the **white dot** on the left edge up or down to tune the shell (**`Tune`**), and drag the **amber dot** on the right edge left or right to tighten or lengthen the hit (**`Decay`**).
3. **Balance the three layers.** Snare Designer blends three distinct parts: the pitched drum **Body** (`Tune`, `Pitch drop`, `Body`, `Overtone`, `Decay`), the wire **Snap** (`Snap`, `Noise colour`, `Noise decay`, `Rattle`), and the sharp stick **Click**. Because the rendered hit is automatically peak-normalised, turning one layer up or down changes the **balance** cleanly without sudden volume jumps.
4. **Make rolls sound human.** Raise **`Vel to tone`** so quiet ghost notes sound darker while hard hits crack brightly, and dial in **`Variation`** so consecutive hits rotate across four slightly different noise and micro-pitch takes (never repeating the exact same take twice in a row).

## The live waveform display

- **Click to audition:** clicking anywhere on the waveform (away from the two edge handles) triggers a preview hit (`C3`, `90%` velocity).
- **Rendered length & time grid:** the top-left label shows **`Snare designer · <N> ms`** — the exact duration of the rendered hit (`Decay × 1.3 + 60 ms`, from `138 ms` to `1.10 s`, with a smooth `4 ms` fade at the end) across millisecond gridlines. When a note fires, a white playhead sweeps across the waveform.
- **Direct waveform handles:** hover over either edge dot to light it up and see a live readout pill:
  - **Left white dot (`Tune`):** drag up or down to sweep the shell pitch logarithmically from `100 Hz` to `420 Hz`.
  - **Right amber dot (`Decay`):** drag left or right to shorten or extend `Decay` from `60 ms` to `800 ms`.

## What each control does, in sound terms

*(Defaults below are for a fresh Snare Designer track, which opens on **`909 snare, tight`**.)*

### Shell & body
- **`Tune`** (`100 Hz` to `420 Hz`, default `190 Hz`): fundamental pitch of the drum shell. Low settings (`140–175 Hz`) give heavy 808, techno, and dubstep thump; mid settings (`180–230 Hz`) suit classic 909, trap, and psytrance; high settings (`240–420 Hz`) give tight jungle, DnB piccolo, and rim-click crack.
- **`Pitch drop`** (`0%` to `100%`, default `45%`): how far the shell pitch dives at the instant of impact (a crisp `14 ms` downward sweep starting up to `3.6×` higher at `100%`). Raise it for punchy electronic slap and attack weight; lower it for flatter, acoustic, or brush-like hits.
- **`Body`** (`0%` to `100%`, default `70%`): loudness of the pitched drum shell relative to the snare wires and click. Pull it near `0–20%` for airy noise snares, top layers, and brushes; push it to `80–100%` for fat 808s and heavy chest-punch snares.
- **`Overtone`** (`0%` to `100%`, default `50%`): blends a second, non-harmonic shell tone tuned `1.62×` above `Tune` — matching the metallic/woody ring of a real snare drum head. Low values keep a pure, clean thump; high values add ringing jungle, piccolo, and rimshot character.
- **`Decay`** (`60 ms` to `800 ms`, default `200 ms`): how long the drum body rings out — and also sets the **overall rendered length** of the hit (`Decay × 1.3 + 60 ms`, from `138 ms` to `1.10 s`). Keep it short (`60–140 ms`) for fast 16th/32nd rolls and tight techno; lengthen it (`260–400 ms`) for booming 808s, jungle rings, and big-room tails.

### Snare wires & attack
- **`Snap`** (`0%` to `100%`, default `75%`): loudness of the snare-wire noise layer relative to the drum body *(also the default destination for MIDI pad/key pressure)*. Turn down for tom-like or rim-click hits; turn up to `85–100%` for bright, sizzling trap, psytrance, and EDM snares.
- **`Noise colour`** (`600 Hz` to `9.0 kHz`, default `2.2 kHz`): high-pass colour of the snare wires (also shifting a gentle ceiling filter and the rattle band alongside it). Lower settings (`600–1500 Hz`) sound dark, dusty, and lo-fi; mid settings (`2–3.5 kHz`) give classic punchy snare crack; high settings (`3.8–9 kHz`) produce crisp, sizzling top-end air and brushes.
- **`Noise decay`** (`40 ms` to `600 ms`, default `160 ms`): how long the snare wires hiss after the hit. Short settings (`40–100 ms`) keep ghost notes and rapid rolls razor sharp; long settings (`300–600 ms`) give classic 808 and big-room wash. *(Make sure **`Decay`** is long enough so the overall hit does not cut off your **`Noise decay`** tail early.)*
- **`Noise top`** (`2 kHz` to `16 kHz`, default `16 kHz` = off): a low pass on the wire noise alone. At `16 kHz` the noise is as bright as it has always been; pull it down to `4–8 kHz` for the darker, woodier hiss of a sampled kit or an old drum machine, or leave it near `12 kHz` for an airy modern tail.
- **`Rattle`** (`0%` to `100%`, default `35%`): adds a focused resonant band (`1.6×` **`Noise colour`**) that mimics loose metal snare wires buzzing against the bottom head. Push it up (`55–90%`) for gritty trap, clappy snares, and swishing brushes.
- **`Click`** (`0%` to `100%`, default `35%`): mixes an ultra-short (`1.6 ms`) stick-on-head transient burst right at the start of the hit. Raise it (`50–100%`) to slice through dense basslines or build sharp rimshots; pull it to `0%` for soft brushes.

### Character, level & expression
- **`Drive`** (`0%` to `100%`, default `15%`): warm, auto-levelled `tanh` saturation across the summed body, wires, and click. Gentle amounts (`10–35%`) glue the layers together and add body; high amounts (`50–100%`) squash transients into thick techno, lo-fi, psytrance, or dubstep crunch.
- **`Level`** (`0%` to `100%`, default `80%`): overall output volume of the snare.
- **`Vel to tone`** (`0%` to `100%`, default `0%`): links note velocity to a smooth low-pass filter (`Q = 0.5`). At `0%`, soft hits are simply quieter copies of loud hits. Raise it so full-velocity hits stay bright and snappy while soft ghost notes automatically darken (down toward `~880 Hz` at `100%`).
- **`Variation`** (`0%` to `100%`, default `0%`): humanizes repeated hits by rotating across **4 independent noise renders** with subtle micro-pitch/speed shifts (`0%`, `+0.4%`, `−0.3%`, `+0.2%`, scaled by `Variation`), guaranteed never to pick the same take twice in a row. Raise to `40–80%` on backbeats and rolls to eliminate robotic "machine-gun" repetition.
- **`Body length`** (`2%` to `200%`, default `100%`): how long the pitched body rings compared with **`Decay`**. On a real snare the drum tone is over within about `50 ms` and the wires carry the tail, so the punchy presets set **`Body length`** to `5–15%` with a longer **`Decay`** and **`Noise decay`**: a short thump, then hiss. At `100%` the body rings as long as it did before this control existed; above `100%` the hit turns into a ringing, tom-like drum.

*(Playback note: every MIDI note triggers the same tuned snare — Snare Designer is fixed-pitch rather than key-tracked — and overlapping hits ring out cleanly without cutting each other off, up to 8 voices in 421Thalamus. With **421Thalamus** active, turning any shaping knob while a snare is ringing smoothly crossfades the sounding hit into the updated render over `6 ms`.)*

## Built-in presets (23)

Grouped as shown in the device header's preset menu:

- **Init (1):** `Plain snare` (clean `200 Hz` starting point, zero drive).
- **Classic machines (3):** `808 snare, long noise` (`160 Hz` body + `400 ms` wire tail), `909 snare, tight` *(default when added)*, `808 snare, fat body` (`170 Hz` full body, shorter noise).
- **Techno (2):** `Techno rumble snare` (low `150 Hz`, dark `1.3 kHz` wires, `60%` drive), `Techno snap` (short `120 ms` bright cut).
- **Trance (2):** `Trance snare, bright tail` (`4 kHz` wires, `300 ms` tail), `Snare for rolls, short` (`90 ms` tight hit for 16th/32nd build-ups).
- **Psytrance (4):** `Full-on 909 layer` (punchy `190 Hz` body layer), `Noise snare, no body` (pure bright `5 kHz` top layer), `Snare for 32nd rolls` (ultra-tight `70 ms` drop-roll snare), `Psy snare, hard` (driven snap and rattle).
- **Drum and bass (3):** `Jungle snare, ringing` (high `Overtone 85%`, `320 ms` ring), `Piccolo, high and tight` (`330 Hz` crisp breakbeat snare), `Tight crack` (`260 Hz` punchy DnB crack).
- **EDM (2):** `Big room snare, long noise` (`450 ms` driven noise tail), `Dubstep layered` (heavy `150 Hz` body + `70%` drive + `380 ms` tail).
- **Hip hop and trap (3):** `Trap snare` (bright `95%` snap and rattle), `Lo-fi dust` (dark `1.1 kHz` wires, `50%` drive), `Rimshot crack` (high `80%` overtone + `70%` click).
- **Other (3):** `Rim click` (`420 Hz`, `100%` click, `60 ms` stick tick), `Clappy snare` (wide `90%` rattle halfway to a clap), `Brush swish` (zero click, airy `5 kHz` swish).

## Three quick recipes (starting points)

1. **Tight, modern club / psytrance snare.** Start from **`Psytrance › Full-on 909 layer`** (or dial in): `Tune 195 Hz`, `Pitch drop 55%`, `Body 80%`, `Overtone 55%`, `Snap 85%`, `Noise colour 2.8 kHz`, `Noise decay 110 ms`, `Rattle 35%`, `Click 55%`, `Decay 140 ms`, `Drive 35%`, `Variation 30%`. For an ultra-clean layered psy snare, add a second Snare Designer track on **`Noise snare, no body`** hitting on the same beats and high-pass it in [Pro EQ](pro-eq.md).
2. **Expressive ghost-note & build-up roll snare.** Load **`Drum and bass › Piccolo, high and tight`** or **`Trance › Snare for rolls, short`**, then turn **`Vel to tone`** up to `75%` and **`Variation`** to `65%`. Draw 16th-note ghost hits at `25–45%` velocity between your full-strength backbeats (or ramp velocity upward over a 2-bar roll): quiet hits sound naturally muted and organic while loud hits snap wide open with no robotic phasing.
3. **Massive half-time dubstep / big-room snare.** Load **`EDM › Dubstep layered`** (`Tune 150 Hz`, `Body 100%`, `Snap 100%`, `Noise decay 300 ms`, `Decay 380 ms`, `Drive 70%`). Pull **`Noise colour`** to `1.8 kHz` for extra midrange weight, nudge **`Rattle`** to `75%`, and follow with [Space reverb](space-reverb.md) or [Hall](hall.md) (short bright plate, low-cut around `250 Hz`) and [Clipper](clipper.md) for maximum perceived impact.

## If it does not sound right
- **A long `Noise decay` tail cuts off suddenly:** **`Decay`** sets the total rendered length of the snare (`Decay × 1.3 + 60 ms`), including the noise tail. Raise **`Decay`** (for example to `350–600 ms`) whenever you want a long **`Noise decay`** wash to fade out naturally.
- **Fast 16th or 32nd rolls sound robotic and "machine-gunny":** raise **`Variation`** to `50–80%` so consecutive hits cycle through four different noise and micro-pitch takes, raise **`Vel to tone`** to `60–85%`, and vary note velocities slightly in the Piano Roll.
- **Turning `Body` down makes the `Snap` suddenly louder (or vice versa):** Snare Designer automatically peak-normalises every rendered hit to `0.95` so your track level stays predictable while sculpting. Treat **`Body`**, **`Snap`**, and **`Click`** as a **balance** between the three layers, and use **`Level`** for overall volume.
- **Snare gets lost under heavy guitars, leads, or rolling bass:** nudge **`Tune`** into a clear pocket (`190–240 Hz`), raise **`Click`** (`50–70%`) and **`Pitch drop`** (`50–65%`) for punch, and brighten **`Noise colour`** to `2.8–4.0 kHz`.
- **Every note on the keyboard plays the same pitch:** Snare Designer is intentionally fixed-pitch so any note triggers your tuned snare reliably. Drag the white **`Tune`** dot on the waveform or automate **`Tune`** when you want pitch risers on snare rolls.
