# Sing Synth: a plain-language guide

Sing Synth is Fortuan's **voice-driven synthesizer**. Hum or sing into your microphone and a monophonic two-oscillator synth plays your melody live, kept cleanly in key by built-in pitch correction — **your raw voice is never heard**. Loudness, brightness (`oo` vs. `ee`), and breathiness shape volume, filter cutoff, and noise as you sing, and a tempo-locked **16th gate** turns a single hummed note into a psytrance rolling bassline. You can also record your sung performance directly to MIDI notes (automatically back-dated onto the beat) or play the same synth engine from a keyboard or Piano Roll. Sing Synth runs in both **421Thalamus** and the **web engine**, ships with **7 built-in presets**, and lives under **Voice** in the **Instruments** browser.

*(Want to transform your sung or hummed phrasing into a trained neural violin, flute, brass, synth, or custom model? See [Cortex](cortex.md). Want to sing, whistle, or beatbox live into **any** instrument or VST3 plug-in on a track—with automatic harmony voices and Chord lane tracking? See [Sing](sing.md). Want to beatbox into a drum kit live with your microphone? See [Mouth Kit](mouth-kit.md). Want to process and tune your actual singing voice, add choir harmonies, or edit vocal clips like Melodyne? See [Voice](voice.md). Need a lightweight vocal auto-tuner effect? See [Pitch Correction](pitch-correction.md). Want robot/synth-carrier vocals? See [Vocoder](vocoder.md). For dedicated rolling bass or 303 synths played from MIDI, see [Psy Bass](psy-bass.md) and [Acid](acid.md).)*

(Source of every tracker rule, knob range, default, tooltip, display readout, recording rule, and preset below: `vxsWLF` (`al-vxs`), `VXS_SC`, `VXS_PK`, `VXSP`, `VXSL`, `VXSTIP`, `VXSPRE`, `vxsKey`, `VXS_LAT`, `VXS_RNG`, `vxsLatMs`, `vxsListen`, `vxsDraw`, `vxsDev`, `vxsInit`, `vxsRecFrame`/`vxsRecClose`, `vxnKeyOf`/`vxnSend`, `npViWant`, and `PRZDEF.vxsyn` in `index.html`, plus `al::inst::VxSynth` in `native/instruments/vx_synth.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Put on headphones and click `Listen`.** Adding Sing Synth loads **`Init`** (a clean single-voice sawtooth with `20 ms` retune, `30 ms` glide, and `Project key` tracking). Click **`Listen`** in the top-left of the controls — or simply **arm the track** — to open your microphone (using the input device and channel set in **Settings › Audio**). Keep headphones on so speaker playback does not feed back into the microphone.
2. **Hum a tune and watch the pitch roll.** The display scrolls a 4-second piano-roll graph with your active key's notes highlighted:
   - The **thin grey line** is the raw pitch you sing.
   - The **bright pink line** is the corrected pitch the synth plays.
   - The **vertical bar on the right** is your microphone level; whenever it crosses the **white `Gate` line**, it turns pink and triggers the synth.
3. **Pick your key and voice range on `Voice`.** By default Sing Synth follows **`Project key`**, or you can choose any root (`C–B`) and one of **8 scales** (or **`Free (any note)`**). Pick **`Low`**, **`Middle`**, or **`High voice`** and **`Fast` / `Balanced` / `Steady`** tracking to match your voice and balance responsiveness against stability.
4. **Sculpt the synth on `Sound` and `Shape`.** Switch to **`Sound`** for the two band-limited oscillators (`Saw`, `Square`, `Sine`, `Tri`), up to `7`-voice stereo **`Unison`**, **`Sub`**, **`Noise`**, **`Drive`**, and `24 dB/oct` multimode **`Filter`**. Switch to **`Shape`** for the amp ADSR, **`Glide`**, **`Legato`**, tempo-synced **`16th gate`** (`Every 16th` or `Rolling (skip the kick)`), dotted-`1/8` ping-pong **`Delay`**, and room **`Reverb`**.
5. **Record straight to MIDI.** Arm the track (which turns **`Listen`** on) and hit **Record**. Each snapped note is written into a MIDI clip on the track, back-dated by the tracker's analysis delay so it sits in time, with velocity taken from your singing loudness. Because MIDI clips play the exact same synth engine, you can tidy individual notes in the Piano Roll afterwards.

## The live pitch display

- **Left keyboard strip:** covers a 2-octave window centred on the last note played (or middle `C3` before singing). Scale notes are highlighted with faint rows and pink key ticks (with the root note shaded slightly brighter in pink), and the currently locked note lights up solid pink.
- **Scrolling pitch trace (4 seconds):** compares your incoming voice (**thin grey line**) against the synth's corrected pitch (**thick glowing pink line**). Before you press **`Listen`**, an illustrative hummed phrase is drawn so you can inspect your chosen scale layout right away.
- **Top-left status:** shows the resolved key and scale (for example `A minor`), the active latency mode (`Fast`, `Balanced`, or `Steady`), and the estimated analysis delay (`about 19–54 ms`, depending on **`Voice range`** and mode; your audio buffer adds on top).
- **Top-right note readout:** displays the current locked note name (for example `E2`) and how many cents sharp or flat you are singing relative to it (`+12 ct sung`).
- **Right-edge level meter:** shows live microphone input from `−70 dB` to `−10 dB` with a horizontal white **`Gate`** threshold marker. The bar turns pink when your voice is loud enough to open the gate.

## What each control does, in sound terms

### Always-visible top bar
- **`Listen`** / **`Listening`** (toggle button): opens or closes your microphone input (from **Settings › Audio**, mono sum or Left/Right). Never outputs raw mic audio. Automatically switches on when you arm the Sing Synth track for recording.
- **`Key`** (menu, default **`Project key`**):
  - **`Project key`**: tracks your song's key and scale *(automatically maps `Major`, `Minor`, `Harmonic minor`, `Dorian`, and `Minor pentatonic`; other project scales fall back to `Minor`)*.
  - **`Free (any note)`**: snaps to the nearest chromatic semitone with no scale restriction.
  - **`C` through `B`**: fixes a specific root note and reveals the **`Scale`** menu beside it.
- **`Scale`** (shown when a specific root `C–B` is chosen, default **`Minor`**): **`Chromatic`**, **`Major`**, **`Minor`**, **`Phrygian`**, **`Phrygian dominant`**, **`Harmonic minor`**, **`Dorian`**, or **`Minor pentatonic`**.

### `Voice` tab (pitch correction, tracking, and vocal expression)
- **`Strength`** (`0%` to `100%`, default `100%`): how far each sung note is pulled toward the nearest scale note. `100%` locks right onto pitch; lower values preserve more of your own tuning and inflection.
- **`Retune`** (`0 ms` to `200 ms`, default `20 ms`): how quickly pitch corrects toward the target note. **`0 ms`** snaps immediately (hard robotic Auto-Tune feel); **`10–50 ms`** sounds natural and vocal.
- **`Humanize`** (`0%` to `100%`, default `20%`): relaxes retuning speed (up to `5×` slower) once a note is held past `150 ms`, letting long notes breathe while short notes still snap tightly.
- **`Vibrato`** (`−100%` to `+100%`, default `0%`): scales your own sung vibrato (fast pitch motion above `~4 Hz`). **`0%`** keeps it as sung, **`−100%`** removes vibrato completely, and **`+100%`** doubles it. *(Also the default destination for MIDI channel pressure.)*
- **`Transition`** (`0 ms` to `150 ms`, default `30 ms`): how long a new pitch must be held before the synth switches notes. Low values track fast vocal runs; higher values filter out glides and slips between notes. Sudden octave jumps must hold for **twice** this time before being accepted (built-in octave guard).
- **`Octave`** (`−2` to `+2`, default `0`): shifts the synth up or down in whole octaves from your voice (`−2` turns a casual hum into sub-heavy bass; `+1` pushes it into a soaring lead).
- **`Lowest`** (`24` to `84`, default `36` = `C1`) and **`Highest`** (`48` to `108`, default `96` = `C6`): sets the allowed MIDI note range. Whenever the span is at least one octave (`12` semitones), notes below **`Lowest`** fold up by octaves and notes above **`Highest`** fold down — great for keeping a bassline in its sweet spot.
- **`Voice range`** (menu, default **`Middle voice`**): sets the pitch tracker's frequency window:
  - **`Low voice`** (`65–400 Hz`, ~`C1–G3`) — baritone/bass voices and low humming (`~27–54 ms` analysis delay).
  - **`Middle voice`** (`85–700 Hz`, ~`F1–F4`) — general singing and humming (`~23–51 ms`).
  - **`High voice`** (`140–1100 Hz`, ~`C♯2–C♯5`) — soprano, falsetto, or whistling (`~19–46 ms`).
  Choosing the narrowest range that fits your voice lowers latency and reduces octave glitches.
- **Latency mode** (3 buttons, default **`Balanced`**):
  - **`Fast`** (`2.5 ms` hop, `2`-frame confirmation, `35 ms` release): responds quickest, best for rhythmic leads and fast runs, slightly more sensitive to shaky starts.
  - **`Balanced`** (`2.5 ms` hop, `4`-frame confirmation, `60 ms` release): everyday sweet spot between tight feel and clean note locking.
  - **`Steady`** (`5 ms` hop, `6`-frame confirmation, `100 ms` release): calmest note detection and longest hold across brief dips, with extra latency.
- **`Gate`** (`−70 dB` to `−20 dB`, default `−50 dB`): minimum microphone level required to trigger notes (marked by the white line on the display meter). Raise it just above your room noise floor.
- **`Loudness`** (`0%` to `100%`, default `70%`): how strongly singing volume controls synth volume. At **`0%`**, the synth plays at a steady level regardless of how softly or loudly you sing *(live voice only)*.
- **`Loud filt`** (`0%` to `100%`, default `30%`): how far singing louder opens the filter cutoff (up to `±2` octaves) *(live voice only)*.
- **`Bright`** (`0%` to `100%`, default `20%`): maps voice high-frequency brightness to filter cutoff (up to `±2` octaves) — open/bright syllables (`ee`, `ah`, `ss`) brighten the synth while closed hums (`oo`, `mm`) darken it *(live voice only)*.
- **`Breath`** (`0%` to `100%`, default `0%`): adds synth white noise whenever your voice sounds breathy or airy *(live voice only)*.

### `Sound` tab (oscillators, sub, noise, drive, and filter)
- **`Osc 1`** and **`Osc 2`** (4 buttons each, default **`Saw`** / **`Saw`**): chooses **`Saw`**, **`Square`**, **`Sine`**, or **`Tri`** band-limited waveforms.
- **`Osc 2`** (`0%` to `100%`, default `0%`): blends between **`Osc 1`** (`0%`) and **`Osc 2`** (`100%`).
- **`Pitch 2`** (`−12 st` to `+12 st`, default `0 st`): semitone offset for **`Osc 2`** (`+12` = an octave up, `+7` = a fifth, `−12` = an octave down).
- **`Detune`** (`0 ct` to `60 ct`, default `12 ct`): spreads **`Unison`** voices apart in cents (and adds a subtle offset to **`Osc 2`**) for width and chorus-like thickness.
- **`Unison`** (`1` to `7`, default `1`): stacks up to `7` detuned copies of the oscillators spread across left and right stereo (`1` = punchy centred mono; `5–7` = wide supersaw).
- **`Sub`** (`0%` to `100%`, default `0%`): adds a clean mono sub oscillator one octave below the played note.
- **`Noise`** (`0%` to `100%`, default `0%`): mixes constant white noise before **`Drive`** and the filter for air or grit.
- **`Drive`** (`0%` to `100%`, default `10%`): pushes the combined oscillators, sub, and noise into warm soft saturation before the filter.
- **`Filter`** (3 buttons, default **`Low pass`**): `24 dB/oct` state-variable filter — **`Low pass`** (warm), **`Band pass`** (focused, nasal), or **`High pass`** (thin, airy).
- **`Sub`** wave (2 buttons, default **`Sine`**): **`Sine`** (pure sub weight) or **`Square`** (hollow, woody sub overtones).
- **`Cutoff`** (`40 Hz` to `16000 Hz`, default `2400 Hz`): resting filter frequency before envelope and voice modulation.
- **`Resonance`** (`0%` to `100%`, default `15%`): boosts frequencies at the cutoff — high settings produce a classic acid squelch.
- **`Env amt`** (`0%` to `100%`, default `30%`): how far the decaying filter envelope opens **`Cutoff`** upward (up to `+6` octaves) on each new note (or each 16th-gate pulse).
- **`Env dec`** (`0.02 s` to `2 s`, default `0.3 s`): how quickly the filter envelope falls back to **`Cutoff`**.

### `Shape` tab (envelopes, glide, space, 16th gate, and legato)
- **`Attack`** (`0.001 s` to `2 s`, default `0.01 s`): rise time when a note starts.
- **`Decay`** (`0.01 s` to `3 s`, default `0.3 s`): fall time from peak down to **`Sustain`**.
- **`Sustain`** (`0%` to `100%`, default `80%`): level held while you keep singing or holding a MIDI key.
- **`Release`** (`0.01 s` to `4 s`, default `0.15 s`): fade-out time after you stop singing or release a key.
- **`Glide`** (`0 ms` to `500 ms`, default `30 ms`): portamento slide time between consecutive notes.
- **`Delay`** (`0%` to `100%`, default `0%`): send level to the built-in tempo-synced **dotted-`1/8` ping-pong echo** with warm damped repeats.
- **`Reverb`** (`0%` to `100%`, default `0%`): send level to the built-in stereo **room reverb**.
- **`Level`** (`−24 dB` to `+6 dB`, default `0 dB`): synth output volume.
- **`16th gate`** (3 buttons, default **`Off`**): tempo-synced rhythmic chopper for live singing:
  - **`Off`**: notes sustain naturally while you sing.
  - **`Every 16th`**: chops a held sung note into crisp 16th-note pulses on the song grid, retriggering both the amp and filter envelopes on every step.
  - **`Rolling (skip the kick)`**: plays three 16ths per beat and skips the 16th on every quarter-note downbeat where the kick sits — hum one steady note and get an instant psytrance rolling bassline.
  *(Runs during live singing only; MIDI clips and keyboard notes play directly as written.)*
- **`Legato`** (toggle button, default **on**): when **on**, sliding from one sung or overlapping MIDI note to the next glides smoothly without restarting the amp and filter envelopes; when **off**, every note change re-plucks both envelopes.
- **`Gate len`** (`10%` to `95%`, default `60%`): how long each pulse stays open when **`16th gate`** is set to **`Every 16th`** or **`Rolling (skip the kick)`**.

*(Engine note: with **421Thalamus** on, Sing Synth's pitch tracker and synth run directly inside the native audio engine on the monitored input buffer for the lowest possible voice-to-sound latency, while the page keeps tracking in parallel to draw the live pitch roll and record MIDI takes. When playing back recorded MIDI clips or a keyboard, both engines play the same monophonic oscillator/filter/FX synth with pitch bend and channel-pressure vibrato.)*

## Built-in presets (7)

- **Init** *(default when added)* — Clean single-oscillator sawtooth (`Cutoff 2400 Hz`, `Retune 20 ms`, `Glide 30 ms`, `Legato` on) ready to shape from scratch.
- **Psy lead** — Wide 5-voice saw + octave-up square (`Osc 2 35%`, `Pitch 2 +12 st`, `Detune 18 ct`, `Cutoff 3200 Hz`, `Resonance 35%`, `Drive 25%`, `Glide 40 ms`, `Delay 30%`, `Reverb 20%`, tight `Retune 10 ms`, `Loud filt 40%`).
- **Acid line** — Squelching monophonic 303-style bass (`Octave −1`, single `Saw`, `Cutoff 520 Hz`, `Resonance 78%`, `Env amt 70%`, `Drive 45%`, `Glide 60 ms`, hard `Retune 0 ms`, `Loud filt 60%`, `Bright 30%`).
- **Rolling bass** — Hum one steady note for a psytrance offbeat bass (`Octave −2`, `Sub 40%`, `Cutoff 480 Hz`, `Env dec 0.06 s`, `16th gate: Rolling (skip the kick)`, `Gate len 60%`, `Retune 0 ms`, `Glide 0 ms`, range folded to `E0–C3`).
- **Pad** — Lush 7-voice stereo supersaw (`Osc 2 50%`, `Detune 25 ct`, slow `Attack 0.4 s`, `Release 1.2 s`, `Reverb 45%`, `Delay 15%`, `Glide 120 ms`, gentle `Retune 60 ms`, `Humanize 50%`, `Vibrato +20%`).
- **Pluck** — Snappy retriggered square + octave-up saw (`Legato` off, `Sustain 0%`, `Env amt 80%`, `Env dec 0.15 s`, `Delay 35%`, `Reverb 25%`, `Retune 5 ms`).
- **Screech** — High-octave aggressive psy/rave lead (`Octave +1`, 3-voice saw + fifth-up square `Pitch 2 +7 st`, `Detune 30 ct`, `Cutoff 4500 Hz`, `Resonance 70%`, `Drive 70%`, `Bright 60%`, `Loud filt 40%`, `Delay 25%`, `Retune 5 ms`).

## Three quick recipes (starting points)

1. **Hum a psytrance rolling bassline in seconds.** Load **`Rolling bass`** (`Octave −2`, `16th gate: Rolling (skip the kick)`), set **`Key`** to your track's root and **`Scale`** to **`Phrygian`** (or leave on **`Project key`**), and switch to **`Fast`** tracking on **`Voice`**. Start playback with a four-on-the-floor kick, click **`Listen`**, and hum long, steady bass notes — Sing Synth automatically skips beat 1 and pulses the offbeat 16ths around the kick. On **`Voice`**, nudge **`Bright`** to **`25%`** so shifting from `"oo"` to `"aa"` opens the bass filter as you phrase, or tighten **`Gate len`** on **`Shape`** to **`45%`** for a punchier staccato roll.
2. **Vowel-swept talking acid lead.** Load **`Acid line`** (`Resonance 78%`, `Drive 45%`, `Retune 0 ms`, `Glide 60 ms`), keep **`Octave −1`** (or **`0`** for a mid-range lead), and on **`Voice`** raise **`Bright`** to **`45%`** while keeping **`Loud filt`** at **`60%`**. Sing slow slides moving from `"oo"` to `"ee"` and `"ah"` — your vowels sweep the resonant 24 dB filter like a hands-free 303 cutoff knob while **`Glide`** bends smoothly between locked scale notes. Add **`Delay 25%`** on **`Shape`** for stereo dotted-eighth trails.
3. **Breathy stereo supersaw pad from a quiet hum.** Load **`Pad`** (`7`-voice `Unison`, `Attack 0.4 s`, `Release 1.2 s`, `Reverb 45%`), and on **`Voice`** raise **`Breath`** to **`35%`** and **`Loudness`** to **`70%`** so gentle singing swells the pad in with airy shimmer. Switch to **`Steady`** tracking for ultra-smooth pitch locking on long sustained phrases, then arm the track and record a MIDI take you can layer with [Hall](hall.md) or [Echo delay](echo-delay.md).

## If it does not sound right
- **I click `Listen` and hear nothing when I hum:** check that your microphone is selected in **Settings › Audio** (and that macOS/Windows grants Fortuan microphone permission). Watch the vertical meter on the right edge of the display: if the bar stays grey below the white line, lower **`Gate`** on **`Voice`** (for example to `−55 dB`) or raise your mic input gain.
- **Background noise or speaker playback keeps triggering random notes:** put on headphones so the synth does not bleed back into the microphone, and raise **`Gate`** on **`Voice`** until the white threshold line sits comfortably above your room's idle meter level.
- **Notes jump an octave up or down unexpectedly:** on **`Voice`**, set **`Voice range`** to match your actual register (`Low`, `Middle`, or `High voice`), raise **`Transition`** slightly (`40–60 ms`), and try **`Balanced`** or **`Steady`** tracking.
- **My recorded `Rolling bass` MIDI clip plays a long sustained note instead of 16th pulses:** **`16th gate`** (and the live voice expression knobs `Loudness`, `Loud filt`, `Bright`, `Breath`) only modulate live microphone input; MIDI clips play the recorded notes directly. To give a recorded bass clip a rolling 16th groove, either chop the notes in the Piano Roll or place [Sidechain](sidechain.md), [Volume Shaper](volume-shaper.md), or [Arpeggiator](arpeggiator.md) on the track.
- **`Project key` is snapping to Minor even though my song uses Phrygian:** **`Project key`** automatically maps `Major`, `Minor`, `Harmonic minor`, `Dorian`, and `Minor pentatonic`; other project scales fall back to `Minor`. Pick your song's root note directly in the **`Key`** menu and choose **`Phrygian`** or **`Phrygian dominant`** in **`Scale`**.
- **Live singing feels slightly behind the beat:** on **`Voice`**, switch to **`Fast`** mode and choose **`Middle voice`** or **`High voice`** if your voice fits (higher minimum pitch needs a shorter analysis window), and pick a smaller audio buffer in **Settings › Audio**. Recorded MIDI takes are automatically back-dated by the analysis delay so they still land on the grid.
