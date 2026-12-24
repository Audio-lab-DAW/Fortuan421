# Growl: a plain-language guide

Growl is Fortuan's **talking bass and sound-design synthesizer** for dubstep wubs and yois, riddim grinds, EDM bass-house barks, neurofunk Reeses, "moving chair" scrapes and squeals, and psytrance talking mids. Every note combines a harmonically rich **FM + saw + Reese** source, a three-resonance **talking mouth** that sweeps between two vowels in time with your song, stick-slip **scrape and squeal** layers, **Drive / Fold / Crush / OTT-style Squash** grit, and a **clean mono sine Sub** tucked safely underneath. It runs with **zero latency** and **8-voice polyphony** in both **421Thalamus** and the **web engine**, and lives under **Bass & acid** in the **Instruments** browser.

*(For clean sub-bass weight, see [Sub](sub.md); for rolling phase-locked psytrance bass, see [Psy Bass](psy-bass.md); for 303 acid squelch, see [Acid](acid.md); for scanning wavetable basses, see [Wavetable](wavetable.md); for pulse-chopped audio-rate growls, see [Fractal](fractal.md); for adding extra external multiband punch or vowel filtering, see [OTT](ott.md) and [Filter](filter.md).)*

(Source of every knob range, default, tooltip, vowel frequency, LFO shape, interactive canvas handle, engine detail, and preset below: `GWP`, `GWLB`, `GWTIP`, `GWRT`, `GWSH`, `GWVW`, `GWPRE`, `grwDev`, `grwDraw`, `grwInit`, `PS_GROWL`, `sndGrwMake`, `sndGrwProc` (`al-grw`), `ivtReg('grw_main')`, and `PRZDEF.growl` in `index.html`, plus `al::inst::Growl` in `native/instruments/growl.cpp`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Play low notes (`C1–C2`) — or click the picture to audition.** Adding Growl loads **`Dubstep > Yoi talker`** right away. Click any empty space on the mouth graph on the left to hear a `0.9 s` `C2` test note.
2. **Drag the two glowing dots to make it talk.** The **sky-blue dot** is **`Vowel A`** (where each motion starts) and the **violet dot** is **`Vowel B`** (where it travels). Drag left/right to move through **`OO → OH → AH → ER → EH → EE`**, and drag up/down to change **`Sharpness`** (nasal talkiness).
3. **Lock the wobble to your groove with `Speed` and `Shape`.** Every note restarts the mouth movement on beat 1 of the note, so **`1/4 Yoi`** says "yoi" on every beat, **`1/8 Sine`** gives a classic wub, **`1/8T Square`** grinds in riddim triplets, and **`Once over the note`** opens slowly across the whole held note.
4. **Shape the growl's teeth in `Source` and `Dirt and level`.** Raise **`FM`** and **`FM ratio`** for angrier metallic bite, turn up **`Reese`** for beating drum-and-bass movement, push **`Drive`**, **`Fold`**, **`Crush`**, and **`Squash`** for loudness and grit — **`Sub`** always stays clean and mono in the middle.
5. **Turn on `Scrape` and `Squeal` for neuro "moving chair" FX.** Raising **`Scrape`** breaks the sound into rough stick-slip bursts like a chair leg dragging across a hard floor, while **`Squeal`** sweeps a narrow whistle on top from **`Squeal from`** to **`Squeal to`**.

## The live mouth display and canvas handles

The `80 Hz – 8 kHz` frequency display on the left visualizes Growl's formant mouth in real time:

- **Top summary line:** shows the start and target vowels plus the current rhythm and shape (for example `EE → OH · 1/4 yoi`).
- **Sky-blue curve (`From`) & violet curve (`To`):** show the three formant peaks of **`Vowel A`** and where **`Move`** carries them toward **`Vowel B`**.
- **Glowing filled white curve (while playing):** shows the mouth moving live between `Vowel A` and `Vowel B`, plus the sharp extra needle peak when **`Squeal`** is turned up.
- **Orange ticks along the bottom:** appear whenever **`Scrape`** is above `0%`, spaced to reflect **`Scrape speed`**.
- **Two draggable handles on the picture:**
  - **Sky-blue dot (`From`):** drag **left/right** for **`Vowel A`** (`0–100%`) and **up/down** for **`Sharpness`** (`1–24`).
  - **Violet dot (`To`):** drag **left/right** for **`Vowel B`** (`0–100%`) and **up/down** for **`Sharpness`** (`1–24`).
- **Click empty space on the canvas:** plays a `0.9 s` `C2` test note so you can audition changes without leaving the panel.

## What each control does, in sound terms

*(In the app the movement's shape and speed are on the tab **`Move`**. `Speed` is drawn pale while the shape is `Once over the note`, which has its own length.)*

### Source
- **`FM`** (`0%` to `100%`, default `45%`): how strongly a second sine oscillator phase-modulates the main oscillator. Low values sound smooth and subby; `50–85%` turn bright, snarling, and aggressive.
- **`FM ratio`** (`0.5` to `5.0`, default `1.0`): pitch multiple of the modulating oscillator, snapped inside the engine to **half-steps** (`0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0`).
  - Whole numbers **`1.0`** and **`2.0`** stay smooth and focused; **`3.0`** and up sound bright and metallic; half-steps (**`0.5`**, **`1.5`**, **`2.5`**, **`3.5`**) add gritty, clangy inharmonic growl.
- **`Saw`** (`0%` to `100%`, default `40%`): feeds the main oscillator back into itself to morph continuously from a pure sine (`0%`) into a buzzy, rich saw-like wave (`60–85%`) that gives the mouth filter plenty of upper harmonics to chew on.
- **`Reese`** (`0 ct` to `60 ct`, default `0 ct`): adds a second slightly detuned voice (`+1` to `+60` cents) that beats against the first — the classic pulsing **Reese** bass of drum and bass and midtempo.
- **`Sub`** (`0%` to `100%`, default `45%`): mixes a **pure, undistorted mono sine wave** underneath the growl.
  - Whenever **`Sub`** is above `0%`, the distorted growl body is automatically high-passed at **`95 Hz`** (instead of `30 Hz`) so the clean sub never clashes with the dirt.
  - Above **`135 Hz`** (`~C#3` and higher), the sub automatically drops **one octave** so mid-range notes keep deep weight; on low bass notes (`C1–C3`), it plays at the exact played pitch so it stays audible and tight.
  - Set **`Sub`** to **`0%`** when using Growl as a mid-range talking layer over a separate bass track (as in all four **Psytrance** presets).

### Mouth
The mouth runs **three parallel resonant band-pass filters** tuned to human vowel formants, smoothly interpolating across six vowel positions from `0%` to `100%`:

| Position | Vowel | Formant peaks (`F1 / F2 / F3`) | Character |
|---|---|---|---|
| `0%` | **`OO`** | `310 / 780 / 2300 Hz` | Deep, closed, round |
| `20%` | **`OH`** | `460 / 820 / 2700 Hz` | Hollow, warm, low-mid |
| `40%` | **`AH`** | `780 / 1180 / 2800 Hz` | Wide open, roaring |
| `60%` | **`ER`** | `490 / 1350 / 1700 Hz` | Throaty, snarling, dubstep mid |
| `80%` | **`EH`** | `560 / 1750 / 2550 Hz` | Forward, biting, vocal |
| `100%` | **`EE`** | `280 / 2200 / 2950 Hz` | Bright, pinched, nasal talk |

- **`Vowel A`** (`0%` to `100%`, default `15%`): starting mouth shape for each movement cycle.
- **`Vowel B`** (`0%` to `100%`, default `75%`): target mouth shape that the movement sweeps toward. Setting **`Vowel A`** higher than **`Vowel B`** (like `Yoi talker`'s `92% → 22%`) sweeps downward from bright **`EE`** to dark **`OH`**.
- **`Sharpness`** (`1` to `24`, default `8`): resonance (`Q`) of the three vowel peaks. Lower values (`5–8`) sound open and smooth like a synth filter; higher values (`12–20`) sound intensely nasal, talking, and talk-box-like.
- **`Mouth`** (`0%` to `100%`, default `85%`): wet/dry mix of the vowel filters. At `0%` you hear the raw driven FM/saw/Reese source; at `85–100%` the talking vowels take over completely. *(On pressure-sensitive MIDI pads or keyboards, aftertouch defaults to pushing **`Mouth`** up by `40%`.)*

### Movement
Every note restarts the mouth movement from the beginning so rhythms stay crisp and repeatable:

- **`Move`** (`0%` to `100%`, default `100%`): how far the mouth travels from **`Vowel A`** toward **`Vowel B`**. Pull down to `0%` to park on a static **`Vowel A`** (or automate **`Move`** across a phrase to make a bass gradually start talking).
- **`Move FM`** (`−100%` to `+100%`, default `+30%`): links the movement LFO to **`FM`** depth at the same time.
  - Positive values open the FM brightness as the mouth moves toward **`Vowel B`**; negative values (`−30%` to `−70%`, as in `Riddim grind` and `Neuro stab`) pull FM down as the mouth moves, creating a snappy inverse bite.
- **`Speed`** (`1/1`, `1/2`, `1/4`, `1/4T`, `1/8`, `1/8T`, `1/16`, `1/16T`, `1/32`; default `1/8`): tempo-locked cycle length in note values (`T` = triplet). Ignored when **`Shape`** is **`Once over the note`**.
- **`Shape`** (default **`Sine`**): how the mouth travels between **`Vowel A`** and **`Vowel B`**:
  - **`Sine`** — Smooth rounded wub back and forth (`A → B → A`).
  - **`Triangle`** — Even linear sweep back and forth (`A → B → A`).
  - **`Ramp down`** — Jumps instantly to **`Vowel B`** and falls smoothly back to **`Vowel A`** (snappy stabs and machine-gun drops).
  - **`Ramp up`** — Climbs smoothly from **`Vowel A`** to **`Vowel B`** and snaps back.
  - **`Square`** — Hard rhythmic jump between **`Vowel B`** (first half) and **`Vowel A`** (second half) — signature riddim chop.
  - **`Yoi (fast open, slow close)`** — Snaps up to **`Vowel B`** in the first `8%` of the cycle and decays smoothly back to **`Vowel A`**, giving the classic talking "yoi" articulation.
  - **`Once over the note`** — One smooth one-way glide from **`Vowel A`** to **`Vowel B`** stretched across the note's length (great for long DnB sweeps, barks, and moving-chair drags).
  - **`Random steps`** — Picks a fresh random vowel position on every cycle (robotic chatter and forest psytrance gurgles).

### Scrape and squeal
The signature neurofunk "moving chair" and pitch-bend controls:

- **`Scrape`** (`0%` to `100%`, default `0%`): breaks the growl into rough, jittered **stick-slip bursts** (both before and after the mouth), like a heavy chair leg chattering across a wooden floor.
- **`Scrape speed`** (`6 Hz` to `140 Hz`, default `40 Hz`, logarithmic): average burst rate with built-in organic timing jitter (`0.7×` to `1.3×`). Around `20–60 Hz` sounds like a dragging chair; `80–140 Hz` turns into a rapid rubbery chatter or creak. *(Active only when **`Scrape`** is above `0%`.)*
- **`Squeal`** (`0%` to `100%`, default `0%`): mixes a narrow, high-Q whistling band (fed by a drifting sine whistle, a breath of noise, and the source) on top of the growl — and locks its intensity to the **`Scrape`** bursts when both are active.
- **`Squeal from`** (`150 Hz` to `6000 Hz`, default `500 Hz`, logarithmic): starting pitch of the squeal at the beginning of each note.
- **`Squeal to`** (`150 Hz` to `6000 Hz`, default `1400 Hz`, logarithmic): ending pitch of the squeal at the end of the note. Set **`Squeal to`** higher than **`Squeal from`** for a rising chair screech, or lower for a falling dive. *(Active only when **`Squeal`** is above `0%`.)*
- **`Bend`** (`−24 st` to `+24 st`, default `0 st`): per-note starting pitch offset in semitones. Each note starts this far away and glides exponentially to the played key — negative values swoop **up** into the note (hoovers, trap growls, chair drags), positive values drop **down** into it (bass house barks, jump-up squelches, psy zaps).
- **`Bend time`** (`0.01 s` to `2.0 s`, default `0.15 s`, logarithmic): how quickly the **`Bend`** glide settles onto the note (`30–60 ms` for snappy stabs and zaps, `0.5–0.9 s` for slow chair drags). *(Active only when **`Bend`** is not `0`.)*

### Dirt and level
- **`Drive`** (`0%` to `100%`, default `55%`): saturating `tanh` distortion applied **before** the mouth (`1×` to `10×` gain), fattening the harmonics so the vowel filters roar.
- **`Fold`** (`0%` to `100%`, default `0%`): sine wavefolder applied **after** the mouth, folding peaks back on themselves for harsh, metallic riddim, tearout, and psytrance overtones.
- **`Crush`** (`0%` to `100%`, default `0%`): sample-and-hold rate reduction after the wavefolder (`1×` up to `~41×` downsampling at `48 kHz`) for gritty, stepped digital edge.
- **`Squash`** (`0%` to `100%`, default `60%`): fast-attack, slow-release OTT-style levelling after distortion — pulls quiet vowel tails and scraping details right up to the front so the growl sounds huge and dense.
- **`Tone`** (`400 Hz` to `18000 Hz`, default `9000 Hz`, logarithmic): gentle two-pole low-pass filter on the growl body (after `Squash` and `Squeal`, before the final soft clip). Pull down (`3.2–5 kHz`) for dark deep growls and foghorns; open up (`11–14 kHz`) for bright screeches and electro leads.
- **`Stereo`** (`0%` to `100%`, default `40%`): offsets the left and right vowel formant frequencies slightly in opposite directions (`±4.5%` at `100%`) so the midrange spreads wide across stereo while **`Sub`** stays dead-centre mono. Set to **`0%`** for tight mono punches.
- **`Attack`** (`0.001 s` to `1.0 s`, default `0.005 s`, logarithmic): linear fade-in at the start of every note.
- **`Release`** (`0.01 s` to `2.0 s`, default `0.06 s`, logarithmic): smooth exponential tail after a note ends (keep short `0.02–0.05 s` for tight tearout, complextro, and psytrance stabs).
- **`Level`** (`0%` to `100%`, default `60%`): overall output level of Growl (in addition to the device header's `Output` trim, `−24` to `+24 dB`).

*(Engine note: in **421Thalamus**, Growl runs natively in real time with **8 voices**, smooth `6 ms` knob glides on sounding notes, pitch bend + mod wheel support, and `1.0 s` default sweep time for **`Once over the note`** and **`Squeal`** when played live on a keyboard — MIDI clip notes always sweep across their exact note length (`0.02–10 s`). In the **web engine**, Growl runs as an 8-voice `al-grw` worklet that also supports **4× oversampling with first-order ADAA** on `Drive` and `Fold` when **Settings > Project > High quality** is enabled, and live held notes sweep **`Once over the note`** / **`Squeal`** over `8.0 s`.)*

## Built-in presets (36)

### Init (1)
- **Init** — Plain `1/8 Sine` growl (`OO → EH`, `FM 45%`, `Saw 40%`, `Drive 55%`, `Squash 60%`, `Sub 45%`). Clean starting point for building your own bass (`C1–C2`).

### Dubstep (11)
- **Yoi talker** *(default when added)* — Talking "yoi" on every beat (`1/4 Yoi`, `EE → OH`, `Sharpness 11`, `FM 55%`, `Drive 60%`, `Squash 70%`, `C1–C2`).
- **Wub 1/8** — Classic `1/8 Sine` dubstep wub (`OO → ER`, `Tone 6 kHz`, `Sub 60%`, `C1–C2`).
- **Riddim grind** — Grinding `1/8T Square` riddim bass (`FM 70%` at `2×`, `Move FM −30%`, `Drive 80%`, `Fold 25%`, `C1–C2`).
- **Screech** — Rising `1/4 Ramp up` screech (`FM 85%` at `3×`, `Fold 35%`, `Bend +7 st`, `Squeal 35%` `1.8 → 3.4 kHz`, `Tone 14 kHz`, `C1–C3`).
- **Robot vowels** — Random robotic talking vowels (`1/8 Random steps`, `OO → EE`, `Sharpness 18`, `Mouth 100%`, `C1–C2`).
- **Tearout machine gun** — Fast `1/16 Ramp down` tearout hammer (`FM 75%` at `2×`, `Drive 85%`, `Fold 40%`, `Crush 25%`, `Squash 90%`, `Release 20 ms`, `C1–C2`).
- **Deep growl** — Slow, sub-heavy `1/2 Triangle` growl (`FM ratio 0.5×`, `OO → AH`, `Tone 3.8 kHz`, `Sub 70%`, `C1–C2`).
- **Metal gargle** — Clangy `1/8 Triangle` metallic gargle (`FM ratio 3.5×`, `Move FM +70%`, `Fold 55%`, `C1–C2`).
- **Halftime snarl** — Slow half-bar snarl (`1/2 Triangle`, `FM ratio 1.5×`, `Drive 70%`, `Squash 80%`, `Sub 60%`, `C1–C2`).
- **Wobble 1/16 roll** — Fast `1/16 Sine` wobble roll for dubstep fills (`C1–C2`).
- **Slow OO to AH** — Single slow mouth opening (`Once over the note`, `OO → AH`, `Sharpness 13`, `Tone 5 kHz`, `Sub 65%`, `C1–C2`).

### EDM (8)
- **Electro house growl** — Bright `1/8 Ramp down` electro house growl (`FM ratio 2×`, `Saw 65%`, `Tone 11 kHz`, `C1–C3`).
- **Complextro stab** — Short `1/16 Yoi` complextro stab (`FM 80%`, `Move FM −60%`, `Fold 20%`, fast `Bend −12 st` in `30 ms`, `C1–C3`).
- **Midtempo snarl** — Snarling `1/4 Triangle` midtempo bass with `Reese 14 ct`, `FM ratio 1.5×`, and `Drive 75%` (`C1–C2`).
- **Bass house bark** — Short vocal bark (`Once over the note`, `AH → OH`, `Bend +5 st` in `40 ms`, `C1–C3`).
- **Talk box lead** — Singing `1/4T Sine` talk-box lead (`OO → EE`, `Sharpness 20`, `Mouth 100%`, `Sub 15%`, `Stereo 60%`, `C3–C5`).
- **Big room growl** — Bright, heavily driven `1/4 Ramp up` big-room growl (`Saw 80%`, `Drive 80%`, `Squash 85%`, `Tone 12 kHz`, `C1–C3`).
- **Future bass wobble** — Soft, wide `1/4T Sine` wobble (`Reese 12 ct`, `Drive 40%`, `Stereo 60%`, `C1–C3`).
- **Trap growl** — Heavy `1/8T Yoi` trap growl (`Sub 70%`, `Bend −7 st` swooping up into the note, `C1–C2`).

### Drum and bass (12)
- **Neuro reese growl** — Classic `1/4 Triangle` neurofunk Reese (`Saw 70%`, `Reese 26 ct`, `Drive 70%`, `Squash 80%`, `Stereo 55%`, `C1–C2`).
- **Moving chair** — Signature stick-slip neuro bass (`Once over the note`, `Scrape 72%` at `34 Hz`, `Squeal 75%` `520 → 1500 Hz`, `Bend −3 st` over `0.5 s`, `C1–C3`).
- **Chair drag, long and low** — Slower, deeper chair drag (`Scrape 85%` at `22 Hz`, `Squeal 55%` `380 → 900 Hz`, `FM ratio 0.5×`, `Bend −5 st` over `0.9 s`, `C1–C2`).
- **Chair screech, short** — Sharp, high chair screech (`Scrape 60%` at `58 Hz`, `Squeal 90%` `900 → 2600 Hz`, `Bend +4 st` over `0.1 s`, `C2–C4`).
- **Squeaky door** — Creaking door squeak (`Scrape 45%` at `90 Hz`, `Squeal 100%` `700 → 2100 Hz`, `Sharpness 20`, `C2–C4`).
- **Foghorn** — Massive, dark `1/2 Ramp up` DnB foghorn (`Saw 80%`, `Reese 18 ct`, `OO → OH`, `Tone 3.2 kHz`, `Sub 65%`, `Bend −2 st`, `C1–C2`).
- **Neuro stab** — Tight `1/8 Yoi` neuro stab (`Reese 15 ct`, `FM 65%` at `2×`, `Move FM −70%`, `Drive 80%`, `Fold 20%`, `C1–C3`).
- **Jump up squelch** — Punchy `1/8 Yoi` jump-up squelch (`Sharpness 16`, fast `Bend +12 st` drop, `Squeal 25%` `600 → 1200 Hz`, `C1–C3`).
- **Tearing reese 1/8** — Wide, tearing `1/8 Ramp down` Reese (`Reese 34 ct`, `Drive 85%`, `Fold 15%`, `Squash 90%`, `Stereo 70%`, `C1–C2`).
- **Rubber squeak** — High `1/4 Yoi` rubbery squeak (`Scrape 25%` at `120 Hz`, `Squeal 80%` `1100 → 1900 Hz`, `Bend +9 st`, `C2–C4`).
- **Liquid soft reese** — Smooth, wide `1/1 Triangle` liquid DnB Reese (`Reese 20 ct`, `Sharpness 6`, `Tone 4.5 kHz`, `Stereo 50%`, `Release 0.12 s`, `C1–C2`).
- **Hoover growl** — Classic `1/2 Ramp up` rave hoover (`FM ratio 0.5×`, `Saw 85%`, `Reese 30 ct`, `Bend −12 st` swooping up an octave, `Stereo 70%`, `C1–C2`).

### Psytrance (4)
*(All four Psytrance presets turn **`Sub`** to **`0%`** so they slot cleanly above a separate rolling bassline.)*

- **Talking psy mid** — `1/16 Triangle` talking midrange layer (`OO → EH`, `Sharpness 16`, `C2–C4`).
- **Psy yoi** — Short `1/8 Yoi` (`FM ratio 2×`, `EE → OO`, `Attack 2 ms`, `C2–C4`) for dark/night psytrance.
- **Forest gurgle** — Random `1/16T Random steps` bubbling vowels (`FM 60%` at `3×`, `Fold 20%`, `C2–C4`) for forest psy.
- **Squelch zap** — One-shot `1/2 Ramp down` zap (`EE → OO`, `Sharpness 20`, `Move FM +80%`, `Bend +12 st` in `60 ms`, `C2–C4`).

## Three quick recipes (starting points)

1. **Modern dubstep "yoi" call-and-response drop.** Start from **`Dubstep > Yoi talker`**. Write a 2-bar `F1` bass pattern mixing half-notes and quarter-notes; automate **`Speed`** from **`1/4`** on beats 1–2 to **`1/8T`** on beat 4, and nudge **`Fold`** up to `20–30%` on the turnaround bar. Follow Growl with [OTT](ott.md) (`Depth 35–45%`) and [Sidechain](sidechain.md) ducked to your kick and snare.
2. **Neurofunk "moving chair" bass line.** Load **`Drum and bass > Moving chair`** and draw a 1-bar or 2-bar `E1` note in the Piano Roll (remember **`Once over the note`** and **`Squeal`** stretch across the exact MIDI note length!). Tune **`Scrape speed`** between `25–45 Hz` until the chatter locks with your drums, pull **`Squeal to`** to `1800–2400 Hz` for more screech, and layer a light [Chorus / Flanger](chorus.md) (`Dimension`, `Mix 20%`) plus [Pro EQ](pro-eq.md) (`Growl mids`) for midrange cut.
3. **Sub-free psytrance talking lead over a rolling bass.** Load **`Psytrance > Forest gurgle`** (or **`Talking psy mid`**) and play sparse off-beat notes around `E2–E3` over a [Psy Bass](psy-bass.md) line. Keep **`Sub`** at **`0%`** so the low end stays uncluttered, raise **`Stereo`** to `65%`, and run Growl into a dotted-eighth ping-pong [Echo delay](echo-delay.md) and short [Space reverb](space-reverb.md).

## If it does not sound right
- **The bass sounds thin or pitched too high:** Growl's bass presets are voiced for **`C1–C2`** (except **`Talk box lead`**, the **`Psytrance`** mid layers, and the high chair/door squeaks). Drop your MIDI notes down an octave — and check **`Sub`** (`0%` in all four Psytrance presets!).
- **My `Moving chair` or `Slow OO to AH` preset sweeps at a different speed when I play live vs in a clip:** **`Once over the note`** and **`Squeal`** automatically match the exact length of each MIDI clip note (`0.02–10 s`). When played live on a keyboard, the engine doesn't know how long you will hold the key, so 421Thalamus uses `1.0 s` (and the web engine uses `8.0 s`) — draw a MIDI note of the exact bar length you want to hear the real sweep.
- **Turning `Scrape speed`, `Squeal from`/`to`, or `Bend time` does nothing:** those helper knobs only act when their parent amount (**`Scrape`**, **`Squeal`**, or **`Bend`**) is moved away from `0`.
- **Turning `FM ratio` slightly between values doesn't change the pitch smoothly:** **`FM ratio`** snaps internally to **`0.5` steps** (`0.5, 1.0, 1.5, … 5.0`) so presets stay reliably musical or metallic without drifting out of tune.
- **The mouth isn't moving at all:** check **`Move`** (`0%` locks the mouth on **`Vowel A`**), **`Mouth`** (`0%` bypasses the vowel filters completely), and make sure **`Vowel A`** and **`Vowel B`** aren't set to the same value.
- **The top end sounds too harsh or fizzy on heavy `Drive` / `Fold`:** pull **`Tone`** down toward `4–7 kHz`, back off **`Fold`** or **`Crush`**, or turn on **Settings > Project > High quality** (in the web engine) for 4× anti-aliased saturation and folding.
