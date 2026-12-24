# Sing: a plain-language guide

Sing is Fortuan's **live voice-to-instrument MIDI device**. Put Sing on **any instrument track**, pick whatever instrument you want to play — a built-in synth, physical instrument, [Drum kit](drum-kit.md), or [VST3 plug-in](vst3.md) — press **`Listen`**, and sing, hum, whistle, or beatbox into your microphone to play that instrument live. **Your raw voice is never heard.** In **`Melody`** mode, Sing tracks your pitch with ultra-low latency (`~16–28 ms` voice-to-sound in **421Thalamus**), follows every pitch bend and vibrato via **`Glide`**, locks to **`Project key`**, and sings up to two automatic **`Harmony`** voices (thirds, fifths, octave double, or chords straight from Fortuan's **Chord lane**). Switch to **`Drums`** mode and your beatboxing triggers General MIDI drum pads using [Mouth Kit](mouth-kit.md)'s hit classifier. Sing passes existing MIDI clips and audio through untouched, records live performances straight into MIDI clips, works with **Push 1**, ships with **10 built-in presets**, and lives under **MIDI** in the **Effects** browser.

*(Want to transform your sung or hummed phrasing directly into a trained neural violin, flute, brass, synth, or custom model? See [Cortex](cortex.md). Want an all-in-one voice-driven synth with its own oscillators, formant brightness, and 16th-note rolling gate? See [Sing Synth](sing-synth.md). Want to beatbox into a built-in 7-pad kit or teach your own mouth sounds (which Sing's **`Drums`** mode also uses)? See [Mouth Kit](mouth-kit.md). Want to tune or harmonize your actual recorded singing voice? See [Voice](voice.md) or [Pitch Correction](pitch-correction.md). Want to stack extra intervals on top of Sing's notes? Add [Chord](chord.md) on the same track. For transforming notes already in MIDI clips, see [Arpeggiator](arpeggiator.md), [Bouncy Notes](bouncy-notes.md), and [MIDI Toolkit](midi-toolkit.md).)*

(Source of every tracker constant, response frame count, parameter range, default, tooltip, harmony rule, Drums hit mapping, Push 1 readout, and preset below: `sngCore` (`SNG1`), `SGD`, `SGD.RESP`, `sgdSeg`, `sgdStart`/`sgdStop`, `sgdVel`, `sgdNoteOn`/`sgdNoteOff`, `sgdBend`, `sgdFrame`, `sgdDraw`, `sgdLatText`, `ND('sing')`, `SG3`/`sg3Want`/`sg3Heard`, `SG4`/`PHY.reg.sing`/`sg4Pre`, `SG5`/`sg5Harm`/`sg5Lane`, `SG6`/`sg6Hit`/`sg6Draw`, and `SG7`/`sg7Paint` in `index.html`, plus `al::sng::Tracker`/`Seg`/`Front` in `native/instruments/sing_front.h`, `al::midi::Sing` in `native/engine/core/dev_midi.h`, and `BusNode::singRun` in `native/engine/mix/bus_graph.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app)
- Put **Sing** on an instrument track and press **Listen** on the device. Recording on that track listens too: arm it, and what you sing goes into the take as notes.
- The picture is the last four seconds of your voice as a line, with the notes it plays as bars and the harmony beside them. At the top right it says which note you sing and how far beside it you are. While nobody sings it shows a made-up voice, so you can see what each dial does.
- With a song key the notes of that key are shaded, and **Third above**, **Third and fifth** and **Chord lane** follow it. A song without a key leaves your notes free.
- Drag in the picture: the amber line below is **Gate**, a note up or down **Octave**, its end **Release**, the small strokes below **Loudness** and **Harmony level**. The words at the top open the lists.
- In **Drums** mode there is a row for each pad. A sound you make plays the pad it resembles; **Teach** is only on [Mouth Kit](mouth-kit.md). **Gate** works at once there too.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Put Sing on an instrument track and choose its sound.** Open the **Effects** browser → **MIDI** → **Sing** (or search *Sing* in the Command Palette) on any instrument track. Sing loads **`Default`** (`Melody` mode, `Fast` response, `Free` pitch, `Middle` voice) and shows **`PLAYS <instrument>`** at the top-left of its picture. Click **`Instrument…`** inside Sing at any time to swap the track's instrument (any built-in synth, physical synth, [Drum kit](drum-kit.md), or VST3 plug-in).
2. **Put on headphones and click `Listen`.** Clicking **`Listen`** (lights bright green) opens your microphone (using the input device and channel set in **Settings › Audio**). Keep headphones on so speaker playback does not feed back into the microphone. Only one Sing device listens at a time — turning **`Listen`** on in a second Sing automatically stops the first.
3. **Sing, hum, or whistle (`Melody` mode).** Watch the scrolling 3-second pitch graph:
   - The **vertical bar on the left** is your mic level; when it crosses the **yellow `Gate` line**, it turns **green** and triggers notes.
   - The **thin white line** is your raw sung pitch; the **thick green line** is the note Sing is playing; **purple lines** show active **`Harmony`** voices.
   - Turn up **`Glide`** (the main dial) to let the instrument follow your pitch bends and vibrato, or turn on **`Stay in key: Project key`** and **`Harmony`** to sing instant in-key leads and chords.
4. **Or beatbox into any drum kit (`Drums` mode).** Switch **`Mode`** to **`Drums`** (or load **`Beatbox drums`**) on a [Drum kit](drum-kit.md) track. Your kicks, snares, hats, claps, rims, and toms fire General MIDI drum pads directly — and any sounds you taught in [Mouth Kit](mouth-kit.md) are used automatically.
5. **Record straight into MIDI clips.** Arm the track and hit **Record** while **`Listen`** is active. Every sung note (plus its **`Harmony`** voices) or beatboxed drum hit is recorded directly into a MIDI clip on the track so you can edit or quantize it in the Piano Roll afterwards.

Tips:
- **Existing MIDI clips still play:** Sing is a live front-end MIDI device — it passes the track's existing MIDI clips and audio through untouched.
- **Chains with [Chord](chord.md):** in **421Thalamus**, Sing's notes pass through the track's note chain, so adding **[Chord](chord.md)** on the same track turns every sung note into a custom chord voicing, and follower tracks hear Sing's notes too.
- **Built-in octave guard & tuning adaptation:** Sing ignores brief accidental octave jumps while scooping into notes, re-triggers repeated notes when your voice dips by `12 dB` or pauses between syllables, and gently adapts to your natural tuning bias over held notes so slightly sharp or flat singing still lands on the notes you meant.
- **Push 1 support:** while Sing listens on a track your Push 1 is playing, the right-hand box of Push 1's 4th display line shows what Sing is playing (for example **`Sing D#4 +2`** with harmony count, or **`Sing Kick`** in Drums mode), and in **Note** mode the pads of the sung note and its harmony voices light up live.

## The live display

### Resting picture (when `Listen` is off)
- Shows **`PLAYS <instrument>`** at the top-left, an active status tag in purple at the top-centre (such as **`in A minor · + third and fifth`** or **`Drums · beatbox`**), and a purple microphone over a five-line stave with a reminder to press **`Listen`** and wear headphones.

### Live `Melody` display
- **Left-edge level meter (`−70 dB` to `−4 dB`):** vertical bar that turns **green** above the **yellow `Gate` line** and stays grey below it.
- **Pitch grid (3-second scrolling window):** automatically zooms to a `2–3` octave range around your recent singing, with faint `C` octave guide lines. When **`Stay in key`** is set to **`Project key`** (or when **`Harmony`** is active with a project key set), in-key note rows are softly shaded purple.
- **Traces:** **thin white line** = your raw sung pitch; **thick green line** = the locked note Sing triggers; **purple lines** = active **`Harmony`** voices.
- **Top-right pitch readout:** shows the closest note you are singing (for example **`A3`**) and how many cents sharp or flat you are (`+4 c` in green within `±15` cents, yellow outside), plus **`plays <note>`** underneath showing the octave-shifted note sent to the instrument.
- **Bottom latency line:** estimates live voice-to-sound latency in milliseconds and shows whether **421Thalamus** or the browser web preview is playing your voice.

### Live `Drums` display
- **7 horizontal drum lanes:** **`Kick`**, **`Snare`**, **`Clap`**, **`Rim`**, **`Tom`**, **`Hat`**, and **`Open hat`** scrolling over the last 3 seconds.
- **Hit dots:** each detected beatbox hit paints a **green dot** (flashing **white** on impact) sized by its velocity, and briefly displays the drum name at the top-right (`Kick`, `Snare`, etc.).
- **Left-edge level meter & yellow `Gate` line**, plus a reminder at the bottom that you can teach your own beatbox sounds in [Mouth Kit](mouth-kit.md).

## What each control does, in sound terms

### Main column (`Sing`)
- **`Mode`** (menu, default **`Melody`**):
  - **`Melody`**: tracks your sung, hummed, or whistled pitch and sends live MIDI notes, **`Glide`** bends, and **`Harmony`** voices to the track's instrument.
  - **`Drums`**: switches to beatbox hit detection using [Mouth Kit](mouth-kit.md)'s hit classifier (with your taught Mouth Kit sounds if present, or its built-in examples for Kick, Snare, Closed hat, and Open hat) to trigger General MIDI drum pads: **`Kick`** (`36`), **`Rim`** (`37`), **`Snare`** (`38`), **`Clap`** (`39`), **`Closed hat`** (`42`), **`Tom`** (`45`), and **`Open hat`** (`46`).
- **`Listen`** (toggle button, bright green when on): opens or closes your microphone input (configured in **Settings › Audio**). Never outputs raw mic audio.
- **`Instrument…`** (button): opens the **Instruments** browser for this track so you can pick or change the instrument playing inside Sing.
- **`Response`** (menu, default **`Fast`**, `Melody` mode): controls how many `4 ms` tracker frames must agree before Sing starts, changes, or ends a note:
  - **`Instant`** (`1` frame to start, `3` to change, `≥48 ms` silence to end): starts on the very first voiced frame and retunes if you scooped in — fastest, most immediate feel for expressive leads and whistling.
  - **`Fast`** (`2` frames to start, `4` to change, `≥48 ms` silence to end): everyday balance of low latency and clean note starts.
  - **`Steady`** (`5` frames to start, `6` to change, `≥60 ms` silence to end): waits longer for a settled pitch before triggering or switching — rock-solid for basslines, pads, and harmony choirs.
- **`Glide`** (`0%` to `100%`, default **`0%`**, main dial, `Melody` mode): how much the instrument bends toward your exact sung pitch between semitones. **`0%`** plays crisp, clean semitone steps; higher settings preserve scoops, slides, and vibrato. *(In **421Thalamus**, built-in instruments receive continuous semitone slides while plug-ins and live browser-to-421Thalamus mode receive standard `±2` semitone pitch bend.)*

### `Pitch` column (`Melody` mode)
- **`Octave`** (`−2` to `+2`, default **`0`**): shifts played notes up or down by whole octaves (`−1` or `−2` turns low humming into deep bass; `+1` pushes vocals into soaring lead territory). Harmony voices are calculated after this shift.
- **`Stay in key`** (menu, default **`Free`**):
  - **`Free`**: snaps each sung note to the nearest chromatic semitone.
  - **`Project key`**: keeps every note strictly inside your song's key and scale (with subtle hysteresis so borderline notes do not flicker) and shades scale rows on the display.
- **`Voice`** (menu, default **`Middle`**): sets the pitch tracker's frequency window:
  - **`Low`** and **`Middle`**: detect low pitches all the way down to `~50 Hz` (`G1`) — right for low humming, bass/baritone voices, and general singing.
  - **`High`**: narrows detection above `~150 Hz` (`D3`) for shorter analysis windows and quicker tracking on high voices, falsetto, and whistling.

### `Feel` column
- **`Gate`** (`−70 dB` to `−20 dB`, default **`−48 dB`**): minimum microphone level needed to open a note or trigger a drum hit (marked by the **yellow line** on the left meter). Set it just above your room's quiet noise floor.
- **`Release`** (`30 ms` to `300 ms`, default **`60 ms`**, `Melody` mode): how long your voice must drop below **`Gate`** (or stop voicing) before Sing ends the note (`Instant` and `Fast` floor at `48 ms`, `Steady` floors at `60 ms`). Use short values for punchy staccato melodies or **`200–300 ms`** to hold sustained pads across quick breaths.
- **`Loudness`** *(full tooltip: **`Loudness to velocity`**)* (`0%` to `100%`, default **`100%`**): how strongly your singing or beatbox volume controls note velocity. At **`100%`**, dynamic phrasing maps cleanly from soft (`30%`) to full (`100%`) velocity; at **`0%`**, every note fires at a steady `85%` velocity.

### `Harmony` column (`Melody` mode)
- **`Harmony`** (menu, default **`Off`**): adds up to two automatic harmony notes whenever you sing (and writes them into recorded MIDI takes alongside your melody):
  - **`Off`**: single melody voice only.
  - **`Third above`**: adds a diatonic third above your note in the project key (or a major third `+4 st` if no project key is set).
  - **`Third and fifth`**: adds a full 3-voice triad above your note in the project key (or a major triad `+4 / +7 st` with no key).
  - **`Third below`**: adds a diatonic third below your note in the project key (or a minor third `−3 st` with no key).
  - **`Octave below`**: doubles your sung melody one octave lower (`−12 st`).
  - **`Chord lane`**: picks the next two distinct chord tones above your sung note from Fortuan's **Chord lane** at the current playhead position (automatically falling back to **`Third and fifth`** wherever no chord is placed).
- **`Level`** *(full tooltip: **`Harmony level`**)* (`0%` to `100%`, default **`70%`**): sets harmony velocity as a percentage of your lead note's velocity (`0%` mutes the harmony; `100%` matches your lead note).

*(Engine note: in **421Thalamus** on the desktop app, **`Melody`** mode runs the exact same NSDF/MPM pitch tracker, note finder, **`Glide`**, and **`Harmony`** rules directly on the monitored audio input right before your instrument renders — cutting total voice-to-sound latency down to **`~16–28 ms`** at `200 Hz` with a `128`-sample buffer, compared to **`~40–70 ms`** in the browser web preview. In **`Drums`** mode, beatbox hits are detected in the page's hit-finder worklet and sent as live notes into your instrument.)*

## Built-in presets (10)

### Basics
- **Default** — `Melody`, `Fast` response, `Free` pitch, `Middle` voice, `Glide 0%`, `Gate −48 dB`, `Release 60 ms`, `Loudness 100%`, `Harmony Off`.

### Starting points
- **Clean lead** — `Stay in key: Project key`, `Loudness 60%` — every sung note locked cleanly to the song's key at an even, synth-friendly velocity.
- **Expressive lead** — `Response: Instant`, `Glide 70%`, `Loudness 100%` — starts immediately and carries every scoop, bend, and vibrato straight into your synth.
- **Bass from your voice** — `Voice: Low`, `Octave −1`, `Response: Steady`, `Stay in key: Project key` — hum low melodies and play a solid, key-locked bassline an octave down.
- **Whistle** — `Voice: High`, `Response: Instant`, `Gate −40 dB`, `Octave −1` — snappy high-range tracking tailored for whistling, transposed an octave lower into comfortable lead range.
- **Hummed pad** — `Response: Steady`, `Release 250 ms`, `Loudness 30%`, `Glide 20%` — smooth, gentle note starts that hold through short breaths for lush polyphonic pads.
- **Harmony choir** — `Harmony: Third and fifth`, `Level 60%`, `Stay in key: Project key`, `Response: Steady` — turns a single hummed melody into a tight three-voice diatonic triad.
- **Chord lane voices** — `Harmony: Chord lane`, `Level 65%`, `Stay in key: Project key` — adds two backing voices that automatically follow your song's **Chord lane** changes as playback rolls.
- **Octave double** — `Harmony: Octave below`, `Level 80%` — thickens any sung melody with an automatic sub-octave double.
- **Beatbox drums** — `Mode: Drums`, `Gate −45 dB`, `Loudness 100%` — ready-made beatbox-to-pads setup for any [Drum kit](drum-kit.md) track.

## Three quick recipes (starting points)

1. **Sing expressive leads into any synth (or VST3).** Put Sing on a track loaded with [Venom](venom.md), [Wavetable](wavetable.md), [Plant](plant.md), or a favourite VST3 lead. Load **`Expressive lead`** (`Response: Instant`, `Glide 70%`), set **`Stay in key`** to **`Project key`**, and set **`Loudness`** to **`75%`** so soft phrases still speak clearly. Press **`Listen`** with headphones on and sing bends and vibrato — every inflection glides naturally while landing cleanly in key. Arm the track and hit **Record** to capture the MIDI melody.
2. **Hum one line, get instant chord-following pads.** Put Sing on a polyphonic pad track (for example [Plant](plant.md), [Filament](filament.md), or [Analog synths](analog-synths.md) **Soft pad**) and add a few chords to Fortuan's **Chord lane**. Load **`Chord lane voices`** (`Harmony: Chord lane`, `Level 65%`, `Stay in key: Project key`), raise **`Release`** to **`220 ms`**, and set **`Response`** to **`Steady`**. Press **Play**, click **`Listen`**, and hum simple sustained notes — Sing automatically voices two moving chord tones above your melody that shift with every chord change, and records all three voices together when you arm and record.
3. **Sketch a beatbox drum groove straight onto a Drum kit.** Put Sing on a [Drum kit](drum-kit.md) track and load **`Beatbox drums`** (`Mode: Drums`, `Gate −45 dB`). Press **`Listen`** and beatbox `"b"`, `"pf"`, `"t"`, and `"tsss"` to trigger Kick, Snare, Closed hat, and Open hat live on the kit's pads. Want tighter accuracy or Clap, Rim, and Tom too? Open [Mouth Kit](mouth-kit.md) once to teach those pads your own sounds (8 quick hits each) — Sing's **`Drums`** mode automatically uses your saved Mouth Kit training across every project.

## If it does not sound right
- **Clicking `Listen` says `"Sing goes on an instrument track."`:** Sing must live on an instrument track (not an audio or return track) because it plays that track's instrument. Create an instrument track, add Sing, and click **`Instrument…`** to choose what plays.
- **I press `Listen` and hear nothing when I sing:** check that your microphone is selected in **Settings › Audio** and that macOS/Windows grants Fortuan microphone permission. Watch the vertical level bar on the left edge of Sing's display: if it stays grey below the yellow line, lower **`Gate`** (for example to `−55 dB`) or turn up your mic input gain.
- **Background noise or speaker bleed keeps triggering random notes:** wear headphones so your instrument does not feed back into the mic, and raise **`Gate`** until the yellow threshold line sits cleanly above your idle room noise.
- **Notes feel sluggish or laggy:** make sure **View › Play Through 421Thalamus** is enabled in the desktop app (where Sing runs directly in the native engine at `~16–28 ms` instead of the browser preview's `~40–70 ms`), switch **`Response`** to **`Fast`** or **`Instant`**, and choose **`Voice: High`** if you are whistling or singing above `D3`.
- **I hear stray glitch notes or double-triggers on basslines or pads:** switch **`Response`** to **`Steady`** and raise **`Release`** (`150–250 ms`) so short breaths and pitch scoops do not chop your notes.
- **`Glide` does not bend my instrument:** check that **`Glide`** is above **`0%`** and that **421Thalamus** is active (in the pure web preview, `Glide` pitch-bend messages are only sent when live-connected to 421Thalamus). Note also that plug-ins use `±2` semitone pitch bend by default, so make sure your plug-in's pitch-bend range is enabled.
- **Moving `Gate` while already listening in `Drums` mode does not change trigger sensitivity:** stop **`Listen`** and turn **`Listen`** back on (or toggle **`Mode`** away and back) after adjusting **`Gate`** in **`Drums`** mode so the beatbox hit detector picks up the new threshold.
