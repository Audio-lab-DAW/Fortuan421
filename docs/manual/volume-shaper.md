# Volume Shaper: a plain-language guide

Volume Shaper lets you draw an exact volume curve and lock it sample-accurately to your song — for razor-tight kick ducking without a sidechain compressor, crisp psytrance rolling-bass gaps, trance gates, tremolos, and multi-bar swells. Unlike a basic beat pump, Volume Shaper can start its curve **on the bar lines**, **on every note of another track** (such as a muted ghost-kick MIDI track or one pad of a drum kit), or **on every audio hit of another track**, and it can split the sound into **two or three frequency bands** so only the lows duck under the kick while the mids and highs stay untouched. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Modulation** in the **Effects browser** (and under **More** in the Mixer's **＋ Add effect** grid; it is also added automatically by **Kick and Bass Lab**'s *Lock the bass to the kick*, **Headroom Finder**, and the **Assistant**).

*(Want a drawn curve that also sweeps a filter or stereo pan, or runs freely in Hz? Use [LFO Shaper](lfo-shaper.md). Want an envelope-following sidechain ducker with mixer cables and 32-band spectral focus? Use [Ducker](ducker.md). Want a quick four-knob beat pump? Use [Sidechain](sidechain.md). Want to align kick and bass phase before ducking? Use [Phase Rotate](phase-rotate.md).)*

(Source of every name, range, and default below: `FTVS`, `ND('ftvs')`, `FXPRE.ftvs`, `HND.ftvs`, `ftVsRow`, `ftVsP`, and `FTVS_WL` in `index.html`, plus `md::Vs` in `native/engine/core/dev_md.h` and `fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.850)
- **Start** stands beside the dials: **Bar lines**, **Notes** or **Hits**. Notes and Hits take the kick (or a track named "ghost") by themselves; the **Sidechain** button above changes the track. **Note** keeps to one note of that track, for example only the kick of a Drum kit. **Level** says how loud a hit must be; drag it on the picture too.
- **Bands** splits the sound in two or three. The strip under the curve shows them: click a band to let it follow the curve or not, drag the lines between them. **Follow**, **Low split** and **High split** do the same beside the picture. The group **Single bands** has 14 presets for it.
- A white line shows where the song is in the curve on the bar lines and with notes. With hits only the engine hears them, so there is no line.
- Controls that do nothing right now are pale: Level while the curve does not start from hits, the splits while the sound is whole.
- The five small signs beside the picture change the whole curve at once: **Invert**, **Reverse**, **Double** (twice in the same time), **Flat** (a line that leaves the sound as it is) and **Random**. A right-click on the picture lists the same by name. Each is one step to undo.
- The rest of this guide was written for the old web app. Its folded waveform and the trigger strip are not in the native app.

## The idea in one minute
1. **Drop Volume Shaper onto a bass, pad, synth, or bus and pick a preset.** A newly added Volume Shaper starts on **Sidechain > Kick duck 1/4** (`Start: On the bar lines`, `Bands: Whole sound`, `Length: 1/4 note`, `Snap: 1/16`, `Depth: 100%`, `Smooth: 1 ms`, `Offset: 0%`, carving a clean concave dip from `0%` back to `100%` over the first half of every beat). Open **Preset** for **19 starting points** across **Sidechain**, **Gates**, **Swells**, and **Psytrance and EDM**.
2. **Watch the live display:**
   - **Green volume curve and shaded area:** shows the actual gain applied across one cycle (with **Depth** already factored in), against beat and 16th-note gridlines. The left edge marks **`0 dB`** at the top and the lowest dip at the bottom (`-∞ dB` at `Depth: 100%`, or `-6 dB` at `50%`).
   - **Header caption:** shows what triggers the curve and which bands follow it (for example `1/4 note per cycle, from the bar line` or `1/4 note from each note of Kick, only below 120 Hz`).
   - **White playhead line and dot:** sweeps across the curve in lockstep with the song (or from each triggering note/hit).
   - **Folded input / output waveform:** while audio passes through in the **web engine**, the last cycle's input peaks appear behind the curve in **grey** with the shaped output overlaid in **green** (fading out after `1.5 s` of silence), so you can line up a bass dip right around the waveform. *(In **421Thalamus**, the playhead sweeps live in bar-line and note-trigger modes while the audio shapes identically; the folded waveform overlay and the audio-hit trigger bar do not currently animate.)*
   - **Audio-hit trigger strip (far right, in `On hits of a track` mode):** shows the trigger track's live level in its track colour, a **yellow horizontal line** at the **Level** threshold, and a **yellow dot** at the top that flashes whenever a hit fires the curve *(animates in the **web engine**)*.
3. **Zero latency and click-free tweaks:** Volume Shaper adds `0` samples of delay, follows the song's exact position in live playback, bounces, freezes, and exports, and smoothly glides parameter or preset edits (`6 ms` in the web engine, `12 ms` in 421Thalamus) so tweaking while playing never clicks.

Tips:
- **Use a muted ghost kick for irregular patterns:** if your kick drops out in breakdowns or plays syncopated hits, set **Start** to **On notes of a track** and pick your Kick track (or a muted MIDI track carrying only the kick hits). Even when that trigger track is muted, its notes still start the curve, and between hits the sound rests cleanly at the curve's right-hand end.
- **Duck only the sub-bass to keep the punch and grit:** switch **Bands** to **Two bands**, set **Split** to `120 Hz` or `150 Hz`, and leave only **Low** lit. Your bass's upper harmonics and attack stay loud and steady while the sub gets out of the kick's way.
- **Make a razor-sharp vertical step:** drag two neighbouring white points onto the exact same horizontal grid line (one at `0%`, one at `100%`) — like **Psy roll gap (first 16th off)** — and dial **Smooth** to `0.5–1.5 ms` to kill clicks without softening the snap.

## Direct picture handles
- **White dots (`Point 1`, `Point 2`, …):** drag **up / down** to set the volume height (`0%` to `100%`) and **left / right** to move any inner point along the cycle (inner points stop at their neighbours so segments never cross, and snap horizontally according to **Snap**).
- **Linked edge dots (`Point 1` and the final point):** the first and last points stay pinned to the left and right edges. Dragging either edge dot up or down moves **both** edge dots to the same height so repeating loops wrap without a jump *(note: on asymmetric duck presets like `Kick duck 1/4` where `Point 1` starts at `0%` and the final point is at `100%`, dragging an edge dot will pull the other edge to match — see Troubleshooting below if you want a curve that starts at `0%` and rests at `100%`)*.
- **Small yellow dots (`Bend`):** appear halfway along every segment wider than `2%` of the cycle. Drag **up / down** (`−1.00` to `+1.00`) to bend a straight line into a fast concave scoop (`−0.35` to `−0.50`, ideal for tight kick ducks) or a slow convex swell (`+0.25` to `+0.40`).

## What each control does, in sound terms

### Toolbar row 1: Start trigger and Frequency bands
- **Start** (3 modes, default **On the bar lines**, menu): decides what launches each pass of the curve:
  - **On the bar lines**: loops continuously locked to the song's bar lines (like a sample-exact tempo-synced shaper).
  - **On notes of a track**: starts a single pass of the curve whenever a note begins on the chosen trigger track (including muted tracks and clips). Between triggers, the curve rests at its right-hand endpoint. *(In the **web engine**, playing live MIDI notes on the trigger track also fires the curve immediately; in **421Thalamus**, scheduled clip notes fire it.)*
  - **On hits of a track**: listens to the chosen track's audio (tapped after its effects and before its fader, so muted trigger tracks still work) and starts a single pass whenever the signal crosses **Level**. Built-in `40 ms` peak release, `60 ms` minimum gap between triggers, and `−6 dB` reset hysteresis stop rapid double-triggers.
- **Track picker** (`Choose a track` / track name button, shown when **Start** is not **On the bar lines**): picks which track triggers the curve. Automatically pre-selects a track named like `ghost` or `kick` / `bd` when available; group tracks and tracks that would form a routing feedback loop are disabled.
- **Notes filter** (`Every note` / `Only …` button, shown in **On notes of a track** mode): lets you trigger on **Every note** of the chosen track, or restrict triggering to **one specific pitch** — for example **Only Kick** on a Drum kit track (pad names appear automatically for Drum kits).
- **Level** (`−48 dB` to `−6 dB` in `6 dB` steps, default `−24 dB`, menu, shown in **On hits of a track** mode): how loud the trigger track must peak to fire the curve. Lower it (`−36` to `−48 dB`) if soft hits are missed; raise it (`−18` to `−6 dB`) if bleed or tails trigger falsely.
- **Bands** (3 modes, default **Whole sound**, menu): splits the audio with phase-aligned `24 dB/oct` Linkwitz–Riley crossovers so you can duck only chosen frequency ranges:
  - **Whole sound**: shapes the entire frequency range with no crossover filtering.
  - **Two bands**: splits at **Split** (`60`, `80`, `100`, `120`, `150`, `200`, `250`, `300`, `400`, or `500 Hz`; default `150 Hz`) into **Low** and **High**.
  - **Three bands**: splits at **Split** (`60` to `500 Hz`, default `150 Hz`) **and** a second crossover (`800 Hz`, `1 kHz`, `1.5 kHz`, `2 kHz`, `2.5 kHz`, `3 kHz`, `4 kHz`, `5 kHz`, or `8 kHz`; default `2.5 kHz`) into **Low**, **Mid**, and **High** (with an all-pass phase matcher on the low band so all three bands recombine flat).
- **Low / Mid / High buttons** (toggle buttons, shown in **Two bands** and **Three bands** modes): lit green = that band follows the drawn curve; unlit = that band passes straight through untouched. Defaults to **Low** on so multiband mode immediately ducks only the sub. *(If every active band is lit, Volume Shaper automatically bypasses the crossover filters for bit-clean full-band shaping.)*

### Toolbar row 2: Preset, Timing, Snap, and Curve tools
- **Preset**: 19 starting points across **Sidechain**, **Gates**, **Swells**, and **Psytrance and EDM**.
- **Length** (7 choices, default **`1/4 note`**, menu): how long one full pass from left to right lasts — **`1/16 note`**, **`1/8 note`**, **`1/4 note`**, **`1/2 note`**, **`1 bar`**, **`2 bars`**, or **`4 bars`**.
- **Snap** (3 choices, default **`1/16`**, menu): horizontal grid snapping when dragging inner points — **`1/16`** (16th notes of the song), **`1/32`** (32nd notes), or **`Off`** (free placement). Inside short cycles (`1/16 note` and `1/8 note`), the snap grid automatically subdivides so you always have at least 8 snap stops across the display.
- **Smooth segments** (checkbox, default **off**): rounds every straight segment into a smooth S-shaped cosine curve (before any yellow **Bend** is applied). Ideal for silky tremolos and gentle breathing pumps.
- **Six curve-editing buttons** (each records a single Undo step):
  - **Add point**: inserts a new white point halfway across the widest horizontal gap on the curve, right on the existing line so the sound does not jump.
  - **Remove point**: removes the last inner point (down to a minimum of 2 points: start and end).
  - **Invert**: flips the entire curve upside down (`100%` becomes `0%` and vice versa).
  - **Reverse**: mirrors the curve left to right and flips each segment's bend to match.
  - **Double**: squashes the curve into the first half and repeats it in the second half to double the speed within the same **Length**. *(Works cleanly when the curve starts and ends at the same height — see Troubleshooting if doubling a duck preset.)*
  - **Flat**: resets the curve to a flat `100%` line so audio passes unchanged.

### Side-rail dials (open by default; click Params / eye button to fold)
- **Depth** (`0 to 100%`, default `100%`, dial): scales how far the curve pulls the volume down.
  - **`0%`**: no ducking — sound passes flat at `0 dB`.
  - **`20 to 55%`**: subtle bus breathing (`−2 dB` at `20%`) up to medium musical pumping (`−6 dB` at `50%`).
  - **`100%`**: full silence (`-∞ dB`) wherever the curve touches the bottom.
- **Smooth** (`0 to 20 ms`, default `1 ms`, dial): one-pole smoothing on the gain envelope to soften vertical jumps without shifting the timing of the curve.
  - **`0 ms`**: instant raw curve (can click on vertical steps, useful for deliberate glitch chops).
  - **`0.5 to 2 ms`**: default sweet spot — removes clicks on hard psytrance steps and kick ducks while keeping attacks razor-sharp.
  - **`3 to 20 ms`**: rounds sharp corners into softer, warmer swells.
- **Offset** (`0 to 100%`, default `0%`, dial): shifts the curve horizontally along its cycle without redrawing points (`25%` shifts by a quarter cycle, `50%` shifts by half a cycle). Great for nudging a pump slightly earlier/later to match a swung groove, or shifting a gate onto the offbeat.

### Built-in presets (19)
- **Sidechain (6):** Kick duck 1/4 *(initial preset)*, Short duck, Long pump, Gentle pump (`Depth 55%`), Half-time pump (`1/2 note`), Psy roll gap (first 16th off) (`Smooth 0.5 ms`).
- **Gates (4):** Gate 1/8 (`1 bar`), Gate 1/16 (`1 bar`), Off-beat 1/8 (`1/4 note`), Trance 3-3-2 (`1/2 note`).
- **Swells (3):** Swell 1 bar (`Smooth 3 ms`), Swell 2 bars (`Smooth 3 ms`), Tremolo 1/8 (`Depth 60%`, `Smooth segments` on).
- **Psytrance and EDM (6):** Kick room, rolling bass (`1/4 note`, `Smooth 0.5 ms`), Rolling bass, soft edge (`1/4 note`, `Smooth 1 ms`), Lead pump, 6 dB (`Depth 50%`, `Smooth 2 ms`), Master breathe, 2 dB (`Depth 20%`, `Smooth 3 ms`), Chop 1/16 (`1/16 note`, `Smooth 1 ms`), Riser swell 4 bars (`4 bars`, `Smooth 3 ms`).

## Four quick recipes (starting points)

1. **Psytrance rolling bass locked cleanly behind the kick.** Put Volume Shaper on your rolling bass track and load **Psytrance and EDM > Kick room, rolling bass** (or **Rolling bass, soft edge** if you hear a click on the first 16th note). Leave **Start** on **On the bar lines** for a steady 4/4 kick, or switch **Start** to **On notes of a track** and pick your Kick track so the bass opens up automatically during kickless fills. Switch **Bands** to **Two bands** (`Split: 120 Hz`, only **Low** lit) if you want the upper click of the first bass note to cut through while the sub stays 100% clear of the kick.
2. **Ghost-kick sidechain ducking for syncopated pads & chords.** Create a muted MIDI track named `Ghost Kick` and place short notes wherever you want a pump (even over breaks where the real kick stops). Put Volume Shaper on your pad or chord group, load **Sidechain > Long pump** (or **Gentle pump**), set **Start** to **On notes of a track**, and choose **Ghost Kick**. Every ghost note fires one clean `1/4`-note pump and returns smoothly to `100%` when the ghost notes stop.
3. **Audio-triggered bass duck from a drum loop or audio kick.** Put Volume Shaper on your bass, load **Sidechain > Short duck**, set **Start** to **On hits of a track**, and pick your audio Kick track. Set **Bands** to **Two bands** (`Split: 120 Hz`, **Low** lit). Play the loop and adjust **Level** (`−24 dB` default) so the kick hits trigger the curve reliably while quiet percussion or rumble does not.
4. **4-bar tension riser & crisp trance gate.** Put Volume Shaper on a white-noise sweep or synth drone and load **Psytrance and EDM > Riser swell 4 bars** (`4 bars`, `Smooth 3 ms`) so it builds across four bars and cuts dead cleanly on the downbeat of the drop. Or drop it on a sustained synth chord with **Gates > Trance 3-3-2** (`1/2 note`), pull **Depth** back to `80%` so a faint tail breathes underneath, and follow with [Echo Tape](echo-tape.md) or [Hall](hall.md).

## If it does not sound right
- **I cannot find Volume Shaper in the track's `＋ Add effect` menu:** open the **Effects browser** panel and look under **Modulation**, or open the Mixer's **＋ Add effect** grid under **More**. You can also add it automatically from **Kick and Bass Lab** (*Lock the bass to the kick*).
- **My track stays silent between kicks in `On notes of a track` or `On hits of a track` mode:** in triggered modes, the sound rests at the **final right-hand point's** height after a cycle finishes. Make sure the right-hand edge of your curve is at `100%` (not `0%`). Because dragging `Point 1` or the final point moves both edges together, if you want a curve that starts at `0%` and rests at `100%`, start from one of the **Sidechain** presets (or put an inner point at `x = 0` at `0%` while keeping the outer edges at `100%`).
- **Clicking `Double` on a duck preset left the second half flat:** **Double** is designed for closed loops whose start and end are at the same height (such as **Gate 1/8**, **Trance 3-3-2**, or **Tremolo 1/8**). To double the speed of an asymmetric duck preset like **Kick duck 1/4**, change **Length** from `1/4 note` to `1/8 note` instead.
- **In `On hits of a track` mode, the curve either never triggers or triggers constantly:** check that you picked the right **Track**, then adjust **Level** — lower it (`−36` to `−48 dB`) if quiet hits are missed, or raise it (`−18` to `−6 dB`) if noise or tails keep re-triggering it. Also note that in **On hits of a track** mode, if the trigger track has high-latency effects (like Linear-phase EQ or a look-ahead Compressor) before its fader, **On notes of a track** or [Ducker](ducker.md) will stay tighter in time.
- **Switching from Three bands to Two bands turned my shaping off:** in **Two bands** mode the two buttons correspond to **Low** and **High** (slots 1 and 2). If only **High** was lit in **Three bands** mode (slot 3), re-click **High** after switching to **Two bands** so it lights green again.
- **I hear clicks on sharp steps:** raise **Smooth** slightly from `0 ms` to `0.5–2 ms` — it smooths only the instant step edge without delaying the rest of the curve.
- **The folded waveform overlay or audio-trigger bar does not show while playing:** those live visual overlays currently draw in the **web engine**; in **421Thalamus**, the audio shaping, frequency-band splitting, and note/hit triggering run normally while the waveform overlay stays hidden.
