# Pitch Correction: a plain-language guide

Pitch Correction is a real-time auto-tuner that listens to a single voice or monophonic instrument, detects the note being sung or played, and gently or firmly pulls it onto your chosen **Key** and **Scale** — or onto any custom set of notes you click on the screen. Inside, a **YIN pitch detector** (`70 Hz` to `1000 Hz`, roughly `C♯1` to `B4`) feeds a stereo **phase vocoder** (`2048`-sample windows with `4×` overlap-add) that shifts pitch smoothly while optionally keeping your natural vocal tone intact (**Preserve formants**). It runs in both **421Thalamus** and the **web engine**, adds **`2048` samples of latency** (`~43 ms` at `48 kHz`, automatically aligned with other tracks by Delay Compensation), and sits in **Pitch & voice** (in the track **＋ Add effect** menu) and **Tone & colour** (in the Effects browser).

*(Want fixed pitch transposition up to `±24` semitones and independent formant sculpting? Use [Pitch & Formant](pitch-and-formant.md). Want Melodyne-style note-blob editing, choir harmonies, or full vocal character changes? Use [Voice](voice.md). Want to hum or sing directly into a key-locked synth? Use [Sing Synth](sing-synth.md). Want to check pitch visually without changing the audio? Use [Tuner](tuner.md).)*

(Source of every name, range, and default below: the Pitch Correction panel, scales, presets, display, handles, and `al-pshift` worklet in `index.html`, and the native engine in `native/engine/core/dev_stft.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app)
- While somebody sings, the last three seconds run through the picture: the thin white line is the pitch that comes in, the coloured one the pitch that comes out, over the notes of the scale.
- **The row of twelve notes under the voice**, from C to B, shows which notes the voice may go to: lit ones are allowed. Click one to take it in or out. From then on **Own notes** is on, and the row starts from the notes of your **Key** and **Scale**.
- **Own notes** (box, default `off`): on = the notes you clicked, off = the notes of **Key** and **Scale** again. Your own notes are kept while it is off. **Key** and **Scale** are pale while it is on, and **Key** is pale with **Chromatic**, which has every note. Loading a preset goes back to its scale. With no note lit at all the voice may go to every note.
- **Mix** (`0 to 100%`, default `100%`): less than `100%` lets the untouched voice through beside the corrected one, in time with it. Around `50%` it sounds like two people singing the same line.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or choose your song's Key and Scale.** A newly added Pitch Correction starts on **Natural > Subtle (natural)** (`Scale: Chromatic`, `Retune speed: 90 ms`, `Correction amount: 60%`, `Preserve formants: on`), so vocals get light, transparent smoothing right away rather than an instant robotic snap. Open **Preset** for **15 starting points** across **Natural**, **Effect**, **Tuning**, and **Psytrance**.
2. **Read the live pitch display:**
   - **Pitch lanes (left and centre):** shows a `14`-semitone window that scrolls smoothly to follow the singer or instrument (centred on `C3` when silent), with note names down the left edge. **Gold-tinted lanes** are **active** notes that Pitch Correction snaps toward; **dark lanes** are **off** and skipped over.
   - **Detected vs. corrected traces (`● detected   ● corrected`):** the **white line** traces the incoming raw pitch and the glowing **green line** shows the pitch after correction. The top-right readout displays the current target note and cent shift (for example `A3 +14 ct`, or `—` when no pitched note is detected), plus the active speed (`retune 90 ms`, or `retune HARD` at `1 ms`). *(Live pitch-trace drawing and the live note/cents readout animate in the **web engine**; in **421Thalamus**, the audio correction, scale lanes, note dots, and retune readout update live while the scrolling trace stays at `—`.)*
   - **Bottom note strip (12 dots):** shows all 12 notes of the octave starting from your **Key** on the left, lit **gold** when allowed and **grey** when turned off.
3. **Closed by default (`display-first`):** Pitch Correction opens with its side rail tucked away. Click any of the **12 note dots** along the bottom or drag the green **Retune speed** dot on the right straight on the picture, hover over the display for the bottom dock (or use the anchored chip in **On the picture** view), or click the **eye** button in the top-right header to open the rail with all controls.

Tips:
- **Put Pitch Correction first on a dry monophonic track:** pitch tracking works cleanest on a single voice, lead synth, or solo instrument **before** reverb, delay, chorus, or heavy distortion.
- **Custom note clicks override Key and Scale:** clicking any bottom note dot switches Pitch Correction into custom-note mode so you can add a passing note or silence a clashing note. While custom notes are active, changing **Key** or **Scale** leaves your custom picks intact until you click **Reset notes to scale** (or load a preset). If you turn every single note dot off, Pitch Correction safely falls back to all 12 chromatic notes.

## Direct picture handles
- **12 Note dots (`Note C` … `Note B`, along the bottom):** click any dot to toggle that note **on** (gold) or **off** (grey) for custom scale tuning.
- **Green dot on the right (`Retune speed`):** drag **up** for faster, harder correction (all the way to `1 ms` / `HARD` at the top) or **down** for slower, gentler correction (down to `200 ms` at the bottom). *(Although the on-screen hint mentions left/right, the dot moves vertically: up = hard-tune, down = natural.)*
- *(**Key**, **Scale**, **Preserve formants**, **Reset notes to scale**, **Correction amount**, and **Tuning offset** live in the hover dock and open rail.)*

## What each control does, in sound terms

### Preset, Key, Scale, and switches
- **Preset**: 15 starting points across **Natural**, **Effect**, **Tuning**, and **Psytrance**.
- **Key** (`C, C♯, D, D♯, E, F, F♯, G, G♯, A, A♯, B`, default `C`, menu): sets the root note of the chosen **Scale** and puts that root on the far left of the 12 bottom note dots. Has no audible effect when **Scale** is **Chromatic** (all 12 notes are already on) or while custom note dots are active.
- **Scale** (8 choices, default `Chromatic`, menu): selects which notes Pitch Correction snaps toward relative to **Key**:
  - **Chromatic** (12 notes): pulls every note to the nearest half-step without restricting the key — ideal for complex melodies, key changes, or subtle vocal tidy-up.
  - **Major** (7 notes): bright major scale for pop, uplifting leads, and diatonic vocals.
  - **Minor** (7 notes): natural minor scale for modern pop, hip-hop, and darker electronic hooks.
  - **Pentatonic major** (5 notes): open five-note major scale — very forgiving and hard to sing out of tune.
  - **Pentatonic minor** (5 notes): five-note minor scale — great for rap hooks, synth leads, and bold robotic snaps.
  - **Harmonic minor** (7 notes): minor scale with a raised seventh — dramatic, hypnotic tension *(tip: **A Harmonic minor** uses the exact same notes as **E Phrygian dominant**, a classic psytrance scale)*.
  - **Dorian** (7 notes): minor scale with a brighter sixth — natural for house, funk, and soulful vocals.
  - **Blues** (6 notes): minor pentatonic plus the flattened fifth "blue note".
- **Preserve formants** (`on / off`, default `on`, checkbox): keeps the singer's natural vocal-tract tone steady while pitch moves.
  - **On (checked):** transparent, natural-sounding correction for singing, spoken word, and acoustic instruments.
  - **Off (unchecked):** formants shift together with the pitch snap, adding that bright, synthetic **hard-tune** edge used in **Hard-tune** and **Robot snap**.
- **Reset notes to scale** (button): discards any custom clicks made on the 12 bottom note dots and restores the exact notes of your chosen **Key** and **Scale**.

### Three tuning dials
- **Retune speed** (`1 to 200 ms`, default `20 ms`; new device starts at `90 ms` via *Subtle (natural)*, logarithmic dial): how quickly Pitch Correction glides from the raw pitch to the target note.
  - **`1 ms` (`HARD`)**: instant zero-glide snap — produces the classic stepped hard-tune / T-Pain pop and rap sound.
  - **`5 to 15 ms`**: tight melodic rap, crisp stepped transitions, and strongly pitched spoken samples.
  - **`20 to 50 ms`**: polished modern pop vocals — locks sustained notes firmly in tune while keeping natural phrasing.
  - **`60 to 200 ms`**: gentle, slow correction that lets natural vibrato, scoops, and slides stay expressive.
- **Correction amount** (`0 to 100%`, default `100%`; new device starts at `60%` via *Subtle (natural)*, dial): how far toward the exact target note each pitch error is pulled.
  - **`0%`**: no pitch correction at all — great for automating correction smoothly in and out during a song without clicks.
  - **`40 to 70%`**: trims pitch drift halfway so the performance sounds tighter while staying human.
  - **`85 to 100%`**: locks fully onto the centre of each target note for polished pop or full hard-tune.
- **Tuning offset** (`−50 to +50 ct`, default `0 ct`, dial): shifts the overall tuning reference down or up by up to half a semitone (`100 ct` = `1` semitone) relative to standard `A3 = 440 Hz`.
  - **`0 ct`**: standard `A = 440 Hz` concert tuning.
  - **`−32 ct`**: matches **`A = 432 Hz`** tuning (built into **Tuning > Tuned to A432**).
  - **Small offsets (`±5 to ±25 ct`)**: tunes a vocal or solo instrument to sit cleanly over a slightly sharp or flat sample, tape recording, or detuned synth.

### Built-in presets (15)
- **Natural (5):** Subtle (natural) *(initial preset)*, Light chromatic, Major scale gentle, Minor scale gentle *(C minor — set Key for another minor key)*, Pentatonic safe.
- **Effect (6):** Hard-tune, Hard-tune C major, Hard-tune A harmonic minor *(also E Phrygian dominant)*, Robot snap, Stepped glide, Melodic rap.
- **Tuning (3):** Tuned to A432, Pop vocal polish, Choir keeper.
- **Psytrance (1):** Spoken sample, E phrygian dominant.

## Four quick recipes (starting points)

1. **Transparent pop vocal polish.** Put Pitch Correction first on your dry lead vocal track and load **Tuning > Pop vocal polish** (`Retune speed: 25 ms`, `Correction amount: 85%`, `Preserve formants: on`). Switch **Scale** and **Key** from Chromatic to your song's actual key if the singer drifts by more than half a semitone, or raise **Retune speed** toward `40–50 ms` if fast vibrato starts sounding stiff.
2. **Classic hard-tune or melodic rap hook.** Load **Effect > Hard-tune** (`Retune speed: 1 ms`, `Correction amount: 100%`, `Preserve formants: off`) for the unmistakable synthetic snap, or **Effect > Melodic rap** (`5 ms`, `100%`, `Preserve formants: on`) for a smoother modern vocal bounce. Set **Key** and **Scale** to your beat — or try **Pentatonic minor** so wide vocal runs jump cleanly between bold, catchy intervals.
3. **Hypnotic singing psytrance spoken sample.** Put Pitch Correction on a spoken sci-fi quote or whispered phrase and load **Psytrance > Spoken sample, E phrygian dominant** (`Key: A`, `Scale: Harmonic minor`, `Retune speed: 8 ms`, `Correction amount: 100%`, `Preserve formants: on`). For an even more trance-inducing robotic chant, click off all the bottom note dots except your track's root and fifth (for example `E` and `B`) so every word locks onto a two-note drone.
4. **Tight backing choir or A432 tuning match.** Drop **Tuning > Choir keeper** (`Retune speed: 70 ms`, `Correction amount: 70%`) onto doubled backing vocals and match your song's **Key** and **Scale** so harmonies blend without sounding robotic. Working on an `A = 432 Hz` track or matching a slightly flat sampled loop? Load **Tuning > Tuned to A432** (`Tuning offset: −32 ct`), or dial **Tuning offset** by ear until the vocal sits right in the pocket.

## If it does not sound right
- **Changing Key or Scale does not update the gold note lanes:** you clicked one of the 12 bottom note dots earlier, which locked Pitch Correction into custom-note mode. Open the dock or rail and click **Reset notes to scale** (or choose a preset) to hand control back to **Key** and **Scale**. *(In 421Thalamus, if clicking Reset notes to scale does not change the sound right away, nudge **Retune speed** or re-select **Scale** to push the reset to the engine.)*
- **The tuning jumps around or warbles on the wrong notes:** check that Pitch Correction sits **before** reverb, delay, or chorus, and that **Key** and **Scale** match your song. If a vocal still has low mic rumble or breath thumps confusing the detector, put a gentle high-pass **Pro EQ** (`80–100 Hz`) before Pitch Correction.
- **Very deep bass or high whistles are not being corrected:** the built-in YIN pitch detector tracks fundamentals between **`70 Hz` and `1000 Hz`** (`C♯1` to `B4`). Notes below `70 Hz` or above `1000 Hz` pass through without snapping.
- **Chords, drums, or a full mix sound glitchy:** Pitch Correction tracks one monophonic note at a time. Keep it on single-note vocal or solo tracks; to transpose chords or full loops by a fixed interval, use [Pitch & Formant](pitch-and-formant.md).
- **Live singing feels slightly delayed while monitoring:** the `2048`-sample phase vocoder adds `~43–46 ms` of processing delay. Delay Compensation aligns everything during playback and export, so bypass Pitch Correction while recording dry vocals (or use the **Voice** device's lower-latency live mode) and switch it back on for playback.
- **The white and green scrolling lines stay blank (`—`) while my track plays:** make sure a sustained single note (`70–1000 Hz`) is reaching the device — and note that the live scrolling pitch trace currently animates in the **web engine**, whereas in **421Thalamus** the audio correction itself runs normally while the trace display stays idle.
