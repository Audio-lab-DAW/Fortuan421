# Chord: a plain-language guide

Chord is Fortuan's **one-finger MIDI chord builder**. Drop it on an instrument track, and every single note you play or draw in a clip turns into a full chord — from classic major and minor triads to lush jazz 9ths, three-octave stacks, house stabs, and dark psytrance voicings. You can pick from **28 built-in chord shapes** or click keys on its 3-octave mini keyboard to build any custom voicing, then add **Strum** to roll the notes like a guitar or harp and set **Velocity** so the added voices sit comfortably behind the root note. Chord has **zero audio latency**, passes audio untouched, runs in both **421Thalamus** and the **web engine**, and sits under **MIDI** in the Effects Browser and Mixer `+ Add effect` menu.

*(Want chords that automatically change between major and minor to stay in your song's key — or playable from Push's top row with melody pads underneath? Use **Chord memory** or draw chords with the Piano Roll's scale guide. Want rhythmic broken-chord patterns locked to tempo? Use **Arpeggiator**. Want a pitched chord that rings as an audio filter on an audio track? Use **Comb and Resonator** or [Vocoder](vocoder.md).)*

(Source of every name, range, interval, and default below: `FXDEF.chord`, `FXXTRA.chord`, `CHPRE`, `CHLIB`, `CHMETA`, `chOpts`, `chordDev`, `synth`, `DVSTART.chord`, and `FXCAT` in `index.html`, plus `al::midi::Chord` in `native/engine/core/dev_midi.h` and `BusNode::nOn`/`nOff` in `native/engine/mix/bus_graph.h`. The recipes are starting points to judge by ear.)

## The idea in one minute
1. **Add Chord to an instrument track:**
   - Click **＋ Add effect** → **MIDI** → **Chord** (in the Devices panel or Mixer).
   - A new Chord opens **unfolded** on **Triads > Major** (`0, +4, +7` semitones), with **Strum** at `0 ms` and **Velocity** at `85 %`. Play a single key (or press Play on a single-note MIDI clip) and you hear a full major triad immediately.
2. **Pick a shape — or draw your own on the mini keyboard:**
   - Open the **Chord shape** menu in the header to audition any of the **28 built-in shapes** (picking a shape plays a quick middle-C preview through the track's synth).
   - Click any key on the **3-octave mini keyboard** (`−12` to `+24` semitones) to add or remove individual notes. The key marked **`●`** is **`0` semitones** (the exact note you play); lit gold keys are the notes Chord adds. Clicking any key switches the menu to **Custom** and previews the chord.
3. **Humanise with Strum and Velocity:**
   - Leave **Strum** at `0 ms` for tight synth stabs and pads, or turn it up to `15–60 ms` to roll the chord smoothly from its lowest note to its highest.
   - Pull **Velocity** down from `85 %` toward `55–70 %` when you want the played melody or bass root to stand out above the harmony.

Tips:
- **Parallel chords are the secret to classic electronic stabs:** Chord keeps the exact same semitone shape on every note you play. Moving a single **House stab** or **Minor 7** chord up and down a minor pentatonic bassline gives you that unmistakable 90s house, deep techno, and psytrance chord-stab movement in seconds.
- **Rootless chords and octaves:** clicking **`●`** (`0`) turns the played root note *off* as long as at least one other key stays lit — handy for shifting a part up an octave (`+12`), stacking only a fifth and ninth, or building rootless jazz voicings over a separate bass track.
- **Order with other MIDI devices:** if you also have [Arpeggiator](arpeggiator.md), [MIDI Toolkit](midi-toolkit.md), or [Bouncy Notes](bouncy-notes.md) on the same track, those transform your clip notes first and **Chord** expands each resulting note right before it reaches the instrument (regardless of which order the cards sit in the chain).
- **One active Chord per track:** if you place more than one Chord device on the same track, only the first active one runs.

## What each control does, in sound terms

### Header & preset picker
- **On / off (`⏻`):** bypasses Chord cleanly so single notes pass straight to the instrument.
- **Presets** *(a new Chord starts with **Major**)*: **36 shapes** in five groups (**Triads**, **Sevenths and more**, **Stacks**, **Psytrance**, **Strummed**). The 28 below are the shapes Chord always had; added are **Octave above**, **Octave below**, **Fifth**, **Stacked 4ths** and four strummed chords. Change a key by hand and the preset name goes away.
- **Remove (`✕`):** removes Chord from the track.

### 3-octave interval keyboard (`−12` to `+24` semitones)
- Shows **36 clickable keys** in three rows of twelve: the octave above the note you play (`+12` to `+23`), the octave that starts at the note you play (`0` to `+11`), and the octave below (`−12` to `−1`). The picture's header names the chord when it has a name.
- **`●` (`0` semitones, red bottom edge):** the note you play or draw. Lit by default, and clickable like any other key (if you click off the last remaining key, Chord resets to `[0]` so the track never goes completely mute).
- **Lit gold keys:** the active chord intervals. Notes fire in order from lowest semitone to highest; any note pushed outside the MIDI range (`0–127`) is skipped cleanly. In **421Thalamus**, up to **16 simultaneous chord notes** are supported per incoming note.

### Performance knobs
- **Strum** (`0` to `120 ms`, default `0 ms`): adds a fixed delay between each note of the chord, sweeping upward from the **lowest lit key to the highest** (the `i`-th note starts `i × Strum` ms after the incoming note).
  - **`0 ms`** — every note hits together for punchy stabs, brass hits, and tight pads.
  - **`8–25 ms`** — subtle human roll that softens the attack and prevents sharp transient spikes on big polyphonic synths.
  - **`30–70 ms`** — natural guitar, electric-piano, or harp strum.
  - **`80–120 ms`** — wide, dreamy broken-chord cascade on lush pads and bells.
  - *(Note: if your chord includes a note below `●`, such as `−12` in **Octaves**, that lower note strikes first at `0 ms` and the root `0` follows `1 × Strum` later.)*
- **Velocity** (`0` to `100 %`, default `85 %`): scales how hard the **added** chord notes hit compared to the incoming note's velocity. The root note (`0` semitones) always keeps `100 %` of its original velocity.
  - **`100 %`** — all voices at equal strength (big trance stacks and wide pads).
  - **`70–85 %`** — natural musical balance with the root slightly forward.
  - **`35–60 %`** — delicate harmonic halo behind a lead or bass.
  - **`0 %`** — added notes are silent (only the root `0` plays, if lit).

### Built-in chord shapes (28)
- **Triads (9):**
  - **Major** (`0, +4, +7`) *(initial shape)* — bright and happy.
  - **Minor** (`0, +3, +7`) — dark and sad.
  - **Sus2** (`0, +2, +7`) — open, without a third; works over both major and minor passages.
  - **Sus4** (`0, +5, +7`) — suspended tension that wants to resolve.
  - **Power** (`0, +7, +12`) — root, fifth, and octave; neither major nor minor, thick on leads and basses.
  - **Diminished** (`0, +3, +6`) — tense and unsettled.
  - **Augmented** (`0, +4, +8`) — dreamy and unstable.
  - **Sixth** (`0, +4, +7, +9`) — sweet, vintage major 6th.
  - **Minor 6** (`0, +3, +7, +9`) — dark, jazzy minor 6th.
- **Sevenths and more (11):**
  - **Major 7** (`0, +4, +7, +11`) — soft, warm, and jazzy.
  - **Minor 7** (`0, +3, +7, +10`) — smooth minor staple for deep house and techno chords.
  - **Add 9** (`0, +4, +7, +14`) — open, bright major with a sparkling 9th.
  - **Minor 9** (`0, +3, +7, +10, +14`) — lush deep-house minor 9th.
  - **Add 11** (`0, +4, +7, +17`) — open, modern major colour.
  - **Minor 11** (`0, +3, +7, +10, +17`) — wide, deep minor 7th + 11th voicing.
  - **Major 9** (`0, +4, +7, +11, +14`) — rich, lush major 9th.
  - **Dominant 7** (`0, +4, +7, +10`) — energetic tension that pulls toward the next chord.
  - **7 sus4** (`0, +5, +7, +10`) — floating, open dominant tension.
  - **Half-diminished** (`0, +3, +6, +10`) — dark jazz and cinematic tension.
  - **Minor add 9** (`0, +3, +7, +14`) — emotional trance and progressive voicing.
- **Stacks (5):**
  - **Octaves** (`−12, 0, +12`) — plays the note across three octaves at once.
  - **Stacked 5ths** (`0, +7, +14, +21`) — open, modern fifth-stack shimmer.
  - **House stab** (`0, +3, +7, +10, +15`) — minor 7th with the minor third doubled an octave up; the classic house chord stab.
  - **Trance stack** (`0, +7, +12, +16, +19`) — root, fifth, octave, and high third + fifth for massive wide trance chords and leads.
  - **Open spread** (`0, +7, +16, +19`) — wide, airy spread major voicing.
- **Psytrance (3):**
  - **Minor with flat 2nd** (`0, +1, +7, +12`) — dark Phrygian tension stack for psychedelic stabs and riffs.
  - **Octave down and fifth** (`−12, 0, +7`) — heavy sub-octave + root + fifth for thick psy leads and stabs.
  - **Minor and octave** (`0, +3, +7, +12`) — full, punchy psytrance minor chord stab.

## Three quick recipes (starting points)

1. **Classic deep-house / techno parallel chord stab.** Add Chord to a short polyphonic synth stab (with a low-pass filter envelope) and pick **Stacks > House stab** (or **Sevenths and more > Minor 7**). Keep **Strum** at `0–10 ms` and **Velocity** around `85–95 %`. Play simple single-note syncopated rhythms on `C3`, `D♯3`, `F3`, and `G3`, then add [Echo delay](echo-delay.md) or [Timeless delay](timeless-delay.md) after the synth for dubbed-out bouncing chords.
2. **Lush strummed breakdown pad.** Drop Chord on a warm polyphonic pad or keys synth, choose **Sevenths and more > Minor 9** or **Minor add 9**, raise **Strum** to `35–65 ms`, and set **Velocity** to `75 %`. Hold long single whole notes — each note blooms gently from bottom to top instead of hitting like a block. Follow with [Hall](hall.md) or [Sidechain](sidechain.md) for wide, breathing motion.
3. **Dark psytrance tension lead or octave power stack.** Put Chord on a polyphonic psy synth lead, pick **Psytrance > Minor with flat 2nd** (for eerie Eastern Phrygian grit) or **Octave down and fifth** (for sheer weight), keep **Strum** at `0 ms`, and dial **Velocity** down to `60–70 %` so the main melody note stays in front while the intervals add dark harmonic body.

## If it does not sound right
- **I only hear one note instead of a chord:** check that your track's instrument is **polyphonic** — monophonic synths like [Acid](acid.md), [Psy Bass](psy-bass.md), or [Sub](sub.md) can only play one pitch at a time (a second note cuts off the first). Also check that Chord is on an **instrument track** (not an audio track) and is turned on (`⏻`).
- **Some chords clash with the rest of my song:** Chord builds the same fixed interval shape on every note (for example, always a Minor triad), so a note whose chord tones fall outside your song's key can clash. Stick to open shapes like **Power**, **Octaves**, **Sus2**, or **Stacked 5ths** for all-key compatibility, or use **Chord memory** / the Piano Roll's scale guide when you want diatonic progressions that switch automatically between major and minor.
- **Clicking a preset or key doesn't preview on a native-only instrument:** the quick middle-C preview plays through the browser preview path; play a key on your computer keyboard or MIDI controller to audition Chord live on **421Thalamus**-only synths like [Proxima Centauri](proxima-centauri.md), [Quasar](quasar.md), or VST3 instruments.
- **I turned on `FX off` to check dry audio and my chords disappeared (or Freeze "Without effects" recorded single notes):** in **421Thalamus**, the channel **FX off** switch currently bypasses Chord along with audio effects, and **Freeze → Without effects** skips Chord when rendering the instrument pass; leave **FX on** while playing Chord and use **Freeze → With effects** (or **Bounce**) to bake chords to audio.
- **I want an arpeggio *of* my Chord notes:** because **Arpeggiator** runs on clip notes before **Chord** expands them, putting both on a track arpeggiates the single notes and plays a full chord on every step. To arpeggiate inside a chord, write the chord notes into the clip (using the Piano Roll's chord tool) and run **Arpeggiator** on that clip.
