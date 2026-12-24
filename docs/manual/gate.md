# Gate: a plain-language guide

Gate silences — or gently turns down — quiet noise, bleed, hum, and unwanted tails between hits or phrases, while letting loud notes pass cleanly at full volume. Switch it to **Expander** mode for softer, natural noise reduction that turns quiet passages down without cutting to dead silence, or wire an external **Sidechain** so another track (such as a kick or hi-hat) opens and closes the gate rhythmically. It runs in both 421Thalamus and the web engine with zero latency by default (or the **Look-ahead** time you set), and sits in the **Dynamics** group of both the Effects browser and the track Add Effect menu.

*(Want to draw a beat-synced rhythmic trance gate pattern by hand? Use **LFO Shaper** or **Fractal**. Want one track to dip out of another track's way instead of opening with it? Use **Ducker**.)*

(Source of every name, range, and default below: the Gate panel, presets, display, and `al-gate` / `al-mxgate` worklets in `index.html`, and the native engine in `native/engine/core/dev_dynamics.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.852)
- While sound passes, a dot shows how loud it is on the curve. It is green while the gate is open; while it is closed, the amber line shows how far the sound is turned down, with the number in the corner.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Pick a preset or drag right on the picture.** A newly added Gate loads **Drums > Tight kick** so it is ready to shape percussive tails right away. Open **Preset** for 20 starting points across **Drums**, **Bass and synth**, **Rhythmic**, **Vocal and general**, and **Psytrance** — or drag the threshold, hysteresis, and envelope dots directly on the display.
2. **Read the two halves of the display:**
   - **Live 4-second history (left, `0` to `−80 dBFS`):** shows the incoming detector level (**IN**, grey fill), the gated output (**OUT**, bright line), and the live volume reduction (**GR**, red line hanging from the top), plus a live dB readout and 4-second peak reduction at the top right. Whenever the gate is open, the background shades softly green and the top-right status light glows green (**OPEN**); when shut, it turns red (**CLOSED**). The dashed green **`open`** line is **Threshold**; the fainter dotted **`close`** line beneath it is **Threshold − Hysteresis**.
   - **Envelope shape (right, `ATK` · `HOLD` · `REL`):** draws how quickly the gate opens from **Floor** to full volume (**Att**), how long it stays open (**Hold**), and how smoothly it closes back down to **Floor** (**Rel**). In **Expander** mode, the active **Ratio** (for example `2.0:1`) appears in purple above the curve.
3. **Side rail and view options:** because Gate has ten knobs plus its switches, a fresh Gate opens with the side rail visible. Click the **eye** button at the top right whenever you want to collapse the rail or switch to **On the picture** (which places **Threshold**, **Hysteresis**, **Att**, **Hold**, and **Rel** right beside their handles).

Tips:
- **Use Key listen to aim the gate accurately:** tick **Key listen** in the side rail to hear the exact mono signal the detector is listening to (after **Key HP** and **Key LP**, from either the track itself or your chosen **Sidechain** track). Tune **Key HP** and **Key LP** until only the hits you want stand out, then switch **Key listen** back **Off**.
- **Zero-click drum attacks with Look-ahead:** raising **Look-ahead** (`1–5 ms`) lets the gate start opening *before* a sharp transient arrives, while the mixer automatically delays other tracks to keep everything locked in time. When live-playing a track with low-latency **Dual Path Latency** active, Gate temporarily runs with `0 ms` look-ahead during the live pass without changing your saved knob value.

## Direct picture handles
You can shape six controls directly on the display:
- **Green dot (on the `open` line):** drag **up or down** to set **Threshold** (`−80 to 0 dB`).
- **Light-green dot (on the `close` line below it):** drag **up or down** to set **Hysteresis** (`0 to 24 dB` below Threshold).
- **Amber dot (`ATK`, top left of the envelope):** drag **left or right** to set **Att** *(Attack, `0.05 to 100 ms`)*.
- **Gold dot (`HOLD`, top right of the plateau):** drag **left or right** to set **Hold** (`0 to 500 ms`).
- **Red dot (`REL`, bottom right of the envelope):** drag **left or right** to set **Rel** *(Release, `5 to 2000 ms`)*, and **up or down** to set **Floor** (`−80 to 0 dB`).

## Gate mode vs. Expander mode
- **Gate *(default)*:** full open/close switching. Once the detector rises above **Threshold**, the gate opens to full level (`0 dB`). After the signal drops below `Threshold − Hysteresis` and the **Hold** timer runs out, the volume drops all the way down to **Floor** at the **Rel** speed. Best for tight drum shaping, 80s gated snares, cutting dead silence between bass or synth notes, and rhythmic sidechain chopping.
- **Expander:** smooth downward expansion. While the gate is open (or inside **Hysteresis** / **Hold**), audio still passes at full volume (`0 dB`). Once it closes, instead of dropping straight to **Floor**, quiet audio is turned down gently in proportion to how far it falls below **Threshold** — controlled by **Ratio** and capped at **Floor**. Best for vocals, room mics, pads, and guitars where a hard gate sounds too abrupt.

## What each control does, in sound terms

### Mode, Key listen, Presets, and Sidechain (side rail)
- **Preset**: 20 ready-made settings grouped into **Drums**, **Bass and synth**, **Rhythmic**, **Vocal and general**, and **Psytrance**.
- **Sidechain** *(under Preset)*: chooses which sound triggers the gate. Leave on **Own sound** to gate the track by its own level, or click it to key the gate from another track tapped **After its effects** (usual choice), **After its fader** (follows volume and mute), **Before its effects**, or **After** a specific device on that track. Works in both 421Thalamus and the web engine; Fortuan automatically blocks routes that would create a feedback loop.
- **Mode** (`Gate` *(default)* or `Expander`): chooses hard gating or smooth downward expansion.
- **Key listen** *(checkbox, default Off)*: auditions the mono detector signal after **Key HP** and **Key LP** (either the track's own sound or the external **Sidechain** track) so you can focus the detector on the exact drum or frequency range you want. Remember to turn it off once tuned.

### Threshold, Hysteresis, Floor, and Ratio
- **Threshold** (`−80 to 0 dB`, default `−40 dB`; new device starts at `−34 dB` via **Tight kick**): the level the detector must cross to open the gate. Lower it if real notes are getting cut off; raise it if background noise or bleed still opens the gate.
- **Hysteresis** (`0 to 24 dB`, default `4 dB`; starts at `5 dB`): creates a lower **close** line (`Threshold − Hysteresis`) so signals hovering near Threshold don't rapidly chatter open and shut. Use **3–6 dB** for drums and bass, or **6–10 dB** for vocals and room mics with uneven tails.
- **Floor** (`−80 to 0 dB`, default `−80 dB`): how quiet the sound gets when the gate is closed. **−80 dB** is near-total silence; **−18 to −35 dB** reduces noise and bleed naturally while keeping the space alive.
- **Ratio** (`1.1:1 to 10:1`, default `2:1`): used only in **Expander** mode. Sets how strongly quiet signals below Threshold are pushed down — **1.5:1 to 2:1** is subtle and natural on vocals and pads; **3:1 to 6:1** cleans bleed firmly without hard-gate chop.

### Envelope timing and Look-ahead
- **Att** *(Attack, `0.05 to 100 ms`, default `1 ms`; starts at `0.1 ms`)*: how fast the gate opens once triggered. Keep it ultra-fast (**0.05–0.5 ms**) for kicks, snares, and claps so transients stay sharp; raise to **1–5 ms** for vocals, bass, and pads to avoid clicking or to soften sharp starts.
- **Hold** (`0 to 500 ms`, default `40 ms`; starts at `25 ms`): keeps the gate fully open for a fixed time *after* the signal drops below the close line before **Rel** begins. Great for letting a kick body, snare crack, or vocal word finish cleanly without cutting short. *(Note: setting **Hold** to exact `0 ms` currently falls back to `40 ms`; set it to `1 ms` for the shortest possible hold.)*
- **Rel** *(Release, `5 to 2000 ms`, default `120 ms`; starts at `90 ms`)*: how quickly the gate fades down to **Floor** once Hold ends. Fast release (**30–90 ms**) tightens kicks and choppy patterns; medium (**100–250 ms**) trims snares and vocals cleanly; slow (**300–600 ms**) lets pads and room mics breathe out naturally.
- **Look-ahead** (`0 to 20 ms`, default `0 ms`): delays the audio slightly behind the detector so the gate starts opening *before* a sudden hit arrives. Even **1–4 ms** saves sharp drum transients and vocal consonants without forcing a clicky `0.05 ms` attack.

### Key filter (detector only)
- **Key HP** (`20 to 2000 Hz`, default `20 Hz`; starts at `40 Hz`): high-pass filter on the detector only — it does **not** thin out the audio you hear. Raise it to **120–400 Hz** on a snare, clap, or vocal so low kick rumble doesn't falsely open the gate, or to **2000 Hz** when focusing on crisp hi-hat ticks.
- **Key LP** (`200 to 20000 Hz`, default `20000 Hz`; starts at `5000 Hz`): low-pass filter on the detector only. Lower it to **500–2000 Hz** on a bass or kick track so cymbal bleed or high hiss never triggers the gate.

### Built-in presets (20)
- **Drums (6):** Tight kick *(initial preset)*, Snare tail trim, Tom cleaner, Hat bleed killer, Room expander, Clap gate.
- **Bass and synth (4):** Bass note stop, Sub gate (clean tails), Lead noise gate, Pad expander (gentle).
- **Rhythmic (4):** Chop (tight), Stutter-like release, Cut reverb tails, Quiet bleed down.
- **Vocal and general (4):** Vocal noise gate, Vocal expander (natural), Guitar hum gate, Noise floor cleaner.
- **Psytrance (2):** Gated reverb snare, Kick shorter than a 16th.

## Four quick recipes (starting points)

1. **Tighten a booming kick to make room for a rolling bass.** Start from **Psytrance > Kick shorter than a 16th** (**Threshold −26 dB**, **Att 0.1 ms**, **Hold 45 ms**, **Rel 35 ms**, **Hysteresis 4 dB**, **Floor −80 dB**). Adjust **Threshold** until the green status dot flashes **OPEN** on every kick, then shorten or lengthen **Hold** and **Rel** by ear until the kick tail vanishes cleanly right before the first bass note hits.
2. **Classic 80s / psytrance gated reverb snare.** Put a big **Hall** (or **Reverb**) on your snare track (or send), then place **Gate** right *after* the reverb and load **Psytrance > Gated reverb snare** (**Threshold −30 dB**, **Att 0.1 ms**, **Hold 70 ms**, **Rel 140 ms**, **Key HP 150 Hz**). Lower **Threshold** if quiet ghost hits stay shut; tweak **Hold** (`50–120 ms`) to choose how huge the burst feels before **Rel** slams it shut.
3. **Clean vocal or guitar noise naturally without robotic cuts.** Load **Vocal and general > Vocal expander (natural)** (**Mode: Expander**, **Threshold −50 dB**, **Hysteresis 6 dB**, **Floor −30 dB**, **Ratio 1.8:1**, **Att 3 ms**, **Hold 150 ms**, **Rel 300 ms**, **Look-ahead 3 ms**, **Key HP 100 Hz**, **Key LP 10000 Hz**). Watch the history graph while the track plays and drag the green **Threshold** dot just above the noise/breath floor and below the quietest sung words. Because **Floor** stays at `−30 dB` and **Mode** is **Expander**, breaths and room tone fade away gently instead of snapping to dead silence.
4. **Sidechain-gated synth pad locked to a drum or hat groove.** Put Gate on a held pad or chord track, click **Sidechain** in the side rail, and choose your **Hi-hat** or **Percussion** track (**After its effects**). Set **Mode: Gate**, **Att 1–3 ms**, **Hold 15–40 ms**, **Rel 60–120 ms**, **Floor −80 dB** (or `−18 dB` to keep a soft bed underneath), and lower **Threshold** until the trigger hits pop the pad open in rhythm. Tick **Key listen** briefly and sweep **Key HP** / **Key LP** if you only want the brightest hits from a full drum loop to open the pad.

## If it does not sound right
- **The track sounds thin, mono, or like a radio — or you hear a different track entirely:** check **Key listen** in the side rail and make sure it is **Off**. When ticked, Gate outputs the filtered mono detector signal (or your sidechain track) instead of the gated track audio.
- **The gate stays closed (red CLOSED light) and nothing comes through:** lower **Threshold** (drag the green dot down) until the grey **IN** peaks rise above the green `open` line. Also check **Key HP** and **Key LP** — if **Key HP** is set near or above **Key LP**, the detector filters out almost the entire signal. If **Sidechain** is set to another track, make sure that track is playing and unmuted.
- **The gate flutters or chatters quickly open and shut on sustained notes:** raise **Hysteresis** (`4–8 dB`), lengthen **Hold** (`40–120 ms`), or switch **Mode** to **Expander** with **Floor** around `−24 to −35 dB`.
- **Setting Hold to 0 ms still sounds like a short hold:** exact `0 ms` currently falls back to `40 ms` in the engine; set **Hold** to **`1 ms`** whenever you want the tightest possible release with almost no hold plateau.
- **Turning Ratio does nothing:** **Ratio** only works when **Mode** is set to **Expander** (in **Gate** mode the gate always drops straight toward **Floor**).
- **Drum attacks sound clipped or clicky when the gate opens:** add **1–3 ms** of **Look-ahead** and soften **Att** slightly (`0.5–2 ms`) so the gate opens cleanly right ahead of each transient.
