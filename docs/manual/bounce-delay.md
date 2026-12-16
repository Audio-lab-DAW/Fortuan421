# Bounce Delay: a plain-language guide

Bounce Delay creates repeats that land like a real bouncing ball — speeding up into a tight ratchet as the ball comes to rest, swelling in reverse into a dramatic wind-up, or stepping evenly across the stereo field, all locked to your song's tempo or set in milliseconds. Use it for rhythmic psytrance snare rolls, accelerating vocal or synth throws, reverse build-ups, tight marble-like percussion scatter, or wide multi-tap stereo echoes. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Delay & space** in the left **Effects** browser.

*(Want a standalone bouncing-ball **instrument** with Wood, Glass, Metal, String, and Drum resonators? See [Bounce](bounce.md). Want a bouncing-ball generator for **MIDI notes** with scales, melodies, and chords? Use [Bouncy Notes](bouncy-notes.md). Want a classic stereo or ping-pong delay with feedback-loop filters, diffusion, and ducking? Use [Echo delay](echo-delay.md).)*

(Source of every name, range, and default below: `FXDEF.bdelay`, `BDP`, `bdTaps`, `BDelay` (`BDWL`), `bdDraw`, `DTIP`, `FXSPEC.bdelay`, and `DVSTART.bdelay`/`DVDOCK` in `index.html`, plus `al::dly2::BounceDelay` in `native/engine/core/dev_dly2.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Bounce Delay onto a track and pick a starting point.** A newly added Bounce Delay loads **`Falling ball 1/4`** (`First gap: 1/4`, `Length is: The first gap`, `Bounces: Get faster (falling ball)`, `Bounciness: 70%`, `Bounces: 10`, `Fade: 22%`, `Pan sweep: 60%`, `Feedback: 0%`, `Tone: 9000 Hz`, `Mix: 35%`). Open the **Preset** menu in the header (or click **`‹` / `›`**) to browse **14 built-in presets** across three groups.
2. **Read the live flight display:**
   - **White launch dot (far left):** the incoming dry hit where the ball drops.
   - **Cyan parabolic arcs:** the ball's flight between repeats. Taller arcs represent longer gaps, and lower arcs represent shorter gaps (following real falling-ball physics, where arc height scales with the square of the gap time).
   - **Glowing landing dots along the floor:** every dot is one repeat. **Dot size** shows how loud that repeat is (controlled by **Fade**), and **dot colour** shows its stereo position from **cyan-blue on the left** through **green in the centre** to **amber-gold on the right** (controlled by **Pan sweep**).
   - **Running amber ball:** rides the arcs in real time (synced to song time while playing, or looping on the clock when stopped, with a short `0.35 s` pause between rounds) so you can see the rhythm at a glance.
   - **Bottom timing readout:** shows `first gap … · all <N> bounces …` (the exact length of the first gap and the total duration of one full round).
3. **Folded by default (dock only):** Bounce Delay opens with its right-hand side rail tucked away so the flight curve fills the panel, and has no draggable handles on the picture itself. **Hover** the device to reveal the bottom dock (which holds all three dropdowns and all eight dials), or click the **eye** button in the title strip to pin the full side rail open.

Tips:
- **Two ways to time a round:** set **Length is** to **`The first gap`** when you want the *first* echo on a beat (for example `1/4` or `1/8 dotted`) and the rest to tumble after it; switch **Length is** to **`The whole round`** with `1/2` or `1 bar` when you want all bounces together to fit neatly inside one exact musical bar or half-bar.
- **Reverse mode flips loudness as well as timing:** choosing **Bounces: `Get slower (ball in reverse)`** reverses both the gap spacing *and* the fade curve — repeats start fast and quiet, then spread out and swell louder into the final landing, making instant reverse-style transitions and build-ups.
- **Feedback restarts the whole round:** turning up **Feedback** sends the buffer at the *last* bounce back into the start of the delay through a soft limiter, so the entire sequence of bounces plays again and again without ever clipping or running away.
- **50% Mix keeps dry at full level:** from `0%` to `50%`, the dry sound stays untouched at full volume while the bounces rise underneath it; from `50%` to `100%`, the bounces stay at full level while the dry sound fades out (`100%` is wet-only, ready for a return track).

## What each control does, in sound terms

### Header
- **Power (`⏻`)** and **Preset** (`‹` / `›` arrows and menu): bypass the effect or switch between **14 built-in presets** (**Bounce**, **More shapes**, **Psytrance**).
- **Eye button:** toggles the right-hand side rail open or folded (when folded, hovering the panel opens the bottom dock).

### Rhythm and shape selectors (top row in the dock and rail)
- **First gap** (`sync`, default **`1/4`**): chooses the musical note length for the timing reference, locked to song tempo (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`), or **`Milliseconds`** to use the free **Time** dial instead. Total base length `T` is clamped between `10 ms` and `6.00 s` (and all repeats stay within the device's `13+ s` stereo buffer).
- **Length is** (`fit`, default **`The first gap`**): decides what **First gap** (or **Time**) measures.
  - **`The first gap`:** the very first gap equals your chosen length, and each bounce multiplies that gap by **Bounciness** (so the full round runs longer than one gap).
  - **`The whole round`:** automatically scales the first gap down so that **all** bounces combined take *exactly* your chosen length (for example, 12 accelerating bounces fitting inside exactly `1 bar`).
- **Bounces** (`shape`, default **`Get faster (falling ball)`**): sets the rhythmic contour.
  - **`Get faster (falling ball)`:** classic bouncing ball — gaps shrink by **Bounciness** on each bounce and grow quieter by **Fade**.
  - **`Get slower (ball in reverse)`:** reversed ball — starts with rapid, quiet taps that widen and swell louder toward the last bounce.
  - **`Stay even`:** equal gaps between every tap (**Bounciness** is ignored and treated as `100%`), turning Bounce Delay into a clean multi-tap rhythmic delay with pan sweep and per-tap fade.

### Dials (dock and side rail)
- **Time** (`20 ms` to `2000 ms`, default `500 ms`): sets the reference length in milliseconds. Moving **Time** automatically switches **First gap** to **`Milliseconds`** (`free`). Short times (`50–150 ms`) give tight marble rattles or slap-flams; longer times (`300–1000 ms`) create spacious rhythmic cascades.
- **Bounciness** (`30%` to `95%`, default `70%`): how much of the previous gap each new bounce keeps. **`50%`** halves every gap (`1/4 → 1/8 → 1/16 → 1/32` — a strict musical ratchet); **`67%`** creates a triplet-like roll; **`80–90%`** stretches into a long, gentle slowdown or speedup. Has no effect when **Bounces** is **`Stay even`**.
- **Bounces** (`2` to `24`, default `10`): total number of repeats (taps) in one round. Changing **Bounces** (or any timing/level/pan control, or the song tempo) smoothly crossfades the old taps into the new ones over **`30 ms`** with no clicks.
- **Fade** (`0%` to `60%`, default `22%`): how much quieter each repeat is than the one before it (`0%` = every bounce at equal volume; `22%` ≈ `−1.9 dB` per bounce; `60%` ≈ `−6.7 dB` per bounce). In **`Get slower (ball in reverse)`** mode, **Fade** runs in reverse so the earliest taps are softest and the final tap lands at full level.
- **Pan sweep** (`−100%` to `+100%`, default `+60%`): pans the repeats smoothly across the stereo field using equal-power panning. Positive values sweep from **left to right** (`+100%` = hard left on bounce 1 to hard right on the last bounce); `0%` keeps all bounces centred; negative values sweep from **right to left**.
- **Feedback** (`0%` to `80%`, default `0%`): sends the audio at the end of the round (the last bounce's delay position) back into the delay input through a soft limiter, so the entire bounce pattern repeats again, quieter each time, without running away. Because feedback taps the buffer before **Fade** and **Tone**, a repeated round still comes back cleanly at the chosen **Feedback** level even when **Fade** is high.
- **Tone** (`400 Hz` to `18000 Hz`, default `9000 Hz`): smooth low-pass filter across the summed wet bounces. Lower it (`1500–4500 Hz`) for warm, woody, rubber-ball echoes that stay out of bright hi-hats and vocals; raise it (`12000–18000 Hz`) for crisp, glassy taps.
- **Mix** (`0%` to `100%`, default `35%`): balances dry input against the bounces (`0%` = dry only; `0–50%` keeps dry at full level and raises wet up to `100%`; `50–100%` keeps wet at full level and fades dry down to `0%`; `100%` = wet only).
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`, vertical bar on the far right): final output trim for the whole device (dry + wet). Double-click to reset to `0 dB`.

### Built-in presets (14)
- **Bounce (7):** Falling ball 1/4 *(default)*, One round in a bar, Ratchet (halving), Wind up (reverse), Ping from left to right, Even taps with feedback, Marble (fast and tight).
- **More shapes (4):** Dark rubber ball, Glass marble, bright, Triplet steps, Wide scatter.
- **Psytrance (3):** Roll into the next beat 1/16, Dotted 1/8, steady, FX wind-up 1 bar.

## Four quick recipes (starting points)

1. **Tight one-bar psytrance snare or vocal ratchet.** Load **Bounce > One round in a bar**, set **First gap** to **`1/2`** (or **`1 bar`**), **Length is** to **`The whole round`**, **Bounciness** to **`62%`**, **Bounces** to **`10`**, **Fade** to **`20%`**, **Pan sweep** to **`+80%`**, **Tone** to **`7500 Hz`**, and automate **Mix** up to **`45%`** on the last hit before a drop. The repeats accelerate cleanly across the stereo field and finish right on the downbeat.
2. **Reverse build-up swell.** Load **Psytrance > FX wind-up 1 bar** (`First gap: 1 bar`, `Length is: The whole round`, `Bounces: Get slower`, `Bounciness: 70%`, `Bounces: 12`, `Fade: 20%`, `Pan sweep: +80%`), raise **Fade** to **`35%`** and **Mix** to **`50%`**, and trigger a single clap, crash, or synth stab at the start of the build bar. Tiny rapid echoes bloom louder and wider into the final landing.
3. **Classic dotted-1/8 lead tap cascade.** Load **Psytrance > Dotted 1/8, steady** (`First gap: 1/8 dotted`, `Bounces: Stay even`, `Bounces: 5`, `Fade: 30%`, `Pan sweep: +60%`, `Tone: 7000 Hz`, `Mix: 25%`). Unlike a regular feedback delay, you get an exact 5-repeat dotted-eighth trail that sweeps cleanly left-to-right and stops dead after the fifth tap, keeping fast arrangements uncluttered.
4. **Glassy marble percussion scatter.** Load **More shapes > Glass marble, bright** (`First gap: Milliseconds`, `Time: 90 ms`, `Bounciness: 85%`, `Bounces: 18`, `Fade: 15%`, `Tone: 14000 Hz`), set **Pan sweep** to **`−85%`** (right-to-left) and **Mix** to **`30%`**, and feed a rimshot or plucked percussion hit into it for a crisp, sparkling burst of bouncing micro-echoes.

## If it does not sound right
- **I cannot find Bounce Delay in the track `＋ Add effect` popup:** Bounce Delay is currently listed in the left **Effects** browser under **Delay & space** (drag it onto the track or click to add it from the browser).
- **Turning Bounciness does nothing:** check the **Bounces** selector — in **`Stay even`** mode all gaps are equal, so **Bounciness** is ignored. Switch **Bounces** to **`Get faster (falling ball)`** or **`Get slower (ball in reverse)`**.
- **The bounces end too early or stretch past the bar:** switch **Length is** to **`The whole round`** and set **First gap** to **`1/2`**, **`1 bar`**, or **`2 bars`** so Bounce Delay fits every single tap inside that exact span automatically.
- **I tried dragging dots on the picture and nothing moved:** Bounce Delay's flight canvas is a live visual display with no direct handles. Hover the device to open the bottom dock, or click the **eye** button in the header to keep the side rail open.
- **Turning Feedback up makes a second loud round even with high Fade:** **Feedback** feeds the raw delayed signal at the last tap back into the start of the round before **Fade** and **Tone** are applied, so each new round starts cleanly at the **Feedback** percentage rather than disappearing. Lower **Feedback** (`15–35%`) for gentle repeating rounds, or set it to `0%` for one self-contained bounce.
- **Moving the Time dial broke tempo sync:** moving **Time** automatically switches **First gap** to **`Milliseconds`**. Pick a note value (such as `1/4` or `1/8 dotted`) in **First gap** to lock back to song tempo.
