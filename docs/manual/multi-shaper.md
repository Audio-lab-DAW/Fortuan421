# Multi Shaper: a plain-language guide

Multi Shaper lets you draw up to **four song-locked curves inside one device** — **Filter**, **Pan**, **Width**, and **Crush** — so a pad, synth, bass, drum bus, or riser can sweep, pan, widen, and bitcrush in tight lockstep with the bar lines of your track. Every curve has its own on/off switch: any curve you leave unticked uses no extra processing and leaves that part of the sound completely untouched, and with all four switches off the audio passes **bit-for-bit unchanged**. It has **zero latency**, runs in both **421Thalamus** and the **web engine** (including across tempo maps and exports), and lives under **Modulation** in the **Effects browser** (and under **More** in the Mixer's **＋ Add effect** grid).

*(Want to draw a song-locked volume / sidechain curve, with MIDI-note or audio-hit triggering and multiband splitting? Use [Volume Shaper](volume-shaper.md). Want a single drawn curve that can also run freely in Hz? Use [LFO Shaper](lfo-shaper.md). Want per-step Stutter, Reverse, Gate, and Crush chops on a 16-step grid? Use [Step FX](step-fx.md). Want a standalone filter or dedicated bitcrusher? Use [Filter](filter.md), [Auto Filter](auto-filter.md), or [Bitcrusher](bitcrusher.md).)*

(Source of every name, range, and default below: `FTMS`, `ND('ftms')`, `FXPRE.ftms`, `HND.ftms`, `ftMsP`, and `FTMS_WL` in `index.html`, plus `ftx::MultiShaper` in `native/engine/core/dev_ftseq.h` and `fx_defaults.h`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The five small signs beside the picture change the whole curve at once: **Invert**, **Reverse**, **Double** (twice in the same time), **Flat** (a line that leaves the sound as it is) and **Random**. A right-click on the picture lists the same by name. Each is one step to undo.
- They change the curve chosen under **Curve**; the other three stay.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. **Drop Multi Shaper onto a track or bus and pick a preset.** A newly added Multi Shaper starts on **Filter > Sweep up, 1 bar** (`Length: 1 bar`, `Curve: Filter`, **Filter** ticked, `Snap: 1/16`, `Smooth segments` on, `Depth: 100%`, `Smooth: 2 ms`, `Offset: 0%`, `Resonance: 0.8`), sweeping a warm low-pass filter open across every bar. Open **Preset** for **11 starting points** across **Filter**, **Pan and width**, **Crush**, and **Combined**.
2. **Layer up to four curves on the same display:**
   - Choose **Filter**, **Pan**, **Width**, or **Crush** in the **Curve** menu to bring its line to the front for editing, and tick the **Filter / Pan / Width / Crush** checkboxes next to it to choose which curves are actually heard.
   - **Foreground curve (bright solid colour + shaded fill):** shows the curve you are editing with **Depth** already factored in — **blue** for Filter (`80 Hz` to `20 kHz`), **yellow** for Pan (`Left` to `Right`), **purple** for Width (`Mono` to `200%`), and **orange** for Crush (`Clean` to `3 bit`). If you view a curve whose checkbox is unticked, it dims and the top caption notes **`(switched off)`** so you can draw it before turning it on.
   - **Background ghost lines:** any *other* ticked curves stay visible behind your active curve as thin translucent lines in their own colours, making it easy to line up a Width opening or a last-beat Crush hit with a Filter sweep.
   - **Gridlines and playhead:** vertical 16th-note subdivisions with brighter beat lines, horizontal quarter divisions (with the centre line highlighted — handy for Pan centre and `100%` stereo Width), and a live **white playhead line and dot** locked to the song's bar lines.
3. **Internal signal order:** audio flows through the ticked stages in this exact order: **Filter -> Crush -> Width -> Pan**. That way, filtering happens before bitcrushing (so crush grit stays crisp rather than muffled), and stereo width is shaped before final left/right panning.

Tips:
- **Draw first, switch on second:** switching the **Curve** menu only changes which curve you are editing — it does not turn that curve on automatically. Tick its checkbox (**Filter**, **Pan**, **Width**, or **Crush**) when you want to hear it.
- **Automate a whole multi-effect build with one knob:** because **Depth** pulls every ticked curve smoothly back toward its neutral position (`20 kHz` wide open for Filter, centre for Pan, `100%` stereo for Width, `Clean` for Crush), automating **Depth** from `0%` to `100%` brings in a combined Filter + Width + Crush build in one lane.
- **Keep kicks tight while widening drops:** load **Pan and width > Mono drop, every beat** on a synth bus or bass top layer to collapse the stereo image to `Mono` during the kick transient (`first 15%` of every beat) and pop straight back to full stereo between hits.

## Direct picture handles
- **White dots (`Point 1`, `Point 2`, …):** drag **up / down** to set the value (`0%` to `100%` of that curve's range) and **left / right** to move any inner point along the cycle (inner points stop at their neighbours so segments never cross, and snap horizontally according to **Snap**).
- **Linked edge dots (`Point 1` and the final point):** the first and last points stay pinned to the left and right edges, and dragging either edge dot up or down moves **both** edges to the same height so repeating loops wrap cleanly *(note: on asymmetric ramps like `Sweep up, 1 bar` or `Crush the last beat`, dragging either edge dot pulls the opposite edge to match — see Troubleshooting below if you want different start and end heights)*.
- **Small yellow dots (`Bend`):** appear halfway along every segment wider than `2%` of the cycle. Drag **up / down** (`−1.00` to `+1.00`) to curve a straight line into a fast concave swoop or a slow convex rise.

## What each control does, in sound terms

### Toolbar: Preset, Timing, Curve selector, Switches, and Curve tools
- **Preset**: 11 starting points across **Filter**, **Pan and width**, **Crush**, and **Combined**.
- **Length** (7 choices, default **`1 bar`**, menu): how long one full pass from left to right lasts, locked to the song's bar lines — **`1/16 note`**, **`1/8 note`**, **`1/4 note`**, **`1/2 note`**, **`1 bar`**, **`2 bars`**, or **`4 bars`**. All four curves share the same cycle length.
- **Curve** (4 choices, default **`Filter`**, menu): picks which of the four curves is in front for editing:
  - **Filter** (`80 Hz` at bottom to `20 kHz` at top, exponential sweep, neutral at top `100%`): `12 dB/oct` low-pass filter whose peak sharpness is set by the **Resonance** dial.
  - **Pan** (`Left` at bottom, centre at `50%`, `Right` at top): constant-power stereo panning that keeps perceived loudness steady as the sound moves left to right.
  - **Width** (`Mono` at bottom, normal `100%` stereo at `50%`, extra-wide `200%` at top): Mid/Side stereo width control (`0×` to `2×` side level).
  - **Crush** (`Clean` at bottom `0%` to harsh `3 bit` at top `100%`): combines bit-depth reduction (down from ~15-bit to ~2–3-bit staircase distortion) with sample-and-hold rate reduction (up to `25×` downsampling for metallic aliasing). At `0%`, the signal stays completely clean.
- **Filter / Pan / Width / Crush** (4 checkboxes, default **Filter** on): independently enable or bypass each processor. Leave unused curves unticked so they add zero colour and zero CPU load.
- **Snap** (3 choices, default **`1/16`**, menu): horizontal snapping when dragging inner points — **`1/16`** (16th notes of the song), **`1/32`** (32nd notes), or **`Off`** (free placement).
- **Smooth segments** (checkbox, default **on**; off on stepped presets): rounds every straight segment across all four curves into a smooth S-shaped cosine curve (before any yellow **Bend** is applied). Turn it **off** for razor-sharp square jumps like **Ping-pong, 1/4** or **Crush the last beat**.
- **Six curve-editing buttons** (affect only the currently selected **Curve**; each records a single Undo step):
  - **Add point**: inserts a new white point halfway across the widest horizontal gap without shifting the existing shape.
  - **Remove point**: removes the last inner point (down to a minimum of 2 points: start and end).
  - **Invert**: flips the current curve upside down (`100%` becomes `0%` and vice versa).
  - **Reverse**: mirrors the current curve left to right and reverses each segment's bend to match.
  - **Double**: squashes the current curve into the first half and repeats it in the second half to double its speed within the same **Length**. *(Works best on closed loops whose start and end are at the same height — see Troubleshooting for open ramps.)*
  - **Flat**: resets the current curve to its own **neutral** flat line (`20 kHz` wide open for Filter, centre for Pan, `100%` stereo for Width, `Clean` for Crush) so that curve leaves the sound unchanged.

### Side-rail dials (open by default; click Params / eye button to fold)
- **Depth** (`0 to 100%`, default `100%`, dial): scales every ticked curve simultaneously toward or away from its neutral value.
  - **`0%`**: all four curves rest at neutral (`20 kHz` open, centre pan, `100%` stereo, clean).
  - **`30 to 70%`**: subtler movement without redrawing any points.
  - **`100%`**: full drawn range on every ticked curve.
- **Smooth** (`0 to 50 ms`, default `2 ms`, dial): one-pole smoothing on all four curves' movement.
  - **`0 ms`**: instant raw steps (maximum snap; may click slightly on vertical jumps).
  - **`1 to 3 ms`**: default sweet spot — removes clicks on hard ping-pong pans and crush gates while keeping rhythm tight.
  - **`10 to 50 ms`**: softens sharp corners into liquid sweeps and gliding pans.
- **Offset** (`0 to 100%`, default `0%`, dial): shifts the playback phase of all four curves along the cycle without moving points (`25%` shifts by a quarter cycle, `50%` shifts by half a cycle — great for flipping a beat pump onto the offbeat or reversing which side hits first in a ping-pong pan).
- **Resonance** (`0.5 to 8.0`, default `0.8`, dial): sets the peak sharpness (`Q`) around the **Filter** curve's cutoff frequency (heard whenever **Filter** is ticked).
  - **`0.5 to 1.0`**: smooth, natural low-pass tone shaping.
  - **`1.5 to 3.0`**: pronounced synth bite and pumping club sweeps.
  - **`4.0 to 8.0`**: sharp, whistling acid resonance.

### Built-in presets (11)
- **Filter (4):** Sweep up, 1 bar *(initial preset)*, Sweep down, 1 bar, Pumping filter, 1/4 (`Resonance 2.0`), Slow rise, 2 bars (`Resonance 1.5`).
- **Pan and width (4):** Ping-pong, 1/4 (`Smooth segments` off), Auto pan, 1 bar, Open up, 2 bars, Mono drop, every beat.
- **Crush (2):** Crush the last beat (`Smooth segments` off), Stutter crush, 1/8 (`Smooth segments` off).
- **Combined (1):** Build, 2 bars: filter, width and crush.

## Four quick recipes (starting points)

1. **Two-bar drop build in one device.** Put Multi Shaper on your synth bus or main pad and load **Combined > Build, 2 bars: filter, width and crush**. The filter sweeps open across two bars, the stereo image widens from `100%` to `180%`, and bitcrush ramps in over the final 15% before the drop. Raise **Resonance** to `2.0` for extra tension, and automate **Depth** to `0%` on the downbeat of the drop so the track lands clean and wide.
2. **Pumping chord stab with alternating ping-pong pan.** Put Multi Shaper on a sustained pad or chord synth, load **Filter > Pumping filter, 1/4**, and raise **Resonance** to `2.2`. Switch **Curve** to **Pan**, tick **Pan**, and draw a gentle left-to-right alternation (or switch **Length** to `1/2 note` and put beat 1 on the left and beat 2 on the right). Pull **Smooth** to `6 ms` so the pan glides smoothly without clicking.
3. **Punchy bass & synth glue (mono on the kick, wide between kicks).** Put Multi Shaper on a stereo bass or lead group and load **Pan and width > Mono drop, every beat** (`1/4 note`). The first `15%` of every beat folds cleanly to mono right over the kick transient, then opens back to `100%` stereo. Want the gap between kicks even wider? Drag the rightmost inner point up to `65–75%` (`130–150%` width) and switch **Smooth** to `4 ms`.
4. **End-of-bar glitch turnaround on drums or vocals.** Drop Multi Shaper on a drum loop or vocal chop and load **Crush > Crush the last beat** (`1 bar`, `Smooth segments` off). Beats 1–3 stay 100% bit-clean; beat 4 snaps into gritty `70%` lo-fi crush. Switch **Curve** to **Filter**, tick **Filter**, and dip the filter down to `40%` on beat 4 too if you want a darker radio-style turnaround instead of bright aliasing.

## If it does not sound right
- **I cannot find Multi Shaper in the track's `＋ Add effect` menu:** open the **Effects browser** panel and look under **Modulation**, or open the Mixer's **＋ Add effect** grid under **More**.
- **I edited the Pan, Width, or Crush curve, but nothing changed in the audio:** check the four checkboxes in the toolbar (**Filter**, **Pan**, **Width**, **Crush**). Picking a curve in the **Curve** menu only displays it for editing — you must also tick its checkbox so the `(switched off)` tag disappears from the top caption. Also check that **Depth** is above `0%`.
- **I cannot drag an inner point freely when `Length` is `1/16 note`:** with `Length: 1/16 note` and `Snap: 1/16`, each 16th note spans the entire width of the display, so points snap straight to the left or right edge. Switch **Snap** to **`1/32`** or **`Off`** for fine placement on very short cycles.
- **Dragging the first or last dot moved the other side of my ramp:** `Point 1` and the final point are linked so loops wrap smoothly. If you want an asymmetric ramp (such as starting dark at `10%` and ending bright at `100%`), leave the outer edges where they are and add or drag an inner point close to the edge (like the built-in **Sweep up, 1 bar** preset does at `98%`).
- **Clicking `Double` left the second half flat:** **Double** works cleanly on closed loops whose start and end are at the same height (such as **Auto pan, 1 bar**). To double the speed of an open ramp like **Sweep up, 1 bar** or **Ping-pong, 1/4**, change **Length** one step shorter (for example `1 bar` -> `1/2 note`) instead.
- **The background ghost curves do not shrink when I turn `Depth` down:** only the foreground curve scales visually with **Depth** while ghost curves show their unscaled shapes; in the audio engine, **Depth** scales **all** ticked curves equally.
- **I hear clicks on sharp pan or crush jumps:** raise **Smooth** from `0 ms` to `2–5 ms` to round off instant transitions without blurring the rhythm.
