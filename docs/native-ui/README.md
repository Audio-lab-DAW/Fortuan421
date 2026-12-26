# Fortuan native app (task NUI): the plan in short

Ilja, 20 Dec 2026: move the whole DAW from the Electron page (index.html, 13.7 MB) to a native C++ app, analysed first, then built in
stages, and use the move to clean up the structure. Full plan (Claude Doc): https://claude.ai/artifact/MNAkynWLsL3gfggK4xRa9s.
Stage briefs: `/mnt/project-files/cpp-ui/stage-briefs.md` in the project (COMMON PART + one section per stage).

## Decisions

- Drawing: Skia (BSD-3), Ganesh GPU backend (Metal on Mac, Direct3D on Windows), CPU raster for headless tests on Linux. Prebuilt,
  pinned Skia cached in CI; Skia's sources are never vendored.
- One GPU surface and one frame clock per window (display refresh), retained view tree, only dirty areas redrawn, no frame when
  nothing changes.
- Own thin platform layer: Cocoa + CAMetalLayer + display link (Mac), Win32 + DXGI (Windows), headless (tests). SDL3 only as fallback.
- Layout Yoga (MIT); text Skia paragraph + HarfBuzz + ICU. No JUCE, no Qt, no embedded browser.
- Licence: Fortuan is GPL-3.0-or-later (PR 1025). Every new library must be GPLv3-compatible and gets a line in NOTICE.md.
- 421Thalamus becomes libthalamus, linked into the app; alengine (for Electron) keeps building from the same sources.
- The native app ("Fortuan Native" preview) lives in `native/app/`, installs beside the Electron app (own bundle id
  `com.fortuan.421.native`, own settings folder) and opens the same .421 files.
- The Electron app stays the daily app until [parity.md](parity.md) is ticked. A screen that is ported gets new work only in native.
- Clean-up rules: each feature rebuilt once as a module with one owner, no wrappers around other modules, no own loops/timers/canvases
  (docs/perf/cpu-rules.md carries over), decided A/B switches dropped (see the switch audit at the end of parity.md), only looks Ilja
  uses stay as Settings.
- Perf goals: display rate playing Heavy with the Mixer open on Apple Silicon, 60 fps on Ilja's 2017 Intel MacBook Pro; UI thread
  <= 4 ms per frame (Apple Silicon) / 8 ms (Intel); playhead, drags and scrolling never capped; meters/scopes 30/s in one instanced
  pass. Every PR that adds a screen reports these numbers. Anything drawn at a rate of its own (levels, waves, numbers,
  pictures that follow the sound) asks `Window::beat(t)` besides its own interval, so on a display faster than 60 Hz it all
  changes in the same frames (benchmark.md, "What the first Mac mini run found").
- Platforms: Mac arm64, Mac x64, Windows x64, from `.github/workflows/native-app.yml`.
- Every screen: a headless screenshot test (CPU raster) and, where it copies an Electron screen, a side-by-side picture.

## Stages

| # | Stage | After |
|---|---|---|
| 0 | Parity list and switch audit (this folder) | - |
| 1 | 421Thalamus as a library (libthalamus) | 0 |
| 2 | Song document and undo in C++ (.421 round trip) | 0 |
| 3 | App skeleton, platform layer, Skia | 0 |
| 4 | UI core toolkit (view tree, layout, input, text, widgets) | 3 |
| 5 | Shared materials: light engine, glass, textures, dials, meters | 4 |
| 6 | First milestone: transport + arrangement that plays | 1, 2, 4, 5 |
| 7 | Arrangement editing | 6 |
| 8 | Mixer | 5, 6 |
| 9 | Devices and browser drawer | 5, 6 |
| 10 | Piano roll and MIDI editing | 7 |
| 11 | Clips/Live view and loop dock | 7 |
| 12 | Controllers (MIDI, Push 1) | 6 |
| 13 | Plug-ins (VST3, ARA) | 9 |
| 14 | App frame (Settings, start screen, menus, updates, reports) | 4 |
| 15 | Analysis and AI | 9 |
| 16 | Files, export, switch-over | last |

## Files here

- [design-language.md](design-language.md): how the app looks (flat, uniform): the rules, Ilja's picks of 24 Dec 2026, which dial
  and slider stands where, and the theme Fortuan flat. Read it before changing how any part looks.
- [tempo-lineup.md](tempo-lineup.md): the tempo follows a recording, a second voice lined up with the lead (24 Dec 2026).
- [names-notes-screens.md](names-notes-screens.md): rename several, notes on tracks and clips, the screens on Alt+1 to 9, "do that again".
- [tutorials.md](tutorials.md): the ? menu, pointing at things and the 14 tutorials. Read before adding a tutorial.
- [tips.md](tips.md): the Tips window, which plays every shortcut on a small real Fortuan. A new gesture or shortcut gets a tip there.
- [parity.md](parity.md): the parity list, one checkbox per line, grouped by stage, then the switch audit. Each stage thread starts
  with its own section.
- [parity.json](parity.json): the same lines with ids, stage, area, source and `done`; switches with status and plan.
- [behaviours.tsv](behaviours.tsv): hand-written behaviour lines from the project memory notes (`stage, area, behaviour, note`).
- `stage_overrides.tsv` (optional): `<line id>\t<stage>` moves a line to another stage.
- [scan.json](scan.json): raw inventory from `tools/native-ui/parity_scan.py` (input of the build).

Rebuild after the page changes:

```
AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/parity_scan.py --runtime --out docs/native-ui/scan.json
python3 tools/native-ui/parity_build.py docs/native-ui/scan.json
```

The build keeps ticks (`done`) from the old parity.json. The runtime part needs python playwright and Chrome; without `--runtime` the
scan is static only (no Settings rows, devices, instruments; commands from docs/commands.md).

## What the scan reads

index.html: off switches (`UI.x` compared with false, with the comment beside them), windows (`fwin` windows, dialogs/sheets/modals,
named pop-ups, fixed overlays from the CSS), menus (labels per function that calls `openMenu`), controller profiles (`ctlProf`), the
About feature list (`AHF`). Headless page: commands with keys (`xtCommands`, `XT_CMD_EXTRA`), devices (`FXDEF` + groups), instruments
(`PRESETS` + groups), preset tables, every Settings tab/sub-page row, and which UI key each Settings switch flips. desktop/: modules,
ipc channels, the Mac menu bar. native/: 421Thalamus commands. docs/ids-devices.txt: device control ids.

Known gaps: menus built from data outside `openMenu` callers, canvas-drawn controls with no DOM (device pictures, Push LCD) and
behaviours that only live in code are covered by the memory-note lines and by each stage thread reading its notes; add missing lines
to behaviours.tsv.

## Fortuan Preview (live preview on Ilja's Mac mini, 22 Dec 2026)

`tools/native-app/preview_mac.sh` builds "Fortuan Preview.app" (cmake `-DFN_PREVIEW=ON`) into `~/Applications`: a real window beside
the installed Fortuan, with its own bundle id (`com.fortuan.421.preview`), settings folder and key store, and no updater. Its title
shows the version, the commit and the commit's time.

- While it is open, it starts the script's `follow` mode. It follows the newest work: the highest `joint-N` branch while N is ahead of the
  version in main (`native/app/res/daw-version.txt`), else main. Every new commit that changes the app is built in the background and the
  preview closes and opens again with it. A new joint branch must hold the last one's commits, or they go away from the preview. Closing the preview stops everything; nothing runs at login.
- It waits while a release build (the GitHub runner) works on this Mac, builds slowly while a music app is at work, and does not restart while it
  plays or records. A build that fails, or a version that does not stay open, leaves the last working preview.
- It never closes under the user's hands: a finished new version waits until the preview has not been touched for two minutes (the script
  looks at the front app, the app itself at its own windows). Newer commits are built meanwhile, and the last one opens.
- With less than 1.5 GB free on the disk it does not build (the Mac's memory swaps to the disk). When macOS has frozen the preview because
  memory ran out, the script wakes it so that it can close for the new version.
- Own checkout and build: `~/.cache/fortuan-native/preview` (log `preview.log`, last build `last-build.txt`). Not a work folder: the
  checkout is reset to the followed branch. The app runs its own copy of the script (`preview_mac.sh` there); only a branch whose script has
  a higher `REV` replaces it, so raise `REV` with every change.
- Versions are in the generated `fn_version.h`, not in compiler flags, so a new version number does not recompile the whole app.
