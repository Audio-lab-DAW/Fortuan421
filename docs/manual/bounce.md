# Bounce: a plain-language guide

Bounce is Fortuan's **bouncing-ball physical-modelling instrument**. Every note you play drops a virtual ball; each time the ball lands, it strikes a tuned resonating surface — **Wood** (marimba bar), **Glass**, **Metal** (glockenspiel steel bar), **String** (24-partial plucked string), or **Drum** (10-mode drum skin) — with loudness and brightness following the speed of each impact. Let balls fall naturally under **Gravity** and **Friction**, or lock them to your song's tempo for **steady pulses**, **dotted-eighth echoes**, **halving ratchets**, **cascading two-thirds rolls**, **one-bar drum fills**, and drifting **Auto** rain and wind-chime textures. Bounce runs with **zero latency** in both **421Thalamus** and the **web engine**, ships with **19 built-in presets**, and lives under **Synths** in the **Instruments** browser.

*(For a MIDI effect that turns the same bouncing-ball physics into MIDI notes, scales, melodies, chords, and drawable walls for any instrument, see [Bouncy Notes](bouncy-notes.md); for a bouncing-ball multi-tap audio delay, see [Bounce Delay](bounce-delay.md); for single-hit struck bars, drums, and mallets, see [Percussion](percussion.md) and [Resonant Matter](resonant-matter.md); for space after Bounce, see [Hall](hall.md), [Space reverb](space-reverb.md), and [Blur](blur.md).)*

(Source of every physics rule, material overtone table, knob range, default, tooltip, display gesture, and preset below: `bbiCore`, `BBIWLB` (`al-bbi`), `BBIP`, `BBIL`, `BBITIP`, `BBIMAT`, `BBIRH`, `BBIBM`, `BBIIV`, `BBIPRE`, `bbiPar`, `bbiBalls`, `bbiDraw`, `bbiDev`, `bbiInit`, `PRZDEF.bball`, and the preset metadata/order block in `index.html`, plus `al::inst::Bounce` in `native/instruments/bounce.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play a note (`C3–C6`) — or click the picture to drop a ball.** Adding Bounce loads **`Init > Wood ball`** (one wooden ball falling freely onto marimba bars and coming to rest). Clicking anywhere inside the display drops a preview ball on the last key you played (or middle C if you haven't played yet).
2. **Watch the ball and the struck surface.** Even while playback is stopped, a live preview ball keeps dropping on middle C so you can judge **`Gravity`**, **`Friction`**, **`Speed`**, **`Mass`**, and **`Rhythm`** by eye. Each landing flashes the bar, vibrates the string, or lights up the drum skin with an expanding ring whose size shows how hard the ball hit.
3. **Shape the surface on `Sound`, or lock to the beat on `Ball`.**
   - The **top 8 knobs** (`Hardness`, `Brightness`, `Dynamics`, `Decay`, `Friction`, `Gravity`, `Speed`, `Lifetime`) stay visible on both tabs.
   - Switch to the **`Sound`** tab to pick one of the **5 materials** (`Wood`, `Glass`, `Metal`, `String`, `Drum`) and adjust **`Damping`**, **`Click`**, **`Tune`**, **`Fine`**, **`Key spread`**, and **`Wander`**.
   - Switch to the **`Ball`** tab to switch **`Rhythm`** from **`Free (gravity)`** to a tempo-synced note length (`1/16` to `2 bars`), pick a **`Bounce`** curve (`By friction`, `Steady`, `Halving`, `Two thirds`, `Whole round`), choose when **`Ball stops`**, or turn on **`Auto`** drops for rain and wind chimes.
4. **Free fall vs. synced first hit.** In **`Free (gravity)`** mode, the ball physically drops from above before its first landing (so there is a short fall time before the first strike — faster at higher **`Gravity`** or **`Speed`**). When **`Rhythm`** is set to any note length, the **first hit lands immediately** on the note start and the **first gap** matches your chosen rhythm exactly.
5. **Deterministic playback.** Every landing is scheduled to the exact audio sample and **`Wander`** / **`Click`** use seeded generators, so two exports of the same track are bit-identical.

## The interactive bounce display

- **Struck surface (bottom strip):** changes appearance with **`Material`** — tapered amber bars for **`Wood`**, translucent cyan bars for **`Glass`**, silver bars for **`Metal`**, a glowing vibrating string for **`String`**, and a full-width coral drumhead for **`Drum`**.
- **Balls, trails, and impact rings:** each ball is coloured by its MIDI note, sized by its **`Mass`**, and leaves a short fading trail. Every strike throws out an oval shock ring proportional to the impact speed.
- **Status header:** the top-left readout shows the active **`Material`**, **`Rhythm`** + **`Bounce`** mode (or `free fall`), and whether **`At note end`** stopping is active.
- **Click anywhere on the display:** drops a single preview ball on the last note you played (defaulting to middle C).

## What each control does, in sound terms

### Always-visible top row
- **`Hardness`** (`0%` to `100%`, default `55%`): how hard the ball is. Low values give a soft, dark felt knock; high values excite bright upper overtones across the whole modal bank.
- **`Brightness`** (`0%` to `100%`, default `60%`): how strongly tone colour tracks impact speed. High values make the first, fastest hit bright and later gentle bounces progressively darker and rounder (like a real ball); at **`0%`**, every landing keeps the same brightness. *(Also the default destination for MIDI channel pressure.)*
- **`Dynamics`** (`0%` to `100%`, default `50%`): how strongly loudness tracks impact speed. At **`50%`**, loudness follows nature (half the impact speed = half the level); at **`0%`**, every bounce hits at full loudness; above **`50%`**, small bounces fade away more sharply.
- **`Decay`** (`0.05 s` to `12 s`, default `1.2 s`): how long each struck note rings (60 dB decay time at middle C). Higher notes naturally ring slightly shorter than low notes, just like real bars, strings, and drums.
- **`Friction`** (`0%` to `90%`, default `20%`): how much speed a ball loses on every bounce. Higher friction shrinks each gap faster and brings the ball to rest sooner. Applies when **`Rhythm`** is **`Free (gravity)`**, and in synced **`By friction`** or **`Whole round`** modes.
- **`Gravity`** (`0.2` to `4.0`, default `1.0`): downward pull on the ball — higher gravity drops the ball faster and tightens every gap. **Only used when `Rhythm` is `Free (gravity)`**; when a note length is chosen, gravity is calculated automatically from the tempo.
- **`Speed`** (`0.25` to `4.0`, default `1.0`): plays the ball's fall faster or slower. In **`Free (gravity)`** mode it speeds up or slows down the entire bounce curve; when **`Rhythm`** is synced to a note length, landing gaps stay locked in time while **`Speed`** scales how quickly **`Lifetime`** runs out.
- **`Lifetime`** (`0.5 s` to `30 s`, default `8 s`): maximum time a ball can keep bouncing before stopping (caps endless **`Steady`** pulses and long bounce trains; struck tones still ring out naturally). Balls also come to rest automatically once gaps shrink below `30 ms` or after `240` hits.

### `Sound` tab (material, tone, tuning, and stereo motion)
- **`Material`** (5 buttons, default **`Wood`**): chooses what the ball strikes — all five are level-matched and always play the pitch of your MIDI note:
  - **`Wood`**: marimba-style tuned bar (`5` modes, strong upper-overtone damping for a warm wooden knock).
  - **`Glass`**: resonant glass chime (`6` modes, bright and shimmering with long upper sustain).
  - **`Metal`**: glockenspiel / steel bar (`6` wide metallic overtones, brightest and longest-ringing top end).
  - **`String`**: plucked string (`24` slightly stretched harmonic partials, musical harp/kalimba colour).
  - **`Drum`**: circular drum membrane (`10` drumhead modes, rich pitched tabla/tom resonance — great an octave down at **`Tune −12 st`**).
- **`Damping`** (`0%` to `100%`, default `50%`): how much faster high overtones die away than the fundamental note. Low values preserve airy shimmer; high values mellow quickly into a warm pure tone.
- **`Click`** (`0%` to `100%`, default `15%`): short filtered contact-noise burst at the instant of every strike (sharper and brighter at higher **`Hardness`** and faster impacts). Set to `0%` for smooth, mallet-free plucks and echoes.
- **`Tune`** (`−24 st` to `+24 st`, default `0 st`) and **`Fine`** (`−50 ct` to `+50 ct`, default `0 ct`): coarse semitone transpose and fine cent tuning.
- **`Key spread`** (`0%` to `100%`, default `30%`): pans lower MIDI notes to the left and higher notes to the right around middle C.
- **`Wander`** (`0%` to `100%`, default `0%`): lets each ball drift sideways as it bounces (bouncing back and forth across a `±12`-key span around its starting key), smoothly panning each landing between left and right. Heavier **`Mass`** wanders more slowly.

### `Ball` tab (rhythm, physics, stopping, and auto drops)
- **`Rhythm`** (default **`Free (gravity)`**):
  - **`Free (gravity)`**: organic physical bounces driven by **`Gravity`**, **`Mass`**, and **`Friction`**.
  - **Synced note lengths** (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`): the first strike lands immediately on the note start and gravity is solved so the first gap (or the full bounce train in **`Whole round`** mode) locks to your song's tempo.
- **`Bounce`** (default **`By friction`**; applies whenever **`Rhythm`** is a note length):
  - **`By friction`**: starts at the chosen note length and shortens each following gap by **`Friction`** (and **`Mass`**).
  - **`Steady`**: every gap stays equal forever (until **`Lifetime`** or note end) — turns Bounce into a tempo-locked rhythmic marimba, kalimba, dotted-8th echo, or triplet drum pulse.
  - **`Halving`**: every gap is half the previous (`1/4 → 1/8 → 1/16 → 1/32…`), building tight musical ratchets.
  - **`Two thirds`**: every gap is `2/3` of the previous, producing a rolling, triplet-like cascade.
  - **`Whole round`**: adjusts the first gap so **every bounce from start to rest fills the chosen note length** (for example, `1 bar` ends right on the next downbeat).
- **`Ball stops`** (default **`When it rests`**):
  - **`When it rests`**: a ball keeps bouncing after you release the key until it naturally comes to rest or hits **`Lifetime`**.
  - **`At note end`**: landings stop immediately when the MIDI note ends, while already-struck resonances finish ringing out cleanly.
- **`Auto`** (toggle, default **off**) + **interval** (`1/16`, `1/8`, `1/4`, `1/2`, `1 bar`, `2 bars`, default **`1/4`**): while a key is held, Bounce automatically drops a fresh ball at that interval — great for holding chords to generate glass rain or shimmering wind chimes.
- **`Mass`** (`0.5` to `3.0`, default `1.0`): heavier balls lose less speed to **`Friction`** (more bounces before resting) and resist **`Wander`** sideways drift.
- **`Vel > Height`** (`0%` to `100%`, default `50%`): softer MIDI velocities drop the ball from lower down, producing gentler impacts. In synced **`Rhythm`** modes it softens the hits without shifting the timing.
- **`Voices`** (`1` to `16`, default `8`): how many balls can bounce at the same time. When the limit is reached, a new drop stops the oldest active ball from making further landings while letting its ringing tail finish naturally.
- **`Seed`** (`1` to `99`, default `1`): changes the random sideways directions used when **`Wander`** is above `0%`. The same seed always gives the same stereo motion.

*(Engine note: in **421Thalamus**, Bounce runs with up to **32 ringing modal banks** with smooth `5 ms` voice-steal fades, glides **`Decay`**, **`Damping`**, **`Tune`**, **`Fine`**, **`Key spread`**, and **`Output`** smoothly even on balls already ringing, and responds to pitch bend, mod wheel, and channel pressure. In both engines, **`Hardness`**, **`Brightness`**, **`Dynamics`**, and **`Click`** shape the next landing, while ball-motion settings apply from the next dropped ball.)*

## Built-in presets (19)

### Init (1)
- **Wood ball** *(default when added)* — One wooden ball per note falling freely and coming to rest (`C3–C6`).

### Free (5)
- **Ping pong** — Light, hard, high-gravity wood ball bouncing fast and crisp with high **`Click`** (`C4–C6`).
- **Marble on glass** — Glass ball with low friction and a `3.2 s` shimmering ring (`C4–C6`).
- **Steel bar** — Long-ringing (`4 s`) low-friction metallic bar (`C3–C5`).
- **Soft wood, slow fall** — Low-gravity (`0.5`), soft-mallet wooden ball with gentle, spacious bounces (`C3–C5`).
- **Glass bells, long ring** — Hard-struck glass bells ringing for `6 s`, ideal for breakdowns (`C4–C6`).

### In time (10)
- **Kalimba every beat** — Soft plucked **`String`** bouncing evenly on every **`1/4`** beat while held (`C3–C5`).
- **String on 1/8** — Tight **`1/8`** steady plucked-string pulse (`At note end`, `C3–C5`).
- **Glass on every 1/8** — Crisp **`1/8`** steady glass pulse with near-constant loudness (`Dynamics 10%`, `C4–C6`).
- **Metal echo on 3/16** — Soft **`Metal`** bouncing every **`1/8 dotted`** (`3/16`), playing the classic psytrance lead echo rhythm natively (`C4–C6`).
- **Drum triplets** — Low tuned **`Drum`** (`−12 st`) bouncing in steady **`1/8 triplet`**s while held (`C2–C4`).
- **Drum ratchet** — Tuned **`Drum`** (`−12 st`) ratcheting `1/4 → 1/8 → 1/16` and faster (`C2–C4`).
- **Psy ratchet, 1/16 halving** — Sharp **`Metal`** ratchet starting on **`1/16`** and halving into the next beat (`C4–C6`).
- **One round in a bar** — Wooden ball whose entire bounce sequence fills exactly **`1 bar`** (`C3–C5`).
- **Drum roll fills a bar** — Low **`Drum`** (`−12 st`) roll accelerating cleanly across **`1 bar`** into the next downbeat (`C2–C4`).
- **Bells, two thirds** — Ringing **`Metal`** bells where each gap is `2/3` of the one before (`C4–C6`).

### Textures (3)
- **Glass rain** — **`Auto`** glass balls dropped every **`1/4`** with **`Wander 60%`** and **`Key spread 60%`** (`Hold a chord`).
- **Bouncing drum** — Organic high-gravity **`Drum`** (`−12 st`) bounces like a tabla finger roll (`C2–C4`).
- **Wind chimes** — **`Auto`** long-ringing **`Metal`** balls (`5 s` decay, `16` voices) dropped every **`1/2`** and drifting wide across stereo (`Hold a chord`).

## Three quick recipes (starting points)

1. **Psytrance dotted-eighth metallic lead echo (no delay effect needed).** Load **`In time > Metal echo on 3/16`**, keep **`Ball stops`** on **`At note end`**, and play short `1/2`-bar or `1`-bar melody notes across `C4–C6` — each held note produces three or more locked `3/16` metallic strikes that cut cleanly when the next note takes over. Raise **`Wander`** to **`35%`** on **`Sound`** so consecutive echoes drift left and right, or nudge **`Hardness`** up to **`70%`** and **`Damping`** down to **`25%`** for extra top-end sparkle.
2. **One-bar accelerating tribal tom / snare build-up.** Load **`In time > Drum roll fills a bar`** (`Drum`, `1 bar`, `Whole round`, `Tune −12 st`), place a single trigger note on beat 1 of the build bar (`C2–G2`), and lower **`Friction`** to **`14%`** for a denser, faster-rolling crescendo (or raise it to **`30%`** for fewer, heavier hits). Lower **`Dynamics`** to **`20%`** and **`Brightness`** to **`25%`** so the rapid final hits stay loud and bright right up to the drop instead of fading away.
3. **Drifting ambient glass-and-harp rain.** Load **`Textures > Glass rain`** (`Auto` on at `1/4`), switch **`Ball`** interval to **`1/8`**, raise **`Voices`** to **`16`**, and on **`Sound`** raise **`Decay`** to **`4.5 s`** and **`Wander`** to **`75%`**. Hold a quiet 3- or 4-note minor ninth chord (`C3–D5`) — softer note velocities automatically drop lower, gentler balls via **`Vel > Height`** — then wash the stereo trail through [Hall](hall.md) or [Clouds](clouds.md).

## If it does not sound right
- **There is a slight delay before the first hit when I play a note:** check **`Ball > Rhythm`**. In **`Free (gravity)`** mode, the ball literally falls from height before striking the surface (`~0.32 s` at `Gravity 1.0`). Either raise **`Gravity`** / **`Speed`**, or pick any synced note length (`1/16` to `2 bars`), which always strikes **immediately** on the note start.
- **Turning `Gravity` or `Friction` does nothing:** when **`Rhythm`** is set to a note length, **`Gravity`** is calculated automatically from the tempo and ignored. Likewise, when **`Bounce`** is **`Steady`**, **`Halving`**, or **`Two thirds`**, **`Friction`** is overridden by that fixed ratio — switch **`Bounce`** to **`By friction`** or **`Whole round`** (or **`Rhythm`** to **`Free (gravity)`**) to hear **`Friction`**.
- **In `Steady` mode, `Dynamics` and `Brightness` don't fade out each bounce:** because a **`Steady`** ball bounces back with `100%` of its speed every time, every landing has the same impact speed. Switch **`Bounce`** to **`By friction`** if you want tempo-locked bounces that gradually soften and darken.
- **Notes keep bouncing after I let go of the key (or cut off too early):** open the **`Ball`** tab and toggle **`Ball stops`** between **`When it rests`** (one-shot full bounce train) and **`At note end`** (stops landing as soon as the note ends).
- **Turning `Seed` does not change anything:** **`Seed`** only sets the sideways drift directions when **`Wander`** (on the **`Sound`** tab) is above **`0%`**.
- **Older balls stop bouncing during fast chords:** open **`Ball`** and raise **`Voices`** (up to **`16`**) so more balls can bounce simultaneously without taking over the oldest ball's slot.
