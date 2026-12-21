# Fortuan Native: the app frame (task NUI, stage 14)

Code: `native/app/frame/`, checks: `native/app/tests/frame_test.cpp` (target `fortuan_native_frame_test`, ctest `frame`, CI step in native-ui.yml).
One object, `frame::AppFrame` (frame.h), is owned by `AppCore`. It owns no loop or timer: a zero-size `ClockView` in the window root takes
wakes from the window's frame clock (settings are saved 0.5 s after the last change; benchmark steps tick on display frames).

| Piece | File | What it does |
|---|---|---|
| JSON | json.h/.cpp | small value type for the app's own files (settings, session, update feed) |
| Files | store.h/.cpp | `Prefs` (settings.json, only changes are stored, observers, damaged file moved to .bad), `Session` (last project, recent list, view state by key), `CrashGuard` (running.lock, 3 crashes in a row = safe mode, crash-notes.txt) |
| Commands | commands.h/.cpp | ONE `Registry` (id, title, group, shortcut, enabled, checked). Menus (`menuFor`), the palette (Cmd/Ctrl+K, fuzzy), shortcuts (`install`) and later Push/assistant all run these. Ids match the page's xtCommands ids |
| Settings | settings_schema.cpp, settings.cpp | 10 tabs as DATA (`settingsSchema()`), window built from it, search across tabs, ↺ per row, "What is changed". A stage adds a row, reads `Prefs::get(id)` |
| Windows | panels.cpp | undo history pop-up (`HistoryModel`), Time Machine (`TimeMachine` store + slider window), start screen (five empty templates + recent), About (feature list) |
| Notices | notices.h/.cpp | gate in front of `Window::notify` (show / once / quiet / loud, "all / important / off"), bell list of 100, screen-reader announce hook; `accessTree()` = what a VoiceOver / UI Automation bridge walks |
| Updater | updater.h/.cpp | logic of desktop/native-update.js: feed names tried in order, manifest per platform (`macx64`, `win` blocks), size + sha256 check, quiet save before install; window "New update available". Network + install are injected (`UpdateIO`) |
| Performance | perf.h/.cpp | `PerfRecorder` sees every presented frame; report text/JSON; `Benchmark` runs scripted steps on the frame clock, one segment per step |

## Start-up order (AppCore -> AppFrame)
`begin()` (crash check, load settings + session, apply theme and Interface size) in the constructor; `showStartup()` on the first drawn frame:
crash offer (safe mode / start normally) -> else reopen the last project (Settings > General) -> else the start screen. Tests pass `startup=false`.

## What the other stages plug in
- Song layer (stage 2/6): set `openProject`, `newProject`, `snapshotProject`, `restoreProject`, `history` on the frame. Time Machine snapshots are bytes.
- Screens: add commands to `frame().cmds`, settings rows to the schema, view state to `session.extra["<key>"]`.
- Benchmark: set `benchmarkSteps` (steps = name, seconds, start/end actions). Report goes to `<settings>/benchmark-report.txt|json`.
- Engine lines in the performance report: set `engineLines`.

## Not done yet (honest list)
- The platform layers do not supply `UpdateIO` (HTTP fetch, download, installer launch), so Check for updates says "not available in this build". The feed name used is
  `fortuan-native-manifest.json` on the `fortuan-native-preview` release: nothing publishes it yet.
- Native menu bar is still `AppCore::menus()` (Command enum); the registry feeds in-app menus and the palette. Moving the bar to the registry needs a platform change.
- VoiceOver / UI Automation bridges are not written (the tree and the announce hook exist). Real VoiceOver needs the Mac layer.
- Settings rows for stages not built yet (Mixer, Export...) store values only. Splash art switches and the page's decided old looks are dropped on purpose.
- Safe mode only sets a flag (`safeMode()`) and skips the saved look; plug-ins (stage 13) read the flag.
- Interface-size change is instant (one zoom and relayout), not the page's slow path.
