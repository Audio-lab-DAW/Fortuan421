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
