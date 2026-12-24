# Meter: a plain-language guide

Meter is an **all-in-one measuring suite** that puts nine studio meters into a single device: **Overview** (everything at once), **Loudness** (ITU-R BS.1770-5 / EBU R128 LUFS against club, streaming, or broadcast targets), **Levels** (Peak, RMS, True Peak, Crest, PSR, PLR), **Spectrum**, **Low end** (`20–200 Hz` sub/kick zoom with mono-safety check), **Spectrogram**, **Stereo** (vectorscope, correlation, L/R balance, and 4-band width), **Waveform** (scrolling headroom and clip monitor), and **Minimal** (a tiny strip built to float over the arrangement). Drop Meter at the end of your **Master** chain (or on any track or bus), click its **Pin** icon to keep it floating while you work on other tracks, and switch views from the **Show** menu. Meter has **zero latency**, passes your audio through **untouched bit-for-bit** in both **421Thalamus** and the **web engine**, and sits under **Analysis** in the **Effects Browser** (click **＋ Add effect** in the Devices panel, or right-click a mixer channel's device list).

*(Want a dedicated bench-style FFT with up to `32768`-point resolution, automatic peak markers, piano Harmonic ruler, and Alt+drag Band Listen? Use [Spectrum](spectrum.md). Want a single-focus LUFS + goniometer panel with a draggable target line? Use [Loudness](loudness.md). Need to fix something Meter reveals? Put [Pro EQ](pro-eq.md), [Stereo Imager](stereo-imager.md), [Ducker](ducker.md), [Clipper](clipper.md), or [Limiter](limiter.md) before Meter.)*

(Source of every name, range, and default below: `ND('measure')`, `MSUW`, `MSUV`, `MSUT`, `MSUB`, `msuNode`, `msuDraw`, `msuHist` (`INS.lhist`), `scsPm`/`scsDraw`, `DVSTART.measure`, and `NBTP` in `index.html`, plus `al::tap::Measure` / `al::tap::Meter` in `native/engine/core/dev_tap.h`. The recipes are starting points to judge by ear.)

## In the app (what you see and what you can drag)
- **Overview** shows everything at once. **Click a part of it** to open its own view, and **Overview** at the top left of a view to go back. **Show** beside the picture has all nine.
- **Drag the green dot** at the loudness graph to set the target, and the red one in **Levels** and **Waveform** to set the peak limit. A ready-made target such as Spotify becomes your own one as soon as you drag it.
- In **Spectrum** the bar under the curve is the range (**Low** and **High**), the dashed line's dot the **Slope**, the dot at the right edge how fast the held peak falls. **Low end** has the slope too.
- **Keep line** keeps the curve to compare with, **Clear line** takes it away. **Reset** starts loudness, range and highest values again.
- Move the pointer over a spectrum to read the frequency, the note and the level. The names over its peaks are their notes: green in the song's key, amber outside it.
- The parts below describe the same settings as they looked in the earlier web version.

## The idea in one minute
1. **Drop Meter at the end of your Master chain and pick your goal.** A newly added Meter opens on **Mastering > Mastering for club** (**Overview** view, **Club and DJ (−9 LUFS)** target, `4.5 dB/oct` spectrum slope). Use **Target** in the toolbar to match where your track is headed — **Club and DJ (−9)**, **Psytrance master (−7)**, **Spotify (−14)**, **Apple Music (−16)**, **YouTube / Tidal / SoundCloud (−14)**, **Broadcast EBU R128 (−23)**, or **Own (knobs)**.
2. **Watch plain-English verdicts instead of guessing numbers:**
   - **Integrated loudness colour:** **blue** = quieter than your target (`Under by … LU`), **green** = within your target tolerance (`On target`), **yellow** = louder than target (`Over by … LU`), **light red** = more than `3 LU` over target. For streaming targets, Meter also tells you how many `dB` that service will turn a louder master down.
   - **Settling `± LU` readout:** next to the big **INTEGRATED** number (in **Overview** and **Loudness** views), a small `±X.XX LU` estimate shows how much the integrated reading could still drift; it shrinks as more of your song plays and turns green with **`settled`** once below `±0.1 LU` (toggle in **Settings > Appearance > Density and motion > Settling plus-minus on loudness**).
   - **True peak warnings:** whenever an inter-sample true peak exceeds your target's ceiling (`−0.3 dBTP` for Club, `−1.0 dBTP` for most targets, or `−2.0 dBTP` on **Spotify** when your master is louder than `−14 LUFS`), **True peak max** turns red and displays `Peaks over … dBTP`.
   - **Range (LRA) settling:** EBU Loudness Range needs at least a minute of music to stabilise, so **Range (LRA)** shows `settling` in grey for the first 60 seconds after a **Reset**.
3. **Switch views with `Show` — and pin it while you mix:**
   - Meter opens **folded** (side-rail knobs tucked away) so the meters fill the card, while **Preset**, **Show**, **Target**, **Peak hold**, **Reset**, **Keep spectrum**, and **Clear** stay visible at the top. Click **Params** (or hover the bottom dock) whenever you want the 7 side-rail knobs.
   - Click the **Pin** button in Meter's title bar to float it in its own window over the arrangement. Switching **Show** to **Minimal** shrinks the floating window to a compact loudness strip (`250 px` wide) you can park in a corner while adjusting your drums, bass, and synths.

Tips:
- **Click `Reset` before measuring a full song or a fresh EQ/limiter pass:** **Integrated**, **LRA**, **True peak max**, **Peak max**, **Max short-term / momentary**, and the loudness and waveform histories accumulate until you click **Reset** (which resets both the web engine and 421Thalamus cleanly).
- **Use `Keep spectrum` for instant before/after checks:** in **Overview**, **Spectrum**, or **Low end** view, click **Keep spectrum** to freeze the current cyan curve as a dashed orange trace, tweak your EQ or saturation, and compare live against the orange line. Click **Clear** when done.
- **Zero audio impact, even on export:** Meter passes your stereo signal straight through untouched bit-for-bit, and **421Thalamus** skips the tap during offline exports so renders run at full speed.

## The nine views (`Show`)
- **Overview** *(default, wide dashboard)*: combines compact loudness numbers (Integrated + `± LU` settling, plain status, Short-term, True peak max, LRA, PLR, PSR) on the left; **Loudness history** (60 seconds up to 10 minutes) over a **`20 Hz–20 kHz` Spectrum** in the middle; and a **Vectorscope**, **Correlation** bar, and **4-band Width** meters on the right.
- **Loudness**: full loudness column on the left (adding **Momentary**, **Max short-term**, and **Max momentary**), a wide **Loudness history** graph in the middle (short-term curve coloured cyan on/under target, yellow above tolerance, red more than `3 LU` over; faint white Momentary curve behind it; dashed amber Integrated line; shaded green target band), and vertical **`M`** / **`S`** level bars on the right.
- **Levels**: stereo **`L` / `R`** meters (`−60` to `0 dBFS`) with live peak (outer bar: blue, yellow above `−6 dBFS`, red above `−0.1 dBFS`), 300 ms **RMS** (inner green/yellow bar), and a 1.5-second peak-hold tick; a stereo **Peak / RMS / True peak max** table; **Peak max** (flags red `Clipped: a sample reached full scale` at `0 dBFS`), **Crest factor (3 s)**, **PSR (3 s)**, **PLR**, and **Integrated**; plus a **Correlation** bar on the right.
- **Spectrum**: full-width log-frequency spectrum (`8192`-point FFT of `(L+R)/2`, `−108` to `−24 dB`), zoomable via the **Low** and **High** knobs, with **Slope**, **Smoothing**, **Peak hold**, and dashed orange **Keep spectrum** reference.
- **Low end**: zoomed **`20–200 Hz`** bass analyser (`16384`-point FFT for fine low-frequency separation, `−96` to `−24 dB`) with shaded **`SUB` (`20–60 Hz`)** and **`KICK AND BASS` (`60–120 Hz`)** regions, an automatic white dot naming the loudest low-end pitch (frequency + musical note, measured flat before slope), and a right-hand **MONO CHECK BELOW 150 Hz** readout (`Safe in mono` at `+0.8` to `+1.0`, `Too wide for a club` between `0.0` and `+0.8`, `Cancels in mono` below `0.0`, plus **Lost in mono** in `dB` and **Side part** `%`) above the full-band **Correlation** meter.
- **Spectrogram**: scrolling `20 Hz–20 kHz` heat map (bass at the bottom, highs at the top, newest sound on the right; fixed `+3 dB/oct` tilt; dark blue → purple → red → orange → pale yellow) for spotting sub rumble, clicks, resonant rings, and long tails over time.
- **Stereo**: square **Vectorscope** (`L`, `R`, `M` axes — upright line is mono, tall cloud is healthy stereo, wide horizontal spread warns of phase trouble); **Correlation** bar (`−1` to `+1` with a 3-second lowest-dip marker); **Balance** gauge (`Centre`, or `L`/`R +dB` over 300 ms RMS); **Bass below 150 Hz** mono-safety summary; and **WIDTH PER BAND** across **Low** (`20–150 Hz`), **Low mid** (`150–1000 Hz`), **High mid** (`1–5 kHz`), and **High** (`5–20 kHz`) with width words (`Mono`, `Narrow`, `Wide`, `Very wide`, `Out of phase`).
- **Waveform**: scrolling `~6.6`-second amplitude history (`10 ms` per pixel column) with `0`, `−1 dB`, and `−6 dB` guide lines; peaks brighten above `−6 dB` and flash **red** wherever a sample hits full scale (`±1.0`).
- **Minimal**: compact `250 px` loudness strip showing **INTEGRATED** + target name, plain status, **Short-term**, **True peak max**, **PLR**, peak warning, and vertical `M` / `S` bars — built for pinning in a corner while you mix.

## What each control does, in sound terms

### Header & toolbar
- **Preset** (header menu): 8 ready-made setups across **Mastering**, **Mixing**, and **Small**.
- **Show** (toolbar menu): switches between the 9 views above and resizes the display automatically.
- **Target** (toolbar menu): picks the loudness and true-peak goal that colours your readouts and target band:
  - **Club and DJ (−9):** `−9 LUFS`, `−0.3 dBTP` limit (`±1.0 LU` band) *(default)*
  - **Psytrance master (−7):** `−7 LUFS`, `−1.0 dBTP` limit (`±1.0 LU` band)
  - **Spotify (−14):** `−14 LUFS`, `−1.0 dBTP` limit (`−2.0 dBTP` automatically when integrated loudness is hotter than `−14 LUFS`; `±1.0 LU` band)
  - **Apple Music (−16):** `−16 LUFS`, `−1.0 dBTP` limit (`±1.0 LU` band)
  - **YouTube (−14):** `−14 LUFS`, `−1.0 dBTP` limit (`±1.0 LU` band)
  - **Tidal (−14):** `−14 LUFS`, `−1.0 dBTP` limit (`±1.0 LU` band)
  - **SoundCloud (−14):** `−14 LUFS`, `−1.0 dBTP` limit (`±1.0 LU` band)
  - **Broadcast EBU R128 (−23):** `−23 LUFS`, `−1.0 dBTP` limit (tighter `±0.5 LU` band)
  - **Own (knobs):** uses your **Own target** and **Own limit** side-rail knobs (`±1.0 LU` band).
- **Peak hold** (checkbox, default on): shows or hides the faint white peak-hold line riding above the live cyan spectrum in **Overview**, **Spectrum**, and **Low end** views.
- **Reset** (button): clears all running loudness, range, peak-max, loudness-history, and waveform-history measurements to start fresh.
- **Keep spectrum** (button): snapshots the current spectrum trace (in **Overview**, **Spectrum**, or **Low end**) as a dashed orange reference line.
- **Clear** (button): removes the dashed orange reference spectrum trace.

### Side-rail knobs (click Params or hover the bottom dock)
- **Slope** (`0.0` to `9.0 dB/oct`, default `4.5 dB/oct`): tilts the spectrum curve clockwise around `1 kHz` in **Overview**, **Spectrum**, and **Low end** views. At `4.5 dB/oct`, a well-balanced modern master reads roughly flat from bass to air; set `0.0 dB/oct` to see raw unweighted energy (especially useful in **Low end**).
- **Smoothing** (`0%` to `95%`, default `70%`): how smoothly the live cyan spectrum moves. Lower settings catch fast clicks and drum hits; `70–85%` reveals steady tonal balance across a mix.
- **Peak fall** (`0.0` to `3.0`, default `0.3`): how fast the white **Peak hold** curve drops back down (`0.1–0.3` drifts slowly so you can read recent peaks; higher values fall away rapidly). *(For a completely frozen comparison curve, click **Keep spectrum**.)*
- **Own target** (`−30` to `−5 LUFS`, default `−9 LUFS`): your custom integrated loudness target when **Target** is set to **Own (knobs)**.
- **Own limit** (`−6.0` to `0.0 dBTP`, default `−1.0 dBTP`): your custom true-peak ceiling when **Target** is set to **Own (knobs)**.
- **Low** (`20 Hz` to `1.0 kHz`, default `20 Hz`): left frequency edge of the **Spectrum** view. Raise it to zoom past the sub and focus on mids and highs.
- **High** (`2.0 kHz` to `22.0 kHz`, default `20.0 kHz`): right frequency edge of the **Spectrum** view. Lower it to spread the lows and midrange across the screen.

### Understanding the dynamics numbers
- **Momentary (`M`):** loudness over the last `400 ms` — follows every kick, snare, and synth stab.
- **Short-term (`S`):** loudness over the last `3 seconds` — shows how loud the current phrase, drop, or breakdown feels.
- **Integrated (`I`):** gated loudness over the whole play since **Reset** (ignoring silence) — the number streaming platforms and mastering checks use.
- **Range (`LRA`):** spread in `LU` between quiet and loud sections (`10th` to `95th` percentile of short-term loudness); typical club/EDM masters sit around `3–7 LU`, acoustic/cinematic tracks `8–15 LU`.
- **PLR (Peak-to-Loudness Ratio):** `True peak max − Integrated`. Shows overall headroom and punch across the whole track (`6–9 dB` for loud club masters, `10–14 dB` for open, dynamic mixes).
- **PSR (Peak-to-Short-Term Ratio):** `3 s True peak − Short-term`. Tracks punch moment by moment; turns **yellow** below `6 dB` to warn when a drop is being squashed very hard by a limiter.
- **Crest factor (3 s):** highest sample peak minus 3-second RMS in `dB` (in **Levels** view) — another way to gauge transient punch versus density.

### Built-in presets (8)
- **Mastering (3):**
  - **Mastering for club** (`Overview`, `Club and DJ −9`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`) *(initial preset)*
  - **Psytrance master** (`Overview`, `Psytrance master −7`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`)
  - **Streaming check** (`Loudness`, `Spotify −14`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`)
- **Mixing (4):**
  - **Mix balance** (`Spectrum`, `Club and DJ −9`, `Slope 4.5`, `Smoothing 75%`, `Peak fall 0.25`)
  - **Low end check** (`Low end`, `Club and DJ −9`, `Slope 0.0`, `Smoothing 75%`, `Peak fall 0.2`)
  - **Stereo check** (`Stereo`, `Club and DJ −9`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`)
  - **Levels and peaks** (`Levels`, `Club and DJ −9`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`)
- **Small (1):**
  - **Minimal** (`Minimal`, `Club and DJ −9`, `Slope 4.5`, `Smoothing 70%`, `Peak fall 0.3`)

## Four quick recipes (starting points)

1. **Final mastering loudness & peak pass.** Put Meter at the very end of your **Master** chain (after [Limiter](limiter.md) or [Clipper](clipper.md)), load **Mastering > Mastering for club** (or **Psytrance master** / **Streaming check**), click **Reset**, and play the whole song from start to finish. Aim for **Integrated** to turn **green (`On target`)** with **`settled`** showing, **True peak max** staying cleanly under the red warning limit, and **PSR** holding above `6 dB` in the loudest drop so the track keeps its punch.
2. **Club-safe sub & kick check (`20–200 Hz`).** Load **Mixing > Low end check** on your Master or Kick & Bass bus and loop the drop. Check the white peak dot to verify your kick and bass fundamentals sit on the right root note, and watch **MONO CHECK BELOW 150 Hz**: aim for **`+0.8` to `+1.0` (`Safe in mono`)** and **`Lost in mono` under `1.0 dB`**. If it warns `Too wide for a club` or `Cancels in mono`, tighten the sub band with [Stereo Imager](stereo-imager.md) (`Mono below crossover 1`).
3. **Floating loudness monitor while you mix.** Put Meter on the **Master** chain, pick **Small > Minimal**, pick your **Target**, and click the **Pin** icon in Meter's title bar. Drag the small floating window to a corner of the screen — now you can click into any drum, bass, or vocal track and see immediately how every fader or EQ change shifts your Master loudness and true peak.
4. **Spotting harshness, rumble, or clipping over time.** Switch **Show** to **Spectrogram** to inspect the whole frequency field scrolling over time — bright bands near the very bottom reveal sub rumble (`< 30 Hz`) you can high-pass away with [Pro EQ](pro-eq.md), while persistent horizontal streaks highlight ringing resonances. Then switch **Show** to **Waveform** to see whether transients breathe nicely or flatten into red full-scale bars against your limiter.

## If it does not look as expected
- **The meters say `Waiting for sound` or `Press Play to measure`:** start playback — Meter measures live audio passing through its slot in the chain. If the device is bypassed (`⏻` off), switch it back on.
- **My numbers look stuck from an earlier loud drop or previous edit:** click **Reset** in Meter's toolbar. Integrated loudness, LRA, True peak max, Peak max, and the loudness/waveform histories all accumulate until reset.
- **Why does `Spotify (−14)` warn `Peaks over −2.0 dBTP` instead of `−1.0 dBTP`?** Spotify's loudness-normalisation guidance recommends at least `−2.0 dBTP` headroom whenever a master is louder than `−14 LUFS` (to avoid codec clipping), so Meter automatically tightens the Spotify ceiling from `−1.0` to `−2.0 dBTP` once Integrated crosses `−14 LUFS`.
- **My `Keep spectrum` orange reference line disappeared when I changed `Show` or `Low`/`High`:** the orange reference trace is matched to the exact view and frequency span (`Low` to `High`) where you captured it. Switch back to that view/span, or click **Keep spectrum** again to take a fresh snapshot.
- **Turning `Peak fall` down to `0.0` still lets the white peak line drop:** `Peak fall` currently falls back to `0.3` at `0.0`. Use a very small non-zero value like `0.05` for a slow fall, or click **Keep spectrum** to freeze a permanent dashed orange trace.
- **Why does `Range (LRA)` show `settling` in grey?** Under EBU Tech 3341/3342, Loudness Range needs at least 60 seconds of music to settle reliably. Keep playing past one minute and the `settling` label clears automatically.
- **I can't find Meter in the Mixer's `+ Add effect` quick popup:** open the **Effects Browser** by clicking **＋ Add effect** in the Devices panel (look under **Analysis**), or right-click a mixer channel's device slots and choose **Meter**.
