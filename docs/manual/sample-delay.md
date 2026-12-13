# Sample Delay: a plain-language guide

Sample Delay shifts a track slightly **later** or **earlier** in time — by milliseconds or down to a single audio sample — without colouring the tone, adding echoes, or using extra DSP power. Use it to line up layered drum hits so their transients lock together, fix a micro-timing offset between double-tracked recordings or hardware synths, pull a slow-attack pad or bass a few milliseconds ahead of the groove, or push hi-hats and claps subtly back in the pocket.

Sample Delay runs identically in both **421Thalamus** and the **web engine** (replacing the old timing nudge row that used to sit on each mixer strip), lives under **Stereo & utility** in the left **Effects** browser, and shows up in the Mixer's effects rack as **`SmplDly`**.

*(Want musical repeating echoes? Use [Echo delay](echo-delay.md), [Timeless delay](timeless-delay.md), [Bounce Delay](bounce-delay.md), or [Vector Delay](vector-delay.md). Want to flip or rotate phase angle rather than shift arrival time? Use [Phase Rotate](phase-rotate.md).)*

(Source of every name, range, and default below: `SDL`, `ND('sdly')`, `sdlMs`/`sdlSmp`/`sdlTxt`/`sdlSet`, `ndTb`, `ltNgMs`/`ltNgPlan`/`ltNgSet`, `mxLatPaint`, and `nbFx`/`nbScene` in `index.html`, plus `BusGraph::nudge`/`nudgeLead` in `native/engine/mix/bus_graph.h` and `native/engine/mix/scene_load.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Sample Delay onto a track (or Group or Return).** A newly added Sample Delay starts at **`In time (0)`** (`Delay: 0 ms`, unit **`ms`**). Open **Preset** in the header (or click **`‹` / `›`**) for **7 built-in presets** (`0`, `±1 ms`, `±5 ms`, `±10 ms`).
2. **Read the live timing display:**
   - **Centre-zero bar (`earlier` ← `in time` → `later`):** stretches **left in light blue** for negative (earlier) values and **right in amber** for positive (later) values. The scale expands around `0` so tiny `0.5–10 ms` adjustments are easy to read while the bar still covers the full `±200 ms` range.
   - **Dual-unit readout at the bottom:** always displays **both** milliseconds and samples side by side (for example `+5 ms · +240 smp`, with your active unit first), or `0 · in time` at zero.
   - **Top status line:** when negative (earlier), reminds you **`the other tracks wait <X> ms`**; if placed on the Master track, warns **`On the master it does nothing: use it on a track`**.
3. **Adjust in milliseconds or single samples:** turn the **Delay** knob on the right, click **`‹` / `›`** for exact 1-unit steps (hold **`Shift`** for 10-unit steps), type a number straight into the toolbar box, or click **`0`** to snap back in time.

Tips:
- **Positive = later, negative = earlier:** delaying a track **later** (`+`) simply holds that track's audio back by that exact number of samples. Playing a track **earlier** (`−`) holds **every other track** back by the same amount instead — keeping the whole song locked together at the cost of that much extra project latency.
- **Live playing stays immediate:** when you play an armed or keyboard-focused track live (with live delay-compensation bypass on), that played track ignores the early-shift wait of other tracks and keeps only its own positive delay so playing feels responsive.
- **Zero DSP cost and exact parity everywhere:** Sample Delay passes audio untouched inside the effect chain and feeds its offset directly into Fortuan's shared sample-accurate delay map — so live playback, full mix exports, and **Stems** match to the single sample in both **421Thalamus** and the **web engine**, even if automatic Delay Compensation is switched off.
- **Groups, Returns, and stacking:** putting Sample Delay on a **Group** track shifts every member track routed into it (adding to each member's own Sample Delay). A **Return** track can only be nudged **later** (`0` to `+200 ms`) because its audio arrives from other tracks' sends. Stacking multiple active Sample Delays on one track adds them together (clamped to `±200 ms` total), and clicking **`⏻`** lets you A/B any offset cleanly.
- **Static timing tool, not a chorus or pitch-bend delay:** Sample Delay sets a fixed track alignment offset when you adjust it — it does not modulate or sweep delay time continuously on every audio frame.

## What each control does, in sound terms

### Header & track latency badge
- **Power (`⏻`)** and **Preset** (`‹` / `›` arrows and menu): bypass Sample Delay (instantly removing its timing offset to A/B the groove or phase) or pick from **7 built-in presets** (**Basics**).
- **Eye button:** folds or reopens the right-hand side rail holding the **Delay** knob (starts open by default).
- **Track latency badge:** whenever a track has a non-zero Sample Delay, the track title bar in the device panel appends **`<±X> ms nudge`** alongside any plugin latency readout (hover it for a plain-English summary).

### Timing toolbar (under the display)
- **Unit (`ms` | `Samples`, default `ms`):** switches the **Delay** knob readout, step buttons, and input box between **milliseconds** and **samples** (computed at your current audio sample rate — for example `48000 Hz`, where `1 ms = 48 smp` and `±200 ms = ±9600 smp`). Hover **`Samples`** to see the active sample rate.
- **`‹` (earlier) and `›` (later):** nudge timing by **`1 ms`** (in **`ms`** mode) or **`1 sample`** (in **`Samples`** mode). Hold **`Shift`** while clicking to jump by **`10 ms`** or **`10 samples`**.
- **Value box:** click to type an exact offset (positive for later, negative with `-` or `−` for earlier; accepts decimals with `.` or `,` and ignores optional `ms`/`smp` suffixes). Press **`Enter`** (or click outside) to apply, or **`Escape`** to cancel.
- **`0` button:** resets Sample Delay straight back to **`0`** (`in time`).

### Side rail
- **Delay** (`−200 ms` to `+200 ms`, or equivalent samples at your current sample rate, default `0 ms`): continuous bipolar timing control. Drag up/right for **later**, down/left for **earlier**, or double-click to reset to `0`.

### Built-in presets (7)
- **Basics (7):** In time (0) *(default)*, 1 ms later, 1 ms earlier, 5 ms later, 5 ms earlier, 10 ms later, 10 ms earlier.

### Command Palette shortcuts
- **`Timing nudge: selected channel 1 ms earlier`** (`lt.nudgeEarly`): shifts the selected track **`1 ms` earlier**.
- **`Timing nudge: selected channel 1 ms later`** (`lt.nudgeLate`): shifts the selected track **`1 ms` later**.
- **`Timing nudge: reset the selected channel`** (`lt.nudgeReset`): resets the selected track back to **`0 ms`**.
- Running any of these commands adjusts the track's first active **Sample Delay** — and automatically inserts one at the start of the track's effect chain if the track does not have one yet (also migrating any legacy timing nudge from an older song).

## Four quick recipes (starting points)

1. **Lock a layered snare or clap transient sample-by-sample.** Solo your two layered drum tracks (for example a tight punch snare and a wider top clap). Drop **Sample Delay** on the top layer, switch **Unit** to **`Samples`**, and click **`‹`** or **`›`** (hold **`Shift`** for 10-sample jumps) while listening for the point where the attack snaps hardest and fullest instead of sounding flammy or hollow. Typical phase locks land within **`±10` to `±80 samples`** (`0.2–1.7 ms`).
2. **Give hi-hats or percussion a relaxed, laid-back pocket.** Add **Sample Delay** to your hi-hat or shaker track (or Group) and load **Basics > 5 ms later** (or type **`+8`** to **`+15 ms`**). Pushing hats slightly behind the kick and bass immediately opens up the transient space without editing a single MIDI note, and you can toggle **`⏻`** to hear the groove tighten or relax.
3. **Pull a slow-attack pad, vocal lead, or synth bass ahead of the beat.** Some heavily enveloped synths, strings, or breathy vocals feel slightly sluggish even when quantized to the grid. Load **Basics > 10 ms earlier** (or dial **`−6 ms`** to **`−18 ms`**) so the swell peaks right on the downbeat while the rest of the mix stays perfectly locked to it.
4. **Tighten a recorded hardware synth or acoustic double.** If a recorded audio clip arrived a few milliseconds late through an external interface or mic distance, drop **Sample Delay** on that track, type **`−2.5`** to **`−12 ms`** (or step in **`Samples`**), and check with the kick or metronome until the attacks land dead centre.

## If it does not sound right
- **I cannot find Sample Delay in the track's `＋ Add effect` popup:** open the left **Effects** browser and look under **Stereo & utility** (drag it onto the track or click to add it), or run **`Timing nudge: selected channel 1 ms later`** from the Command Palette to insert one automatically.
- **I put Sample Delay on the Master track and nothing happened:** Sample Delay shifts tracks *relative to one another*, so on the Master bus it has no effect (the display notes **`On the master it does nothing: use it on a track`**). Put it on an individual track or a Group track instead.
- **I cannot dial a negative (earlier) value on a Return track:** Return tracks receive audio from other tracks' sends, so they can only be delayed **later** (`0` to `+200 ms`). To make a return feel earlier, pull its pre-delay down inside the reverb/delay itself, or delay the dry tracks slightly later instead.
- **Sample Delay inside a Rack chain has no effect:** Sample Delay works at the track/bus level (in the track's main effect chain, outside any [Rack](rack.md)). Click **`⇥`** on the device card inside the Rack to move it out onto the track.
- **I froze the track With effects and my Sample Delay disappeared:** freezing **Without effects** keeps Sample Delay live and active on the track; freezing **With effects** locks track effects without baking the timing nudge into the audio file. Unfreeze to bring it back, or use **Freeze > Without effects** (or **Freeze up to** the device before Sample Delay) when you want to keep timing nudges active on a frozen track.
- **Setting a big negative offset made live playing feel different from playback:** negative Sample Delay holds every *other* track back so the nudged track arrives early, adding that much latency to playback — while a track you are playing live bypasses that wait so your keyboard stays immediate. Keep negative values small (`−1` to `−20 ms`) if you are still recording live parts, or prefer positive (`+`) delays on the other tracks when possible.
- **Automating the Delay knob does not create pitch-bend or swoosh effects:** Sample Delay is a static sample-accurate timing offset, not a modulated delay line. For live sweeping echoes and wobble, use [Timeless delay](timeless-delay.md), [Echo delay](echo-delay.md), or [Chorus / Flanger](chorus.md).
