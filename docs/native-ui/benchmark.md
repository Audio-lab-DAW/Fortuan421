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
  `--hz N` steps the frames as a display of N Hz does (60).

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
