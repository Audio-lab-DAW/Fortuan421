# Vocoder: a plain-language guide

Vocoder is a classic channel vocoder that listens to your voice — or any spoken sample, drum loop, or synth line — and uses its moving vowels and rhythm to shape a built-in chord synthesizer and white-noise source. That turns ordinary speech into singing robots, French house vocoder chords, ghostly whispers, and talking synth pads. Inside, Vocoder splits your incoming track into **`4` to `32` frequency bands** from `90 Hz` to `12 kHz`, follows how loud each band is from moment to moment, and imprints that shape onto a matching bank of filters fed by the built-in synth (with subtle alternating left/right panning across bands for natural stereo width) plus a dedicated **Sibilance** noise path so `"s"`, `"t"`, and `"sh"` consonants stay clear. It runs in both **421Thalamus** and the **web engine**, adds **`4.45 ms`** of latency (`~214` samples at `48 kHz`, automatically aligned with other tracks by Delay Compensation, and split cleanly by **Dual Path Latency** when turned on), and sits in **Pitch & voice** (in the track **＋ Add effect** menu) and **Modulation** (in the Effects browser).

*(Want to shift or auto-tune your actual voice without replacing its tone with a synth? Use [Pitch & Formant](pitch-and-formant.md) or [Pitch Correction](pitch-correction.md). Want metallic ring modulation and endless barber-pole pitch sweeps? Use [Frequency Shifter](frequency-shifter.md). Want talking vowel sweeps without a vocal input? Use the Formant mode in [Filter](filter.md) or [Auto Filter](auto-filter.md).)*

(Source of every name, range, and default below: the Vocoder panel, chords, presets, display, handles, and `al-voc` worklet in `index.html`, and the native engine in `native/engine/core/dev_modulation.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While a voice comes in, a bar in each band shows how loud the voice is there. That is what the synth sound gets shaped by.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Put Vocoder on a voice, spoken sample, or rhythmic loop and pick a preset.** A newly added Vocoder starts on **Classic > Classic robot** (`Carrier: Sawtooth`, `Chord: Single note`, `Bands: 16`, `Carrier note: A1`, `Detune: 8 ct`, `Noise carrier: 12%`, `Sibilance: 40%`, `Formant shift: 0`, `Band width: 1.2`, `Attack: 3.0 ms`, `Release: 40 ms`, `Mix: 100%`, `Output: +12.0 dB`). Open **Preset** for **18 starting points** across **Classic**, **Character**, **Mix**, and **Psytrance**.
2. **Read the live display:**
   - **Modulator bands (top, `MODULATOR BANDS (live)`):** shows `4` to `32` colour-graded vertical bars (green in the lows through cyan and blue to violet in the highs) bouncing in real time with your track's energy across `90 Hz` to `12 kHz`. When **Bands** is `20` or fewer, every second band prints its centre frequency underneath. Top-right **`OUT`** lights up green whenever Vocoder is outputting sound. *(The live modulator bars animate in the **web engine**; in **421Thalamus**, the vocoded audio and `OUT` indicator run live while the bars stay flat.)*
   - **Carrier keyboard (bottom, `CARRIER NOTES`):** a 6-octave keyboard (`C0` to `B5`) that lights up your chosen **Carrier note** and every extra note in your chosen **Chord** in purple, with the root note and extra-note count printed just above (for example `CARRIER NOTES C2 (3 extra)`).
3. **Open by default:** because Vocoder has 12 dials plus **Carrier** and **Chord** menus, it opens with its side rail visible right away so every knob is at hand. Click the **eye** button in the top-right header to fold the rail away whenever you only want the live display and its two direct handles.

Tips:
- **Put Vocoder before reverb and delay:** crisp, dry speech or punchy drums give the envelope followers clean rhythms and syllables to track; add reverb or delay *after* Vocoder for huge talking spaces.
- **Automate Carrier note to make the vocoder sing:** Vocoder uses its own built-in carrier synth (it does not require a separate MIDI sidechain track). Automate **Carrier note** across bars to step through a melody or bass progression while your vocal track speaks.
- **Note on the Chord menu in 421Thalamus:** choosing a **Chord** from the dropdown immediately updates both the purple keyboard and the sounding chord in the **web engine**; in **421Thalamus**, the dropdown updates the keyboard display while the engine currently keeps the chord built into the loaded preset, so start from a chord preset (such as **French house chord**, **Choir pad**, **Electro pop**, or **Talkbox warm**) when you want a multi-note chord in 421Thalamus.

## Direct picture handles
- **Green dot (`Formant · band width`):** drag **left / right** to shift **Formant shift** (`−12` to `+12` semitones in `0.5`-semitone steps) and **up / down** to adjust **Band width** (`0.4` at the bottom to `3.0` at the top).
- **Purple dot (`Carrier note`, just above the keyboard):** drag **left / right** along the keyboard from `C0` (`24`) to `C5` (`84`) to set the root note of the built-in carrier synth by ear.

## What each control does, in sound terms

### Preset, Carrier, and Chord
- **Preset**: 18 starting points across **Classic**, **Character**, **Mix**, and **Psytrance**.
- **Carrier** (4 waveforms, default **Sawtooth**, menu): chooses the raw synthesizer tone that your voice sculpts:
  - **Sawtooth**: bright, buzz-rich waveform containing every harmonic — the classic, full-bodied vocoder sound with the clearest vowel definition.
  - **Pulse**: narrow, reedy pulse wave (`30%` duty cycle) with strong upper harmonics — cuts cleanly through dense electronic mixes for crisp vintage electro vocals.
  - **Square**: hollow, woody odd-harmonic wave (`50%` duty cycle) — deeper and more robotic, ideal for dark monsters and low cyber voices.
  - **Sine**: pure, smooth fundamental tone with no upper harmonics — ghostly, glassy, and surreal (blend in **Noise carrier** or **Sibilance** to keep speech intelligible).
- **Chord** (11 voicings, default **Single note**, menu): stacks extra synth voices above **Carrier note** so a single spoken line sings full harmonies:
  - **Single note** (root only), **Octave** (`+12`), **Fifth** (`+7`), **Power** (`+7, +12`), **Major** (`+4, +7`), **Minor** (`+3, +7`), **Major 7** (`+4, +7, +11`), **Minor 7** (`+3, +7, +10`), **Suspended** (`+5, +7`), **Major 9** (`+4, +7, +11, +14`), **Minor 9** (`+3, +7, +10, +14`).

### Built-in carrier synth dials
- **Carrier note** (`24 to 84`, `C0` to `C5`, default `48` / `C2`; new device starts at `45` / `A1` via *Classic robot*, dial): sets the root pitch of the built-in carrier synth in MIDI note numbers (the purple keyboard and readout show the musical note name). Lower notes (`C1`–`A1`) give deep, warm, full-spectrum vocoder buzz; higher notes (`C3`–`F3`) sound thinner, brighter, and more choir-like or alien.
- **Oct** (`−2 to +2 oct`, default `0 oct`, dial): shifts the entire carrier synth and its chord down or up by up to two octaves without moving your **Carrier note** marker — handy for instant octave jumps in a chorus or drop.
- **Detune** (`0 to 50 ct`, default `8 ct`, dial): thickens chords by nudging alternating chord voices apart by `+detune` and `−detune` cents (`100 ct` = `1` semitone) for a lush, beating chorus width. *(On **Single note**, raising **Detune** slightly flattens that single voice by `−detune` cents — keep it at `0` to `8 ct` when matching a tight bassline on a single note.)*
- **Noise carrier** (`0 to 100%`, default `12%`, dial): crossfades the carrier synth from pure pitched tone (`0%`) to pure white noise (`100%`).
  - **`0%`**: strictly pitched synth robot with no breathiness.
  - **`8 to 20%`**: adds a subtle airy sheen that helps high vowels and soft speech read clearly.
  - **`40 to 60%`**: raspy, hoarse half-tone / half-whisper texture.
  - **`100%`**: pure whisper — removes pitch completely so your vocal track becomes an eerie, rhythmic breath.

### Filter bank and speech clarity dials
- **Bands** (`4 to 32`, default `16`, dial): sets how many frequency slices Vocoder divides the spectrum into between `90 Hz` and `12 kHz`.
  - **`4 to 10`**: chunky, gritty, abstract vintage robot sound — rhythmic and synthetic, harder to understand every word.
  - **`12 to 18`**: classic sweet spot — unmistakably robotic yet easy to follow.
  - **`20 to 32`**: silky, detailed, high-definition speech clarity where lyrics stay crisp and easy to understand.
- **Formant shift** (`−12 to +12`, default `0`, dial, in semitones): shifts the carrier filter bank up or down relative to your voice's natural resonances without changing the musical pitch of the chord.
  - **Negative (`−3` to `−12`)**: deeper, heavier, larger-than-life throat — monstrous, dark, or mechanical.
  - **`0`**: natural vocal proportions.
  - **Positive (`+3` to `+12`)**: brighter, smaller, thinner throat — crisp, cartoonish, or alien.
- **Band width** (`0.4 to 3.0`, default `1.2`, dial): adjusts how smoothly or sharply each filter band separates from its neighbours.
  - **Lower (`0.4 to 1.0`)**: wider, smoother, overlapping bands — warmer, more natural vocal blend and clearer consonants at high band counts.
  - **Middle (`1.1 to 1.4`)**: balanced classic channel-vocoder bite.
  - **Higher (`1.5 to 3.0`)**: narrower, sharper, more resonant bands — more hollow, metallic, and distinctly synth-like separation between frequency slices.
- **Sibilance** (`0 to 100%`, default `40%`, dial): detects sharp high-frequency speech sounds (`"s"`, `"t"`, `"f"`, `"ch"`, `"sh"`) in the input and blends crisp noise bursts directly into the output.
  - **`0%`**: smooth, purely synth-filtered output — consonants soften into mellow pulses.
  - **`40 to 60%`**: natural intelligibility so lyrics read cleanly over a beat.
  - **`70 to 100%`**: razor-sharp, airy consonants for whispery pop vocals or spoken sci-fi samples.

### Envelope follower and mix dials
- **Attack** (`0.5 to 30 ms`, default `3.0 ms`, logarithmic dial): how quickly each band opens when a syllable or drum hit arrives. Fast settings (`0.5–3 ms`) preserve crisp consonants and snappy percussion; slower settings (`6–30 ms`) soften transients into smooth, pad-like swells.
- **Release** (`5 to 300 ms`, default `40 ms`, logarithmic dial): how quickly each band fades shut after a syllable ends. Short settings (`5–35 ms`) keep rapid speech and tight drum chops super crisp; longer settings (`80–300 ms`) smear words together into dreamy, sustained vocal pads.
- **Mix** (`0 to 100%`, default `100%`, dial): blends your untreated dry voice (`0%`) with the vocoded synth (`100%`). Settings around `30–60%` layer a subtle talking-synth sheen behind a natural lead vocal.
- **Output** (`−12 to +12 dB`, default `0 dB`; built-in presets boost `+8.5` to `+12.0 dB`, dial): sets the loudness of the wet vocoded signal (the dry path at `Mix < 100%` stays at its original level). Narrow filter banks naturally quiet the carrier, which is why built-in presets boost **Output** to match normal track volume.

### Built-in presets (18)
- **Classic (7):** Classic robot *(initial preset)*, French house chord, Early electro, Talkbox warm, Choir pad, Dark monster, Bright speak.
- **Character (6):** Whisper, Hoarse mix, Electro pop, Cyber low, Alien, Sub voice.
- **Mix (3):** Parallel (50 %), Clear consonants, Lush detuned.
- **Psytrance (2):** Spoken sample, alien; Spoken sample, machine.

## Four quick recipes (starting points)

1. **Classic French house vocoder chord.** Drop Vocoder onto a dry, rhythmic vocal hook and load **Classic > French house chord** (`Carrier: Sawtooth`, `Chord: Minor 7`, `Carrier note: C2`, `Detune: 10 ct`, `Bands: 16`). Drag the **purple dot** along the bottom keyboard to match your song's key (or automate **Carrier note** to follow your chord root), and nudge **Sibilance** to `50–60%` if you want the lyrics to pop even harder over the kick.
2. **Crisp alien or machine spoken break (psytrance / sci-fi).** Put Vocoder on a spoken movie quote or whispered vocal sample and load **Psytrance > Spoken sample, alien** (`Formant shift: +4`, `Bands: 20`, `Sibilance: 60%`, `Mix: 80%`) for a sharp, otherworldly transmission, or **Psytrance > Spoken sample, machine** (`Carrier: Pulse`, `Formant shift: −3`, `Carrier note: E1`) for a darker, mechanical voice. Follow Vocoder with [Echo Tape](echo-tape.md) or [Hall](hall.md) for massive floating tails.
3. **Lush layered vocal pad (parallel backing).** Put Vocoder on a doubled chorus vocal, load **Classic > Choir pad** (`Attack: 6 ms`, `Release: 90 ms`, `Detune: 16 ct`) or **Mix > Lush detuned** (`Attack: 8 ms`, `Release: 120 ms`, `Detune: 28 ct`), and dial **Mix** back to `35–55%` so the real singer leads while a wide, shimmering vocoder choir breathes underneath.
4. **Talking synth-chord drums (creative sound design).** Vocoder is not just for voices: put it on a crisp drum loop or hi-hat pattern, load **Classic > French house chord** or **Character > Electro pop**, tighten **Attack** to `1 ms` and **Release** to `20–35 ms`, and pull **Band width** down around `0.8–1.0`. Every snare and hat hit now bursts out as a tight, pitched synth chord in perfect rhythm with your groove — drag the **green dot** to sweep the resonance live.

## If it does not sound right
- **The lyrics are muffled or hard to understand:** raise **Bands** to `20–28`, raise **Sibilance** toward `60–90%`, tighten **Attack** (`1–2 ms`) and **Release** (`20–35 ms`), and make sure **Carrier** is **Sawtooth** or **Pulse** (rather than **Sine**). Moving **Carrier note** down into the `C1–C2` range also packs more harmonics into the vocal frequency bands so vowels read more clearly.
- **Changing the Chord menu updates the purple keys, but the chord sound stays the same:** in **421Thalamus**, the **Chord** dropdown currently updates the keyboard display without changing the engine's active chord array (it works live in the **web engine**). To use a chord in 421Thalamus, start by selecting a preset that already carries a chord (such as **French house chord**, **Choir pad**, **Electro pop**, **Talkbox warm**, **Parallel (50 %)**, or **Lush detuned**) and adjust **Carrier note**, **Formant shift**, and the other dials from there.
- **Vocoder sounds much quieter after resetting Output to `0 dB`:** splitting a synth through narrow band-pass filters naturally trims its peak level, so the built-in presets intentionally set **Output** between `+8.5 dB` and `+12.0 dB` to level-match your track. Remember that **Output** controls only the wet vocoded signal when **Mix** is below `100%`.
- **A single-note vocoder sounds slightly flat against my bassline:** when **Chord** is set to **Single note**, turning **Detune** up slightly flattens the single voice (by `−detune` cents). Set **Detune** to `0 ct` for dead-on single-note pitch.
- **The tone rings too hollow or metallic (or feels too blurry):** drag the **green dot** vertically (**Band width**). Lower values (`0.5–1.0`) widen and smooth the filter bands for a natural, fused sound; higher values (`1.6–3.0`) make each band sharper and more resonant for synthetic, metallic separation.
- **The colourful modulator band bars stay flat while my track plays:** make sure audio is reaching the track (check that the top-right **`OUT`** label lights up green), and note that the live scrolling band bars currently animate in the **web engine**, while in **421Thalamus** the audio processing and **`OUT`** indicator run normally without bar movement.
