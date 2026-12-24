# Sub: a plain-language guide

**Sub** is Fortuan's dedicated sub-bass instrument. Instead of taking a bright synth wave and trying to filter the buzz out afterwards, Sub starts with a pure sine wave and builds the sound upwards from **up to 96 exact sine overtones** — fading out anything near half the sample rate so there is never aliasing or stray frequencies that do not belong to the note. Every note stays clean on every key and hits with the exact same phase and punch. It runs identically in both 421Thalamus and the web engine, and sits in the **Bass & acid** group of the Instrument Browser right after Psy Bass (separate from the simpler basic [**Sub bass**](analog-synths.md) preset further down the list).

*(For talking vowel growls, dubstep wubs, and neuro Reeses, see [Growl](growl.md); for rolling psytrance bass, see [Psy Bass](psy-bass.md); for 303 acid lines, see [Acid](acid.md).)*

(Source of every name, range, and default below: the Sub engine, picture, tooltips, presets, and panel in `index.html` and the native implementation in `native/instruments/sbass.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset** from the title bar (**25 built-in presets** across 10 groups: Init, Club, House, Techno, Trance, Drum and bass, Dubstep, 808 and trap, Psytrance, and Small speakers) — or start from **Pure sine sub** (default).
2. **Watch the live picture** on the left:
   - **Top third:** one cycle of the waveform, a dashed **start** line showing **Start phase** when **Same start** is on, and a **Peak** readout in dB at the top right (it turns red if your level is about to clip above `0 dB`).
   - **Bottom two-thirds:** bar chart of the fundamental note and each of its overtones (`2` to `9` labelled) from **20 Hz to 2 kHz**, against note names above and Hz below (with dashed guide lines at **30**, **40**, and **60 Hz**). The shaded red area below **120 Hz** is marked **Small speakers cannot play this** — any bar to the right of that zone is what phones and laptops will actually hear.
   - **Click the picture** (or press **Play** in the title bar) at any time to hear the last played note (defaults to low **G0 / 49.0 Hz** so you hear real sub weight rather than middle C).
3. **Shape the core with the top 8 knobs**: **Shape**, **2nd**, **3rd**, and **Phones** add controlled warmth and phone visibility; **Attack**, **Decay**, **Sustain**, and **Release** shape the envelope.
4. **Switch the two lower tabs** for extra colour, drive, filters, stereo top, and kick ducking (**Tone**) or 808 pitch drops, slides, phase lock, octave shift, and equal-loudness balance (**Pitch and level**).

Tip: real club sub lives around **C0 to C1** (`33` to `65 Hz`, with the sweet spot around `40` to `55 Hz`). Sub plays **one note at a time** (monophonic), so overlapping bass notes never clash into low-end mud.

## What each control does, in sound terms

*(In the app there are two tabs. **`Tone`**: shape and what it goes to, the 2nd and 3rd harmonic, envelope, dirt, top, range and width. **`Pitch and level`**: pitch drop, octave, glide, start phase, velocity and key level. A control that does nothing with the others as they are, such as `Drop time` while `Pitch drop` is `0`, is drawn pale and still works.)*

### Top row (always visible)
- **Shape** (`0 to 100 %`, default `0 %`): morphs the pure sine into the wave chosen under **Shape goes to** (**Triangle**, **Square**, or **Saw**). At `0 %`, only the fundamental note plays; raising it adds exact overtones so the bass cuts through small speakers while taking more room in the mix.
- **2nd** (`0 to 100 %`, default `0 %`): adds the 2nd overtone, one octave above the note. Makes the sub warmer and easier to place in a mix without shifting its pitch (`30 %` sits roughly `10 dB` under the fundamental).
- **3rd** (`0 to 100 %`, default `0 %`): adds the 3rd overtone, an octave and a fifth above the note. Adds a hollow, growling edge and flattens waveform peaks so the sub can sound louder at the same peak level.
- **Phones** *(tooltip: Small speakers, `0 to 100 %`, default `0 %`)*: adds a short row of overtones (harmonics `2` to `10`) just above `100 Hz`, automatically adjusted for whichever note you play, without changing the fundamental sub. Your ear reconstructs the missing low note from those harmonics so the bass line stays audible on phones and laptops.
- **Attack** (`1 ms to 500 ms`, default `5 ms`): smooth fade-in time at note start. A few milliseconds (`2–6 ms`) stay click-free; `1–3 ms` feels punchy for 808s and psytrance; `20–50 ms` creates a slow-blooming techno rumble.
- **Decay** (`10 ms to 10.0 s`, default `400 ms`): how long a note takes to fall from full level to **Sustain**. With **Sustain** at `0 %`, this sets the whole length of an 808 or short sub hit.
- **Sustain** (`0 to 100 %`, default `100 %`): the level held while a key stays down. Keep at `100 %` for steady held subs, or drop to `0 %` so each note dies away naturally like an 808.
- **Release** (`5 ms to 5.0 s`, default `60 ms`): smooth fade-out when a note ends. `30–100 ms` ends cleanly without clicks or smearing into the next note; `15–25 ms` keeps fast 16ths distinct.

### Tone tab
- **Shape goes to** (**Triangle** *(default)*, **Square**, **Saw**): chooses which waveform **Shape** morphs into. **Triangle** is softest and roundest; **Square** is hollow and punchy (garage, UKG); **Saw** is brightest and richest. All three are built from exact overtones so they stay alias-free on every key.
- **Duck to kick** (button, shows **Ducks to \<track\>** when active): adds Fortuan's beat-synced **Sidechain** effect right after Sub on this track, linked to your kick or drum track, dipping the sub on every beat so kick and sub do not fight. Adjust depth and speed on that Sidechain effect, or click the button again to remove it. *(This follows the song beat rather than listening to the kick's audio — ideal for four-on-the-floor beats; for broken or syncopated kicks, use [Ducker](ducker.md) instead.)*
- **Drive** (`0 to 100 %`, default `0 %`): pushes the wave into a soft saturation ceiling and analyses the result back into exact overtones, boosting perceived loudness and grit with zero aliasing or out-of-tune harshness.
- **Asymmetry** (`0 to 100 %`, default `0 %`): only acts when **Drive** is above `0 %`. At `0 %`, Drive adds odd overtones (hollow); raising **Asymmetry** biases the wave before saturation to add warm, tube-like even overtones as well.
- **Octave up** (`0 to 100 %`, default `0 %`): mixes in an exact copy of the sound one octave higher — great for bass lines (like dubstep) that must read clearly on every speaker system.
- **Top** (`0 to 100 %`, default `0 %`): adds a brighter upper layer for small speakers — harmonics `4` to `8`, cleanly rolled off below `140 Hz` so it stays completely out of the kick and sub range. While **Phones** fills the gap just above `100 Hz`, **Top** adds crisp brightness above it.
- **Tone** (`40 Hz to 20 kHz`, default `20 kHz`): smooth low-pass filter that removes overtones above this frequency. All the way up (`20 kHz`) it is bypassed completely.
- **Low cut** (`10 to 80 Hz`, default `10 Hz`): smooth high-pass filter that strips sub-audible rumble below this frequency to save headroom. All the way down (`10 Hz`) it is bypassed completely — leave it off if another EQ already cuts sub-rumble.
- **Width** (`0 to 100 %`, default `0 %`): spreads overtones **above `150 Hz`** across left and right while keeping the fundamental note and everything below `150 Hz` strictly dead-centre mono. Only audible once overtones exist above `150 Hz` (via **Shape**, **Drive**, **Phones**, **Top**, or **Octave up**).

### Pitch and level tab
- **Glide** (**Off**, **Legato** *(default)*, **Always**): chooses when pitch slides from one note to the next:
  - **Off:** never slides; every note starts fresh.
  - **Legato:** slides only when a new note starts while the previous note is still held, carrying the wave on without re-triggering the envelope.
  - **Always:** every note slides in from the previous note's pitch (classic trap 808 glides).
- **Same start** (button, default **on**): when **on**, every new note begins at the exact wave point set by **Start phase**, giving identical punch and consistent phase against the kick. Switch **off** to let each note continue smoothly from where the previous wave left off.
- **Octave** (`+2 octaves`, `+1 octave`, `Octave 0` *(default)*, `-1 octave`, `-2 octaves`): transposes the whole instrument by whole octaves so clips written higher on the keyboard can play in sub range.
- **Pitch drop** (`−24 to +48 st`, default `0 st`): how far the pitch starts above (or below, if negative) the note before snapping down to it. Positive values (`+2` to `+24 st`) create the classic 808 knock; negative values scoop upward into the note.
- **Drop time** (`5 ms to 500 ms`, default `40 ms`): how fast **Pitch drop** settles onto the note (only acts when **Pitch drop** is not `0`). `10–50 ms` gives a tight knock; longer values turn into a noticeable dive or laser sweep.
- **Glide** *(knob, `0 ms to 1.00 s`, default `60 ms`)*: how long the pitch slide lasts when **Glide** mode is **Legato** or **Always**.
- **Start phase** (`0° to 360°`, default `0°`): exact point on the waveform cycle where each note starts when **Same start** is **on**. `0°` starts at zero crossing going up (cleanest, click-free); `90°` starts at the waveform peak for an extra punchy click.
- **Velocity** (`0 to 100 %`, default `30 %`): how strongly note velocity changes loudness. Set to `0 %` if you want every sub note locked to the exact same volume.
- **Key level** (`0 to 100 %`, default `0 %`): makes lower notes louder and higher notes quieter around `G0` (`49 Hz`), by up to `10 dB` per octave (capped at `±12 dB`), compensating for how the ear hears deeper notes as quieter at club volume. Watch the **Peak** readout in the top right of the picture, as low notes rise quickly.
- **Gain** *(device frame bar, `−24 to +24 dB`, default `0 dB`)*: trims or boosts Sub's overall output level (reflected live in the picture's **Peak** readout).

### Built-in presets (25)
- **Init:** Pure sine sub
- **Club:** Warm club sub, Even loudness sub
- **House:** House sub, round; Deep house organ sub; Garage sub, square; UK garage, sliding square
- **Techno:** Techno rumble sub, Hard techno drive
- **Trance:** Trance, offbeat sub
- **Drum and bass:** Drum and bass sub, Jungle sub, triangle bite
- **Dubstep:** Dubstep sub, two octaves; Dubstep sub, heavy
- **808 and trap:** 808 long, 808 short, 808 with knock, 808 slide
- **Psytrance:** Psytrance sub layer, Psytrance bass, short saw, Psytrance rolling sub
- **Small speakers:** Small speaker sub, Phone and laptop sub, Mono sub, wide top, Sub with a top layer

## Four quick recipes (starting points)

1. **Warm club sub that translates to laptops.** Start from **Pure sine sub** (or load **Club > Warm club sub**): set **2nd** `12 %`, **3rd** `6 %`, **Phones** `35 %`, **Drive** `15 %`, **Asymmetry** `30 %`, **Tone** `400–1200 Hz`, **Attack** `4 ms`, **Release** `60 ms`, **Velocity** `0 %`. Click **Duck to kick** if your kick hits every beat. Play sustained notes in **C0–C1**.
2. **Classic sliding trap 808 with knock.** Load **808 and trap > 808 long** (or **808 with knock**): **Pitch drop** `+4 st` (or `+18` to `+24 st` for a harder knock), **Drop time** `30–45 ms`, **Attack** `1 ms`, **Decay** `2.5–3.0 s`, **Sustain** `0 %`, **Release** `200 ms`, **Drive** `40 %`, **Asymmetry** `30 %`, **Tone** `800 Hz`, **Glide** set to **Always** at `80–140 ms`. Add overlapping high slide notes an octave up to bend smoothly into them.
3. **Phone-ready mono sub with a wide top.** Load **Small speakers > Sub with a top layer** (or **Mono sub, wide top**): **Phones** `35 %`, **Top** `55 %`, **Drive** `25 %`, **Asymmetry** `20 %`, **Tone** `2500–3000 Hz`, **Width** `75 %`. The bars inside the red zone stay dead-centre mono on club subs while the harmonics above `150 Hz` open wide in stereo and stay clear on phone speakers.
4. **Tight psytrance or trance sub layer.** Load **Psytrance > Psytrance sub layer** (or **Trance > Trance, offbeat sub**): **Same start** **on**, **Start phase** `0°`, **Glide** **Off**, **Velocity** `0 %`, **Attack** `2–3 ms`, **Decay** `120–180 ms`, **Sustain** `0 %`, **Release** `20–40 ms`. Leave **Shape** and **Drive** low so the layer sits cleanly underneath your main filtered bass without adding clutter.

## If it does not sound right
- **I can barely hear the sub on laptop or phone speakers:** check the bottom picture — if all the green bars sit inside the red **Small speakers cannot play this** zone (under `120 Hz`), raise **Phones** (`30–60 %`), add a touch of **Top** (`20–50 %`), or raise **Drive** and **Asymmetry** while keeping **Tone** above `1 kHz`.
- **Low notes feel much quieter than higher bass notes:** open **Pitch and level** and raise **Key level** (`30–60 %`). Watch the **Peak** readout at the top right of the picture and lower **Gain** slightly if it turns red on your lowest note.
- **Clicks at the start or end of notes:** raise **Attack** slightly (`3–6 ms`), keep **Start phase** at `0°` (with **Same start** **on**), and keep **Release** at `25–60 ms`.
- **Width, Asymmetry, or Drop time seem to do nothing:** each pairs with a main knob — **Asymmetry** only acts when **Drive** is above `0 %`, **Drop time** only acts when **Pitch drop** is not `0 st`, and **Width** only widens overtones above `150 Hz` (it never touches a pure sine sub).
- **Duck to kick does not match my broken-beat kick pattern:** **Duck to kick** adds the tempo-locked **Sidechain** effect (which dips on every beat). Click it again to turn it off, then add [Ducker](ducker.md) (or drag a mixer cable from your kick to this track) to duck strictly when the kick audio hits.
