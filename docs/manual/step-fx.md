# Step FX: a plain-language guide

Step FX is a **16-step, song-locked multi-effect sequencer** that lets you chop, repeat, flip backwards, or crush individual beats and 16th notes of a loop without cutting up audio clips. Each of the 16 steps either leaves the audio completely untouched (**None**) or fires one of four effects — **Stutter**, **Reverse**, **Gate**, or **Crush** — with the step's height controlling how intense it is. When all 16 steps are empty, your stereo audio passes **bit-for-bit unchanged**; active step transitions glide across a fast `~1 ms` (`48`-sample) crossfade so patterns stay punchy and click-free. It has **zero latency**, runs in both **421Thalamus** and the **web engine** (including across tempo maps, bounces, freezes, and exports), and lives under **Modulation** in the **Effects browser** (and under **More** in the Mixer's **＋ Add effect** grid).

*(Want turntable slow-downs, half/double-speed switches, or live-held tape stops? Use [Tape Stop / Stutter](tape-stop.md). Want smooth drawn curves for Filter, Pan, Width, and Crush across a bar? Use [Multi Shaper](multi-shaper.md). Want a drawn volume/sidechain curve with MIDI-note or audio-hit triggering and multiband splitting? Use [Volume Shaper](volume-shaper.md). Want a continuous standalone bit/rate reducer? Use [Bitcrusher](bitcrusher.md).)*

(Source of every name, range, and default below: `FTSF`, `ND('ftsf')`, `FXPRE.ftsf`, `HND.ftsf`, `ftSfP`, and `FTSF_WL` in `index.html`, plus `ftx::StepFx` in `native/engine/core/dev_ftseq.h` and `fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The four small signs beside the picture change the whole row at once: **Earlier** and **Later** move it one step along (what leaves at one end comes back at the other), **Random** makes another one, **Clear** takes all steps away. A right-click on the picture lists the same by name. Each is one step to undo.
- A step moves together with its effect and its amount.
- **Reverse can listen.** With **Reverse from** above its lowest place, a Reverse step only turns round where the piece before it has a peak over that level; quiet pieces play on as they are. **Reverse** chooses how the tape runs back: even, faster and faster (it is pulled into the next beat), slower and slower, or slow, fast, slow like a hand on a record. All of them take the same time.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Step FX onto a drum bus, synth loop, vocal, or master channel and pick a preset.** A newly added Step FX starts on **Stutters > Stutter on the last 16ths** (`Step: 1/16`, `Amount: 100%`, with steps `13` to `16` ramping Stutter from `50%` up to `100%` for an instant end-of-bar roll). Open **Preset** for **10 starting points** across **Stutters**, **Reverse and gate**, and **Crush and mix**.
2. **Read the 16-step grid at a glance:**
   - The pattern always locks to the song's bar lines, with every 4th column (`1`, `5`, `9`, `13`) slightly brighter to mark the beats and a bright column highlight following the live playhead as the track plays.
   - Each step shows a colour-coded bar and a 3-letter tag underneath:
     - **None (flat grey line, no tag):** passes the audio dry.
     - **Stutter (`STU`, blue):** grabs the very start of the step and repeats it **`2`, `3`, `4`, `6`, or `8` times** within that step — higher bars produce faster ratchets (`0–19%` -> `2×`, `20–39%` -> `3×`, `40–59%` -> `4×`, `60–79%` -> `6×`, `80–100%` -> `8×`).
     - **Reverse (`REV`, purple):** plays the audio that happened **just before** this step backwards (from a ~5.5-second rolling history buffer). Height selects how much of a step is reversed and looped: **`< 34%`** = quarter-step (`0.25×`), **`34–66%`** = half-step (`0.5×`), **`67–100%`** = full step (`1×`).
     - **Gate (`GAT`, yellow):** cuts the step short into a tight chop. Height controls how much of the step is silenced — from `100%` open at `0%` height down to only the first `6%` open at `100%` height (`50%` leaves roughly the first half of the step audible), with smooth anti-click edges.
     - **Crush (`CRS`, orange):** combines bit-depth reduction (`15-bit` down to gritty `2-bit`) with sample-and-hold rate reduction (up to `25×` downsampling for metallic aliasing). Low heights add subtle crunch; high heights turn the step into harsh lo-fi static.
3. **One master blend dial:** the **Amount** dial on the right blends all 16 steps against the dry signal (`0%` = completely untouched, `100%` = full wet steps), making it easy to bring a whole fill pattern in or out with a single automation lane.

Tips:
- **Automate `Amount` for instant 4-bar or 8-bar fills:** keep a favourite stutter or glitch preset loaded on your drum bus with **Amount** at `0%`, then pop **Amount** up to `100%` just on the last beat or last bar of every 8-bar phrase.
- **Place `Reverse` *after* a loud hit:** because **Reverse** reads the audio that just happened before the step starts, put a purple `REV` step right after a snare, vocal syllable, or chord stab to hear it suck cleanly backwards.
- **Shift a groove live:** while a loop is playing, click **Shift ◀** or **Shift ▶** to rotate the entire 16-step pattern one slot at a time and test offbeat variations without redrawing anything.

## Direct picture handles
- **16 step dots (`Step 1` to `Step 16`):** each column has a coloured dot sitting at the top of its bar (or along the bottom edge when empty).
  - **Click / tap a dot:** cycles that step's effect in order: **None -> Stutter -> Reverse -> Gate -> Crush -> None**. Turning an empty or very low step on starts it at `60%` height.
  - **Drag a dot up / down:** sets the step's strength from `0%` to `100%` in `1/16` (`~6%`) increments. Dragging an empty step upward past `6%` switches it straight to **Stutter**.
  - *(Note: pressing down on an already-active step's dot advances its effect type right away before the drag starts — see Troubleshooting below for the quickest way to adjust height without losing your chosen effect.)*

## What each control does, in sound terms

### Toolbar: Preset, Step length, and Pattern buttons
- **Preset**: 10 starting points across **Stutters**, **Reverse and gate**, and **Crush and mix**.
- **Step** (3 choices, default **`1/16`**, menu): how long each of the 16 steps lasts, always starting on a bar line:
  - **`1/16`**: 16 steps = **1 bar** — ideal for standard drum turnarounds, trance gates, and offbeat reverses.
  - **`1/8`**: 16 steps = **2 bars** — slower half-time chops, broader stutters, and two-bar call-and-response patterns.
  - **`1/32`**: 16 steps = **1/2 bar** — hyper-fast ratchets, micro-stutters, and rapid glitch bursts.
- **Four pattern buttons** (each records a single Undo step):
  - **Random steps**: builds a fresh random pattern across all 16 steps (roughly half stay empty and the rest get random effects and strengths in `1/8` steps). Great for sparking unexpected breakbeat or IDM chops.
  - **Clear**: resets every step to **None** (`empty`) so the track passes bit-for-bit untouched.
  - **Shift ◀**: moves every step one column to the left (step 1 wraps around to step 16).
  - **Shift ▶**: moves every step one column to the right (step 16 wraps around to step 1).

### Side-rail dial (open by default; click Params / eye button to fold)
- **Amount** (`0 to 100%`, default `100%`, dial): global dry/wet mix for all active steps.
  - **`0%`**: dry audio only — handy for bypassing fills between bars via automation.
  - **`35 to 70%`**: parallel blend — keeps the original groove solid underneath while layering ghost stutters, reverse halos, or crunchy textures on top, and softens **Gate** steps into rhythmic dips instead of full silence.
  - **`100%`**: full wet replacement on every active step.

### Built-in presets (10)
- **Stutters (3):** Stutter on the last 16ths *(initial preset; `1/16`, steps 13–16 ramping `50% -> 100%`)*, Stutter every 4th, 1/8 (`1/8`, 2-bar pattern on beats 1, 3, 5, 7), Roll into the next bar (`1/16`, steps 13–16 ramping `30% -> 100%`).
- **Reverse and gate (4):** Reverse on the off-beats (`1/16`, steps 3, 7, 11, 15 at `100%`), Reverse the last step (`1/16`, step 16 at `50%`), Trance gate 1/16 (`1/16`, every even step gated at `50%`), Chopped 1/8 (`1/8`, bar 1 alternating `80%`/`40%` gate, bar 2 clean).
- **Crush and mix (3):** Crush the offbeats (`1/16`, steps 3, 7, 11, 15 at `60%`), Lo-fi last beat (`1/16`, steps 13–16 ramping `30% -> 90%`), Glitch bar (`1/16`, combined Stutter, Gate, Reverse, and Crush pattern across the bar).

## Four quick recipes (starting points)

1. **Automated 8-bar drum fill without editing clips.** Put Step FX on your drum group and load **Stutters > Roll into the next bar** (or **Stutter on the last 16ths**). Turn **Amount** to `0%`, then automate **Amount** up to `100%` only on beat 4 of bar 4 and bar 8. Want an even tighter hyper-ratchet? Switch **Step** from **`1/16`** to **`1/32`** so the four stutter steps fire twice as fast right before the drop.
2. **Classic trance gate or rhythmic pad chop.** Put Step FX on a sustained synth chord or pad and load **Reverse and gate > Trance gate 1/16**. To make the gate breathe gently instead of chopping to dead silence, pull **Amount** down to `60–75%`, or try **Chopped 1/8** (`2 bars`) so bar 1 chops rhythmically and bar 2 opens out into a smooth sustained release. Follow with [Echo delay](echo-delay.md) or [Space reverb](space-reverb.md) so the gated edges ring out cleanly.
3. **Backwards snare & vocal offbeat bounce.** Put Step FX on a vocal chop or percussion loop and load **Reverse and gate > Reverse on the off-beats** (steps `3`, `7`, `11`, `15` at `100%` full-step reverse). Pull **Amount** back to `55–70%` so the dry transients stay anchored while backwards tails ghost underneath, or use **Reverse the last step** at `100%` **Amount** for a crisp end-of-bar turntable pull-back.
4. **Instant IDM / breakbeat glitch generator.** Drop Step FX on a drum loop and load **Crush and mix > Glitch bar** (or click **Random steps** a couple of times until a groove catches your ear). Click **Shift ◀** or **Shift ▶** while the loop plays to align the strongest chops with your snare, and dial **Amount** to `75–85%` if you want the kick's low punch to stay rock-solid underneath the crushes and stutters.

## If it does not sound right
- **I cannot find Step FX in the track's `＋ Add effect` menu:** open the **Effects browser** panel and look under **Modulation**, or open the Mixer's **＋ Add effect** grid under **More**.
- **Dragging an active step dot changed its effect type (colour):** pressing down on a step dot cycles its type immediately before dragging begins (`None -> Stutter -> Reverse -> Gate -> Crush -> None`). To adjust a step's height and keep its type, drag it to the height you want and then click it four times (without moving) to return to the same colour — or click it until it sits one type *before* the one you want, then click-and-drag up or down.
- **A `Reverse` step sounds silent or thin (especially on step 1):** **Reverse** plays the audio that occurred *just before* that step started. If the track was silent right before that step (for instance at the very beginning of a song or after a long pause), there is nothing in the history buffer to reverse yet. Put `REV` steps right after a drum hit, chord, or vocal note.
- **Small height changes on `Stutter` or `Reverse` did not change the sound:** both effects step between musical subdivisions rather than gliding continuously — **Stutter** switches between `2×`, `3×`, `4×`, `6×`, and `8×` every `20%` of height, and **Reverse** switches between `1/4`, `1/2`, and `1` full step at `34%` and `67%`. Drag across one of those thresholds to hear the rhythm step up or down.
- **`Gate` chops sound too abrupt:** lower **Amount** to `50–75%` to keep a softer dry bed underneath, or drag the yellow step bar lower so more of each step stays open.
- **The top step numbers (`1`–`16`) overlap the `STEP FX` title and hint text:** this is a display-label overlap along the top edge of the grid and does not affect how the 16 step columns or audio behave.
