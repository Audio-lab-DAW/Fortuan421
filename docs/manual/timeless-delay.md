# Timeless delay: a plain-language guide

Timeless delay is a character-rich, tempo-synced tape and dub delay with built-in feedback-loop **Drive**, **Tape** warmth, **Wow** pitch wobble, stereo **Width**, progressive **Diffusion**, and automatic **Duck**ing. Use it for warm dotted-quarter tape echoes, gritty dub throws that darken and saturate on every repeat, wobbly lo-fi cassette trails, wide shoegaze clouds, or runaway self-oscillating feedback loops. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and sits under **Space & time** in the track **＋ Add effect** menu (and **Delay & space** in the Effects browser).

*(Want a clean digital echo with true alternating left/right ping-pong? Use [Echo delay](echo-delay.md). Want multi-machine vintage tape models, swing, or a custom multi-tap rhythm grid in 421Thalamus? Use [Echo Tape](echo-tape.md).)*

(Source of every name, range, and default below: `FXDEF.tdelay`, `FXPRE.tdelay`/`FXSPEC.tdelay`, `vizTD`, `HND.tdelay`, `fxDevHtml`, `DVSTART.tdelay`, and `SND-14` (`sndDxCore`/`sndDxDefs`) in `index.html`, plus `tdl::TDelay` in `native/engine/core/dev_tdelay.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Timeless delay onto a track and pick a vibe.** A newly added Timeless delay starts on **Basics > Warm tape** (`Sync: 1/4 dotted`, `Feedback: 16%`, `Mix: 28%`, `Low cut: 180 Hz`, `High cut: 4500 Hz`, `Drive: 35%`, `Wow: 30%`, `Rate: 0.6 Hz`, `Width: 60%`, `Tape: 0%`, `Diffusion: 0%`, `Duck: 0%`). Open the **Preset** menu in the header (or click **`‹` / `›`**) to browse **28 built-in presets** across eight categories.
2. **Read the live display:**
   - **Dry bar (far left):** a tall white vertical bar marking the original sound.
   - **Echo trail (main area):** up to 40 glowing bars fading left to right across a subtle centre line. When **Ping-pong** is off, bars shift from warm amber to yellow across the tail; when **Ping-pong** is on, bars alternate cyan above and orange below the line. Turning up **Wow** adds a gentle horizontal wobble to the bars, and lowering **High cut** shortens them faster.
   - **Bottom readout:** shows current timing (`1/4 dotted` or `… ms`), `feedback …%`, and `drag the first echo`.
3. **Side rail open by default:** because Timeless delay has twelve sound controls, it opens with its full parameter rail visible — four dials on top (**Drive**, **Wow**, **Rate**, **Width**) and eight horizontal sliders below (**Time**, **Feedback**, **Mix**, **Low cut**, **High cut**, **Tape**, **Diffusion**, **Duck**), plus the vertical **Gain** strip on the far right. Click the **eye** button in the top-right header anytime to tuck the rail away.

Tips:
- **Drive multiplies how long repeats last:** **Drive** sits inside the feedback loop and boosts quiet signals as it saturates. At `Drive: 0%`, `Feedback: 50–65%` decays naturally; at `Drive: 40–60%`, `Feedback: 14–22%` already gives a long tail, and pushing Feedback much higher makes repeats build up into a continuous, saturated dub loop.
- **Want tape warmth without runaway feedback? Use Tape:** unlike **Drive**, the **Tape** slider adds soft asymmetric saturation and gentle top-end roll-off at **unity gain** for quiet signals — so you can warm up every repeat without having to lower **Feedback**.
- **Turn on High quality for driven repeats:** when device or project **Quality** is set to **High quality**, both **Drive** and **Tape** run at **2× oversampling with anti-aliasing (ADAA)**, keeping heavily driven dub and cassette tails smooth instead of harsh or metallic.
- **Mix is additive (dry stays at full volume):** `Mix` controls how loudly the wet echoes are added on top of the untouched dry sound (`0%` = dry only, `100%` = echoes equal in level to the dry signal).

## Direct picture handles
- **Orange dot (`Time · feedback`, on the first echo):** drag left / right to switch to **`free`** timing and set **Time** (`0.02 s` to `2.00 s`); drag up / down to set **Feedback** (`0%` to `98%`).
- **Green dot (`Mix`, right edge):** drag up / down to set **Mix** (`0%` to `100%`).
- **Small purple dot (`Wow`, left edge):** drag up / down to set **Wow** (`0%` to `100%`).
- **Drag the background (away from dots):** dragging sideways switches to **`free`** **Time** and adjusts the spacing; dragging up / down adjusts **Feedback**.

## What each control does, in sound terms

### Header
- **Preset** (`‹` / `›` arrows and menu): 28 ready-made settings across eight categories (**Basics**, **Tape**, **Clean**, **Ambient**, **Lo-fi**, **Dance**, **Psytrance**, **Endless (repeats build up)**). Switching presets resets **Tape**, **Diffusion**, and **Duck** to `0%`.
- **Time in** (`Milliseconds`, `1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`), the choice under the Time dial: a note value locks the repeat spacing to the project tempo and wins over the Time dial; **`Milliseconds`** lets the Time dial set any time.
- **Ping-pong** (button in the Output group): switches the delay input to mono-left feeding the feedback loop. Until 24 Dec 2026 choosing any preset switched it on by mistake (the app wrote the preset's "off" as a text the engine took for on); a song saved that way still shows and plays it on. *(Current app note: in both engines today, Timeless delay's Ping-pong wiring feeds the left delay back into itself rather than crossing to the right, so wet repeats stay on the left while the right stays dry. For wide stereo echoes in Timeless delay, leave **Ping-pong** off and turn up **Width**; for true alternating L/R ping-pong, use [Echo delay](echo-delay.md) or [Echo Tape](echo-tape.md).)*
- **Quality (High quality / Classic)** *(rail quality chip)*: **Classic** uses the standard feedback saturator; **High quality** runs both **Drive** and **Tape** at 2× oversampling with anti-aliasing so loud, distorted echoes stay clean of digital fizz.

### Side-rail dials (top row)
- **Drive** (`0%` to `100%`, default `35%` in Warm tape): smooth `tanh` saturation inside the feedback loop. Each repeat passes through it again, growing thicker and crunchier as it fades — and because Drive boosts small-signal gain in the loop, higher Drive makes echoes sustain longer (and can self-oscillate at moderate Feedback).
- **Wow** (`0%` to `100%`, default `30%` in Warm tape): sine-wave pitch wobble on the delay time (up to `±4 ms`). Low values (`5–25%`) add subtle analogue movement; high values (`50–90%`) create seasick lo-fi cassette warble and chorused ambient washes.
- **Rate** (`0.05 Hz` to `8.0 Hz`, default `0.6 Hz` in Warm tape): speed of the **Wow** wobble. Slow rates (`0.2–0.8 Hz`) mimic drifting tape reels; faster rates (`2–5 Hz`) give shimmery vibrato or chorus-like modulation.
- **Width** (`0%` to `100%`, default `60%` in Warm tape): stereo spread across the echoes. Raising **Width** makes the right channel's delay time up to **6% longer** than the left and swings the right channel's **Wow** in opposite phase to the left — turning centred repeats into a wide, drifting stereo image.

### Side-rail sliders (below the dials)
- **Time** (`0.02 s` to `2.00 s` / `20 ms` to `2000 ms`, default `0.375 s`): free repeat spacing. Moving this slider automatically sets **Sync** to **`free`**. Changes glide smoothly (`50 ms` tape-like glide) so sweeping or automating **Time** creates classic pitch-bending tape sweeps.
- **Feedback** (`0%` to `98%`, default `16%` in Warm tape): how much of each echo feeds back for the next repeat. Keep it lower (`10–22%`) when **Drive** is high for decaying trails, or raise it to build held dub loops and infinite washes.
- **Mix** (`0%` to `100%`, default `28%`): level of the wet echoes added on top of the untouched dry sound.
- **Low cut** (`20 Hz` to `2000 Hz`, default `180 Hz`): high-pass filter inside the feedback loop. Each repeat loses a little more bass, keeping kicks and sub-bass uncluttered (`250–500 Hz` works well for vocals, leads, and stabs).
- **High cut** (`800 Hz` to `20000 Hz`, default `4500 Hz`): low-pass filter inside the feedback loop. Each repeat grows darker than the one before (`2000–4500 Hz` for warm dub/tape; `8000–14000 Hz` for bright clean echoes).
- **Tape** (`0%` to `100%`, default `0%`): warm magnetic-tape stage inside the feedback loop. Adds soft, slightly lopsided saturation (at unity gain so it never makes Feedback run away), a `20 Hz` DC blocker, and a gentle high-frequency roll-off (down to `6.4 kHz` at `100%`) on every bounce.
- **Diffusion** (`0%` to `100%`, default `0%`): four staggered stereo allpass diffusers inside the feedback loop. At `0%` (bypassed) echoes stay crisp and rhythmic; at `25–50%` attacks soften; at `65–100%` repeats melt into a lush reverb-like cloud.
- **Duck** (`0%` to `100%`, default `0%`): lowers the wet echoes automatically while the dry sound plays (`3 ms` attack, `250 ms` release), letting repeats swell back cleanly in the rests. Bypassed at `0%`.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`, vertical bar on the far right): final output trim for the whole device. Double-click to reset to `0 dB`.

### Built-in presets (28)
- **Basics (5):** Warm tape *(default)*, Ping-pong 1/8, Dub space, Slapback, Wide shimmer.
- **Tape (5):** Dub echo, Cassette, Space echo, Bucket brigade, Slap tape 1/16.
- **Clean (4):** Dotted 1/8 clean, Triplet 1/8, Ping 1/4, Wide stereo 1/8.
- **Ambient (4):** Ambient bloom, Shoegaze, Dark wash, Frozen loop *(builds up into a held loop)*.
- **Lo-fi (2):** Warped tape, Worn out.
- **Dance (2):** Techno echo, Vocal throw.
- **Psytrance (4):** Psy trip, dotted ping-pong, Lead 3/16, low mix, Atmosphere 1/4 dark, FX throw 1/2.
- **Endless (repeats build up) (2):** Warm tape, building up *(old default)*, Ping-pong 1/8, building up.

## Four quick recipes (starting points)

1. **Warm, ducked dotted-quarter tape vocal.** Start from the default **Basics > Warm tape** (`1/4 dotted`, `Feedback 16%`, `Drive 35%`, `Wow 30%`, `Width 60%`), switch **Quality** to **High quality**, raise **Low cut** to **`320 Hz`**, add **Tape** **`35%`**, **Diffusion** **`20%`**, and **Duck** **`50%`**. The repeats stay warmly tucked behind the singing and bloom out with subtle stereo drift between phrases.
2. **Dark dub snare / synth throw.** Load **Basics > Dub space** (`1/4`, `Drive 55%`, `Low cut 300 Hz`, `High cut 2500 Hz`, `Wow 40%`, `Width 80%`), turn on **High quality**, add **Tape** **`45%`** and **Diffusion** **`30%`**, and automate **Mix** up on the last hit of a bar. For a runaway self-oscillating throw, push **Feedback** up toward **`30%`** and pull it back under **`15%`** when you want the tail to fade out.
3. **Wide psytrance lead echo.** Load **Psytrance > Lead 3/16, low mix** (`1/8 dotted`, `Mix 18%`, `Low cut 500 Hz`, `High cut 6000 Hz`, `Drive 10%`, `Wow 8%`, `Width 80%`) and add **Duck** **`35%`**. Keeps fast 16th-note melodies crisp while adding wide, subtly moving stereo depth.
4. **Dreamy lo-fi tape cloud.** Load **Tape > Cassette** (`1/8`, `Low cut 400 Hz`, `High cut 2600 Hz`, `Drive 55%`, `Wow 70%`), turn **Width** up to **`90%`**, raise **Tape** to **`60%`** and **Diffusion** to **`70%`**, and turn on **High quality**. Turns dry guitar, keys, or pads into a wide, softly warbling smeared haze.

## If it does not sound right
- **The echoes keep getting louder and never stop:** **Drive** boosts the feedback loop's gain — even `Feedback: 35–45%` will build into a continuous saturated loop when **Drive** is turned up (and the **Frozen loop** and **Endless** presets are designed to do this on purpose). Lower **Feedback** under **`15–20%`** (or turn **Drive** down and use **Tape** for warmth instead) to let the repeats fade cleanly.
- **With Ping-pong checked, repeats only come out of the left speaker:** right now Timeless delay's Ping-pong switch routes only the left side into the delay loop without crossing to the right. Untick **Ping-pong** and raise **Width** (`60–100%`) for lush stereo echoes in Timeless delay, or use [Echo delay](echo-delay.md) / [Echo Tape](echo-tape.md) when you want true bouncing left/right ping-pong.
- **Driven repeats sound harsh or fizzy:** switch the device's **Quality** chip to **High quality** so **Drive** and **Tape** run at 2× oversampling with anti-aliasing.
- **Repeats clutter fast vocals or leads:** raise **Duck** (`40–70%`) so echoes step back whenever the dry sound plays, and tighten **Low cut** (`300–500 Hz`) and **High cut** (`3000–5500 Hz`).
- **Turning Mix to 100% still lets the dry signal through:** Timeless delay adds wet repeats on top of the full-volume dry sound rather than fading dry out. For a 100%-wet-only return delay, use [Echo Tape](echo-tape.md) with **Blend** at `100%`.
