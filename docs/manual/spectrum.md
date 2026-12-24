# Spectrum: a plain-language guide

Spectrum is a real-time **bench-style frequency analyser** that shows how loud every pitch from `20 Hz` sub bass up to `22 kHz` air is in your sound. It lays out a clean `10 × 10` graticule with a live trace, a falling or frozen peak-hold trace, an orange reference snapshot for before/after comparisons, automatic `MKR1` and `ΔMKR2` peak readouts, a piano-key **Harmonic ruler** along the bottom that flags out-of-key and ringing notes, and **Alt+drag Band Listen** to solo any slice of frequencies by ear. Put Spectrum on any track, bus, or the **Master** chain to spot sub/kick clashes, muddy low-mids, harsh resonances, or tonal tilt. Spectrum has **zero latency**, passes your audio through **untouched bit-for-bit** in both **421Thalamus** and the **web engine**, and sits under **Utility** in the track **＋ Add effect** menu (and under **Analysis** in the Effects browser).

*(Want to fix a harsh peak or muddy build-up you spot here? Place [Pro EQ](pro-eq.md) or [Resonance Suppressor](resonance-suppressor.md) right before Spectrum. Want LUFS loudness and true peak alongside your tonal balance? Pair Spectrum with [Loudness](loudness.md) or use **Meter**. Want a floating see-through spectrum over the whole app? Click the **Spectrum overlay** button in the top transport bar.)*

(Source of every name, range, and default below: `ND('spec')`, `FXSPEC.spec`, `INS.spec`, `NI_hrDraw`/`NI_hrWrap`, `INB` (Band Listen), `DVSTART.spec`, and `NBTP` in `index.html`, plus `al::tap::Spec` in `native/engine/core/dev_tap.h`. The recipes are starting points to judge by ear.)

## In the app (what you see and what you can drag)
- **The curve** is what passes through the device now, the thin line over it the **peak hold**. At the top left stands the loudest pitch with its note and level. Move the pointer over the curve to read the frequency, the note and the level there.
- **The names over the peaks** are the notes of up to five of the strongest peaks between 30 Hz and 4 kHz, with the cents they are off when it is ten or more. When the song has a key, a name is **green** if the note belongs to it and **amber** if it does not. A longer **FFT** names lower notes: `8192` from about 32 Hz, `2048` from about 100 Hz.
- **Drag the bar under the curve** to zoom into a range: the left end is **Low**, the right end **High**. **Drag the bar at the left** for the levels: **Top** and **Floor**.
- **Drag the dot on the dashed line** up or down for the **Slope**, and the dot at the right edge for how fast the held peak falls (at the top it stays where it is).
- **Keep line** at the top right keeps the curve as a dashed line, to compare a change with. **Clear line** takes it away. It is not saved with the song.
- **Smooth**, **FFT** and **Peak hold** are beside the picture. The sound is measured only while the device shows.
- The parts below describe the same settings as they looked in the earlier web version; the harmonic ruler, the second marker and Band Listen are not in the app.

## The idea in one minute
1. **Drop Spectrum after any sound or EQ and pick a view.** A newly added Spectrum starts on **Mix > Full range** (`20 Hz–20 kHz`, `FFT 8192`, `Slope 3.0 dB/oct`, `Smooth 55%`, `Top −6 dB`, `Floor −96 dB`, `Peak hold` on). Open **Preset** in the header for **12 views** across **Mix** (full-range balance and response speeds) and **Focus** (zoomed into sub/kick, bass, vocals, highs, or psytrance low end).
2. **Read the bench-style display:**
   - **Yellow live curve (`1 CLRW`):** the real-time positive-peak frequency trace, calibrated so a full-scale sine wave reads `0.0 dBFS` when `Slope` is `0`.
   - **Cyan peak-hold curve (`2 PK HOLD` or `2 MAXH`):** rides along the highest peaks when **Peak hold** is ticked. It falls smoothly at the **Peak fall** rate (`2 PK HOLD`), or stays frozen at the all-time peak (`2 MAXH`) when **Peak fall** is turned down to `0.0`.
   - **Dashed orange curve (reference):** click **Hold ref** in the toolbar to freeze the current yellow curve as an orange trace so you can compare before and after an EQ move, or compare a reference track against your own mix. Click **Clear ref** to remove it.
   - **Automatic peak markers (`1` and `Δ2`):**
     - **`MKR1` (top-right corner, white triangle `1`):** automatically locks onto the loudest peak above `25 Hz` (and at least `3 dB` above Floor), showing its exact frequency, nearest musical note name, and level (`dBFS` when flat, `dB` when tilted).
     - **`ΔMKR2` (bottom-right corner, white triangle `Δ2`):** locks onto the second-loudest separate peak and shows the **difference** in frequency (`+`/`−` Hz) and level (`+`/`−` dB) relative to `MKR1`.
   - **Corner readouts:**
     - **Top-left:** `REF` (top line level in `dBFS`) and `dB/div` (each vertical grid square is one tenth of `Top − Floor`).
     - **Bottom row 1:** `START` frequency (`Low`), `LOG` frequency scale, and `STOP` frequency (`High`).
     - **Bottom row 2:** `RBW` (resolution bandwidth in Hz — narrower at higher FFT sizes), `AVG` (averaging time in seconds, or `OFF`), `DET PEAK`, and `TILT` (when `Slope > 0`).
   - **Harmonic ruler (piano strip along the bottom edge):** enabled by default (`Settings > Display > Analysis > Harmonic ruler under spectrum views`). Shows a log-aligned piano keyboard with your song key's notes softly lit, and names up to **five strongest peaks** above the strip with note and cents (for example `A2 0 c`):
     - **White:** in your song's key.
     - **Amber:** outside your song's key.
     - **Red (`… rings`):** a resonant pitch that keeps ringing for more than one beat while the rest of the sound fades by `6 dB` or more — an instant clue for a ringing room mode, resonant snare, or harsh synth overtone.
3. **Folded by default:** Spectrum opens with its side rail tucked away so the analyser fills the panel, with **Preset**, **FFT**, **Peak hold**, **Hold ref**, and **Clear ref** always visible along the top. Drag the four coloured dots right on the canvas, hover the bottom dock for quick controls, or click **Params** (the eye/sliders button) in the header to open the full side rail.

Tips:
- **Alt+drag Band Listen (web engine):** hold **Alt** (Option on Mac) and **drag** across any region of the spectrum to hear *only* that frequency band through a steep 24 dB/oct Linkwitz–Riley filter (shaded green as `LISTEN <lo>-<hi> Hz` across every open spectrum view). **Alt+click** once to audition a narrow third-of-an-octave slice around the cursor; **Alt+click** inside the green band or press **Esc** to hear the full mix again. Exports and analysers stay untouched. *(Band Listen currently filters the web engine's monitor path.)*
- **Why `3.0` or `4.5 dB/oct` slope looks "flat" on music:** real music naturally carries more energy in the lows than in the highs (pink noise drops `3 dB` per octave, and balanced modern mixes typically drop around `4.5 dB` per octave). Tilting the display clockwise by `3.0` to `4.5 dB/oct` makes a well-balanced mix sit roughly level across the screen so thin highs or boomy lows jump out immediately.
- **Zero audio impact, even on export:** Spectrum reads mono `(L+R)/2` into an analysis tap while passing your stereo audio through untouched bit-for-bit, and **421Thalamus** skips the tap during offline exports so renders run at full speed.

## Direct picture handles
- **Cyan dot (top-right edge, `Top`):** drag **up / down** to raise or lower the top reference line (`−60` to `+6 dB`).
- **Purple dot (bottom-right edge, `Floor`):** drag **up / down** to raise or lower the bottom floor (`−120` to `−40 dB`).
- **Orange dot (middle-left edge, `Slope`):** drag **up / down** to tilt the frequency slope (`0.0` to `9.0 dB/oct` around `1 kHz`).
- **Green dot (bottom edge, `Smoothing`):** drag **left / right** to make the curve faster or smoother (`0%` to `95%`).

## What each control does, in sound terms

### Header & toolbar
- **Preset** (header menu): 12 ready-made views in **Mix** and **Focus**.
- **FFT** (`2048 fast`, `4096`, `8192` default, `16384`, `32768 fine`): how many audio samples each frequency snapshot analyses. Lower values (`2048`, `4096`) react faster to punchy drums and transients but blur closely spaced bass notes together (`~40 Hz` RBW at `48 kHz`); higher values (`16384`, `32768`) separate kick fundamentals and bass harmonics down to `~2.5 Hz` RBW at `48 kHz` with a slightly gentler time response.
- **Peak hold** (checkbox, default on): shows or hides the cyan trace 2 (`2 PK HOLD` / `2 MAXH`) that remembers recent peaks above the live yellow curve.
- **Hold ref** (button): freezes the current yellow live trace as a dashed orange reference line. Ideal for checking what an EQ or saturator changed, or comparing your mix's shape against a reference track.
- **Clear ref** (button): clears the dashed orange reference line.

### Side-rail knobs (click Params or hover the bottom dock)
- **Slope** (`0.0` to `9.0 dB/oct`, default `3.0 dB/oct`): tilts the displayed curve around `1 kHz` so highs read higher and lows read lower. Use `0.0 dB/oct` when measuring exact `dBFS` levels or checking pure sub/kick energy; use `3.0` to `4.5 dB/oct` when judging overall tonal balance across a full mix.
- **Smooth** (`0%` to `95%`, default `55%`): time-based averaging of the live yellow trace (shown as `AVG` in seconds at the bottom-left, consistent at any screen refresh rate). Turn down (`0–25%`) to catch fast clicks and drum hits; turn up (`70–90%`) for a calm, steady tonal contour on full mixes and masters.
- **Peak fall** (`0.0` to `3.0`, default `0.35`, shown as `0.4`): how quickly the cyan **Peak hold** trace drops back down (`× 60 dB/s`, so `0.35` falls at `21 dB/s` and `0.04` falls at `2.4 dB/s`). Turn it all the way down to **`0.0`** for infinite **Max Hold** (`2 MAXH`) that holds the highest peak at every frequency until playback resets or FFT size changes.
- **Low** (`20 Hz` to `1.0 kHz`, default `20 Hz`): sets the left edge (`START`) of the frequency axis. Raise it to zoom past the sub bass and inspect mids, vocals, or top end in more detail.
- **High** (`2.0 kHz` to `22.0 kHz`, default `20.0 kHz`): sets the right edge (`STOP`) of the frequency axis. Lower it to spread out the lows and midrange across the whole screen. *(The Focus presets `Sub and kick`, `Bass range`, and `Psytrance low end` zoom the stop frequency even tighter — down to `300`, `800`, and `500 Hz` — automatically.)*

### Side-rail sliders
- **Top** (`−60.0` to `+6.0 dB`, default `−6.0 dB`): sets the top line (`REF`) of the graticule. Lower it if a quiet track barely reaches halfway up the screen; raise it to `0` or `+6 dB` if hot peaks clip off the top.
- **Floor** (`−120.0` to `−40.0 dB`, default `−96.0 dB`): sets the bottom line of the graticule. Bring **Floor** up (for example to `−84 dB` with **Top** at `−12 dB`, giving `7.2 dB/div`) to magnify subtle `1–2 dB` tonal differences while mastering.

### Built-in presets (12)
- **Mix (7):**
  - **Full range** (`FFT 8192`, `Smooth 55%`, `Slope 3.0 dB/oct`, `−96` to `−6 dB`, `20 Hz–20 kHz`, `Peak hold` on) *(initial preset)*
  - **Pink-noise balance (4.5 dB per octave)** (`FFT 8192`, `Smooth 70%`, `Slope 4.5 dB/oct`, `−90` to `−6 dB`, `20 Hz–20 kHz`, `Peak hold` on)
  - **Flat (no tilt)** (`FFT 8192`, `Smooth 50%`, `Slope 0.0 dB/oct`, `−100` to `0 dB`, `20 Hz–20 kHz`, `Peak hold` off)
  - **Fast response** (`FFT 2048 fast`, `Smooth 25%`, `Slope 3.0 dB/oct`, `−90` to `−6 dB`, `Peak hold` on, fast `0.9` peak fall)
  - **Slow and smooth** (`FFT 16384`, `Smooth 88%`, `Slope 4.5 dB/oct`, `−90` to `−12 dB`, `Peak hold` on, slow `0.1` peak fall)
  - **Mastering fine detail** (`FFT 32768 fine`, `Smooth 80%`, `Slope 4.5 dB/oct`, `−84` to `−12 dB`, `20 Hz–22 kHz`, `Peak hold` on)
  - **Peak hold monitor** (`FFT 8192`, `Smooth 60%`, `Slope 3.0 dB/oct`, `−96` to `−3 dB`, very slow `0.04` peak fall)
- **Focus (5):**
  - **Sub and kick (20 to 300 Hz)** (`FFT 32768 fine`, `Smooth 75%`, `Slope 0.0 dB/oct`, `−96` to `−6 dB`, `20–300 Hz`)
  - **Bass range (30 to 800 Hz)** (`FFT 16384`, `Smooth 70%`, `Slope 1.5 dB/oct`, `−96` to `−6 dB`, `30–800 Hz`)
  - **Vocal range (80 Hz to 8 kHz)** (`FFT 8192`, `Smooth 55%`, `Slope 3.0 dB/oct`, `−90` to `−6 dB`, `80 Hz–8 kHz`)
  - **Highs and air (2 to 22 kHz)** (`FFT 8192`, `Smooth 60%`, `Slope 4.5 dB/oct`, `−100` to `−18 dB`, `2–22 kHz`)
  - **Psytrance low end · psy** (`FFT 32768 fine`, `Smooth 78%`, `Slope 0.0 dB/oct`, `−90` to `−6 dB`, `25–500 Hz`)

## Four quick recipes (starting points)

1. **Full-mix tonal balance check (Master).** Place Spectrum on the **Master** chain and load **Mix > Pink-noise balance (4.5 dB per octave)** (or **Mastering fine detail** for closer zoom). Loop your busiest chorus or drop: a balanced modern mix will trace a gentle, mostly horizontal line from `50 Hz` to `10 kHz` with a soft roll-off above `12–16 kHz`. If one area bulges `4–6 dB` above the rest, trim it gently with [Pro EQ](pro-eq.md) ahead of Spectrum.
2. **Checking kick and bass tuning (`20–300 Hz`).** Load **Focus > Sub and kick (20 to 300 Hz)** (or **Psytrance low end · psy**) on your Kick & Bass bus or Master. The `32768`-point FFT sharpens individual bass notes so `MKR1` and the bottom **Harmonic ruler** display the exact fundamental note and cents of your kick and bass — making it easy to verify both sit cleanly in the song key and don't pile up on the exact same frequency at once.
3. **Before/after EQ comparison with Hold ref.** Put Spectrum right after [Pro EQ](pro-eq.md), load **Mix > Slow and smooth**, play a representative 4-bar loop, and click **Hold ref** to freeze your starting tone as a dashed orange line. Now shape your EQ and watch the live yellow curve move against the orange "before" trace so you can see exactly how much body, presence, or air you added or removed.
4. **Hunting down a harsh ringing resonance.** On a bright synth, snare, or vocal track, load **Mix > Full range** and watch the bottom **Harmonic ruler** while playing: any narrow frequency that rings on longer than the rest of the sound lights up **red** with `rings` and its exact note name (and you can **Alt+click** or **Alt+drag** over it in the web engine to isolate it by ear). Notch that exact frequency in [Pro EQ](pro-eq.md) or let [Resonance Suppressor](resonance-suppressor.md) smooth it dynamically.

## If it does not look as expected
- **The bass looks blurry and blocky, or `MKR1` jumps between wide frequencies:** raise **FFT** in the toolbar to **`16384`** or **`32768 fine`** (or pick **Focus > Sub and kick**). Higher FFT sizes give much finer frequency resolution below `200 Hz`.
- **The whole curve looks flat or invisible after dragging `Top` and `Floor`:** make sure **Top** stays higher than **Floor** (for example `Top −6 dB` and `Floor −96 dB`). Dragging **Top** down below **Floor** squashes the vertical display range to zero.
- **The orange `Hold ref` trace no longer lines up after I changed Slope, Low, or High:** **Hold ref** snapshots the curve as currently drawn (with the slope and frequency range active at that moment). Set your **Slope**, **Low**, and **High** first, then click **Hold ref** again for an apples-to-apples comparison.
- **Touching the `High` knob on a Focus low-end preset jumps the view out to `2.0 kHz`:** the **High** knob's range starts at `2.0 kHz`, whereas the **Sub and kick**, **Bass range**, and **Psytrance low end** presets zoom below that (`300–800 Hz`). Re-select the preset in the **Preset** menu to snap back to its zoomed low-end range.
- **The curve looks brighter/louder in the highs than I hear (or too bass-heavy):** check **Slope** (`TILT` in the bottom-left readout). `0.0 dB/oct` shows raw unweighted energy (music naturally slopes downward from left to right); `3.0` to `4.5 dB/oct` tilts the display so balanced music reads roughly flat.
- **I do not see the piano Harmonic ruler at the bottom:** check **Settings > Display > Analysis > Harmonic ruler under spectrum views**, and make sure playback is active (the ruler only draws when live audio is flowing into a full- or mid-size spectrum view).
