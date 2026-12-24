# LFO Shaper: a plain-language guide

LFO Shaper lets you draw any repeating curve and lock it to your song's tempo (or run it freely in Hz) to rhythmically chop **Volume** (trance gates, sidechain pumps, tremolos), sweep a resonant low-pass **Filter** (wobbles, risers, acid pulses), or move stereo **Pan** left and right (auto-pan and ping-pong). Instead of being stuck with basic sine or square shapes, you can drag points directly on the display, bend any segment into a sharp scoop or soft swell, or reshape the whole loop in one click with six curve tools. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and sits in **Modulation** (in both the track **＋ Add effect** menu and the Effects browser).

*(Need a kick-triggered or multi-band volume ducker with audio or MIDI sidechain input? Use [Ducker](ducker.md) or [Volume Shaper](volume-shaper.md). Want a step-and-freehand pulse gate with built-in phaser and 3D width? Use [Fractal](fractal.md). Want an envelope-following filter with twelve classic models? Use [Auto Filter](auto-filter.md). Want beat-synced turntable stops and stutters? Use [Tape Stop / Stutter](tape-stop.md).)*

(Source of every name, range, and default below: `ND('shaper')`, `FXSPEC.shaper`, and `DVSTART.shaper` in `index.html`, and the native engine in `native/engine/core/dev_lfosh.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The five small signs beside the picture change the whole curve at once: **Invert**, **Reverse**, **Double** (twice in the same time), **Flat** (a line that leaves the sound as it is) and **Random**. A right-click on the picture lists the same by name. Each is one step to undo.
- With the target Pan, Flat stands in the middle.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop LFO Shaper onto a pad, bass, synth chord, or drum loop and pick a preset.** A newly added LFO Shaper starts on **Trance gate > Gate 1/4 pulse** (`Target: Volume`, `Cycle length: 1 bar`, `Depth: 100%`, `Phase: 0%`, `Smooth segments: off`, four equal beat pulses). Open **Preset** for **32 starting points** across **Trance gate**, **Sidechain pump**, **Tremolo**, **Auto-pan**, **Filter**, and **Psytrance**.
2. **Watch the live display:**
   - **Curve editor (main area):** colour-coded to your chosen **Target** — **green** (`VOLUME`), **cyan** (`CUTOFF`), or **purple** (`PAN`) — with beat gridlines and a top-right readout showing the active cycle length and duration in seconds (for example `1 bar · 2 s per cycle` at `120 BPM`).
   - **Glowing white playhead dot:** sweeps across the curve in lockstep with the song's position (shifted by **Phase**) so you can see the exact spot shaping your sound right now.
   - **`OUT` bar meter (far right):** shows the live output peak level *(animates in the **web engine**; in **421Thalamus**, the playhead dot sweeps live while the `OUT` bar stays idle)*.
3. **Folded by default:** LFO Shaper opens with its side rail tucked away so the drawn curve fills the panel. Click the **eye** button in the top-right header whenever you want the four dials (**Depth**, **Free rate**, **Phase**, **Filter cutoff**); the **Target**, **Cycle length**, **Smooth segments**, and six curve-editing buttons are always visible right in the toolbar.

Tips:
- **In 421Thalamus, hard gates stay click-free automatically:** 421Thalamus evaluates the curve on every single sample directly from the song's beat, glides **Depth** and **Filter cutoff** smoothly (`6 ms`), and rounds vertical jumps with a tiny `0.5 ms` edge so sharp trance gates stay punchy without clicking. Live playback, automation, and exports follow the exact same song position.
- **Chain two LFO Shapers for compound motion:** put one on **Volume** (for example a `1 bar` sidechain pump or `1/8` trance gate) and a second on **Filter** (`4 bars` ramp up) or **Pan** (`1/8 dotted` auto-pan) so the sound pumps, opens, and drifts across stereo all at once.
- **Pan top/bottom orientation:** in **Pan** mode, the top of the graph (`100%`) pans **right** and the bottom (`0%`) pans **left** in both engines *(the small `L` and `R` labels drawn along the right edge of the grid are currently swapped relative to the sounding stereo position)*.

## Direct picture handles
- **White dots (`Point 1`, `Point 2`, …):** drag **up / down** to set the height (`0%` to `100%`) and **left / right** to move any inner point along the cycle (inner points stop just before their neighbours so segments never cross).
- **Loop-locked edges (`Point 1` and the final point):** the first and last points stay pinned to the left and right edges and automatically share the same height — dragging either one moves both together so the loop wraps cleanly back to the start.
- **Small yellow dots (`Bend`):** appear at the midpoint of every segment wider than `2%` of the cycle. Drag **up / down** (`−1.00` to `+1.00`) to curve a straight line into a snappy concave scoop (great for tight sidechain ducks) or a full convex swell.

## What each control does, in sound terms

### Toolbar: Target, Cycle length, and Smooth segments
- **Preset**: 32 starting points across **Trance gate**, **Sidechain pump**, **Tremolo**, **Auto-pan**, **Filter**, and **Psytrance**.
- **Target** (3 modes, default **Volume**, menu): chooses what the drawn curve moves:
  - **Volume**: shapes track loudness from `1 − Depth` at the bottom (`0%`) up to unity gain at the top (`100%`). At `Depth: 100%`, bottom is total silence; at `Depth: 50%`, bottom dips halfway (`−6 dB`) while top stays at full level.
  - **Filter**: sweeps a resonant `12 dB/oct` low-pass filter (`Q ≈ 1.4 dB` gentle bite) downward from **Filter cutoff**. At the top of the curve (`100%`), the filter sits at **Filter cutoff**; pulling the curve to the bottom (`0%`) sweeps down by up to **6 octaves** (at `Depth: 100%`).
  - **Pan**: moves the stereo position smoothly across left and right using equal-power panning. The centre line (`50%`) is dead centre; moving away from the centre pans toward **Right** (upper half) or **Left** (lower half) by up to **Depth**.
- **Cycle length** (14 choices, default **`1 bar`** via *Gate 1/4 pulse*, menu): sets how long one full pass from left to right lasts:
  - **`Free (Hz)`**: unlocks from song tempo and uses the **Free rate** dial (`0.05` to `20 Hz`).
  - **13 tempo-locked lengths:** `1/32`, `1/16`, `1/16 dotted`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`, `4 bars`.
- **Smooth segments** (checkbox, default **off**): replaces sharp linear corners between points with smooth S-curved cosine transitions (before any **Bend** is applied). Turn it on to soften choppy gates into breathing waves or fluid tremolos without redrawing points.

### Curve-editing buttons
- **Add point**: inserts a new white point halfway across the widest horizontal gap on the curve, sitting right on the current line so the sound does not jump.
- **Remove point**: deletes the last inner point (keeps at least 3 points: start, one middle point, and end).
- **Invert**: flips the entire curve upside down — turns an on-beat gate into an off-beat gate, or a filter ramp-up into a ramp-down, in one click.
- **Reverse**: mirrors the curve left to right (and flips each segment's bend to match).
- **Double**: squashes the entire curve into the first half and repeats it in the second half, instantly doubling the rhythmic speed inside the same **Cycle length**.
- **Random**: generates a brand-new 6-to-11-point curve with random heights (about a third dropping to `0%` for rhythmic rests) and random bends.
- *(Tip: these six buttons take effect immediately, though they do not currently record an Undo step on their own — keep that in mind before clicking **Random** on a custom curve.)*

### Side-rail dials (click the eye button to show)
- **Depth** (`0 to 100%`, default `100%`, dial): controls how strongly the drawn shape affects the audio.
  - **`0%`**: no modulation — Volume stays flat, Filter stays parked at **Filter cutoff**, and Pan stays centred.
  - **`40 to 70%`**: gentle, musical pulse, soft filter motion, or subtle stereo drift.
  - **`100%`**: full mute-to-full-level gating, full 6-octave filter sweeps, or hard left/right ping-pong.
- **Free rate** (`0.05 to 20 Hz`, default `1.00 Hz`, logarithmic dial): sets the cycle speed in cycles per second when **Cycle length** is **`Free (Hz)`** — from a slow `20`-second drift (`0.05 Hz`) up to a buzzing `20 Hz` flutter. Ignored whenever a tempo-synced **Cycle length** is selected.
- **Phase** (`0 to 100%`, default `0%`, dial): shifts the curve horizontally along the timeline without redrawing it (`25%` shifts by a quarter of a cycle, `50%` shifts by half a cycle). Use it to slide a gate onto the offbeat, line up a pump with a swung groove, or offset two layers so they pan in opposite directions.
- **Filter cutoff** (`200 to 20000 Hz`, default `16000 Hz`, logarithmic dial): sets the ceiling frequency (top of the graph, `100%`) when **Target** is **Filter**. Lowering **Filter cutoff** (for example to `2500 Hz`) keeps the whole sweep warm and dark; raising it (`12–16 kHz`) lets the highs open completely at the peaks. Inactive when **Target** is **Volume** or **Pan**.

### Built-in presets (32)
- **Trance gate (7):** Gate 1/4 pulse *(initial preset)*, Gate 1/8 trance, Gate 1/16 stutter, Soft gate 1/8, Triplet gate, Syncopated 3-3-2, Offbeat 1/8.
- **Sidechain pump (5):** Sidechain 1/4 kick, Sidechain gentle, Sidechain 1/8, Deep pump (long), Snare ducks (2 and 4).
- **Tremolo (5):** Tremolo sine 1/8, Tremolo triangle, Square tremolo, Fast tremolo, Swell in and out.
- **Auto-pan (5):** Auto-pan sine 1 bar, Auto-pan triangle, Hard ping-pong 1/4, Ping-pong 1/8, Slow wide drift.
- **Filter (6):** Filter wobble 1/4, Filter ramp up (1 bar), Filter ramp down, Filter chop 1/8, Filter saw 1/8, 8-bar riser *(note: loads on `Cycle length: 4 bars`, the longest synced division; switch to `Free (Hz)` around `0.06–0.08 Hz` if you want a full 8-bar sweep)*.
- **Psytrance (4):** Rolling bass shape (145), Rolling bass shape, busy 16ths, Acid 1/16 filter pulse, Dotted 1/8 auto-pan.

## Four quick recipes (starting points)

1. **Classic trance-gated pad.** Put LFO Shaper on a lush sustained chord pad and load **Trance gate > Gate 1/8 trance** or **Syncopated 3-3-2**. Click the **eye** button and pull **Depth** back to `75–85%` if you want a subtle pad tail to breathe between chops, or tick **Smooth segments** for a softer, less staccato bounce. Follow with [Echo Tape](echo-tape.md) or [Hall](hall.md) so the chopped chords bloom into space.
2. **Tight psytrance rolling bass duck.** Put LFO Shaper on your rolling bass track and load **Psytrance > Rolling bass shape (145)** (carves out the first `40 ms` for the kick and rises cleanly over `70 ms` on every beat) or **Rolling bass shape, busy 16ths** (back in under `55 ms` for fast 16th lines). Drag the **yellow bend dot** on each rise to fine-tune how quickly the sub snaps back after the kick's punch.
3. **Sweeping acid filter pulse.** Put LFO Shaper on a bright sawtooth lead or bassline and load **Psytrance > Acid 1/16 filter pulse** (`Target: Filter`, `Cycle length: 1/16`, `Depth: 45%`) or **Filter > Filter saw 1/8**. Open the rail and automate **Filter cutoff** upward from `1200 Hz` to `14000 Hz` over an 8-bar build while the rhythmic 16th chop stays locked to the groove.
4. **Polyrhythmic stereo hats & percussion.** Put LFO Shaper on a steady 16th hi-hat loop or shaker and load **Psytrance > Dotted 1/8 auto-pan** (`Target: Pan`, `Cycle length: 1/8 dotted`, `Depth: 60%`). Because dotted 8ths drift across the 4/4 bar line, every hit lands in a slightly different stereo pocket — adjust **Depth** (`35–65%`) to keep the groove wide without pulling too hard to one ear.

## If it does not sound right
- **Moving Free rate does nothing:** check **Cycle length** — **Free rate** only runs when **Cycle length** is set to **`Free (Hz)`**. On any musical division (`1/32` to `4 bars`), speed is locked to the song's BPM.
- **Moving Filter cutoff does nothing:** check **Target** — **Filter cutoff** is only active when **Target** is set to **Filter**.
- **In Pan mode, the sound moves to the opposite speaker from the `L` / `R` labels:** the audio engine pans **Right** at the top of the curve and **Left** at the bottom; the `L`/`R` letters printed on the right edge of the display are currently inverted. Click **Invert** if you want to mirror an asymmetric pan pattern to the other side.
- **The `8-bar riser` preset resets every 4 bars:** `Cycle length`'s longest tempo-synced division is `4 bars`. For a full 8-bar sweep, switch **Cycle length** to **`Free (Hz)`** and set **Free rate** to `BPM / 1920` (about `0.063 Hz` at `120 BPM`, or `0.076 Hz` at `145 BPM`), or automate **Filter cutoff** across 8 bars in the arrangement.
- **Clicking Undo after Random or Invert did not restore my previous curve:** the six curve-editing buttons currently update the curve without pushing a separate Undo snapshot. Dragging a white point or yellow bend dot records Undo normally, so duplicate or remember your preset before hitting **Random**.
- **The `OUT` meter bar on the right stays empty while audio is playing:** the `OUT` peak meter currently animates in the **web engine**; in **421Thalamus**, the audio shaping and moving white playhead dot run live normally while the meter bar stays idle.
