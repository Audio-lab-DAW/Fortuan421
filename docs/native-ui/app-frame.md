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
| Windows | panels.cpp | undo history pop-up (`HistoryModel`), Time Machine (`TimeMachine` store + slider window), start screen (five empty templates + the recent songs as large pictures, `SongCard`, read one per frame through `AppFrame::songPicture`), About (feature list) |
| Notices | notices.h/.cpp | gate in front of `Window::notify` (show / once / quiet / loud, "all / important / off"), bell list of 100, screen-reader announce hook; `accessTree()` = what a VoiceOver / UI Automation bridge walks |
| Updater | updater.h/.cpp, update_install.h/.cpp | see "Updates inside the app" below |
| Performance | perf.h/.cpp | `PerfRecorder` sees every presented frame; report text/JSON; `Benchmark` runs scripted steps on the frame clock, one segment per step |


## The splash

"The cartouche wakes" (Ilja, 24 Dec 2026, his pick M1): a torch-lit wall of hieroglyphs with the logo in the middle, and
under it a dark band with "Fortuan", the version and "Starting Fortuan…" / "Ready" (`frame/splash.cpp`). It is the real
loading screen: the last song opens under it in steps, one a frame. The cartouche wakes in 2.6 s while that runs, or
within 0.75 s of being ready when the song opens faster; ready, the card stays one second and dives out. `frame/wall.h`
mixes three pictures of the wall (torch, cartouche, lit signs) in one shader. Another wall: replace the three pictures,
tools/native-app/splash-wall/README.md. The turning axolotl of the earlier splash stays on the Settings card.

## Updates inside the app (task IAU, 22 Dec 2026)
- **What is published:** `native-ui.yml` (job publish) adds `fortuan-native-manifest.json` to each release, made by `tools/native-app/make_manifest.py`:
  version, build, notes, and url, size and SHA-256 per platform. The app always reads it from `releases/latest/download/`. Keep stable: the two zip
  names, the `Fortuan Native` folder in the Windows zip, `--latest`, the bundle's program name.
- **The download page:** `.github/workflows/downloads.yml` runs after every published build and calls `tools/native-app/release_page.py`: the
  Linux files get short names (`Fortuan-Linux.AppImage`, `.deb`, `.rpm`), the title is `Fortuan <version>`, and the text is a table of
  the files that are there with this version's changes. It never touches the manifest or the two zips. A file added to a release by hand
  (`gh release upload`): run the script again and it gets its line. `docs/install.md` tells users how to answer Windows and macOS once.
- **When it looks:** after the start (once the splash is gone) and when the app comes to the front, at most every 4 hours, never while the song plays, records or runs the
  benchmark; no timer. Settings > General > Look for new versions by itself turns that off. By hand: Help > Check for Updates, or Settings. A copy
  without a build number (built by hand) never looks by itself; self-tests, benchmark runs and tests have no `Host::appPath()` and no updater at all.
- **What happens** (`core/app_update.cpp` connects `frame/updater.*`, `ai/net.h` and `frame/update_install.*`): Update now downloads into
  `<settings>/updates` on a worker, checks size and SHA-256, unpacks (Mac `ditto`, Windows `tar.exe`), checks the signature seal on the Mac, and
  starts the new program once with `--update-probe`: it must say the manifest's version and build. Then the window offers "Restart and update".
  Only that click closes the app, through the normal `app.quit`.
- **The swap:** when the app really closes, the NEW program is started from the unpacked folder with `--update-finish`. It waits until the old
  process is gone, copies the new files beside the old ones, renames them into place, and opens the app. Any failure puts the old files back and
  opens the old app. The next start tells the result once. On Windows only the package's own entries are replaced.
- **The window** (Ilja, 11 Dec 2026): boxes Installed, Newest and, apart, Last checked (`updates.checked`); short points of what is new; the size of the app
  (measured once on a worker when the window opens) and of the download in small print; the logo is `ui::drawFortuanLogo` (arrange/fortuan_logo.h), the one the whole app uses.
- **Going back:** Help > Revert to Older Version (or the same button in the update window) is a menu of the builds before this one: a line each, the
  picked one with what was new in it, and one button, "Revert to 1.845". It goes through the same download, checks and swap. The version left behind is not offered by itself again (`updates.skip`; versions from before this list only wait a day), by hand it is.
  When a new build is published, `tools/native-app/keep_older.py` moves the replaced one into the single pre-release "Older versions" (tag
  `older-versions`, the 30 newest, one build per version, from 1.811 on) and writes its list `older-versions.json`. Keep that tag: the publish job skips it.
- **One Fortuan** (Ilja, 24 Dec 2026: "I just want one single application"): an update or a revert replaces the app, no version is kept on the disk.
  At each start on a Mac `olderCopies()` looks in `/Applications` and the user's own Applications folder for other copies that are no newer, known by
  bundle id: the web-based apps before this one always, native copies when the running one stands in one of the two folders itself. They go to the
  Trash and a line says so. Never touched: a newer
  copy, one that is open, Fortuan Preview, anything outside those two folders. What a cut-off swap left (`.update-old`, `.update-new`) is deleted.
  On Windows, where the app is a folder the user puts anywhere, only those leftovers are cleaned.
- **Refused in plain words:** an app that macOS runs from a protected place (opened straight from the download), a folder it may not write in.
- **Not protected against:** the checksum comes from the same GitHub release as the zip, so it catches damage, not someone who controls the
  repository. A signing key would be the next step.
- Checks: `tests/update_test.cpp` (real processes; `--package <zip>` in the Windows and Mac jobs swaps the real package), `frame_test` (window, rules).

## Start-up order (AppCore -> AppFrame)
`begin()` (crash check, load settings + session, apply theme and Interface size) in the constructor; `showStartup()` on the first drawn frame:
crash offer (safe mode / start normally) -> else reopen the last project (Settings > General) -> else the start screen. Tests pass `startup=false`.

## What the other stages plug in
- Song layer (stage 2/6): set `openProject`, `newProject`, `snapshotProject`, `restoreProject`, `history` on the frame. Time Machine snapshots are bytes.
- Screens: add commands to `frame().cmds`, settings rows to the schema, view state to `session.extra["<key>"]`.
- Benchmark: set `benchmarkSteps` (steps = name, seconds, start/end actions). Report goes to `<settings>/benchmark-report.txt|json`.
- Engine lines in the performance report: set `engineLines`.

## Not done yet (honest list)
- Keys (native/app/ease/keys.cpp): every default key is one row of `kKeys` (command id, key, area); more keys of the same command are in `kSecond`. Never call `addShortcut` or test a letter in a view: add the command, then a row. The same key may only repeat in another area (arrange, notes); ease_test fails on a clash. Never take a key away that people know. The palette's finders (tracks, clips, sections, devices, samples, settings) live there too.
- Hints and areas (task W1-F): a view answers `hintAt(point)` for the hint line in the top bar (parts divided by " · "; "Shift: …", "Mod: …", "Alt: …" light up while held); the drawn screens do so in native/app/ease/hints.cpp, everything else falls back to its tooltip. Change the words there when a gesture changes. A control sets `cmd` to its command id: tooltip and hint then show the current key, so never write a key into `tip`. `hitPad` makes a small control easier to hit. A Button with a right-click menu draws a small corner mark by itself. `Window::areas` lists what F6 / Shift+F6 jumps between; nothing is drawn around the active one, nor around a focused button or window (Ilja, 23 Dec 2026: no blue boxes that show where you are working; a field you type in has a grey edge). None of this draws a frame while nothing changes.
- Native menu bar: `AppCore::menus()`, built from ONE list, `kBar` in `native/app/core/menu_bar.cpp`: File, Edit, Track, Clip, Transport, Mix, View, Window, Help, with submenus, the same on the Mac and on Windows (docs/menu-bar.md shows it, written by `fortuan_native_ease_test --menus`). A new item = one `item("Title", "command.id")` line in the menu where a musician would look for it; ticks come from the command's own state, keys from the registry (`menusNow()`). The Mac's menu bar takes a key before the app does, so an item added by id shows a Cmd key only when no other command uses that key.
- Numbers on device dials have one style, in one place: `ParamDef::format` (devices/catalog.cpp): a space before the unit, at most 3 digits, no decimals on counts and percents. Never format a dial's number yourself.
- Night, OLED care, Focus (core/comfort.*, Settings > Look): Night and the dimming are one colour filter on the frame's last copy to the screen (`Window::setVeil`), nothing is painted again. Waiting (ten minutes, the hours of the night) is one `Host::callLater`, no frames and no polling. New bright things that never move go through `ui::calmC()` while painting; a new flash looks at `ui::calmFlash`. `Host::reduceMotion` / `dimFlashing` are the computer's own switches (setting `look.systemMotion`).
- Empty places (`emptyLine()` in arrange/draw_util.h): one quiet line that says what to do first. It must be true: ease_test does what the line says.
- VoiceOver / UI Automation bridges are not written (the tree and the announce hook exist). Real VoiceOver needs the Mac layer.
- Every Settings row is read by the app (task WLP): most are applied in core/app_settings.cpp, and tests/settings_test.cpp fails for a row whose id no source file names. A save keeps the old file in `song backups`.
- **Unsaved work is never lost (Ilja, 14 Dec 2026), and closing asks (Ilja, 26 Dec 2026; core/song_keep.cpp, core/save_ask.cpp)**: before anything closes, the song's changes go to `<settings>/autosave/<name> ~<id>.421` with a small `.json` beside it (name, own file, when it was closed); so does autosave, on edits and when the app goes back, never while playing. Then ✕, "Close other tabs" and Quit ask one question for all songs with unsaved work: Cancel, Don't save, Save (a new song asks where; a cancelled file dialog or an error leaves everything open). Don't save only leaves the copy where it is: File > Unsaved songs lists it for 30 days, then it goes to the Trash. When its own file was saved again since then, or is open, it comes back as a song of its own ("(unsaved)"). No question for a restart, an update, a log-off or a kill: the next start brings every song back as it was, from `session.json` (open songs, kept files, play position, zoom, scroll, track). Settings > Project "Ask to save when closing" off = no question at all, everything comes back. Each open song has its own id, so two songs called Untitled do not meet. A save removes the song's kept file. When no copy can be written, a second question says so. A recording is put into a clip before the app closes. Check: `fortuan_native_settings_test --closing 1` (with random edits, closes and power cuts).
- Safe mode only sets a flag (`safeMode()`) and skips the saved look; plug-ins (stage 13) read the flag.
- Interface-size change is instant (one zoom and relayout), not the page's slow path.

## Task NGP (worker "settings"): the rest of the Settings rows and small windows
Code: `frame/settings_more.cpp` (rows as data, `addMoreSettings`, called at the end of the schema's `build()`), `frame/windows_more.{h,cpp}`
(windows + `installMore`, one call in `AppCore`). Checks: `tests/settings_test.cpp` (target `fortuan_native_settings_test`, ctest `settings`, CI
Linux + Windows): 183 rows, ids unique, every row round-trips through settings.json, search finds sample rows, Snap/Follow reach the arrangement,
the windows open (PNGs: keys, cpu-box, whats-new, settings-<tab>). Headless full redraw: keys 8 ms, CPU box 3 ms, What is new 9-10 ms, a Settings page 9-10 ms.

Rows added (same tab, label, options and default as the page's settings table): General › Start screen drawings (34); Look › Follow system
appearance, Also recolour the tracks; Audio › Switch to Recording when I arm (choice; replaces the draft toggle in Record and
MIDI), unplug choices = the page's three; Record and MIDI › Count-in and metronome (6), the Capture rows of the Capture window (midiwin/) get the page's labels (replace the draft Count-in number and
Metronome while recording); Mixer › Channels (5), Each channel shows (10), Master shows (4) (the draft 3-step Strip width became the page's slider);
Arrange › Zoom and scroll (7), Snap values = the arrangement's; Project › File (6); Export › Preset, File name, Loudness target, True-peak ceiling,
Range, Tail, Fixed seed + seed, Stems by group, Dither and Normalize as the page's choices, the page's rates; Performance › Automatic, Latency,
Pictures at normal resolution, Note cache, Sleeping tracks, Extra light parts (9), the page's Frame limit choices; Developer › Keyboard shortcuts,
What is new, CPU and frame box (Action rows, so search finds the windows).

Wired to code on main: Theme, Interface size, HUD, Notifications, start screen / session restore (stage 14), and now Arrange › Snap and Follow
the playhead (`MoreHooks` -> `ArrangeScreen::snap/follow`; the top bar's Snap/Follow buttons do not repaint their caption from the setting:
`ArrangeScreen` has no setter yet, stage 7 can add one). Frame limit is stored only: capping in `needsFrame` would stop the Mac/Windows frame
clock (they stop when it returns false), so it needs a platform hook. Every other new row only stores its value (Mixer stage 8, Export stage 16,
recording/capture stage 10/12, zoom keys stage 7, Light-mode parts and Latency once the materials/engine read them, Look follow-system once the
platform reports light/dark).

Left out: Export "Pick a folder first when the browser allows it" (browser only); scan noise rows ("saves", Audio slider "C");
Shortcuts tab's per-key editor (not in the parity rows; the keys window lists the Registry's keys read-only).

Windows: Keyboard shortcuts (since 25 Dec 2026 the page Settings > Shortcuts, `help.shortcuts` opens it there), CPU and frame box (#cpuPop: fps, UI ms median/95 %, load = UI ms / display frame, dropped frames of the last 5 s, latency from the
buffer setting, engine lines; one wake a second; `view.cpu`), What is new (#uywM: desktop/update-notes.txt compiled in as
`notes/update-notes.txt`, newest first, Copy; `help.whatsNew`). Toast (#toast) and notifications were already there (notices.cpp).
Not done: Grid (#gridWin) is the Grid instrument's big module editor (stage 9 devices, not a frame window); Fit to headroom (#fhWin) needs an
offline render of the song and of each track (stage 15/16); #tmStyle is only the page's `<style>` element of the Time Machine (nothing to port);
Lessons (#lmg, #lmgO) and Workshop (#xtWs) are too big for this task.

Parity ids covered: `window:ovKeys`, `window:cpuPop`, `window:uywM`, `window:toast` (already), and these setting rows (`setting:<Tab>/<label>`):
- `setting:Look/` (4): 75%200% · Also recolour the tracks in this project · Follow system appearance
- `setting:Arrange/` (7): Clip width · Invert direction · Sideways · Track height · Trackpad pinch zooms · Zoom · Zoom speed
- `setting:Mixer/` (20): Cables · Channel number · dB scale · Effect slots · Fader height · Group colour band · Highest peak · Keep the master in view · Loudness and peak · Loudness target · Master strip width · Mute, solo, record · Pan · Pan control · Picture · Sends · Stereo correlation · Strip width · True peak · Volume number
- `setting:Audio/` (10): A new device starts at 20 % of Fortuan's level · Check the output device (warns about Bluetooth, eqMac and ca · Fade in over 1.5 s for a new or returning device · Input device · Mono check: sum left and right to hear the mix in mono · Output device · Safety limiter on the master: catches sudden loud peaks befo · Swap left and right channels · Switch to Recording when I arm · When the listening device is unplugged
- `setting:General/` (40): Ask before closing a project with unsaved changes · Dipole field, aurora · Dipole field, density · Dipole field, energy · Dipole field, radiation belt · Drum head · Drum head, first version · Fortuan G1: circles and spokes · Fortuan G2: lowered circles and spokes · Fortuan G3: fading circles · Fortuan G4: octave circles · Fortuan G5: lowered circles · Fortuan G6: moon markers · Fortuan splash W1: moons bend the circles · Fortuan splash W2: a wave on the circles · Gibbs effect · Gravitational wave · Harmonic stack · Hydrogen atom · Hydrogen atom, first version · Light wave · Lissajous figure · Lorenz attractor · Mach cone · Mandelbrot zoom · Moons in resonance · Notifications · Phase flow · Plucked string · Plucked string, first version · Poincaré section · Rose curves · Show the Fortuan splash screen at start · Show the guided tour button (?) in the top bar · Show the start screen at start-up · Show tooltips with short explanations when hovering · Time and frequency · TRAPPIST-1 · Wave interference · Winding a wave
- `setting:Performance/` (18): 30 screen updates a secondEven frames instead of uneven ones · Automatic · Device displays 15 a secondWhile playing; full speed while y · Extra light · Fewer stereoscopesSelected track and master only, 15 a secon · Frame limit · Frame-rate read-out on screen · Half resolutionOn a Retina Mac: 4 times fewer pixels. From t · Latency · LatencyCPU savingBalancedLessMiddleMost · Lighter MixerOther strips 15 a second while playing; selecte · Lightest lookNo glass, shadows, lights or animations. · Map strip 15 a secondSpectrum, levels and the Map wave above · No decorative extrasThe same extras Live mode leaves out. · No leftover lightsThe light layers that Lightest leaves stan · Pictures at normal resolutionCanvases draw 4 times fewer pix · Track meters 15 a secondThe selected track keeps every frame · Visualizer 10 a second
- `setting:Export/` (15): Bit depth · Dither · File name · Fixed seed · Loudness target · Normalize · Preset · Range · Safety limiter on the export (true peak: catches peaks above · Sample rate · Stems by group: a group, its tracks and their share of the r · Tail (reverb and delay ring-out) · True-peak ceiling · 🎲 Fixed seed · 🎲 Fixed seedNew seedSame project + same seed = the same soun
- `setting:Project/` (7): Also save the song file itself every 10 minutes (off: autosa · Every · Keep the backups of earlier saves in the app's folder (off:  · Samples from files · Save a picture of the song (title, BPM, key, length, tracks) · Save the undo history and the Time Machine's versions in the · Undo steps kept in the file
- `setting:Record and MIDI/` (11): A phrase ends after a silence of · Click during the count-in · Click while recording · Click while the song plays · Count-in before playing and recording · Count-in length · Look back at most · Metronome on · Place it · Quantize the capture · Sound buffer keeps

## Song files: tabs, templates, windows (task W1-A)

- Undo history in the file: `history/index.json` in the web app's format (`model/pf421.h`: `History`, `readHistory`, `pack`). Every save writes the last undo and redo steps (Settings > Project, 40), nearest first until 15 % of the song's audio (32 to 256 MB) is used; a step is a list of `obj/` pieces, shared with the song's own. `Song::open` puts them back with `Store::restoreSteps` (states only, no operations). Pieces that nothing names are left out of the next save. Templates get no history. 
- Time Machine versions in the file (`core/song_versions.cpp`, `readVersions`, `readVersion`, `pack`): the same index holds the song's versions (ids `nv-...`; the web app's own ids stay; `sr` = stars). A save writes the whole list of the Time Machine: names, hearts and stars always, then the daily ones, then the newest while there is room. Opening a song puts the file's versions into the list (`TimeMachine::takeIn`, matched by id); their data stays in the file (`Snapshot::away`, read through `fetch`). Versions of the web app are never thinned out (`earlier`). With the Time Machine off, the file keeps the versions it has; with `project.undoInFile` off, they move to the settings folder.
- `native/app/core/song_tabs.cpp`: up to seven songs in tabs; a waiting tab keeps its song (undo, view, play position). Its right-click menu is the web app's, entry for entry. Closing a tab with unsaved work asks (`core/save_ask.cpp`); what is not saved is kept (+ > Unsaved songs).
- `core/song_windows.cpp`: New project (`project.new`) and Song info (`project.songInfo`). The cover is `info.coverId` (SHA-256) and the file part `cover/cover.jpg|png`.
- `core/templates.{h,cpp}`: the five built-in templates (the web app's layouts: groups, returns, sends, master chain). Your own are whole songs in `<settings>/templates/<name>.421` (`project.saveTemplate`: everything, or tracks, devices and mixer).
- Every sound is always inside the .421, so there are no linked samples: "Collect all samples" saves and says so; "Find missing samples" asks for the files of clips whose sound is gone.
- Settings > Project: `project.saveFile` (the file itself every 10 minutes), `project.backupsInApp`, `project.pictures`, `project.pngNext`. Settings > Export: own presets in the pref `export.own`.
## The pointer's shape

A view sets `cursor` (one shape for all of it) or overrides `cursorAt(point, modifiers)`; `Cursor::None` leaves it to the view above, an arrow at the end. The drawn screens answer in `ease/cursors.cpp`. The window asks when the pointer or a modifier key changes and calls `Host::setCursor` only when the shape changes. Pencil, fade curve and scissors are our own pictures (`cursorPicture`).
