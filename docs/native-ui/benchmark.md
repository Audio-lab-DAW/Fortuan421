# Fortuan Native benchmark B1 (task NBM, 21 Dec 2026)

One press runs the web app's Benchmark B1 in the native C++ app, so the numbers compare directly.

- **Run it:** View > Run Benchmark (B1), or the palette (Cmd/Ctrl+K, "benchmark"), or the Performance window's
  Run benchmark button. Light, Normal and Heavy run one after the other (about 1 min each while steps are missing).
  Command line: `"Fortuan Native" --bench light|normal|heavy|all [--bench-trace] [--bench-quit]`.
- **Songs:** `native/app/bench/b1/bench-B1-{light,normal,heavy}.421`, written (tools/native-app/make_bench_b1.py) by the web app itself (`bmkMake(size)` +
  `pfPack`, BMK.VER B1, web 1.786), so the content is the web's to the note. They ship in the app
  (Mac `Contents/Resources/bench`, Windows `bench\` next to the exe). Remake them when BMK.VER changes.
- **Steps:** the web's BMK.STEPS in order and length. Ported now: Play (20 s), Scroll and zoom (10 s), Back in front/Stop/idle
  (10 s), plus the native-only Mute/solo clicks. The rest are listed as "not in the native app yet" and skipped without
  waiting. A stage adds its step with `app.bench().port("mixer", {start, each, end})` (keys: mixer, nodes, devices, warp,
  track, push, behind, min).
- **Per step:** frames presented, copy = frames where only the playhead or another line moved, same = display frames where nothing
  changed and nothing was presented (task SPB), fps ((frames + same) / wall s),
  frame interval p50/p95/p99, frames > 33 ms, UI thread ms p50/p95/p99, GPU ms avg/p95, redrawn share, process CPU in
  cores, 421Thalamus render load avg/worst (from `thal::status()` at step edges, never per frame), overloads, memory MB.
- **Report:** `~/Downloads/Fortuan performance reports/Fortuan native bench B1 <version> <size> <stamp>.txt` + `.json`;
  header with machine, display Hz, window size and scale, backend, engine device. The last report goes to the clipboard.
  Since 23 Dec 2026: `<version>` is the version Fortuan shows (1.835, not the program's inner 0.1.0), the live preview adds
  its commit (`Host::buildLabel`), and a `screen:` line says what was on the screen (look, Mixer, devices panel, button
  light, textures, interface size).
- **Where the UI time went** (table, per step, ms per frame): ticks (animations, meters, timers), layout, paint, present
  (the rest of the UI thread's frame: flush, submit, the display), and of that the wait for the display's next picture
  (`FrameTiming::waitMs`, Mac `nextDrawable`; '-' elsewhere), plus how often the whole window was laid out and the whole
  song went to the engine. **Longest frames**: up to 8 per step with the same parts, the redrawn share, the number of
  areas and the biggest area's place and size (`DrawStats::dirtyBig`). A long frame with little UI time was not held up
  by the app's own drawing. **What was redrawn most**: the frames of a step grouped by their biggest redrawn area (to 8
  points), up to 6 groups, the one that took the most UI time in all first, with the area's share of the window and the
  paint and UI time per such frame: an area that is redrawn far too often shows here even when no frame is long.
  JSON: `uiTicks`, `uiLayout`, `uiPaint`, `uiPresent`, `uiWait`, `layouts`, `songsSent`, `longest`, `redrawnMost`.
- **Scroll and zoom goes by the clock** (23 Dec 2026): 0.6 beats and 6 points per 1/60 s. Before it went by the frame, so a
  240 Hz display scrolled four times as far as a 60 Hz one. Scroll rows from before that day are not comparable in distance.
  Side-by-side table vs the newest web report of the same size (look Full) in that folder, else the built-in Mac mini
  1.761 numbers (those web runs had the Chromium trace on).
- **Tracing (Mac):** os_signpost, subsystem `com.fortuan.421.native`, Points of Interest: one "Bench step" interval per
  step, a "Frame" event per frame and "Long frame" over 33 ms (free unless Instruments records). "Run Benchmark with
  Instruments Trace" also starts `xcrun xctrace record --template 'Time Profiler'` (needs Xcode) and saves the `.trace`
  beside the report.
- **Check:** `build/fortuan_native_bench_test --out DIR --size all --scale 0.05` (test clock, CI step on Linux).
- **Idle:** stopped and unchanged, the app presents no frames (bench test checks it after the run). During the idle
  step itself the run's own wake for the step end keeps the frame clock going (the platform has no timers), so those
  frames are counted as 'same' (not presented); the idle row's frames are the ones with changes.
- Measured on Linux without a window: `fortuan_native_bench_test --size normal --scale 0.2 --engine 1` runs the real engine on the null
  device at 60 frames a second of wall time; `FN_LOOKAHEAD_MS=0` gives the numbers without look-ahead.
- `fortuan_native_bench_test` options for looking closer: `--slow MS` prints every frame of at least MS with its parts,
  `--shot SEC` writes a picture of the window at that time, `--width` / `--height` set the window (the Mac mini's is 1768 x 1064),
  `--hz N` steps the frames as a display of N Hz does (60), `--zoom 1.85` sets the interface size, `--hud 1` runs with
  the frame-rate read-out on. **The Mac mini's window of 24 Dec 2026** is `--width 3722 --height 2054 --zoom 1.85 --hz 240`
  (the report prints it as 2012x1110 pt at interface size 185 %): run a report from the Mac like that before reading it,
  a size that is no whole number of pixels shows faults a 100 % window never has.
- **Since 24 Dec 2026** the report also says: `frame-rate read-out on` in the `screen:` line; under every group of
  "What was redrawn most" an `asked by:` line with the parts of the window that asked for a redraw in those frames and
  in how many (`Window::onInvalid`, a part without a name goes by "in <the named part around it>", or by its place and size in the window when nothing
  around it has a name either; a name counts once per frame; JSON `askedBy`); and
  in the longest frames `busy before`: the UI thread's own CPU time between the frame before and this one
  (`B1Runner::frameBegins`, `threadCpuMs`). A long frame with little UI time and little `busy before` was held up
  outside Fortuan, by the display or by other work on the computer.
- **The GPU backend on Linux** (`cmake -DFN_BENCH_GL=ON`, then `--gpu 1`): the bench test draws with Skia's GPU backend
  (Ganesh on OpenGL over EGL without a display; Mesa's llvmpipe computes the pixels). The Mac draws with the same
  backend on Metal, so `paint` here is the same work as `paint` there: recording the drawing, and turning paths into
  masks. That part cannot be seen in CPU raster, where a path and a rectangle cost about the same. What it does not
  measure is the GPU's own time and the flush (llvmpipe is a CPU). With `--engine 1` the sound runs too. It is off in
  CI (it needs libEGL and Mesa).

## What the first Mac mini run found (1.833, 23 Dec 2026)

Light and Normal ran at 226 to 231 frames a second while playing. Heavy (64 tracks): 142, with 93 frames over 33 ms.
Fixed after it (branch bench-1833-fixes), each with its rule:

- **Scrolling laid out the whole window every frame** (`ArrangeScreen::viewChanged` > `ArrHeaders::placeMeters` >
  `relayout()`). Rule: a child that follows a scroll is placed with `View::placeNow` (its frame at once, Yoga gets the
  same numbers); `relayout()` is for a size that really changes. `DrawStats::layouts` counts them, arrange_test holds it at 0.
- **A Mute or Solo click built the whole song for the engine and drew the whole arrangement** (17 to 29 ms + 35 to 50 ms
  in the Linux check with 64 tracks). Now `ArrangeScreen::sendLevels` sends the tracks' levels as live values
  (`Song::liveVols`, the scene's own law in `Song::audible`), `Song::onlyFlags` sets the flags without `rebuild()`, the
  lane list goes again only when a changed track has a volume lane, and only the track's rows are redrawn
  (`rowLookChanged`, whole rows: an area that cuts a shape draws its edge pixels a shade differently). About 1 ms + 6 ms now.
- **Reverbs held about 600 MB in Heavy**, built on the audio threads at the first sound. `cr::FftWork`
  (engine/core/convolver.h) shares one FFT frame per size among the stages of a reverb and keeps only half blocks per
  stage: a reverb takes less than half the memory and about a third less processor, bit for bit the same sound (36 seeded
  renders and the 604 files of fx_check against the old code). When it is built did not change (the random impulse
  depends on the order).
- **A 240 Hz display got about 137 pictures a second while playing** (Light: 2735 frames in 20 s) although nothing but
  the playhead moves more than 60 times a second: the levels (30/s on their own grid), the song wave (60/s), the
  spectrum (30/s), the numbers, the dock's pictures and the EQ curve each kept their own interval, so each fell on its
  own frame. `Window::beat(t)` is one beat for all of them: true for the first frame at least 1/60 s (less 2 ms) after
  the last beat, and each of those views asks it besides its own interval (`MeterView::take` waits for `nextBeat()`).
  On a 60 Hz display every frame is a beat, so nothing changes there. Linux check as a 240 Hz display with sound
  (`--hz 240 --engine 1`): the views that asked for a redraw between two beats went from thirteen to none (only the
  benchmark's own message is left), the pictures while playing from 92 to 67 a second on a machine that is too slow
  to keep up with 240 Hz; a display that keeps the rate gets 60 plus the playhead's own frames.
- Not explained from that report: Heavy's long frames while playing and standing still. 31 % of the window was redrawn
  per frame against 4 to 6 % in Light and Normal, in nearly every drawn frame, which is the size of the area under the
  floating panels together with the strip under them (0,664 1768x400 = 38 %). The Linux check with sound redraws that
  area twice a second while playing (the glass's rate for small changes), about 30 ms each on the CPU, and 7 % of the
  window on average. The longest-frames and redrawn-most lists above are there to name the area in the next run.

## What the second Mac mini run found (1.841, 24 Dec 2026)

Window 3722 x 2054 pixels at interface size 185 %, 240 Hz, the frame-rate read-out on. Against 1.833 (window 1768 x 1064 at
100 %, so the picture is 3.9 times as many pixels):

| step | 1.833 | 1.841 |
|---|---|---|
| Heavy, playing | 142 fps, 93 frames over 33 ms, 31 % redrawn | 199 fps, 8 over 33 ms, 4 % redrawn |
| Heavy, Mute and Solo clicks | 144 fps, 37 over 33 ms | 223 fps, 1 over 33 ms |
| Heavy, scroll and zoom | 65 fps | 75 fps |
| Normal, playing | 231 fps | 238 fps |
| Light, playing | 227 fps | 211 fps |
| Normal / Light, scroll and zoom | 147 / 208 fps | 130 / 87 fps (bigger window; Light has the run's first zoom, 34 long frames) |

Found in it, each checked on Linux as the Mac ran it (see the options above), and what was done:

- **No frame at rest ('same' 0 in every step, about 2200 copy-only frames in idle, 0.44 cores instead of 0.1).** The
  frame-rate read-out had every display frame presented (`presentNext` in `AppCore::prepare`). It asks for no frame any
  more: it is drawn with every frame that is presented anyway, and a frame nothing changed in counts as kept up with.
  Linux, idle with the read-out on: 238 of 241 frames were copies, as on the Mac.
- **The transport bar's middle gap went back and forth by one point for ever** at 185 % and some window widths
  (found on Linux at 3722 pixels; this Mac run was not in it): the islands' widths move by a pixel with the gap, the gap
  followed every half point. A window layout and a redraw of the bar in every frame, also at rest (3527 layouts in 3885
  frames, now 13). `BottomBar::leftOff`: the gap moves only when it is off by more than 1.5 points. Rule: a size that
  is fed back from the layout it changes needs a tolerance bigger than a pixel's rounding.
- **Heavy's long frames while playing redrew 93 to 100 % of the window in one area.** `Window::invalidateWin` made one
  bounding box of everything once more than 24 areas had changed in a frame, which is what happens after any hold-up
  with 64 tracks. Now the two areas whose box adds the least become one until the list fits. Linux, Heavy with sound
  on a machine that is always late: 22 % of the window per frame became 8 %. The hold-ups themselves (34 to 58 ms with
  6 to 12 ms of UI time) are not explained by this report: another task started a sound measurement on that Mac in the
  same minute. `busy before` will say next time.
- **The spectrum's two curves cost more than the rest of the bottom strip** (strip frames 2.2 to 3.1 ms of paint, the
  song wave alone 0.2). An antialiased stroked path through 577 points is turned into a mask on the UI thread in every
  frame. `ui::polyline` (arrange/polyline.h) draws the line as a band of triangles with soft edges in one draw:
  4.8 ms became 0.4 ms per frame on the GPU backend on Linux. **Pro EQ's picture** the same (its spectrum, band curves
  and sum curve with their shapes: `ui::areaUnder` for a shape between a curve and a level line): 4.7 ms became 0.5.
  Rule: in a view that redraws while sound runs, a curve through many points is `ui::polyline` and the shape under it
  `ui::areaUnder`, never `drawPath` with antialiasing. The bench test compares both with the path they stand for.
- **The Mixer button asked for its whole area 30 times a second** for its two level lines, with the room over it for
  the sheet that peeks out. Now the two lines only.
- Not found here: in Heavy the frames of the bottom strip took the transport bar with them 18 times a second
  (areas from 8,952, 12 to 13 % of the window, 5.7 to 7.4 ms of UI time). On Linux the bar is not in those frames.
  The `asked by:` line is there to name the part in the next run.
- Scroll and zoom is a whole-window redraw per frame: 9.1 ms of paint in Heavy, 4.5 in Normal, plus 2.3 to 4.4 ms for
  the present. Light's 34 long frames are the first zoom of the run (presents of 85 to 98 ms: the GPU's first use of
  its programs). Not changed in this round.

## After Stop (26 Dec 2026)
Ilja: "when you're playing and then you pause, a lot of the visuals lag". No frame was late; the pictures got too little to
show. `fortuan_native_fluid_test` counts what each part of the window is given per quarter second, playing and after Stop.
- 421Thalamus went to four meter lines a second as soon as nothing sounded, while the analyser, the EQ graphs and the
  scrolling pictures went on for up to two seconds. It now keeps its 60 lines until two seconds of silence have passed
  in a standing song. The analyser after Stop: 4 -> 30 pictures a second, as while playing.
- What falls after Stop falls by the time that passed and moves 60 times a second (`MeterView::settling`, `gapNow()`).
- In the Mixer a level that still rang was multiplied by 0.6 after every line from the engine. It shows what is heard now.
- After the two seconds the empty lines push no more columns into the scrolling pictures: a standing window rests.
- "Every 30th of a second" must be asked with a little less than 1/30 (`gapNow()`): with exactly that, two frames of a
  60 Hz display often came a hair too early, and the levels moved 20 times a second while playing.
