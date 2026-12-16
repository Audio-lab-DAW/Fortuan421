# Hat Designer: a plain-language guide

Hat Designer is Fortuan's **synthesized hi-hat and cymbal instrument**. Instead of flipping through static hat samples that either sound too papery or ring too long for your tempo, you build the hi-hat directly from its acoustic core — **six band-limited metallic square oscillators** using the classic Roland TR-808 inharmonic frequency ratios, blended with **Noise**, shaped through a **Low cut** and resonant **Tone** band, tightened or opened from a `15 ms` tick to a `1.2 s` crash with **Decay**, warmed through alias-free **2× oversampled Drive**, and humanized with **Vel to tone** and 4-take **Variation**. Every new hit **automatically chokes** any ringing previous hit on the same track — just like real hi-hat cymbals closing together — and every render is **auto-levelled** to a consistent peak (`−0.45 dBFS`) so sculpting the tone never causes sudden volume jumps. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, ships with **19 presets** across 9 groups, and lives under **Drums & percussion** in the **Instruments** browser.

*(Building a full drum groove? See [Kick Designer](kick-designer.md), [Snare Designer](snare-designer.md), [Clap Designer](clap-designer.md), and [Tom Designer](tom-designer.md) for dedicated standalone drums, [Drum kit](drum-kit.md) for a 16-pad drum machine and beat slicer with built-in closed/open hat choking, and [Mouth Kit](mouth-kit.md) for triggering closed and open hats from your microphone. For extra grit, sparkle, or bus glue, see [Drum Bus](drum-bus.md), [Drive](drive.md), [Transient Shaper](transient-shaper.md), and [Sidechain](sidechain.md).)*

(Source of every parameter range, default, synthesis formula, choking behaviour, canvas handle, pressure mapping, and preset below: `PZR.hat`, `PZP.hat`, `PZL`, `PZI.hat`, `PZPRE.hat`, `pzBuf`, `pzPlay`, `PZDEV`, `PL2.pz_main`, `PS2_DRUMS`, `ivtReg('pz_main')`, and `PRZDEF.zhat` in `index.html`, plus `al::inst::PzDrum` (`ZHat`) in `native/instruments/pzdrums.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a starting hat or cymbal from the preset menu.** Adding Hat Designer loads **`Classic machines › 909 closed`** — classic metallic oscillators with `20%` air noise, a crisp `7.5 kHz` low cut, `9 kHz` sheen, and a snappy `50 ms` decay. Step through **19 presets** with **`‹`** / **`›`** across Init, Classic machines, House, Techno, Trance, Psytrance, Drum and bass, Hip hop and trap, and Other (including rides, crashes, and shakers).
2. **Audition and shape right on the waveform.** Click anywhere on the green waveform display to hear the hat immediately. Drag the **white dot** on the left edge up or down to retune the six metallic oscillators (**`Pitch`**), and drag the **green dot** on the right edge left or right to tighten or open the ring (**`Decay`**).
3. **Balance metal versus air.** A hi-hat's personality comes from the mix between its clangy metallic oscillators and broadband sizzle (**`Noise`**). Keep `Noise` at `0–20%` for iconic 808/909 and glassy psytrance ticks; push it to `50–85%` for airy house hats, drum-and-bass sizzle, crashes, and shakers.
4. **Make fast 16th-note grooves breathe.** Because Hat Designer **chokes itself** on every new hit, you can automate **`Decay`** on one track to switch seamlessly between open and closed hats — and raise **`Vel to tone`** and **`Variation`** so rapid 16ths and trap rolls feel alive instead of machine-gun stiff.

## The live waveform display

- **Click to audition:** clicking anywhere on the waveform (away from the two edge handles) triggers a preview hit (`C3`, `90%` velocity).
- **Rendered length & time grid:** the top-left label shows **`Hat designer · <N> ms`** — the exact rendered length of the hit (`Decay × 1.5 + 50 ms`, from `73 ms` to `1.85 s`, `125 ms` on the default `909 closed`, with a `0.4 ms` click-free attack and a `4 ms` fade at the end) across millisecond gridlines. When a note fires, a white playhead sweeps across the waveform.
- **Direct waveform handles:** hover over either edge dot to light it up and see a live readout pill:
  - **Left white dot (`Pitch`):** drag up or down to sweep the metallic oscillator cluster logarithmically from `4.0` to `20.0`.
  - **Right green dot (`Decay`):** drag left or right to shorten or extend `Decay` from `15 ms` to `1200 ms`.

## What each control does, in sound terms

*(Defaults below are for a fresh Hat Designer track, which opens on **`909 closed`**.)*

### Metal, noise & tone
- **`Pitch`** (`4` to `20`, default `9`): tunes all **six band-limited square oscillators** together (using the classic 808 metallic frequencies `205.3`, `304.4`, `369.6`, `522.7`, `540`, and `800 Hz` at `Pitch = 9`, scaled proportionally from `0.44×` at `4` up to `2.22×` at `20`). Lower values (`4–7`) give chunky, dark industrial and techno clang; middle values (`8–12`) sit in classic 808/909 and house territory; high values (`14–20`) create glassy psytrance 16ths, rides, and shimmering crashes.
- **`Tone`** *(shown as **`Overtone`** in the device panel, **`Tone`** in 421Thalamus)* (`3.0 kHz` to `14.0 kHz`, default `9.0 kHz`): centre frequency of a resonant band-pass shimmer filter (`Q = 1.1`) blended over the high-passed signal (`60%` direct + `130%` band-pass) *(also the default destination for MIDI pad/key pressure)*. Lower settings (`3–6.5 kHz`) sound dusky, lo-fi, or papery; middle settings (`7–9.5 kHz`) give classic 808/909 presence; high settings (`10–14 kHz`) add crisp trap, DnB, trance, and psytrance air.
- **`Low cut`** (`2.0 kHz` to `12.0 kHz`, default `7.5 kHz`): smooth high-pass filter placed before **`Tone`** that strips low-mid clang and mud from the metal and noise. Lower settings (`2–5.5 kHz`) keep metallic body for 808 hats, rides, crashes, and lo-fi grooves; higher settings (`7.5–12 kHz`) carve ultra-clean space above dense synth leads and rolling psytrance basslines.
- **`Noise`** (`0%` to `100%`, default `20%`): crossfades between pure metallic oscillators (`0%`) and pure white noise (`100%`). At `0%` you get authentic 808 all-metal tone; `15–35%` blends crisp metallic ping with sizzle like a 909 or trance hat; `50–85%` turns the sound into breathy house hats, DnB sizzle, crashes, and shakers.

### Envelope, character & expression
- **`Decay`** (`15 ms` to `1.2 s`, default `50 ms`): exponential decay length of the hit — and the control that sets the total rendered buffer length (`Decay × 1.5 + 50 ms`). Ultra-short settings (`15–40 ms`) give razor-tight ticks and 145 BPM psytrance 16ths; `45–120 ms` covers closed hats, pedal hats, and shakers; `200–600 ms` gives classic off-beat open hats; `0.9–1.2 s` rings out as a ride or crash cymbal.
- **`Drive`** (`0%` to `100%`, default `10%`): auto-levelled **2× oversampled anti-aliased `tanh` saturation** applied to the shaped hat. Because it is oversampled and anti-aliased (ADAA), even heavy settings (`40–100%`) thicken and crunch the top end for dirty techno, trap, and lo-fi hats without harsh digital aliasing.
- **`Level`** (`0%` to `100%`, default `70%`): overall output volume of the hat.
- **`Vel to tone`** (`0%` to `100%`, default `0%`): links note velocity to a smooth low-pass filter (`Q = 0.5`). At `0%`, quiet hits are simply softer copies of loud hits. Raise it so accented off-beats sizzle brightly while quiet ghost 16ths naturally darken (down toward `~880 Hz` at `100%`).
- **`Variation`** (`0%` to `100%`, default `0%`): humanizes repeated hits by rotating across **4 independent noise renders** with subtle micro-speed shifts (`0%`, `+0.4%`, `−0.3%`, `+0.2%`, scaled by `Variation`), guaranteed never to pick the same take twice in a row. Raise to `35–75%` on fast 16th-note hats and trap rolls to banish static phasing.

*(Playback & choking note: every MIDI note triggers the same tuned hat — Hat Designer is fixed-pitch rather than key-tracked. Every new note **automatically chokes** any earlier hit still ringing on the same Hat Designer track over `4 ms` in 421Thalamus (`4–7 ms` in the web engine), so a closed hat immediately cuts an open hat cleanly. With **421Thalamus** active, turning any shaping knob while a long hat or crash is ringing smoothly crossfades the sounding hit into the updated render over `6 ms`.)*

## Built-in presets (19)

Grouped as shown in the device header's preset menu:

- **Init (1):** `Plain hat` (50/50 metal and noise at `8 kHz`, `60 ms` decay, zero drive).
- **Classic machines (4):** `808 closed, metallic` (pure six-oscillator 808 metal at `7.1 kHz`, `0%` noise, `50 ms`), `808 open, metallic` (same pure 808 metal ringing for `500 ms`), `909 closed` *(default when added: `9 kHz` tone, `7.5 kHz` low cut, `20%` noise, `50 ms`)*, `909 open` (`450 ms` open 909 hat).
- **House (1):** `House open, shaky` (softer, `55%`-noise `300 ms` off-beat hat).
- **Techno (3):** `Techno closed, dirty` (low `Pitch 5`, `100%` drive, `35 ms` gritty closed hat for techno 16ths), `Tight tick` (crisp `25 ms` tick at `10 kHz`), `Metal pedal` (metallic `Pitch 12`, `90 ms` foot-pedal hat).
- **Trance (2):** `Trance open, long and bright` (bright `12 kHz` tone, `300 ms` off-beat hat), `Bright open` (`11.5 kHz`, `600 ms` driven open shimmer).
- **Psytrance (2):** `Psy closed, 16ths` (ultra-short `30 ms`, high `Pitch 18`, `14 kHz` tone / `12 kHz` low cut — dies within one 16th at 145 BPM), `Psy open, offbeat` (clean `200 ms`, `10 kHz` off-beat hat for steps 3, 7, 11, and 15).
- **Drum and bass (1):** `Crisp and noisy` (`85%` noise, `13 kHz` tone, `80 ms` for fast breakbeat patterns).
- **Hip hop and trap (2):** `Trap hat` (bright `11 kHz`, `40 ms`, `20%` drive for rapid triplet rolls), `Lo-fi hat` (dark `5.5 kHz` / `4.5 kHz` low cut, `50%` noise, `40%` dusty drive).
- **Other (3):** `Ride` (metallic `Pitch 14`, `900 ms` ringing ride cymbal), `Crash` (`Pitch 16`, `55%` noise, full `1.2 s` section-opener crash), `Noisy shaker` (`85%` noise, `120 ms` smooth shaker).

## Three quick recipes (starting points)

1. **Pumping 145 BPM psytrance 16th hats.** Load **`Psytrance › Psy closed, 16ths`** (`Pitch 18`, `Tone 14 kHz`, `Low cut 12 kHz`, `Noise 10%`, `Decay 30 ms`), raise **`Vel to tone`** to `65%`, and **`Variation`** to `55%`. Program straight 16th notes with soft velocities on the beat (`35%`), medium on steps 2 & 4 (`65%`), and loud accents on the off-beat (`100%`) — `Vel to tone` automatically darkens the soft notes and snaps the off-beats wide open. Pair with a second Hat Designer track on **`Psy open, offbeat`** for bar-ending lifts.
2. **One-track open & closed 909 groove with self-choking.** Start on **`Classic machines › 909 closed`**, add a `Decay` automation lane (or draw clip automation on `pz:dec`), and lift **`Decay`** to `350–450 ms` on the off-beats while dropping it back to `45 ms` on the next 16th. Every closed hit automatically chokes the preceding open hat in `4 ms` for an authentic tight hi-hat feel without needing two separate tracks.
3. **Gritty warehouse techno hat & shaker layer.** Load **`Techno › Techno closed, dirty`** (`Pitch 5`, `Drive 100%`, `Decay 35 ms`), pull **`Low cut`** down slightly to `4.5 kHz` for extra metallic bite, and raise **`Variation`** to `50%`. Follow with a light touch of [Sidechain](sidechain.md) (`1/4`, `30%` depth) or [Drum Bus](drum-bus.md) so the gritty metal breathes around the kick drum.

## If it does not sound right
- **Where is the `Tone` knob in the device panel?** In the current interface, Hat Designer's `3–14 kHz` band-pass knob is labelled **`Overtone`** right next to **`Pitch`** (it appears as `Tone` in 421Thalamus and automation). Turning **`Overtone`** sweeps that bright shimmer band.
- **Open hats keep cutting off early:** Hat Designer automatically chokes any sounding hit whenever a new note arrives on the same track — just like a real hi-hat stand. If you want a long **`Ride`** or **`Crash`** to ring continuously underneath closed 16th hats, put the cymbal on its own separate Hat Designer track.
- **Fast 16th-note hats sound metallic or robotic ("machine-gunning"):** raise **`Variation`** to `45–75%` so consecutive hits rotate across four independent noise takes with tiny speed offsets, and add **`Vel to tone`** (`50–80%`) with alternating velocities in the Piano Roll.
- **The hats clash with bright vocals, leads, or snare wires:** raise **`Low cut`** to `8–11 kHz` to clear out the upper midrange, tighten **`Decay`** under `45 ms`, or nudge **`Pitch`** higher (`12–18`) so the metal sits cleanly above the mix.
- **Every note on the keyboard plays the same pitch:** Hat Designer is intentionally fixed-pitch so any key triggers your hat. Drag the white **`Pitch`** dot on the waveform or automate **`Pitch`** when you want pitching trap rolls or rising build-up hats.
