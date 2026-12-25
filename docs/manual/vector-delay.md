# Vector Delay: a plain-language guide

Vector Delay turns a swarm of moving particles into a living multi-tap delay: every particle (up to **16**) owns its own stereo delay line with independent time, pitch shift, stereo pan, loudness, filter, and soft-limited feedback. As particles orbit, collide, drift in a flow stream, or spray out of a beat-synced emitter, their positions and movement continuously reshape the echoes in real time. Use it for wide drifting echo clouds, pitch-climbing shimmers, scale-quantised chimes, backwards swarms, rhythmic emitter bursts, thick choruses, or metallic comb resonances. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and lives under **Delay & space** in the left **Effects** browser (and on the **`+ Vector Delay`** quick-add button inside [Fractal](fractal.md)).

*(Want a bouncing-ball rhythmic tap delay? Use [Bounce Delay](bounce-delay.md). Want a classic stereo or ping-pong delay with diffusion and ducking? Use [Echo delay](echo-delay.md). Want a warm tape/dub delay? Use [Timeless delay](timeless-delay.md). Want a 64-grain cloud texture? Use [Clouds](clouds.md).)*

(Source of every name, range, and default below: `vfCore`, `vdlCore`, `VDelay` (`VDLWL`), `vdlDraw`, `vdlHnd`, `vdlInit` (`FXDEF.vdelay`, `VDLP`, `VDLTABS`), `FXSPEC.vdelay`, and `DVSTART.vdelay` in `index.html`, plus `al::dly2::VectorDelay` in `native/engine/core/dev_dly2.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- Every dot is one echo, as big as it is loud, in the colour of the side it plays on. They fly by the effect's own rules, and while the song plays they move with it. Echoes in the engine start from another chance, so a single dot need not stand where the sound has it.
- The three words say what the place of a dot does: **right**, **up** and **distance**. Click a word to choose what it moves (time, pitch, pan, level, filter). Drag the point on its arrow or ring for how much; past the middle it turns round.
- The two bars at the edge are the box the dots may fly in. Drag their ends.
- Double-click in the field to put the **Emitter** there, double-click on it to take it away. Drag it, its white point for the angle, its ring for the spread.
- The strip below shows the same echoes over the time, with their repeats: drag the line for **Time**, the point for **Feedback**.
- A preset puts the box and the emitter back.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Vector Delay onto a track and pick a starting point.** A newly added Vector Delay loads **`Echo cloud`** (`Voices: 6`, `Scale: 100%`, `Speed: 100%`, `Mix: 35%`, `Time: 1/8 dotted`, `Feedback: 45%`, `Damp: on`, `Filter: Low pass` at `7000 Hz`, with `X > Pan +100%`, `Y > Filter +50%`, and `Dist > Time +35%`). Open the **Preset** menu in the header (or click **`‹` / `›`**) to browse **16 built-in presets** across five groups.
2. **Read and shape the live particle field:**
   - **Concentric rings & `L` / `R` markers:** show distance from the centre and the stereo field.
   - **Glowing particles & motion trails:** each glowing dot is one active delay line, joined to the centre by a faint radial line. **Dot size** shows how loud that delay line is, and **dot colour** shows its stereo pan — **cyan-blue on the left**, **green in the centre**, and **amber-orange on the right**.
   - **Dashed amber range box & two orange range bars (bottom and left):** drag the four circular handles (**Left edge**, **Right edge**, **Bottom edge**, **Top edge**) to squeeze or shift the region where particles are allowed to bounce.
   - **Emitter cone & handles (when Emitter is on):** an amber cone shows the spray direction and width. Drag the amber **Emitter** dot to move the launcher anywhere inside the range box, and drag the white **Aim** dot to rotate its firing **Angle**.
   - **Live vs preview:** while the song plays in the web engine, the field shows the audio engine's exact particle positions (updated 30 times a second); otherwise a **`preview`** label appears at the bottom running the same simulation.
3. **Five focused pages with four always-on controls:** Vector Delay opens with its right-hand side rail open (click the **eye** button in the header to fold it). **Voices**, **Scale**, **Speed**, and **Mix** stay visible on every page; click **Delay**, **Vectors**, **Forces**, **Particles**, or **Emitter** at the top of the rail to switch the rest of the controls.

Tips:
- **Zero-click jumps vs tape pitch bends:** with **Glide** at `0 ms`, each line crossfades cleanly between two reading heads whenever its delay time changes, keeping pitches steady. Turn **Glide** above `0 ms` (with **Reverse** off) to let the delay times slide smoothly with classic tape-style pitch bends.
- **One repeat shifted vs climbing shimmer:** with **Recycle** off, **Pitch** shifts the echoes once and holds that interval on every repeat (for example, steady fifths above). Turn **Recycle** on to place the pitch shift *inside* the feedback loop so every repeat climbs higher or falls lower.
- **Built-in loudness balance and safe feedback:** every particle has its own feedback loop with a soft limiter, so feedback cannot run away even at `100%` with `16` voices. Vector Delay also automatically balances total wet level across active voices (`1 / N` when all lines sit on the same delay time, relaxing to `1 / √N` when spread apart in time).
- **50% Mix keeps dry at full level:** from `0%` to `50%`, the dry signal stays at full volume while the delay cloud rises underneath; from `50%` to `100%`, the wet cloud stays at full volume while dry fades out (`100%` is wet-only, ready for a return track).

## What each control does, in sound terms

### Header
- **Power (`⏻`)** and **Preset** (`‹` / `›` arrows and menu): bypass the effect or switch between **16 built-in presets** (**Clouds**, **Pitch**, **Reverse and bursts**, **Short**, **Psytrance**).
- **Eye button:** folds or opens the right-hand control rail.

### Always visible (shown on all five pages)
- **Voices** (`1` to `16`, default `6`): number of active particles (independent stereo delay lines). When **Emitter** is on, this sets the maximum number of launched particles that can be alive at the same time.
- **Scale** (`0%` to `200%`, default `100%`): zooms the particles' positions outward or inward from the centre as seen by the **Vectors** modulations. Higher **Scale** makes everything the particles drive swing wider; `0%` collapses positional modulation to the centre.
- **Speed** (`0%` to `400%`, default `100%`): playback speed of the particle physics simulation. Set to `0%` to freeze all particles in place for a static multi-tap delay.
- **Mix** (`0%` to `100%`, default `35%`): dry/wet balance (`0%` = dry only; `0–50%` keeps dry at `100%` and raises wet; `50–100%` keeps wet at `100%` and fades dry down to `0%`).
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`, vertical bar on the far right): final output trim for the whole device (dry + wet). Double-click to reset to `0 dB`.

### Delay page
- **Time selector** (`sync`, default **`1/8 dotted`**): locks the base delay time to song tempo (`1/32`, `1/16`, `1/16 dotted`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`), or chooses **`Milliseconds`** to use the free **Time** dial instead (up to `4.0 s` synced).
- **Time dial** (`1 ms` to `2000 ms`, default `250 ms`): base delay time before particle modulation. Moving **Time** automatically switches the **Time** selector to **`Milliseconds`**. Very short times (`5–30 ms`) create metallic combs and thick choruses; longer times (`100–600 ms`) create rhythmic echoes and clouds.
- **Glide** (`0 ms` to `500 ms`, default `0 ms`): how smoothly delay times slide when particles move. At `0 ms`, lines crossfade silently with no pitch bend; above `0 ms` (with **Reverse** off), lines glide smoothly and bend pitch like a tape delay.
- **Feedback** (`0%` to `100%`, default `45%`): how much of each delay line feeds back into itself for extra repeats. Each line runs through its own DC blocker and soft limiter so it cannot clip or run away.
- **Damp** (checkbox, default **on**): places a gentle `6 dB/oct` low cut (`140 Hz`) and high cut (`6.5 kHz`) inside each line's feedback loop, making successive repeats naturally warmer and cleaner in the low end.
- **Pitch** (`−24 st` to `+24 st`, default `0 st`) and **Fine** (`−100 ct` to `+100 ct`, default `0 ct`): transpose every delay line in semitones and cents using a two-head pitch shifter (`50 ms` crossfade window).
- **Recycle** (checkbox, default **off**): when **off**, repeats are pitch-shifted (or reversed) once on output while feedback reads the unshifted line; when **on**, pitch shifting and reverse sit inside the feedback loop so each repeat shifts again (rising shimmers or falling cascades).
- **Reverse** (checkbox, default **off**): plays each delay line backwards in slices matching its delay time.
- **Pan** (`L` to `R`, default `C`): base stereo position of all delay lines before particle modulation shifts them.
- **Gain** (`0%` to `100%`, default `80%`): base loudness of each delay line before particle modulation (distinct from the far-right device output **Gain** bar).
- **Filter selector** (`Off`, `Low pass` *(default)*, `Band pass`, `High pass`, `Notch`), **Filter** cutoff (`40 Hz` to `18000 Hz`, default `7000 Hz`), and **Q** (`0.5` to `12.0`, default `0.7`): per-particle resonant filter placed on every delay line.

### Vectors page
Maps five live properties of each particle to delay parameters. Each source has a target dropdown (**`Off`**, **`Time`**, **`Pitch`**, **`Pan`**, **`Gain`**, **`Filter`**) and a bipolar depth dial (`−100%` to `+100%`; negative values flip the direction):
- **X >** (default **`Pan`**, `+100%`): left-to-right position of the particle (`−1` left edge to `+1` right edge).
- **Y >** (default **`Filter`**, `+50%`): vertical height of the particle (`−1` bottom to `+1` top).
- **Dist >** (default **`Time`**, `+35%`): distance of the particle from the centre of the field.
- **Speed >** (default **`Off`**, `0%`): how fast the particle is currently moving.
- **Mass >** (default **`Off`**, `0%`): the particle's fixed weight (does not change once spawned — great for giving each voice its own steady offset, provided **Rnd > Mass** on the **Particles** page is above `0%`).
- **Steps** (`psc`, default **`Free`**): quantises particle-driven **Pitch** modulation to **`Free`** (continuous), **`Semitones`**, or one of **11 musical scales** (`Major`, `Minor`, `Dorian`, `Phrygian`, `Lydian`, `Mixolydian`, `Harmonic minor`, `Major pentatonic`, `Minor pentatonic`, `Blues`, `Whole tone`).

*(Modulation span at `100%`: **Pan** sweeps full left–right, **Gain** scales `0×` to `2×`, **Filter** sweeps `±4 octaves`, and **Time** / **Pitch** span up to `±2 octaves` / `±24 st` in the web engine and `±1 octave` / `±12 st` in 421Thalamus.)*

### Forces page
- **Motion** (`Forces` *(default)*, `Flow` or `Flock`): switches the particle physics engine and swaps the motion dials shown below:
  - **`Flock`** — the particles fly like birds, each following its nearest neighbours: **`Gravity`** keeps them close, **`Magnet`** apart, **`Detail`** makes them fly alike, **`Drift`** makes them restless, **`Flow`** is their speed and **`Center`** how firmly they circle the middle.
  - **In `Forces` mode:**
    - **Gravity** (`−100%` to `+100%`, default `+30%`): particles pull toward each other (`+`) or repel each other (`−`), weighted by mass (in 421Thalamus, applies a downward/upward gravity field).
    - **Magnet** (`0%` to `100%`, default `0%`): magnetic attraction/repulsion based on particle charge (opposite charges attract, like charges push apart; in 421Thalamus, pulls particles toward their shared centre of mass).
    - **Center** (`0%` to `100%`, default `40%`): pulls every particle back toward the middle of the range box so particles orbit gracefully instead of hugging the walls.
  - **In `Flow` mode:**
    - **Flow** (`0%` to `100%`, default `50%`): how strongly the invisible swirling stream pushes particles along.
    - **Detail** (`0%` to `100%`, default `30%`): how tight and intricate the swirls in the stream are.
    - **Drift** (`0%` to `100%`, default `30%`): how quickly the flow pattern itself evolves over time.
- **Drag** (`0%` to `100%`, default `0%`, shown in both modes): fluid resistance that slows particles down, like moving through water.

### Particles page
- **Mass** (`0.2` to `5.0`, default `1.0`): average particle weight. Heavier particles accelerate more slowly and resist sudden direction changes.
- **Rnd > Mass** (`0%` to `100%`, default `30%`): spreads particle weights apart around **Mass**. At `0%`, every particle has the exact same weight.
- **Charge** (`0%` to `100%`, default `50%`): probability that a newly spawned particle gets a positive charge (used by **Magnet**; in 421Thalamus, also drives particle-to-particle repulsion).
- **Start speed** (`0%` to `100%`, default `50%`): initial speed imparted when particles first spawn or launch from the **Emitter**.
- **Seed** (`1` to `99`, default `1`): repeatable starting pattern. Picking another number generates a fresh, deterministic particle dance that replays identically on export.

### Emitter page
- **Emitter** (checkbox, default **off**): when **off**, all **Voices** particles exist continuously; when **on**, particles fire in bursts on a tempo-synced beat grid, fade out over **Life (beats)**, and never exceed **Voices** alive at once.
- **Every** (`1/32` to `2 bars`, default **`1/4`**): how often the emitter triggers a burst, locked to song tempo.
- **Burst** (`1` to `8`, default `1`): how many particles fire on each trigger.
- **Life (beats)** (`0.25` to `16.0`, default `2.0`): how many beats each launched particle stays alive before vanishing.
- **Skip** (`0%` to `100%`, default `0%`): chance that any given trigger is randomly skipped, creating organic syncopated bursts.
- **Fade** (`0%` to `100%`, default `50%`): how much of a particle's lifetime is spent fading in/out.
- **Fade shape** (`−100%` to `+100%`, default `0%`): shapes the fade envelope — far left starts loud and decays out, middle gives an even fade-in and fade-out, far right swells up toward the end of the particle's life.
- **Angle** (`−180°` to `+180°`, default `90°` = straight up): firing direction of the emitter (also draggable via the white **Aim** dot on the canvas).
- **Spread** (`0°` to `360°`, default `60°`): width of the spray cone around **Angle** (`360°` fires in every direction).

### Built-in presets (16)
- **Clouds (5):** Echo cloud *(default)*, Three in orbit, Wide slap, Still taps, River (flow, tape glide).
- **Pitch (4):** Rising shimmer, Falling cascade, Fifths above (once), Scale chimes.
- **Reverse and bursts (3):** Backwards swarm, Bursts every beat, Sprinkler.
- **Short (2):** Metal combs, Thick chorus.
- **Psytrance (2):** Lead 3/16 cloud, FX rising fifths, dotted.

## Four quick recipes (starting points)

1. **Subtle drifting psytrance lead cloud.** Load **Psytrance > Lead 3/16 cloud** (`Voices: 4`, `Time: 1/8 dotted`, `Feedback: 35%`, `Mix: 20%`). Drag the **Left edge** and **Right edge** orange handles slightly inward if you want the cloud tighter around the lead, or raise **Damp** (on) and lower **Filter** to **`5000 Hz`** so the moving echoes sit cleanly behind bright hi-hats.
2. **Rising fifths vocal or FX throw.** Load **Psytrance > FX rising fifths, dotted** (`Voices: 5`, `Time: 1/8 dotted`, `Pitch: +7 st`, `Recycle: on`, `Feedback: 55%`, `Mix: 30%`, `Filter: 9000 Hz`). Trigger it on a single vocal word or synth stab — each repeat climbs another musical fifth while drifting outward across the stereo image.
3. **Harmonic scale-chime sparkle on plucks or arps.** Load **Pitch > Scale chimes** (`Voices: 8`, `Time: 1/8`, `Y > Pitch +50%`, `Steps: Major pentatonic`, `X > Pan +100%`, `Dist > Time +45%`, `Filter: 12000 Hz`). Switch **Steps** to **`Minor pentatonic`** or **`Phrygian`** to match your track's key, and nudge **Speed** down to **`60%`** for slower, crystalline harmonic clouds.
4. **Beat-synced emitter spray for transitions.** Load **Reverse and bursts > Bursts every beat** (`Emitter: on`, `Every: 1/4`, `Burst: 2`, `Life (beats): 2.0`, `Voices: 8`, `Spread: 120°`, `Time: 1/8`, `Feedback: 40%`). Drag the amber **Emitter** dot near the bottom edge of the field, aim the white **Aim** dot upward, turn **Reverse** on, and raise **Mix** to **`45%`** during a breakdown for rhythmic bursts of backwards echoes blooming upward.

## If it does not sound right
- **I cannot find Vector Delay in the track `＋ Add effect` popup:** Vector Delay is listed in the left **Effects** browser under **Delay & space** (drag it onto the track or click to add it), and is also available via **`+ Vector Delay`** inside [Fractal](fractal.md).
- **Turning `Mass >` on the Vectors page does nothing:** open the **Particles** page and check **Rnd > Mass** — at `0%` every particle has the exact same mass, so `Mass >` produces a constant value. Raise **Rnd > Mass** (`30–100%`) so particles differ in weight.
- **Turning `Glide` up does not bend the pitch:** check whether **Reverse** is ticked on the **Delay** page (pitch-gliding delay slide only runs when **Reverse** is off), and make sure at least one particle source on the **Vectors** page is routed to **`Time`** with **Speed** above `0%`.
- **Moving the `Time` dial broke tempo sync:** dragging **Time** automatically switches the **Time** selector to **`Milliseconds`**. Pick a note value (such as `1/8 dotted`) in the **Time** dropdown to lock back to song tempo.
- **Gravity / Magnet / Center disappeared on the Forces page (or Flow / Detail / Drift disappeared):** the **Forces** page shows only the dials that apply to the currently selected **Motion** mode (**`Forces`** vs **`Flow`**). Switch **Motion** to reveal the other set.
- **The first echo from an Emitter burst is silent for a beat:** in the web engine, each newly launched emitter particle starts with a clean delay buffer and repeats audio that enters after launch (capped at **Voices** simultaneous particles). Lower **Every** or increase **Voices** and **Life (beats)** for a denser continuous spray.
- **`Fine` detune disappears when `Steps` is set to a scale in 421Thalamus:** in the web engine, **Fine** is applied after scale quantisation; in 421Thalamus, **Fine** is currently added before scale snapping, so non-`Free` **Steps** snap it back to the scale note. Keep **Steps** on **`Free`** when you want micro-detuning with **Fine** in 421Thalamus.
