# Voice: a plain-language guide

Voice is an all-in-one vocal workshop for singing and speech. It combines **live pitch correction** (from subtle polish to robotic hard tune), **character voices** (`Man`, `Woman`, `Child`, `Giant`, `Small creature`, `Robot`), a **stereo doubler and up to 8-voice harmony choir**, **Melodyne-style per-note pitch/drift/vibrato/formant/level editing** on clips, one-click **Pop vocal chains**, and local **AI voice conversion** (desktop app). It runs in both **421Thalamus** and the **web engine** with automatic delay compensation, and lives under **Pitch & voice** in the track **`＋ Add effect`** popup and under **Tone & colour** in the left **Effects** browser.

*(Need only a lightweight auto-tuner with a clickable 12-note scale strip? Use [Pitch Correction](pitch-correction.md). Want simple polyphonic/audio pitch and formant shifting? Use [Pitch & Formant](pitch-and-formant.md). Want to hum or sing directly into a key-locked synth? Use [Sing Synth](sing-synth.md). Want classic synth-carrier robot vocals? Use [Vocoder](vocoder.md).)*

(Source of every name, range, and default below: `vxCore`, `vxWLF`, `vxDraw`, `vxWinOpen`, `vxChain`, `vxInit` (`ND('voice')`), and `vaiOpen` in `index.html`, `al::vox::Voice` in `native/engine/core/dev_voice.h`, plus `desktop/voice-ai.js` and `desktop/voice-ai-worker.js`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The upper part shows a voice that sings two notes a little off (thin) and what comes out (bold), over the notes of your scale. The other voices of the choir and the doubler stand at their own notes, in the colour of their side, as late as they come. It is an example, not your recording.
- Drag the start of the bold line for **Pitch**, its end towards the note for **Correct**, the point after the second note starts for **Speed**. Click a note's name to make it the key, the two words at the top for the character and the scale.
- **Throat** is how loud a vowel is over its frequencies: thin before, bold after. Drag its peak for **Formant**, the ring for the spread between the voices.
- **Stage** shows where every voice stands: left and right, the later ones further back. Drag the outer voice sideways for the width and up for how late they come, the number for how many, the ring for the **Doubler**.
- The rest of this guide was written for the old web app. Recording, note editing on the picture and AI voice are not in the native app's Voice.

## The idea in one minute
1. **Drop Voice onto a vocal track and choose how you want to work:**
   - **Live / playback effect:** loads **`Natural`** (`Correct: 0%`, `Speed: 40 ms`, `Voice: Natural`, `Voices: 1`, `Doubler: 0%`, `Mix: 100%`, `Keep formant: on`, `You: Find out`). Open **Preset** in the header (or click **`‹` / `›`**) to browse **23 built-in presets** across four groups, or click **Live** to sing through the microphone right away.
   - **Clip note editing:** press **Record** on an audio track to capture a vocal take (or drop an audio file onto the track and click **Notes**). Voice analyses the recording into movable **note blobs** right on the display — drag notes up or down, double-click to split, or click **Editor** for the full-screen note editor.
   - **AI voice (desktop app):** click **AI voice** to convert a vocal clip into a built-in blend or a voice learned from any clean example clip, while keeping your melody and note edits.
2. **Read the two display views:**
   - **Live view** *(shown before loading a clip, or whenever **Live** is on)*: displays a scrolling piano-roll graph with scale notes subtly highlighted, your **incoming pitch (grey line)**, the **output pitch (glowing pink line)**, and a right-hand readout showing the current output note, detected/chosen voice range (`You:`), active **Voice** character (plus any automatic octave/formant shift), live **Delay** in ms, and an input level bar (green, turning red above `−6 dB`).
   - **Notes view** *(shown after **Notes** or **Record** when **Live** is off)*: displays each detected note as a **cyan blob** (shaped by loudness; **gold** when selected) with a **white output pitch line** through it, dashed ghost outlines where moved notes started, and purple `F+…`/`F-…` tags where a note's formant was changed.
3. **Always non-destructive & time-aligned:** note edits and AI voice conversions always keep your original recording untouched and render cleanly in the background. Voice adds a small pitch-tracking delay (`~14–31 ms` depending on **You**), which Fortuan's automatic delay compensation aligns with the rest of your song during playback and export.

Tips:
- **Singing Live with 421Thalamus:** when **421Thalamus** is active, **Live** routes the audio input chosen in **Settings > Audio** (using the channel picked in Voice's **Input** button) straight through the native engine while muting the web audio output so you never hear double monitoring; the display and **Record** still follow your mic live.
- **Pick `You: High voice` for the snappiest live feel:** tracking latency is two periods of the lowest pitch in your chosen range — **`~14 ms`** (`High voice`, down to `140 Hz`), **`~24 ms`** (`Find out`, down to `85 Hz`), or **`~31 ms`** (`Low voice`, down to `65 Hz`), plus your audio interface latency.
- **Pop chain presets build a full vocal strip for you:** choosing any preset in the **Pop chain** group automatically inserts a tuned [De-Esser](de-esser.md), [Compressor](compressor.md), and [Pro EQ](pro-eq.md) right after Voice on the track, plus sends to **Vocal plate** ([Convolution Reverb](convolution-reverb.md)) and **Vocal delay** ([Echo delay](echo-delay.md)) return tracks (audio/instrument tracks only; choosing another Pop chain cleanly replaces the previous one).

## Device buttons and direct editing

### Action buttons
- **Live:** switches live microphone monitoring on/off so you can hear yourself through Voice and watch your pitch curve in real time.
- **Input:** opens a menu to pick your **Microphone** (`Default input` or any detected audio input — device names appear after the first time **Live** is enabled) and **Channel** (`Input 1 (left)`, `Input 2 (right)`, or `Both, mixed`).
- **Record:** records a mono microphone take straight onto an **audio track** (starts playback if stopped and aligns the take using **Settings > Recording latency offset** or output latency). Press **Record** again or **Stop** to finish; Voice automatically drops the clip on the track and opens its notes. *(On non-audio tracks, Voice works live without recording takes.)*
- **Notes:** analyses the track's audio clip (the selected clip, else the clip under the playhead, else the first audio clip on the track) and shows its editable notes on the display.
- **Editor:** opens the large **Voice notes** editor window (analysing the track's clip first if needed).
- **AI voice:** opens the **AI voice** conversion window (desktop app for Mac and Windows; analyses the clip first if needed).

### Editing straight on the Notes display
- **Select:** click a note, **Shift+click** to add/remove notes, or drag on the empty background to box-select several notes.
- **Move pitch:** drag selected notes up or down (snaps to semitones or your chosen **Snap** setting; hold **Alt** to move freely by cents).
- **Split a note:** **double-click** a note where you want to divide it.

## What each control does, in sound terms

### Header
- **Power (`⏻`)** and **Preset** (`‹` / `›` arrows and menu): bypass Voice or switch between **23 built-in presets** (**Natural**, **Character**, **Group**, **Pop chain**).
- **Eye button:** folds or opens the control area.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`): final output level trim.

### Mode, key, choir & voice range
- **Voice** (9 choices, default **`Natural`**): selects an overall voice character:
  - **`Natural`**: leaves your voice character unchanged.
  - **`Man`** / **`Woman`** / **`Child`**: adapts automatically to your own voice (listening for ~1.5 seconds when **You** is `Find out`, or starting from `Low voice`/`High voice`), shifting pitch by whole octaves when needed and moving vocal formants to match that character.
  - **`Deeper`** (`−3 st` formant) and **`Brighter`** (`+2.5 st` formant): shift throat colour warmer/bigger or clearer/lighter without changing notes.
  - **`Giant`** (`−12 st` pitch, `−5 st` formant) and **`Small creature`** (`+12 st` pitch, `+6 st` formant): dramatic octave-plus-formant transformations.
  - **`Robot`**: locks every voiced sound straight onto your **Key** note in the nearest octave.
- **Key** (`C` to `B`, default `C`) and **Scale** (`Chromatic` *(default)*, `Major`, `Minor`, `Pentatonic major`, `Pentatonic minor`, `Harmonic minor`, `Dorian`, `Blues`): sets the target notes for live pitch correction, **Robot**, scale-snapping in the note editor, and scale-aware **Choir** harmonies. *(When **Scale** is `Chromatic`, scale-step choir modes like `Thirds`, `Fifths`, `Chord`, and `Sixth below` step through the Major scale of your **Key**.)*
- **Choir** (7 choices, default **`Unison`**): chooses the intervals sung when **Voices** is above `1` — **`Unison`** (same note), **`Octaves`** (root, `+12`, `−12 st`), **`Octave below`** (root and `−12 st`), **`Thirds`** (root + 3rd in scale), **`Fifths`** (root + 5th in scale), **`Chord (3rd and 5th)`** (root + 3rd + 5th in scale), or **`Sixth below`** (root + 6th below in scale).
- **You** (`Find out` *(default)*, `Low voice`, `High voice`): tells the pitch tracker and adaptive characters your natural range — **`Find out`** auto-detects low/high/child after ~1.5 s of singing (resets after 4 s of silence; tracks down to `85 Hz`, `~24 ms` delay), **`Low voice`** reaches deep bass notes (`65 Hz`, `~31 ms` delay), and **`High voice`** gives the shortest live delay (`140 Hz`, `~14 ms` delay).
- **Keep formant** (checkbox, default **on**): keeps the natural vocal tone steady as pitch moves. Switch **off** for tape-style colour shifts (chipmunk when pitched up, syrupy/dark when pitched down).

### Pitch correction & tone dials
- **Correct** (`0%` to `100%`, default `0%`): how strongly live sung notes are pulled toward the nearest allowed note in **Key** + **Scale** (`0%` off, `100%` locked onto the scale).
- **Speed** (`Hard` (`0 ms`) to `400 ms`, default `40 ms`): how fast live correction reacts — **`Hard`** (`0 ms`) gives the instant robotic hard-tune snap; **`20–50 ms`** sounds polished and musical; **`80–200 ms`** gently nudges sustained notes while preserving slides and vibrato.
- **Pitch** (`−24 st` to `+24 st`, default `0 st`): transposes the entire voice up or down (`±12 st` = one octave).
- **Formant** (`−12 st` to `+12 st`, default `0 st`): shifts voice size/colour independently of pitch (down = darker and larger, up = brighter and smaller).
- **Tuning** (`−50 ct` to `+50 ct`, default `0 ct`): fine-tunes the pitch-correction grid away from `A = 440 Hz` when matching slightly sharp or flat tracks.
- **Mix** (`0%` to `100%`, default `100%`): blends the latency-aligned original voice (`0%`) with the processed output (`100%`).

### Choir & doubler dials
- **Voices** (`1` to `8`, default `1`): number of choir voices singing together (`1` = solo; `2–8` = group or full choir, loudness-balanced automatically).
- **Time spread** (`0 ms` to `80 ms`, default `0 ms`): staggers the arrival of the extra choir voices so they feel like separate singers instead of a stiff chorus.
- **Pitch spread** (`0 ct` to `50 ct`, default `0 ct`): detunes the extra choir voices gently sharp and flat around the target note, with subtle slow organic pitch drift per voice.
- **Formant spread** (`0 st` to `4 st`, default `0 st`): gives each extra choir voice its own slight formant shift so the group sounds like distinct voices.
- **Width** (`0%` to `100%`, default `80%`): stereo pan spread of the choir voices (and scales **Doubler** stereo width).
- **Doubler** (`0%` to `100%`, default `0%`): adds two dedicated stereo double-tracked voices panned left and right (`11 ms` / `−7 ct` left, `19 ms` / `+8 ct` right, with subtle drift) while keeping total loudness steady.

## The large Voice notes editor (`Editor`)
Click **Editor** for detailed Melodyne-style vocal editing with zoom and per-note shaping:
- **Snap** (`Semitones`, `Scale`, `Free`): controls where dragged notes land (hold **Alt** to move freely anytime). **Key** and **Scale** stay synced with the Voice device.
- **Correct pitch** (**Centre** `0–100%`, **Drift** `0–100%`, **Correct** button): one-click tuning macro on selected notes (or all notes when none are selected) — pulls each note's average pitch onto the scale by **Centre** and flattens slow pitch drift by **Drift**.
- **Per-note sliders** *(affect selected notes, or all notes if none are selected)*:
  - **Drift** (`0%` to `200%`, default `100%`): slow pitch wandering inside a note (`0%` straight, `100%` as sung, `200%` exaggerated).
  - **Vibrato** (`0%` to `200%`, default `100%`): fast pitch wobble (`0%` none, `100%` as sung, `200%` deeper).
  - **Formant** (`−12 st` to `+12 st`, default `0 st`): brighten or darken individual notes.
  - **Level** (`−12 dB` to `+12 dB`, default `0 dB`): lift quiet syllables or tame loud peaks note by note.
- **Split** / **Join (`J`)** / **Reset** / **Keep formant** / **Fit** / **Close (`Esc`)**: split selected notes at the playhead (or their midpoint), merge selected notes, undo edits back to the original take, toggle clip-wide formant preservation, or refit the view.
- **Shortcuts & navigation:** **Cmd/Ctrl+A** selects all notes; **Up/Down arrows** nudge selected notes by 1 semitone (**Shift+Up/Down** by 1 octave); **double-click** splits a note; **scroll wheel** scrolls pitch, **Shift+wheel** scrolls time, **Ctrl/Cmd+wheel** zooms time around the pointer.

## AI voice (`AI voice`, desktop app)
Converts a recorded vocal clip into another singer's tone colour locally on your computer (OpenVoice V2, MIT licence, ~66 MB one-time verified download — nothing is uploaded anywhere; converted clips keep working even if reopened in the web version):
- **Voices list:** includes three built-in blends of multiple singers (**Low blend**, **High blend**, **Mixed blend**) plus any custom voices you create. Check **choir** on up to **3 extra voices** to layer an AI choir alongside the lead.
- **Make a voice from an example:** pick an audio clip from your project, click **A file…**, or drop an audio file onto the window (up to 60 s read; aim for **10–30 s** of one clean dry voice without music), give it a name, and click **Make voice**. Saved voices stay available across all projects and can be **Renamed** or **Deleted**. *(Only use your own voice or someone who gave permission.)*
- **Convert this clip:**
  - **Amount** (`0–100%`, default `100%`): how strongly the new voice replaces yours *(needs **Convert again**)*.
  - **Notes** (`Keep my notes`, `Nearest octave of the voice`, `The voice's own range (talking)`): keeps your exact song melody, shifts by whole octaves into the target voice's range while staying in key, or matches the target voice's natural speaking height *(needs **Convert again**)*.
  - **Pitch range** (`−24` to `+24 st`, default `0 st`): extra semitone shift on top of **Notes** *(needs **Convert again**)*.
  - **Formant** (`−6` to `+6 st`, default `0 st`) and **Breath and consonants** (`0–100%`, default `50%` — blends back your natural breaths, `s`/`t`/`k` sounds, and crisp air above `9 kHz`): both **update immediately** without re-running the AI model.
  - **Speed** (`Normal (processor)` or `Faster (test: graphics chip)`): CPU reference mode or GPU/CoreML acceleration with automatic CPU fallback.
  - **Convert / Convert again** and **Back to the recording / Use the AI voice**: non-destructively toggle between your original take and the AI conversion — any note edits you make later in **Notes** or **Editor** automatically follow through the AI voice. *(Live AI voice is not yet possible because the model needs ~0.5 s of look-ahead context — record first, then convert.)*

### Built-in presets (23)
- **Natural (5):** Natural *(default)*, Gentle tuning, Tuned (pop), Hard tune, Melodic rap.
- **Character (8):** Man, Woman, Child, Deeper, Brighter, Giant, Small creature, Robot.
- **Group (7):** Doubler, Wide double, Small group, Choir, Octave choir, Harmony in thirds, Chord stack.
- **Pop chain (3):** Pop lead (adds a chain), Hard-tuned lead (adds a chain), Airy pop (adds a chain).

## Four quick recipes (starting points)

1. **Ready-to-mix modern pop lead in one click.** Put Voice on your vocal track, set **Key** and **Scale** to match your song, and choose **Pop chain > Pop lead (adds a chain)** (`Correct: 100%`, `Speed: 25 ms`, `Doubler: 25%`, `Width: 70%`, plus De-Esser, Compressor, Pro EQ, and Vocal plate/delay sends). For an airy ballad feel, try **Pop chain > Airy pop** (`Speed: 45 ms`, `Formant: +0.5 st`); for snappy modern rap/pop, choose **Hard-tuned lead** (`Speed: Hard`).
2. **Surgical Melodyne-style vocal polish on a recorded take.** Load **Natural > Natural** (`Correct: 0%` so live correction doesn't fight your manual edits), click **Notes**, then **Editor**. Set **Key** and **Scale**, run **Correct pitch** with **`Centre: 80%`** and **`Drift: 35%`** for a quick natural tightening, then manually nudge any off-pitch word, lower **Vibrato** to **`60%`** on wobbly long notes, and use **Level** (`±3 dB`) to even out soft syllables.
3. **Lush wide backing-vocal harmony choir from a single vocal take.** Load **Group > Chord stack** (`Voices: 6`, `Choir: Chord (3rd and 5th)`, `Time spread: 20 ms`, `Pitch spread: 10 ct`, `Formant spread: 0.5 st`, `Width: 100%`, `Correct: 100%`, `Speed: 15 ms`) and set **Key** and **Scale** to your song. Raise **Formant spread** toward **`1.2 st`** and **Time spread** toward **`35 ms`** to make the stack sound like six separate singers rather than one person multiplied.
4. **Stylised character voice or sci-fi / psytrance spoken sample.** Load **Character > Giant** (`Pitch: −12 st`, `Formant: −5 st`) for massive narrator drops, **Character > Robot** (set **Key** to your song's root note) for hypnotic monotone hooks, or **Character > Woman** / **Man** on a spoken clip (let **You: Find out** listen for ~1.5 seconds, or pick `Low voice`/`High voice` explicitly so the adaptation starts on the very first word).

## If it does not sound right
- **Live singing feels slightly delayed:** set **You** to **`High voice`** (`~14 ms` instead of `24–31 ms`) if you are not singing below `140 Hz`, and use a smaller audio buffer in **Settings > Audio**. Remember that during normal playback and export, automatic delay compensation keeps everything tightly on the beat.
- **Low bass notes glitch or jump an octave:** switch **You** from `Find out` (`85 Hz` floor) or `High voice` (`140 Hz` floor) to **`Low voice`** (`65 Hz` floor) so deep voices track cleanly.
- **No microphone sound when pressing Live or Record:** click **Input** and check both **Microphone** and **Channel** (`Input 1 (left)` vs `Input 2 (right)` — many audio interfaces put a mic on Input 2), and confirm microphone permission is enabled for Fortuan. To record takes with **Record**, Voice must be on an **audio track**.
- **Moving a note up makes it sound like a chipmunk:** make sure **Keep formant** is ticked (both on the Voice device and inside the **Editor** window).
- **Choir harmonies sound out of key:** set **Key** and **Scale** to your song's key — if **Scale** is left on `Chromatic`, scale-step choir modes (`Thirds`, `Fifths`, `Chord`, `Sixth below`) default to **Major** in your chosen **Key**.
- **AI voice words sound slightly muffled on `s`/`t`/`k` sounds:** raise **Breath and consonants** toward **`60–80%`** (updates immediately without re-converting) to bring back your original consonants and high air.
- **Using Correct pitch in Editor after dragging notes manually:** if you plan to use the **Correct pitch** macro together with manual note drags, run **Correct pitch** *first* and do manual note nudges *afterward* so your manual transpositions stay exactly where you put them.
