# Bouncy Notes: a plain-language guide

Bouncy Notes is Fortuan's **physics-driven MIDI note generator** for instrument tracks. Every note in a MIDI clip drops a ball onto a keyboard; each time the ball bounces, it plays a note — naturally speeding up and fading out like a real rubber ball coming to rest, or locking to the song's beat for ratchets, dotted-eighth echoes, scale melodies, polyrhythmic rain, and full chord progressions. You can even **draw up to 8 walls** directly in the picture to deflect balls onto new pitches without disturbing their rhythm. Bouncy Notes has **zero audio latency**, passes audio untouched, and generates identical notes in both **421Thalamus** and the **web engine**.

*(Want a standalone bouncing-ball **instrument** that strikes Wood, Glass, Metal, String, or Drum surfaces directly? See [Bounce](bounce.md). Want a bouncing-ball audio delay? See [Bounce Delay](bounce-delay.md). Want a 16-step rhythmic arpeggio? Use [Arpeggiator](arpeggiator.md). Want one-finger chords on live keyboard input? Use [Chord](chord.md). Want scale locking, humanisation, probability, or pitching MIDI echoes? Use [MIDI Toolkit](midi-toolkit.md).)*

(Source of every name, range, physics formula, wall rule, and preset below: `PBSC`, `PBTON`, `bnBalls`, `bnX`, `bnY`, `bnRun`, `bnDraw`, `bnSeg`, `bnWallHit`, `bnWallDraw`, `bnDeg`, `BNWALK`, `BNHARM`, `bnRows`, `bnProg`, `ND('bnotes')`, `bn2Init`, `tfInit`, `FXPRE.bnotes`, `DVSTART.bnotes`, `mfxNotes`, and `nbMfx` in `index.html`, plus `al::midi::Pass` in `native/engine/core/dev_midi.h`. The recipes are starting points to judge by ear.)

## In Fortuan (the native app, from 1.851)
- The upper part shows what one played note does: the ball falls, and every landing is a note, sooner and softer each time. With **Auto** the held note drops another ball at every **Interval**; those are drawn paler.
- Drag the first landing for **Gravity** (with a **Rhythm** it is the rhythm, from note to note), the top of the second arc for **Friction**, the ring at the top for **Lifetime**, and with Auto the ring at the second ball for **Interval**.
- The part below shows the notes that come out: how high, how long and how loud, with the lines of the scale. Drag the first note's end for **Length**, the ring at the right for **Random direction**, and the dashed line for **Range**.
- The eight cells at the foot are the **chord steps**: click one to choose the step of the scale (I to VII) the notes move to. **Each step** says how long one lasts. They are on the tab **Chords** too, next to **Next balls**, which gives the second, third and fourth ball of Auto their own rhythm.
- A pale control does nothing in the way the balls bounce now, for example Gravity while a Rhythm sets the time.
- The walls and the turning box of the old web app are not in Fortuan.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Add Bouncy Notes to an instrument track with a MIDI clip:**
   - Open the **Effects Browser** → **MIDI** → **Bouncy Notes** (or search for *Bouncy Notes* in the Command Palette).
   - A new Bouncy Notes opens **unfolded** (controls visible) on the **Balls** tab with **Balls > One ball** loaded. Even when playback is stopped, a single preview ball keeps dropping on middle C so you can watch how every knob behaves.
2. **Choose free physics or beat-synced rhythms:**
   - Leave **Rhythm** on **Free (gravity)** for organic, accelerating bounces shaped by **Gravity**, **Mass**, and **Friction** — then optionally snap them to the groove with **Quantize** on the **Notes** tab.
   - Or pick a note length under **Rhythm** (like **`1/4`** or **`1/8 dotted`**) and choose a **Bounce** style: **Steady** (even pulse), **Halving** (`1/4 → 1/8 → 1/16` ratchet), **Two thirds** (cascading roll), **By friction**, or **Whole round** (the whole bounce train fits cleanly inside one bar or beat).
3. **Turn bounces into melodies, chords, and wall-deflected patterns:**
   - Switch to the **Notes** tab to pick a **Scale** & **Tonic**, turn on **Melody** (`Up the scale`, `Up and down`, `Skipping up`) or **Harmony** (`Third`, `Fifth`, `Chord (3 notes)`, `Chord (4 notes)`), and enter **Chord steps** (`I`, `V`, `VI`, `IV`) that cycle automatically from the start of the clip.
   - **Drag inside the black picture** above the keyboard to draw a glowing purple **wall**: balls crossing it kick sideways toward its lower end, changing pitches while keeping their exact bounce timing and loudness. Click any wall to remove it.

Tips:
- **Clips and live keys:** Bouncy Notes works on **MIDI clips** and on keys you play live: hold a key and it bounces.
- **Exact & repeatable:** every bounce time and random kick is calculated from closed formulas and **Seed** (never frame-rate dependent), so playback, freeze, and export produce bit-identical notes every time.
- **Duplicate notes suppressed automatically:** if two balls (or harmony notes) land on the exact same pitch and tick, Bouncy Notes emits only one note.
- **Walls stay when you change presets:** drawn walls are kept when you browse presets so you can test different rhythms and scales against the same wall layout.
- **Chaining with other MIDI effects:** Bouncy Notes, [Arpeggiator](arpeggiator.md), and [MIDI Toolkit](midi-toolkit.md) run **left to right** in the order their cards sit on the track. Put [MIDI Toolkit](midi-toolkit.md) *after* Bouncy Notes to lock to the song's Project key or add humanisation/probability; put [Chord](chord.md) on the track to expand every bounced note into a custom chord voicing right before the instrument. *(Note: the canvas preview reads the clip's original notes directly, so a MIDI effect placed before Bouncy Notes is heard in the audio even though it is not drawn on the canvas.)*
- **Stays active with `FX off` and `Freeze`:** bypassing track audio effects (**FX off**) keeps Bouncy Notes running, and **Freeze → Without effects** bakes its bounced notes into the frozen audio.

## What each control does, in sound terms

### Header & page tabs
- **On / off (`⏻`):** bypasses Bouncy Notes so original clip notes pass straight through.
- **Preset menu:** loads any of the **28 built-in presets** across seven groups (**Balls**, **Melodic**, **Auto**, **On the beat**, **Melody and chords**, **Chord steps**, **Psytrance and EDM**).
- **Params (`eye`):** shows or hides the floating control panel on the right (starts **open**; hide it to widen the physics canvas and wall-drawing space).
- **Remove (`✕`):** removes Bouncy Notes from the track.
- **Balls / Notes tabs:** switch the floating controls between ball physics & rhythm (**Balls**) and pitch, melody, harmony, & note shaping (**Notes**).

### Interactive physics picture & walls (`640 px`)
- **Live physics canvas:** each incoming clip note drops a coloured ball (colour by trigger pitch, size by **Mass**, fading motion trail) onto the keyboard below. When playback is stopped, a single preview ball drops repeatedly on middle C (`preview: one ball on C`) so you can judge physics and walls by eye.
- **Bottom keyboard strip:** bright keys are inside the chosen **Scale**, dark keys are outside it, **cyan underlines** mark the **Tonic**, and **gold flashes** show keys as balls strike them. *(The lit keys reflect each ball's scale-snapped landing pitch; additional **Melody**, **Harmony**, and **Chord steps** offsets play in the audio.)*
- **Drawing & removing walls (up to 8):**
  - **Drag** anywhere in the black physics area (above the keyboard, to the left of the controls) to place a wall.
  - A **small arrow** at the lower end of a sloped wall shows which direction it kicks balls; a flat wall pushes balls away from its midpoint.
  - Walls change **only sideways movement** (which keys the ball hits) — vertical bounce times and velocities stay untouched.
  - **Click** any wall to delete it (supports Undo).

### `Balls` tab — rhythm, auto-drop & physics

#### Toolbar controls
- **Rhythm** *(default **`Free (gravity)`**)*:
  - **`Free (gravity)`** — balls fall from the top under **Gravity** (`20 × Gravity` units/s²), so the first note arrives after the initial fall and bounces naturally speed up.
  - **Note length** (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`, `1 bar`, `2 bars`) — the ball starts on the keys (`beat 0` of the note) and gravity is solved automatically so the first bounce gap equals that exact note value at the song tempo.
- **Bounce** *(default **`By friction`**, applies when **Rhythm** is a note length)*:
  - **`By friction`** — each successive gap shrinks according to **Friction** and **Mass**.
  - **`Steady`** — the ball keeps 100 % of its bounce height (`e = 1`), pulsing evenly on every step until **Lifetime** ends (or **Voices** steals the oldest ball).
  - **`Halving`** — each gap is half the previous (`1/4 → 1/8 → 1/16 → 1/32…`), creating tight rhythmic ratchets.
  - **`Two thirds`** — each gap is `2/3` of the previous, creating a natural triplet-like cascading roll.
  - **`Whole round`** — shortens the first gap to `Rhythm × (1 − bounciness)` so the entire fading bounce series finishes in exactly the chosen **Rhythm** span (e.g., a 1-bar accelerating roll landing right on the next downbeat).
- **Auto** *(checkbox, default off)*: while a clip note is held, automatically drops extra balls repeatedly at every **Interval** until the note ends — turn one long held note or chord into continuous rain or polyrhythms.
- **Interval** *(default **`1/4`**)*: spacing between repeated **Auto** drops (`1/16`, `1/8`, `1/4`, `1/2`, `1 bar`, `2 bars`).
- **Next balls** *(three dropdowns, default **`Same`**, **`Same`**, **`Same`**)*: when **Auto** is on and **Rhythm** is set to a note length, lets the **2nd**, **3rd**, and **4th** balls dropped during a held note bounce in different rhythms (`1/16` to `2 bars`), cycling `1st → 2nd → 3rd → 4th → 1st…` for effortless polyrhythms.

#### Knobs (`Balls` tab)
- **Gravity** *(`0.2` to `4.0`, default `1.0`)*: downward pull in **Free (gravity)** mode — low values (`0.3–0.5`) give slow, floating lunar bounces; high values (`2.0–4.0`) snap down rapidly. *(Overridden automatically when **Rhythm** is a note length.)*
- **Mass** *(`0.5` to `3.0`, default `1.0`)*: heavier balls lose less bounce energy to **Friction**, drift more slowly sideways under **Rnd > Dir**, deflect less off walls, and draw larger on screen.
- **Friction** *(`0 %` to `90 %`, default `20 %`)*: bounce energy lost on each landing (`0 %` = longest bouncing trains; `45–90 %` = heavy, dead drops that stop after 2–3 hits). Active in **Free (gravity)**, **By friction**, and **Whole round** modes; overridden in **Steady**, **Halving**, and **Two thirds**.
- **Speed** *(`0.25` to `4.0`, default `1.0`)*: scales ball physics speed (`2.0` = twice as fast, `0.5` = half speed) in **Free (gravity)** mode. When **Rhythm** is locked to a note length, bounce beat spacing stays on the grid while **Speed** scales how fast **Lifetime** runs out and how quickly balls drift horizontally.
- **Voices** *(`1` to `16`, default `8`)*: maximum balls bouncing simultaneously. When a new drop exceeds this limit, the oldest active ball ends cleanly.
- **Lifetime** *(`0.5 s` to `30 s`, default `8 s`)*: maximum duration of each ball before it disappears. Balls also come to rest early once bounce gaps shrink below `30 ms` (or after `240` bounces).
- **Range** *(`12` to `60` semitones, default `24`)*: total pitch corridor (`±Range / 2` around the trigger note) that sideways-moving balls reflect back and forth inside.
- **Rnd > Dir** *(`0 %` to `100 %`, default `0 %`)*: gives each ball a random sideways velocity so bounces walk and ricochet across keys within **Range**. At `0 %`, balls bounce vertically on one pitch unless deflected by a wall or moved by **Melody** / **Chord steps**.
- **Seed** *(`1` to `99`, default `1`)*: fixes the repeatable random sequence for **Rnd > Dir** and **Rnd > Len**. Change **Seed** for a fresh pattern that still stays identical on every playback and export.

### `Notes` tab — scale, melody, harmony, chord steps & dynamics

#### Toolbar controls
- **Scale** *(default **`Chromatic`**)*: constrains bounced pitches to **12 scales** — *Chromatic*, *Major*, *Minor*, *Dorian*, *Phrygian*, *Lydian*, *Mixolydian*, *Harmonic minor*, *Major pentatonic*, *Minor pentatonic*, *Blues*, and *Whole tone*. Out-of-scale landings snap to the nearest in-scale key (downward on ties). *(If **Melody**, **Harmony**, or **Chord steps** is enabled while **Scale** is left on `Chromatic`, scale-degree steps default to Major.)*
- **Tonic** *(default **`C`**)*: root note of the active scale (`C` through `B`).
- **Quantize** *(default **`Off`**)*: snaps bounce note starts onto a musical grid — `Off`, `1/32`, `1/16`, `1/8 triplet`, `1/8`, or `1/4`. Especially useful for tightening **Free (gravity)** physics into a song groove.
- **Melody** *(default **`Off`**)*: steps each consecutive bounce of a ball through the scale so one held note plays a melodic figure:
  - **`Up the scale`** — climbs one scale degree per bounce (`0, +1, +2, +3…`).
  - **`Down the scale`** — descends one scale degree per bounce (`0, −1, −2, −3…`).
  - **`Up and down`** — 12-step wave climbing 3 scale steps up, returning through root to 3 steps down, and looping.
  - **`Skipping up`** — climbs in alternating thirds (`0, +2, +1, +3, +2, +4, +3, +5…`) and rises an octave/half-octave each cycle.
- **Harmony** *(default **`Off`**)*: adds in-scale harmony notes above every bounce at `82 %` of that bounce's velocity — **`Third`** (+2 scale degrees), **`Fifth`** (+4), **`Octave`** (+7), **`Fifth and octave`** (+4, +7), **`Chord (3 notes)`** (triad), or **`Chord (4 notes)`** (seventh chord).
- **Thru** *(checkbox, default off)*: lets original clip notes sound alongside the bounces. In **Free (gravity)** mode, turn **Thru** on if you want your original note heard right on the beat before the ball's first bounce lands. In synced **Rhythm** mode, **Thru** automatically avoids doubling beat 0 (the raw clip note plays on beat 0; **Harmony** and **Chord steps** join on the following bounces).
- **Chord steps** *(8 slots `·` / `I`–`VII` + **Every** `1/4`, `1/2`, `1 bar`, `2 bars`, `4 bars`, default `1 bar`)*: steps every bounce (and its harmony) through up to an 8-step diatonic progression (`I` = trigger key, `IV` = four scale steps up, `V` = five, etc.). Empty `·` slots are skipped, and steps advance from the start of the clip at the **Every** rate.

#### Knobs (`Notes` tab)
- **Vel > Height** *(`0 %` to `100 %`, default `50 %`)*: scales drop height from incoming note velocity. Higher values make softer notes drop from lower down (landing sooner in Free mode and making shorter arcs visually).
- **Vel fade** *(`0 %` to `100 %`, default `70 %`)*: how strongly bounces get quieter as the ball loses speed (`0 %` = constant volume; `100 %` = steep fade down to `2 %`). *(In synced **`Steady`** bounce mode the ball never slows down, so **Vel fade** leaves every bounce at full trigger velocity.)*
- **Length** *(`20 ms` to `1000 ms`, default `120 ms`)*: base duration of each bounced note.
- **Rnd > Len** *(`0 %` to `100 %`, default `0 %`)*: randomly varies each bounce's duration by up to `±90 %` of **Length** (repeatable per **Seed**).

### Built-in presets (28)
- **Balls (5):** *One ball* (default), *Rubber ball*, *Dead drop*, *Slow moon*, *Heavy and fast*.
- **Melodic (3):** *Scatter (minor pentatonic)*, *Falling harp (major)*, *On the grid 1/16*.
- **Auto (3):** *Rain every 1/4*, *Slow drip every bar*, *Thru plus bounces*.
- **On the beat (5):** *Every beat, for ever*, *Ratchet: 1/4, 1/8, 1/16*, *Falling by two thirds*, *One round fills a bar*, *Steady 1/8 walk up the scale*.
- **Melody and chords (4):** *Ratchet melody (up and down)*, *Chords on every beat*, *Falling sevenths*, *Skipping fifths*.
- **Chord steps (3):** *Chords I V VI IV, one per bar*, *Minor steps on every half bar*, *Auto with three rhythms*.
- **Psytrance and EDM (5):** *Ratchet into the next beat, 1/16*, *Dotted 8th echo notes*, *Build-up roll, faster and faster*, *1/16 arp up the minor scale*, *Fifths on every 1/8*.

## Three quick recipes (starting points)

1. **Psytrance ratchet lead or build-up roll from single notes.** Add Bouncy Notes before a snappy lead or [Acid](acid.md) synth, place short trigger notes on the beats where you want a burst, and load **Psytrance and EDM > Ratchet into the next beat, 1/16** (`Rhythm: 1/16`, `Bounce: Halving`, `Length: 60 ms`). Want a 1-bar snare/synth build-up that accelerates seamlessly into the drop? Switch to **On the beat > One round fills a bar** (`Rhythm: 1 bar`, `Bounce: Whole round`, `Friction: 22 %`) and nudge **Friction** lower for more hits or higher for fewer.
2. **One held note turned into a full chord progression.** Drop Bouncy Notes on a warm pad, keys, or pluck track and draw one long note spanning 4 bars on your song's root note (e.g. `C4` or `A3`). Load **Chord steps > Chords I V VI IV, one per bar** (or **Minor steps on every half bar** for `I–VI–III–VII` seventh chords), set **Scale** and **Tonic** on the **Notes** tab to match your track, and adjust **Length** (`150–400 ms`) to go from staccato plucks to lush pulsing chords.
3. **Polyrhythmic generative rain sculpted with walls.** Add Bouncy Notes to a mallet, bell, or soft synth track and hold a single long chord (2–4 bars). Load **Chord steps > Auto with three rhythms** (`Auto: on`, `Interval: 1/2`, `Rhythm: 1/4`, `Next balls: 1/8 triplet` & `1/8`, `Scale: Minor pentatonic`, `Rnd > Dir: 40 %`). Now drag **2 or 3 angled walls** across the black canvas — one leaning right on the left side, one leaning left on the right side — to funnel the bouncing balls into repeating melodic eddies without changing their polyrhythmic timing.

## If it does not sound right
- **I can't find Bouncy Notes in the Mixer `＋ Add effect` popup:** open the **Effects Browser** panel on the left (under **MIDI**) or use the **Command Palette** to add **Bouncy Notes** to an instrument track.
- **I play keys on my MIDI keyboard and nothing bounces:** hold the key a little longer, the bounces play while it is held, and check that Bouncy Notes is on (`⏻`) on the track you are playing.
- **In `Free (gravity)` mode, the first note sounds late:** a ball in Free mode has to fall from the top of the canvas before its first bounce lands. Turn **Thru** on (on the **Notes** tab) to hear your clip note immediately on the beat, or switch **Rhythm** to a note length (balls start directly on the keys at beat `0`).
- **Turning `Gravity`, `Friction`, or `Vel fade` didn't change the sound:** when **Rhythm** is locked to a note length, **Gravity** is solved automatically from the rhythm. Likewise, when **Bounce** is **`Steady`**, **`Halving`**, or **`Two thirds`**, **Friction** is overridden by that fixed ratio — and in **`Steady`** mode, because every bounce lands at identical speed, **Vel fade** has no fade to apply (switch **Bounce** to **`By friction`** if you want synced bounces that gradually soften).
- **`Next balls` didn't do anything:** **Next balls** requires **Auto** checked, a clip note held longer than **Interval** (so a 2nd/3rd/4th ball is actually dropped), and **Rhythm** set to a note length rather than `Free (gravity)`.
- **My `Harmony` or `Chord steps` plays Major chords even though `Scale` is `Chromatic`:** scale-degree moves require a diatonic scale; when **Scale** is `Chromatic`, Bouncy Notes defaults those steps to **Major**. Pick your desired **Scale** and **Tonic** on the **Notes** tab.
- **I switched presets and my old purple walls are still deflecting notes:** walls are intentionally preserved across preset changes so you can test presets against the same wall layout. Click each wall in the picture to remove it.
