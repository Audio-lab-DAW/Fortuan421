# Loudness: a plain-language guide

Loudness is a real-time **ITU-R BS.1770-5 / EBU R128** loudness, true-peak, and stereo-phase meter. It shows Momentary, Short-term, and Integrated loudness in **LUFS**, Loudness Range (**LRA**), a scrolling loudness history graph against your chosen target, a stereo goniometer and phase-correlation bar, and 4× oversampled **True Peak** bars in **dBTP**. Put it last on your **Master** chain (after your limiter) to hit streaming, broadcast, podcast, or club loudness targets without inter-sample clipping or mono phase trouble, or drop it on any track or bus to compare relative levels by ear and eye. Loudness has **zero latency**, passes your audio through **untouched bit-for-bit** in both **421Thalamus** and the **web engine**, and sits under **Dynamics** in the track **＋ Add effect** menu (and under **Analysis** in the Effects browser).

*(Want to push your mix up to a loudness target cleanly? Place [Limiter](limiter.md) or [Clipper](clipper.md) right before Loudness. Want to narrow a wide bass or fix negative stereo correlation? Place [Stereo Imager](stereo-imager.md) earlier in the chain. Want loudness alongside spectrum, spectrogram, low-end, and waveform views in one panel? Use **Meter**, or click the Master LUFS box in the top transport bar.)*

(Source of every name, range, and default below: `ND('loud')`, `FXSPEC.loud`, `INS.lhist`, `inlSettle`, `al-meter` (`Met`), `DVSTART.loud`, and `NBTP` in `index.html`, plus `al::tap::Loud` and `al::tap::Meter` in `native/engine/core/dev_tap.h`. The recipes are starting points to judge by ear.)

## In the app (what you see and what you can drag)
- **Integrated** is the large number: green on target (within 1 LU), yellow above it, red more than 3 LU above, blue below. Under it stands the same in words. **Momentary**, **Short-term** (each with its highest value), **Range** and **True peak** stand beside it.
- **The graph** shows the last minute and grows to everything since the reset, up to ten minutes: short-term as the bright line, momentary behind it, integrated dashed. **Drag the green dot** at its right end to set the **Target**.
- At the right: the stereo picture (an upright line is mono), the **Correlation** (red below 0: parts cancel in mono) and the peaks. **Drag the red dot** for the **peak limit**.
- **Reset** starts the measuring again. It goes on also while the device does not show, so the integrated value is right for the whole song.
- The parts below describe the same settings as they looked in the earlier web version.

## The idea in one minute
1. **Drop Loudness last on the Master chain and pick your destination.** A newly added Loudness meter starts on **Streaming > Spotify, YouTube, Tidal: -14** (`Target: −14.0 LUFS`, `True-peak limit: −1.0 dBTP`). Open **Preset** in the header for **13 targets** across **Streaming**, **Broadcast**, and **Club and release**.
2. **Read the three zones of the live display (left to right):**
   - **LUFS numbers & summary (left):**
     - **`MOMENTARY`** (`400 ms` window): fast loudness of the current beat, hit, or word.
     - **`SHORT-TERM`** (`3 s` window): smooth loudness of the current phrase, drop, or chorus.
     - **`INTEGRATED`** (since last **Reset**): gated overall loudness of everything played so far (`−70 LUFS` silence gate plus `−10 LU` relative gate, so quiet pauses do not drag the reading down).
     - **Number colour rule:** **blue** when more than `2 LU` below your target, **green** when within `−2 LU` to `+1 LU` of target (right in the pocket), and **red** when more than `+1 LU` above target. Below `−80 LUFS`, numbers display `−∞`.
     - **Bottom readout:** **`LRA … LU`** (Loudness Range: dynamic spread from quiet to loud sections — dimmed violet during the first `60 seconds` of active audio while it settles, then bright violet) and **`TP max …`** (the highest inter-sample true peak seen since Reset; turns red if it crosses your True-peak limit).
   - **Loudness history graph (centre, `−40` to `0 LUFS`, last `60–90 s`):**
     - **Shaded green band (`±1 LU`)** and **dashed green `target` line** show your target zone.
     - **Faint white trace:** Momentary (`400 ms`) loudness.
     - **Bold coloured trace:** Short-term (`3 s`) loudness — **blue** up to `Target + 1 LU`, **yellow** between `+1 LU` and `+3 LU` above target, and **red** more than `+3 LU` above target.
     - **Dashed amber line:** current Integrated loudness across the graph.
   - **Stereo image & True-peak bars (right):**
     - **Goniometer (top):** circular stereo phase scope (`M` straight up = mono centre, `L` / `R` diagonals = left and right) with a fading cyan trail. A tall vertical line means mono; a balanced upright cloud means healthy stereo; a flat horizontal smudge warns of out-of-phase audio.
     - **Correlation meter (`corr`, middle):** horizontal bar from `−1` to `+1` — **green** (`+0.3` to `+1.0`, solid mono compatibility), **orange** (`0` to `+0.3`, very wide), **red** (below `0`, left and right partly cancel out when summed to mono).
     - **True-peak bars (`TP`, far right):** Left and Right peak-hold bars (`−40` to `0 dBTP`) with a red horizontal **True-peak limit** line. Each bar holds the highest true peak seen on that channel since **Reset**, turning from **green** to **red** if it crosses the limit.
3. **Folded by default:** Loudness opens with its side rail tucked away so the numbers, history graph, goniometer, and true-peak bars fill the panel. Drag the **On-the-picture** handles right on the canvas, hover the bottom dock for quick sliders, or click the **eye** button in the top-right header to open the side rail. **Reset** stays visible in the top toolbar.

Tips:
- **Always click Reset before a fresh full-song pass:** Integrated loudness, LRA, and True Peak (`TP max` and the `TP` bars) keep accumulating across stops and starts until you click **Reset**. Click **Reset**, play your whole track from bar 1 to the final tail, and read the finished numbers at the end.
- **Why True Peak (`dBTP`) matters more than sample peak (`dBFS`):** Loudness uses the standard **4× oversampled 48-tap** interpolator (ITU-R BS.1770-5 Annex 2) to measure peaks *between* digital samples. A mix peaking at `−0.2 dBFS` on a normal meter can still reach `+0.6 dBTP` and clip on Bluetooth, MP3/AAC encoding, or DACs — leaving `−1.0 dBTP` headroom (or `−2.0 dBTP` for Amazon Music / broadcast) prevents that distortion.
- **Zero audio impact, even on export:** in **421Thalamus**, Loudness copies audio into an analysis tap while passing the original stereo stream bit-for-bit, and skips the tap completely during offline exports so exports run at full speed with identical sound.

## Direct picture handles
- **Green dot (`Target`, right side of the history graph on the dashed green line):** drag **up / down** to set **Target** from `−30.0` to `−5.0 LUFS`.
- **Small red dot (`True-peak limit`, on the red line across the right-hand `TP` bars):** drag **up / down** to set **True-peak limit** from `−6.0` to `0.0 dBTP`.

## What each control does, in sound terms

### Header & toolbar
- **Preset** (header menu): 13 standard loudness and true-peak targets across **Streaming**, **Broadcast**, and **Club and release**. Changing a preset updates **Target** and **True-peak limit** without resetting your ongoing measurement.
- **Reset** (toolbar button): clears **Integrated** loudness, **LRA**, the **`TP max`** readout, the right-hand **`TP`** peak-hold bars, the scrolling history graph, and the goniometer trail so you can start a clean measurement from scratch (in both **421Thalamus** and the web engine).

### Side-rail sliders (click the eye button or hover the bottom dock)
- **Target** (`−30.0` to `−5.0 LUFS`, default `−14.0 LUFS`): your target loudness in LUFS. Moves the shaded `±1 LU` green band and dashed green line on the history graph, and sets the colour thresholds for the big `MOMENTARY`, `SHORT-TERM`, and `INTEGRATED` numbers and the Short-term history line. Does not change your audio level.
- **Tpmax** *(True-peak limit, `−6.0` to `0.0 dBTP`, default `−1.0 dBTP`)*: the red ceiling line across the right-hand `TP` bars and the warning threshold for **`TP max`**. Any peak above this line turns the `TP` bar and `TP max` readout red. Does not limit your audio by itself — pair it with [Limiter](limiter.md) or [Clipper](clipper.md) to enforce the ceiling.

### Built-in presets (13)
- **Streaming (5):**
  - **Spotify, YouTube, Tidal: -14** (`−14.0 LUFS`, `−1.0 dBTP`) *(initial preset)*
  - **Apple Music: -16** (`−16.0 LUFS`, `−1.0 dBTP`)
  - **Amazon Music: -14** (`−14.0 LUFS`, `−2.0 dBTP`)
  - **SoundCloud: -10** (`−10.0 LUFS`, `−1.0 dBTP`)
  - **Deezer: -15** (`−15.0 LUFS`, `−1.0 dBTP`)
- **Broadcast (4):**
  - **EBU R128: -23** (`−23.0 LUFS`, `−1.0 dBTP`)
  - **ATSC A/85: -24** (`−24.0 LUFS`, `−2.0 dBTP`)
  - **Podcast: -16** (`−16.0 LUFS`, `−1.0 dBTP`)
  - **Cinema dialogue: -27** (`−27.0 LUFS`, `−2.0 dBTP`)
- **Club and release (4):**
  - **Club and DJ master: -9** (`−9.0 LUFS`, `−0.3 dBTP`)
  - **Bandcamp and CD: -11** (`−11.0 LUFS`, `−0.3 dBTP`)
  - **Dynamic master: -18** (`−18.0 LUFS`, `−1.0 dBTP`)
  - **Loud psytrance: -7 · psy** (`−7.0 LUFS`, `−0.3 dBTP`)

## Four quick recipes (starting points)

1. **Streaming-ready master check (`−14 LUFS`, `−1.0 dBTP`).** Place [Limiter](limiter.md) (with **True peak** on and **Ceiling** at `−1.0 dB`) followed by Loudness at the very end of your **Master** chain, using **Streaming > Spotify, YouTube, Tidal: -14**. Click **Reset** and play your song from start to finish. Aim for **`INTEGRATED`** near `−14` to `−12 LUFS` (loud choruses/drops touching `−11` to `−9 LUFS` on **`SHORT-TERM`**) while keeping **`TP max`** at or below `−1.0 dBTP` (not red).
2. **Loud club or psytrance master (`−9` to `−7 LUFS`).** Load **Club and release > Club and DJ master: -9** (or **Loud psytrance: -7 · psy**). Put [Clipper](clipper.md) and [Limiter](limiter.md) (`Ceiling: −0.3 dB`) ahead of Loudness. Loop your loudest drop and watch **`SHORT-TERM`** sit smoothly inside the green target band (`−9` to `−7 LUFS`), check that **`TP max`** stays at or below `−0.3 dBTP`, and watch **`corr`** stay solidly green (`+0.4` or higher) so the low end hits hard on club mono rigs.
3. **Consistent podcast or voiceover (`−16 LUFS`, controlled LRA).** Load **Broadcast > Podcast: -16** on the master bus after your vocal compressor and limiter. Click **Reset** and play at least one minute of spoken material so **`LRA`** turns bright violet. Aim for **`INTEGRATED`** right around `−16.0 LUFS`, **`LRA`** between **`4` and `8 LU`** (even and comfortable to listen to on headphones or in a car), and **`TP max`** under `−1.0 dBTP`.
4. **Stereo width and mono-compatibility check.** Put Loudness on a wide synth bus or the **Master** chain and watch the **goniometer** and **`corr`** bar during your busiest section. If the cloud spreads flat sideways and **`corr`** dips into **orange** (under `+0.3`) or **red** (below `0`), insert [Stereo Imager](stereo-imager.md) before Loudness, turn on **Mono below crossover 1**, and pull back the mid/high band width until **`corr`** stays comfortably green (`+0.3` to `+0.9`) while keeping the mix open.

## If it does not read as expected
- **`LRA` stays dim purple:** per EBU Tech 3341, Loudness Range needs **`60 seconds`** of active audio (louder than `−70 LUFS`) after a **Reset** to stabilize. Keep playing for a minute and `LRA` will brighten once settled.
- **The right-hand `TP` bars stay frozen high even after the song stops:** both `TP` bars and `TP max` are **peak-hold** indicators showing the highest true peak since your last reset so you never miss a quick transient clip. Click **Reset** in the toolbar to clear them before your next pass.
- **`INTEGRATED` barely moves when I adjust my limiter or volume:** **Integrated** averages every active moment since your last **Reset**, so old playback still weighs on it. Click **Reset** every time you change your master level and want a fresh reading.
- **Streaming services turn my track down even though `TP max` is green:** if **`INTEGRATED`** is louder than a platform's playback target (for example `−8 LUFS` uploaded to Spotify's `−14 LUFS`), the platform lowers the whole track by roughly the difference (`~6 dB`). That is normal for loud dance/pop masters — just make sure **`TP max`** stays under `−1.0 dBTP` so lossy streaming codecs do not clip.
- **Loudness does not change my track's volume when I move Target or Tpmax:** Loudness is a pure measurement tool — it never alters your audio. Use your track fader, [Compressor](compressor.md), [Clipper](clipper.md), or [Limiter](limiter.md) ahead of Loudness to adjust level and peaks.
