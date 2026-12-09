# Convolution Reverb: a plain-language guide

Convolution Reverb places any sound inside a realistic **Room**, **Hall**, **Plate**, **Chamber**, **Cathedral**, **Spring**, **Ambient bloom**, or **Tiled bathroom** using an impulse response — a detailed acoustic fingerprint of how a space rings over time — or lets you load your own audio impulse response file (`.wav`, `.aiff`, `.flac`, `.mp3`). Unlike an algorithmic reverb (which builds a tail from feedback delay networks), convolution gives you a smooth, natural, non-metallic tail with crisp early reflections tailored to each space, plus optional **True stereo** cross-channel imaging. It runs in both **421Thalamus** and the web engine with **zero reported latency**, and sits in **Space & time** (in the track Add Effect menu) and **Delay & space** (in the Effects browser).

*(Want an algorithmic reverb with built-in Shimmer, infinite Freeze, and Ducking? Use [Hall](hall.md). Want swirling tape echoes? Use [Echo Tape](echo-tape.md). Want long pads pulled into a darkening gravitational collapse? Use [Black Hole](black-hole.md).)*

(Source of every name, range, and default below: the Convolution Reverb panel, presets, display, handles, `genIR`, and `sndCvTs` in `index.html`, and the native engine in `native/engine/core/dev_conv.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or choose a Space.** A newly added Convolution Reverb loads **Rooms > Small room** (`Space: Room`, `Decay: 0.5 s`, `Pre-delay: 2 ms`, `Size: 25%`, `HF damping: 9000 Hz`, `Low cut: 200 Hz`, `Width: 90%`, `Mix: 22%`, `Output: 0.0 dB`, `True stereo: off`). Open **Preset** for 23 starting points across **Rooms**, **Halls**, **Plates and vintage**, **Creative**, and **Psytrance**, or choose one of the eight built-in **Space** models.
2. **Read the three-part live display:**
   - **Left panel (`IR · <space> · <decay> s`, or `IMPULSE: <file>`):** shows the impulse response's volume envelope from `0 dB` down to `−70 dB` over time. The cyan curve brightens as sound plays through the reverb.
   - **Middle panel (`DECAY BY FREQUENCY`, `20 Hz` to `20 kHz`):** the **purple curve** shows how **Low cut** and **HF damping** shape the tail across frequency, while the live **cyan spectrum** shows the reverb output in real time.
   - **Right bar (`MIX`):** green vertical meter showing the dry/wet **Mix** percentage.
3. **Closed by default (`display-first`):** Convolution Reverb opens with its side rail tucked away. Drag the five coloured dots right on the display, hover over the display for the bottom dock (or use the anchored chips in **On the picture** view), or click the **eye** button in the top-right corner of the header to reveal all controls.

Tips:
- **Short pause when reshaping a space:** changing **Space**, **Decay**, **Pre-delay**, **Size**, **HF damping**, **Low cut**, **Width**, or **True stereo** rebuilds the impulse response about `0.12–0.14 s` after you finish moving the control so dragging stays smooth. In **421Thalamus**, the old and new tails crossfade cleanly over `20 ms`, and the device sleeps automatically once the tail has gone quiet.
- **Return track ready:** Fortuan 4:2:1's built-in **Vocal plate** return track uses Convolution Reverb set to **Plate** at `100%` **Mix** (`Decay: 2.2 s`, `Pre-delay: 40 ms`). Set **Mix** to `100%` whenever you place Convolution Reverb on your own return track so you do not double the dry signal.

## Direct picture handles
You can adjust the five main controls straight on the canvas:
- **Small yellow dot near the start of the IR (`Pre-delay`):** drag **left or right** (`0 to 250 ms`).
- **Cyan dot near the end of the IR (`Decay time (RT60)`):** drag **left or right** (`0.2 to 14.0 s`).
- **Small purple dot near the top of `DECAY BY FREQUENCY` (`HF damping`):** drag **left** for a darker tail or **right** for a brighter tail (`800 Hz to 20 kHz`).
- **Small red dot near the bottom of `DECAY BY FREQUENCY` (`Low cut`):** drag **right** to trim more low-end mud (`20 Hz to 1000 Hz`).
- **Small green dot on the `MIX` bar (`Mix`):** drag **up or down** (`0 to 100%`).

## What each control does, in sound terms

### Presets, Space, True stereo, and custom IR files (top of rail / dock)
- **Preset**: 23 starting points across **Rooms**, **Halls**, **Plates and vintage**, **Creative**, and **Psytrance**. Five long-tail presets (**Cathedral**, **Ambient bloom**, **Huge swell**, **Endless wash**, and **Vocal sample cathedral**) include a small **Output** trim (`−1.0 to −6.5 dB`) so huge washes stay level-matched while you browse.
- **Space** (8 generated spaces, default `Hall`; `Room` in the initial preset):
  - **`Room`**: tight onset (`4 ms` base) with 14 close early reflections and natural tone. Great for dry synths, acoustic instruments, vocals in a booth, and live drum rooms.
  - **`Hall`**: smooth `20 ms` base swell with 9 spacious early reflections and warm highs. Ideal for strings, pads, keys, concert spaces, and psytrance leads.
  - **`Plate`**: instant `2 ms` onset, dense tail with no separate early slaps, and a bright top end. Classic studio sheen for vocals, snares, and claps.
  - **`Chamber`**: medium `10 ms` onset with 11 tight reflections and balanced warmth, like a tiled studio echo chamber.
  - **`Cathedral`**: slow `40 ms` bloom, 7 wide early reflections, and a dark, soaring tail. Best for dramatic breakdowns, choirs, and big spoken samples.
  - **`Spring`**: immediate `1 ms` onset with a lively, wobbling metallic modulation inside the tail that mimics a physical guitar-amp spring tank.
  - **`Ambient bloom`**: slow `250 ms` fade-in with no sharp early taps and a soft dark roll-off, so chords and leads blossom gently into a lush cloud behind the dry sound.
  - **`Tiled bathroom`**: crisp `2 ms` onset, 18 dense early reflections, and extra-bright highs for hard, splashy, characterful small-room ambience.
- **True stereo** (`Off` *(default)* or `On`):
  - When **off**, left audio feeds the left reverb channel and right audio feeds the right channel independently.
  - When **on**, the stereo impulse splits into **four paths** (`L → L`, `R → R`, plus half-level cross-bleed `L → R` and `R → L`, energy-matched so loudness stays steady). A sound panned left now naturally lights up the right side of the room too — more cohesive and lifelike on stereo drums, pianos, guitars, and panned synths.
- **Load IR file…**: opens a file picker so you can load your own audio impulse response (`.wav`, `.aif`, `.aiff`, `.flac`, `.mp3`).
  - *Important:* custom IR files are kept only in memory for the current session and are **not saved inside the project file**. In **421Thalamus** (the desktop native engine), user IR files are not sent to the engine yet, so 421Thalamus plays the generated space instead; loaded IR files play in the web engine. When a file is loaded in the web engine, **Mix**, **Output**, and **True stereo** (for stereo files) still work, while the space-shaping knobs (**Space**, **Decay**, **Pre-delay**, **Size**, **HF damping**, **Low cut**, **Width**) apply only to generated spaces.
- **Back to generated**: switches back from a loaded IR file to the built-in generated **Space**.

### Shaping knobs
- **Decay** (`0.2 to 14.0 s`, default `2.4 s`; `0.5 s` in Small room): how long the reverb tail takes to drop by 60 dB (`RT60`). Use **`0.3–1.0 s`** for tight rooms and drum glue, **`1.2–2.5 s`** for vocal plates and halls, and **`4.5–14.0 s`** for cathedrals, risers, and ambient washes.
- **Pre-delay** (`0 to 250 ms`, default `10 ms`; `2 ms` in Small room): a short gap of silence before the reverb begins. **`12–45 ms`** lets vocal consonants, lead plucks, and snare hits punch through clearly before the tail blooms behind them.
- **Size** (`0 to 100%`, default `50%`; `25%` in Small room): stretches the early-reflection timing and slows the initial attack swell of the space. Low values (**`15–35%`**) feel intimate and close; high values (**`70–100%`**) feel wide and distant.
- **HF damping** (`800 Hz to 20 kHz`, default `9000 Hz`): controls how bright the tail starts and how quickly high frequencies soften as it rings out. Lowering it (**`4000–6500 Hz`**) tames harsh sibilance and hi-hat splash so the reverb sits behind the mix; raising it (**`11000–14000 Hz`**) keeps plate sparkle and air.
- **Low cut** (`20 Hz to 1000 Hz`, default `120 Hz`; `200 Hz` in Small room): trims low frequencies out of the impulse response so kicks and bass notes do not boom inside the tail. **`120–200 Hz`** works for general mixing; **`350–500 Hz`** keeps dense psytrance leads and pads clean.
- **Width** (`0 to 100%`, default `100%`; `90%` in Small room): adjusts the stereo spread of the generated reverb tail from wide stereo (`100%`) down to centered mono (`0%`). Pull down to **`40–70%`** for focused vintage spring or mono-compatible drum rooms.
- **Mix** (`0 to 100%`, default `30%`; `22%` in Small room): equal-power blend between dry (`0%`) and wet reverb (`100%`). Use **`15–35%`** directly on an instrument or vocal track, or **`100%`** on a Return track.
- **Output** (`−12.0 to +12.0 dB`, default `0.0 dB`): fine-tunes the **wet reverb level** after mixing — handy for balancing very long, dense tails against the dry sound without changing the **Mix** curve.

### Built-in presets (23)
- **Rooms (5):** Small room *(initial preset)*, Live room, Tiled bathroom, Vocal booth, Drum room.
- **Halls (5):** Concert hall, Big hall, Church, Cathedral, Chamber.
- **Plates and vintage (5):** Bright plate, Dark plate, Vocal plate, Snare plate, Spring tank.
- **Creative (4):** Ambient bloom, Huge swell, Short and tight, Endless wash.
- **Psytrance (4):** Psy space tail, Lead hall, low cut 400 Hz, Atmosphere, 6 s dark, Vocal sample cathedral.

## Four quick recipes (starting points)

1. **Clear vocal plate (insert or return track).** Load **Plates and vintage > Vocal plate** (`Space: Plate`, `Decay: 1.4 s`, `Pre-delay: 12 ms`, `HF damping: 9500 Hz`, `Low cut: 220 Hz`, `Mix: 22%`). If the vocal feels pushed too far back, nudge the yellow **Pre-delay** dot up to `25–45 ms` so words stay right in front. On a Return track, raise **Mix** to `100%` and dial in the track's Send knob instead.
2. **Tight drum room with realistic stereo depth.** Put Convolution Reverb on a Drum bus (or a shared Drum Room return) and load **Rooms > Drum room** (`Space: Room`, `Decay: 0.8 s`, `Size: 60%`, `Low cut: 180 Hz`, `Mix: 28%`). Tick **True stereo** so panned hi-hats and toms illuminate both sides of the room naturally, then pull **Mix** down to `10–18%` until the kit feels glued together without sounding washed out.
3. **Clean psytrance lead or breakdown atmosphere.** For a lead that stays razor-sharp over a rolling bassline, load **Psytrance > Lead hall, low cut 400 Hz** (`Space: Hall`, `Decay: 1.8 s`, `Pre-delay: 26 ms`, `Low cut: 400 Hz`, `Mix: 18%`). For a vast break pad or spoken sci-fi sample, try **Psytrance > Atmosphere, 6 s dark** (`Space: Ambient bloom`, `Decay: 6.0 s`, `Low cut: 500 Hz`) or **Psytrance > Vocal sample cathedral** (`Decay: 4.5 s`, `Pre-delay: 52 ms`), and follow it with [Ducker](ducker.md) if you want the tail to pump cleanly around the kick.
4. **Vintage spring character or dreamy bloom.** On a guitar riff, synth stab, or dub snare, load **Plates and vintage > Spring tank** (`Space: Spring`, `Decay: 1.6 s`, `HF damping: 6500 Hz`, `Low cut: 260 Hz`) and narrow **Width** to `50–70%` for an authentic retro amp tank. For an instant cinematic wash behind a single piano or synth note, load **Creative > Ambient bloom** (`Decay: 6.5 s`, `Mix: 38%`) — its slow attack swells smoothly after the note hits.

## If it does not sound right
- **I loaded my own IR file, and I still hear the generated reverb (or it vanished when I reopened the project):** custom IR files are not stored inside the project file, so reloading a project resets to the generated space until you pick the file again. Also, in **421Thalamus** (the desktop native engine), user IR files currently fall back to the generated space — use the built-in generated spaces for consistent playback and export in 421Thalamus.
- **Moving Decay, Pre-delay, Low cut, or HF damping did not change my loaded IR file:** those shaping knobs rebuild the built-in generated spaces. With a custom audio IR file loaded in the web engine, **Mix**, **Output**, and **True stereo** (on stereo files) control the sound; place [Pro EQ](pro-eq.md) after Convolution Reverb if you want to filter a custom IR file.
- **There is a brief pause before my knob tweak takes effect:** Convolution Reverb waits roughly `0.12–0.14 s` after you stop moving a space-shaping knob before regenerating the impulse response so dragging stays smooth. **Mix** and **Output** respond immediately.
- **The mix sounds muddy or boomy when the reverb is on:** drag the red **Low cut** dot up to `250–500 Hz` and pull the purple **HF damping** dot down to `5000–7500 Hz`, or add `20–40 ms` of **Pre-delay** so the dry transients stay separate from the tail.
- **Panned instruments only get reverb on one side:** open the rail (or hover dock) and tick **True stereo** so each side of the stereo input naturally excites both left and right sides of the space.
- **The tooltip says "lower dots" for damping and low cut, where is damping?** On the `DECAY BY FREQUENCY` box, the red **Low cut** dot sits near the bottom-left and the purple **HF damping** dot sits near the **top-right**.
