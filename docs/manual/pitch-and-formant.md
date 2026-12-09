# Pitch & Formant: a plain-language guide

Pitch & Formant shifts the pitch of any track up or down by up to **two octaves (`±24` semitones plus `±100` cents fine tuning)** while letting you either preserve its natural tone colour or reshape its vocal-tract and body resonance independently (**Formant**, `±12` semitones). Inside, it runs a stereo **phase vocoder** (`2048`-sample spectral windows with `4×` overlap-add) that separates a sound's pitch from its spectral envelope so melodies, spoken samples, and vocals stay clear instead of turning squeaky or sludgy — unless you turn **Preserve formants** off for a classic sped-up or slowed-down tape feel. It runs in both **421Thalamus** and the **web engine**, adds **`2048` samples of latency** (`~43 ms` at `48 kHz`, automatically aligned with other tracks by Delay Compensation), and sits in **Pitch & voice** (in the track **＋ Add effect** menu) and **Tone & colour** (in the Effects browser).

*(Want automatic scale-snapping tuning on a monophonic voice or synth? Use [Pitch Correction](pitch-correction.md). Want inharmonic metallic shifts or ring modulation measured in Hz? Use [Frequency Shifter](frequency-shifter.md). Want beat-synced turntable stops or half/double-speed flips? Use [Tape Stop / Stutter](tape-stop.md). Want granular pitched clouds? Use [Clouds](clouds.md).)*

(Source of every name, range, and default below: the Pitch & Formant panel, presets, display, handles, and `al-pshift` worklet in `index.html`, and the native engine in `native/engine/core/dev_stft.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or centre the gold dot.** A newly added Pitch & Formant loads its first preset, **Pitch > Octave up** (`Pitch: +12` semitones, `Fine: 0 ct`, `Formant: 0`, `Preserve formants: on`), so your track immediately jumps up an octave until you pick another preset or drag the gold dot back to `0`. Open **Preset** for **23 starting points** across **Pitch**, **Voice**, **Creative**, and **Psytrance**.
2. **Read the two-part display:**
   - **Upper 2D pad (`PITCH →` sideways, `FORMANT` up/down):** vertical grid lines mark octaves (`−24`, `−12`, `0`, `+12`, `+24` semitones), horizontal grid lines mark `±6` and `±12` semitones of formant shift, and a dashed gold line connects the neutral centre (`0, 0`) to the gold handle dot. The top-right readout displays exact values (for example `+12.0 st · formant 0.0 · preserving`).
   - **Bottom 6-octave keyboard (`C1` to `B6`):** highlights the detected incoming monophonic note in **cyan** (`in <note>`) and the shifted output note in **gold** (`→ out <note>`), while the translucent gold halo around the dot pulses with output level *(live keyboard tracking and output halo pulse run in the web engine; in 421Thalamus, the pad, dot, and readouts update live while the keyboard stays idle)*.
3. **Closed by default (`display-first`):** Pitch & Formant opens with its side rail tucked away. Drag the gold **Pitch · formant** dot straight on the pad, hover over the display for the bottom dock (or use the anchored chips in **On the picture** view), or click the **eye** button in the top-right header to open the rail with all controls.

Tips:
- **Preserve formants unlocks the Formant dial:** when **Preserve formants** is ticked, Pitch & Formant keeps the voice or instrument's natural body colour while pitch moves, and lets **Formant** shift that colour up (smaller, brighter, thinner) or down (larger, deeper, darker) independently. When **Preserve formants** is **off**, the formants move naturally together with **Pitch** (classic tape-speed character) and the **Formant** dial has no audible effect.
- **421Thalamus vs. web engine note:** in **421Thalamus**, pitch changes glide smoothly (`8 ms`), phase stays wrapped cleanly over long sessions, and five **Creative** presets (**Detune +14 cents**, **Detune −12 cents**, **Octave down, tape-like**, **Octave up, deep formants**, and **Dreamy fifth**) include a built-in `40–50%` wet/dry blend. In the **web engine**, every preset plays `100%` wet. Because Pitch & Formant has no separate **Mix** dial in its panel, place it on a **Return** track (or duplicate the track) whenever you want to dial in your own dry/wet harmony blend.

## Direct picture handles
- **Gold dot (`Pitch · formant`):** drag **left or right** for **Pitch** (`−24 to +24` semitones, in `0.5`-semitone steps) and **up or down** for **Formant** (`−12 to +12` semitones, in `0.5`-semitone steps).
- *(**Fine (cents)** and **Preserve formants** have no dot on the pad — hover over the display for the bottom dock, or click the **eye** button in the top-right header to open the rail.)*

## What each control does, in sound terms

### Preset and four shaping controls
- **Preset**: 23 starting points across **Pitch**, **Voice**, **Creative**, and **Psytrance**.
- **Pitch (semitones)** (`−24 to +24`, default `0`; new device starts at `+12` via *Octave up*, dial): moves the musical pitch down or up by up to two full octaves (`12` semitones = one octave, `7` = a fifth, `5` = a fourth, `3` = a minor third, `2` = a whole step).
  - **`±1 to ±4` semitones**: tuning a sample to fit your song's key, or subtle vocal character shifts.
  - **`±5 to ±7` semitones**: fourth and fifth harmony layers, deeper spoken samples, and bold monster/chipmunk voices.
  - **`±12 to ±24` semitones**: octave doubling, sub-octave weight, high airy octaves, and extreme sound design.
- **Fine (cents)** (`−100 to +100 ct`, default `0 ct`, dial): micro-pitch adjustment of up to one semitone down or up (`100` cents = `1` semitone).
  - **`±5 to ±20 ct`**: tight chorus-style detune thickening when layered with the dry sound, or correcting a sample recorded slightly flat or sharp.
  - **`±25 to ±50 ct`**: eerie quarter-tone tension or warped tape drift.
- **Formant** (`−12 to +12`, default `0`, dial): shifts the vocal-tract or instrument-body resonance **while Preserve formants is on**, without changing the musical notes.
  - **Negative (`−2 to −8`)**: larger, deeper, darker throat or body resonance — makes a voice sound heavier, older, or cavernous at the exact same pitch.
  - **`0`**: keeps the original timbre natural while **Pitch** transposes the notes.
  - **Positive (`+2 to +8`)**: smaller, brighter, thinner resonance — creates light backing vocals, childlike voices, or pinched alien/robotic transmissions.
  - *(Has no audible effect when **Preserve formants** is off.)*
- **Preserve formants** (`on / off`, default `on`, checkbox): keeps the sound's original spectral envelope in place while **Pitch** moves, and activates the **Formant** dial.
  - **On (checked):** natural-sounding vocal and melodic transposition plus independent **Formant** sculpting.
  - **Off (unchecked):** formants shift together with **Pitch** just like changing tape or vinyl speed — squeaky upward, heavy and dark downward.

### Built-in presets (23)
- **Pitch (7):** Octave up *(initial preset)*, Octave down, Fifth up, Fourth down, Minor third up, Semitone down, Whole step up.
- **Voice (8):** Chipmunk, Giant, Higher to lower voice, Lower to higher voice, Child, Deep voice, Thin robot, Alien formants.
- **Creative (6):** Detune +14 cents, Detune −12 cents, Octave down, tape-like, Octave up, deep formants, Dreamy fifth, Tape speed-like.
- **Psytrance (2):** Spoken sample, deeper and darker; Spoken sample, alien.

## Four quick recipes (starting points)

1. **Mysterious deep psytrance spoken sample.** Put Pitch & Formant on a movie quote or sci-fi narration before a drop and load **Psytrance > Spoken sample, deeper and darker** (`Pitch: −4`, `Formant: −4`, `Preserve formants: on`). Pull **Formant** down toward `−6` if you want an even darker, cavernous tone while keeping the words easy to understand, or switch to **Psytrance > Spoken sample, alien** (`Pitch: −3`, `Formant: +6`) for a thin, otherworldly radio voice.
2. **Warm octave or fifth harmony layer on vocals and leads.** Place Pitch & Formant on a **Return** track (or duplicate your vocal or synth track) and load **Pitch > Octave up** (`Pitch: +12`, `Formant: 0`, `Preserve formants: on`) — or **Creative > Octave up, deep formants** (`Pitch: +12`, `Formant: −5`) so the high octave stays full and warm instead of squeaky. Pull the return fader `−12` to `−6 dB` behind the dry track, or try **Creative > Dreamy fifth** (`Pitch: +7`, `Fine: +8 ct`, `Formant: +2`) for a lush shimmer harmony.
3. **Second-singer vocal colour without changing the melody.** Leave **Pitch** at `0` with **Preserve formants** checked, and drag the gold dot **straight up or down** (or start from **Voice > Thin robot** at `Formant: +8` or **Voice > Alien formants** at `Formant: −8`). Subtle shifts (`±2` to `±4`) give a doubled vocal a distinct second voice; bold shifts (`±6` to `±10`) turn spoken lines and ad-libs into modern electronic formant chops.
4. **Old-school tape-pitched sample or rising transition.** Load **Creative > Tape speed-like** (`Pitch: −5`, `Preserve formants: off`) or **Voice > Giant** (`Pitch: −7`, `Preserve formants: off`) on a chord stab, vocal phrase, or sampled loop. With **Preserve formants** off, the tone darkens naturally as pitch drops just like a pitched-down sampler or turntable. Automate **Pitch** smoothly up `+12` semitones across a four-bar build for a dramatic riser into the drop.

## If it does not sound right
- **My track jumped an octave higher the moment I added Pitch & Formant:** a newly added Pitch & Formant loads **Pitch > Octave up** (`+12` semitones) by default. Drag the gold dot back to the centre `0` line (or set **Pitch** to `0`) to start neutral, or pick another starting point from **Preset**.
- **Moving the Formant dial does nothing:** make sure **Preserve formants** is ticked (hover over the display for the bottom dock, or click the **eye** button to open the rail). When **Preserve formants** is off, formants track **Pitch** directly and the **Formant** dial is ignored — including in the **Chipmunk** and **Giant** presets, which turn **Preserve formants** off.
- **Some Creative presets sound blended with the dry sound in 421Thalamus, or 100% wet in the web engine:** five **Creative** presets (**Detune +14 cents**, **Detune −12 cents**, **Octave down, tape-like**, **Octave up, deep formants**, and **Dreamy fifth**) store a hidden `40–50%` wet mix that **421Thalamus** applies automatically, while the **web engine** always runs `100%` wet. Because Pitch & Formant has no **Mix** dial on screen, load a **Pitch** or **Voice** preset for pure `100%` wet in 421Thalamus, or put Pitch & Formant on a **Return** track to control the dry/wet balance yourself.
- **Sharp drums or percussive hits sound slightly smeared or phasey:** a phase vocoder processes audio in `2048`-sample spectral frames (`~43 ms`), which works best on vocals, pads, melodies, and sustained synths but softens razor-sharp transients. For punchy drum pitch stops or half/double-speed flips, use [Tape Stop / Stutter](tape-stop.md); for tight metallic percussion shifts, try [Frequency Shifter](frequency-shifter.md).
- **Live playing feels slightly late with Pitch & Formant on the track:** the phase vocoder introduces `2048` samples (`~43–46 ms`) of look-ahead window delay. Delay Compensation aligns everything during playback and export, but bypass Pitch & Formant while recording live parts and re-enable it afterward.
- **The bottom keyboard does not light up while my track plays:** the note detector locks onto sustained monophonic notes (`50–1500 Hz`), so chords and noisy percussion will not register a single note — and live keyboard tracking currently animates in the **web engine** rather than **421Thalamus**.
