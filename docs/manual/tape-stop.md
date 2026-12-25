# Tape Stop / Stutter: a plain-language guide

Tape Stop / Stutter creates beat-synced DJ turntable stops, half-time drops, double-speed fills, reverse flips, and rhythmic beat stutters, all driven by a **16-step pattern** locked to your song's tempo or triggered live on demand. Inside, it continuously records the last four seconds of stereo audio into a rolling tape buffer and manipulates playback speed or loops a short beat-synced slice whenever an active step (or the **Trigger** button) turns on, with clean `~1.4 ms` crossfades in and out so transitions never click. It reports **zero latency** and sits in **Space & time** (in the track **＋ Add effect** menu) and **Delay & space** (in the Effects browser).

*(Want rhythmic volume gates, sidechain pumps, or freehand chop patterns? Use [Fractal](fractal.md). Want tape echoes and pitch-gliding delays? Use [Echo Tape](echo-tape.md). Want a frozen stereo cloud or loop smear? Use [Blur](blur.md). Want a long gravitational pitch drop into darkness? Use [Black Hole](black-hole.md).)*

(Source of every name, range, and default below: the Tape Stop / Stutter panel, presets, display, handles, and `al-tstop` worklet in `index.html`, and the native engine in `native/engine/core/dev_modulation.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- **Reverse can listen.** With **Reverse from** above its lowest place, the tape only turns round where the step before has a peak over that level, and quiet sound plays on as it is. **Reverse** (Even, Gets faster, Gets slower, or Slow, fast, slow) chooses how fast it runs on the way back; the picture draws that speed.
- **Trigger** holds the effect on until you click it again, whatever the steps do, so you can play it by hand while the song runs.
- The four small signs beside the picture change the whole row at once: **Earlier** and **Later** move it one step along (what leaves at one end comes back at the other), **Random** makes another one, **Clear** takes all steps away. A right-click on the picture lists the same by name. Each is one step to undo.
- Stop time is pale while the effect is not Tape stop, Stutter size while it is not Stutter: they do nothing then.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or click steps on the grid.** A newly added Tape Stop / Stutter loads **Tape stop > Tape stop on bar end** (`Effect: Tape stop`, `Step size: 1/4`, `Stop time: 500 ms`, `Stutter size: 1/16`, **Step 4** active — beat 4 of bar 1 in a 4-bar cycle). Open **Preset** for 16 starting points across **Tape stop**, **Half and double**, **Reverse and stutter**, and **Psytrance**.
2. **Read the two-part live display:**
   - **Left side (16-step grid):** shows `STEPS · <Step size> each · <Effect>` at the top (plus **`● TRIGGER ON`** in red whenever **Trigger** is latched). The 16 numbered pads run from left to right in time with the song; subtle brighter backgrounds mark steps `1`, `5`, `9`, and `13` so you can spot each four-step group at a glance. Lit **cyan** pads trigger the effect, and the active playback step lights up **bright white with a cyan glow** as the transport passes over it.
   - **Right side (spinning platter):** a turntable platter whose arm turns at the current tape speed (`normal` in cyan while dry, turning **coral-red** while engaged with the live readout underneath: `0%–100% speed`, `50% speed`, `200% speed`, or `REVERSE`).
3. **Rail open by default:** Tape Stop / Stutter opens with its control rail visible so you can switch modes, step divisions, **Stop time**, and trigger buttons immediately. Click the **eye** button in the top-right header anytime to collapse the rail and keep only the step grid and platter.

Tips:
- **Adjacent active steps act as one continuous hold:** lighting several steps in a row (for example steps `13–16` for a one-beat stutter or steps `9–16` for a full-bar half-time drop) keeps the effect smoothly engaged across the whole span without re-triggering between steps.
- **Give long tape stops enough step time:** if **Stop time** is longer than your lit step(s), the pitch only slows partway down before snapping back to normal when the step ends. Light two or more steps in a row (or pick a wider **Step size**) when using long **Stop time** settings (`800–2000 ms`).
- **Web engine vs. 421Thalamus note:** full 16-step tempo-synced pattern triggering, custom **Stutter size**, and live platter speed feedback currently run in the **web engine**. In **421Thalamus** (the desktop native engine), the 16-step pattern does not yet fire automatically (only **Trigger (toggle)** engages the effect, **Stutter size** stays fixed, and the platter readout remains on `normal`).

## Direct picture interaction
- **Click any of the 16 step pads (`Step 1` to `Step 16`):** toggles that step **on** (cyan) or **off** (dark) immediately. Every click adds an Undo step so you can experiment freely.

## What each control does, in sound terms

### Preset and three mode selectors
- **Preset**: 16 starting points across **Tape stop**, **Half and double**, **Reverse and stutter**, and **Psytrance**.
- **Effect** (5 modes, default `Tape stop`):
  - **`Tape stop`**: smoothly brakes playback down to a dead halt over **Stop time** using a curved turntable ramp (dropping briskly at first, then easing cleanly to silence just below `2%` speed so nothing clicks or hangs on a hum).
  - **`Half speed`**: instantly plays the incoming audio at **`50%` speed** — one octave lower and half as fast — for heavy half-time drops and slowed breakdowns.
  - **`Double speed`**: plays from the rolling 4-second stereo tape buffer at **`200%` speed** — one octave higher and twice as fast — for energetic chipmunk fills and risers. *(Because audio cannot be read from the future, `Double speed` reads ahead through the 4-second rolling buffer, pulling material played up to four seconds earlier; let at least one bar play first so the buffer is full.)*
  - **`Reverse`**: flips the tape head backward at **`−100%` speed** the instant the step engages, playing the audio that just happened in reverse.
  - **`Stutter`**: captures a slice of length **Stutter size** immediately preceding the step and loops it tightly for as long as the step (or consecutive steps, or **Trigger**) stays active.
- **Step size** (`1/16`, `1/8`, `1/4`, `1/2`, `1 bar`; default `1/4`): sets how long each of the 16 steps lasts in musical time, which sets the total cycle length of the pattern:
  - **`1/16`**: 16 steps = **1 bar** — tight drum rolls, 16th-note stutters, and fast end-of-bar cuts.
  - **`1/8`**: 16 steps = **2 bars** — half-bar fills, 2-bar reverse flips, and full-on transition stutters.
  - **`1/4`**: 16 steps = **4 bars** — classic 4-bar phrase endings and pre-drop tape stops.
  - **`1/2`**: 16 steps = **8 bars** — slow phrasing and long half-time switches.
  - **`1 bar`**: 16 steps = **16 bars** — full-section turnarounds.
- **Stutter size** (`1/32`, `1/16`, `1/8`, `1/4`; default `1/16`): sets the repeated slice length **when Effect is `Stutter`**.
  - **`1/32` and `1/16`**: rapid buzz rolls, snare-style build-ups, and crisp glitch stutters.
  - **`1/8` and `1/4`**: chunky beat repeats and rhythmic gated chops.
  - *(Has no audible effect in `Tape stop`, `Half speed`, `Double speed`, or `Reverse` modes.)*

### Dial and three action buttons
- **Stop time** (`40 to 2000 ms`, default `400 ms`; `500 ms` in *Tape stop on bar end*, dial): sets how long the sound takes to wind all the way down to `0%` speed **when Effect is `Tape stop`**.
  - **`40–200 ms`**: sharp, punchy DJ brake or instant power-down cut.
  - **`250–600 ms`**: tight one-beat tape stop at typical dance/pop tempos (`120–145 BPM`).
  - **`800–2000 ms`**: long, dramatic meltdown across several beats or a full breakdown.
  - *(Has no audible effect in `Half speed`, `Double speed`, `Reverse`, or `Stutter` modes.)*
- **Trigger (toggle)**: latches the chosen **Effect** on continuously right now, overriding the 16-step pattern until you click it again (the display shows **`● TRIGGER ON`**). Ideal for live performance drops or testing a **Stop time** / **Stutter size** on the fly.
- **Clear steps**: turns all 16 steps off at once so you can paint a fresh pattern from scratch or use **Trigger (toggle)** alone.
- **Random steps**: creates a new random 16-step pattern (roughly a quarter of the steps lit) for quick rhythmic glitch ideas.

### Built-in presets (16)
- **Tape stop (4):** Tape stop on bar end *(initial preset)*, Hard tape stop, Slow wind-down, Stop every 2 bars.
- **Half and double (4):** Half-time drop, Half-time last beat, Double-speed fill, half bar, Double up on 4.
- **Reverse and stutter (6):** Reverse last 1/8, Reverse bar end, Stutter 1/16 end, Stutter 1/32 build, Stutter 1/8 gate, Roll build.
- **Psytrance (2):** Stutter 1/32 at the end of 2 bars, Drop stop, short.

## Four quick recipes (starting points)

1. **Classic pre-drop tape stop on a full drum or synth bus.** Load **Psytrance > Drop stop, short** (`Effect: Tape stop`, `Step size: 1/4`, `Stop time: 300 ms`, **Step 7** lit) or **Tape stop > Tape stop on bar end** (`Stop time: 500 ms`, **Step 4** lit). Click the cyan step pad off and click whichever beat sits right before your drop instead — for example, **Step 16** with `Step size: 1/4` stops beat 4 of bar 4 every 4 bars. Shorten **Stop time** toward `150–250 ms` for a tighter snap, or light **Steps 15 and 16** with `Stop time: 900 ms` for a heavier half-bar wind-down.
2. **Full-on 1/32 transition stutter before a new phrase.** Load **Psytrance > Stutter 1/32 at the end of 2 bars** (`Effect: Stutter`, `Step size: 1/8`, `Stutter size: 1/32`, **Steps 15–16** lit) on a lead, percussion bus, or master bus. Because steps 15 and 16 are next to each other, the last beat of every second bar locks into a crisp machine-gun 1/32 roll. Switch **Stutter size** to `1/16` for a chunkier groove, or light **Steps 13–16** for a full half-bar build.
3. **Half-time trap or bass breakdown.** Load **Half and double > Half-time drop** (`Effect: Half speed`, `Step size: 1/8`, **Steps 9–16** lit) on a melody, vocal chop, or arpeggio. The first bar plays at normal speed and pitch; the second bar drops smoothly down an octave at half speed. Want half-time across an entire breakdown section? Click **Clear steps** and automate **Bypass** (or toggle **Trigger**) for the exact bars you want slowed down.
4. **Reverse snare or vocal turnaround.** Load **Reverse and stutter > Reverse last 1/8** (`Effect: Reverse`, `Step size: 1/8`, **Step 8** lit) or **Reverse bar end** (`Step size: 1/4`, **Step 4** lit). The effect flips the audio that just played backward right before the downbeat — try it on a vocal bus, breakbeat loop, or rhythmic synth riff to create instant suction into the next bar.

## If it does not sound right
- **The 16-step pattern never fires (only Trigger works):** check which audio engine is running. The 16-step beat-synced pattern currently runs in the **web engine**; in **421Thalamus**, the step pattern does not trigger automatically yet (only **Trigger (toggle)** engages the effect). Also verify that at least one step pad is lit cyan and that the transport is playing.
- **Stop time or Stutter size does not seem to do anything:** **Stop time** applies only when **Effect** is `Tape stop`, and **Stutter size** applies only when **Effect** is `Stutter`.
- **My tape stop cuts off halfway and jumps back to normal speed before reaching silence:** the active step is shorter than **Stop time** (for instance, one `1/4` step at `120 BPM` lasts `500 ms`, so a `1500 ms` stop only gets a third of the way down). Light two or more consecutive step pads, choose a wider **Step size**, or turn **Stop time** down to match the step length.
- **Double speed plays silence right at the start of a song, or plays an earlier phrase:** `Double speed` reads ahead at `2×` speed through the 4-second rolling tape buffer, so it replays audio recorded up to 4 seconds earlier (which is empty during the first few seconds after pressing Play). Trigger `Double speed` after at least one bar of audio has played, or use **Stutter** / **Half speed** for immediate beat-locked glitches.
- **The Trigger button stayed highlighted after I switched presets:** loading a preset turns **Trigger** off internally even if the button looks lit from before. Click **Trigger (toggle)** twice (on then off), or switch to the step pattern you want.
- **I clicked Clear steps or Random steps, then hit Undo and nothing changed:** **Clear steps** and **Random steps** update the live pattern right away without pushing a separate Undo snapshot; click any step pad directly if you want to tweak individual steps with Undo.
