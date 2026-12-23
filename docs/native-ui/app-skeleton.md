# Fortuan Native, stage 3: app skeleton, platform layer, Skia

What exists after stage 3 (task NUI3) and how the later stages plug into it. Plan and rules: docs/native-ui/README.md.

## Layout (native/app/)

| Part | Files | What it does |
| --- | --- | --- |
| Skia pin | `skia.lock`, `cmake/Skia.cmake`, `tools/native-app/fetch_skia.sh` | Prebuilt Skia m144 (JetBrains skia-pack, BSD-3) per platform, sha256-checked, cached in CI. Never vendored. |
| Contract | `platform/platform.h` | Events (pointer, scroll with phases, pinch, key, text with input-method composing), menu model, `Host` services (frame request, clipboard, open dialog, full screen, settings folder, fonts, backend, display Hz). |
| Core | `core/app_core.*`, `core/hud.*`, `core/test_scene.*`, `core/text.*` | Platform-free app: draws one frame into the window's single canvas when `needsFrame()` says something changed; the perf HUD; the test scene; text (Skia paragraph + HarfBuzz + ICU, system fonts until stage 4). |
| Mac | `platform/mac/main_mac.mm`, `Info.plist.in` | Cocoa window, one `CAMetalLayer`, Ganesh Metal, `CADisplayLink` (macOS 14+, ProMotion up to 120 Hz; `CVDisplayLink` on 12-13), paused when idle; NSTextInputClient; menu bar; full screen; drag and drop; open panel; clipboard. Bundle id `com.fortuan.421.native`, settings `~/Library/Application Support/Fortuan Native`. Universal app (arm64 + x86_64). |
| Windows | `platform/win/main_win.cpp`, `app.rc`, `app.manifest` | Win32 window, one flip-model DXGI swap chain (3 buffers, max latency 1), Ganesh Direct3D 12 (WARP when no GPU), the swap chain's waitable object is the frame clock, `WaitMessage` when idle; per-monitor DPI v2; WM_CHAR + IME composition; Ctrl + wheel and WM_GESTURE pinch; menu bar; F11 borderless full screen; WM_DROPFILES; settings `%APPDATA%\Fortuan Native`. |
| Headless | `platform/headless/main_headless.cpp` | CPU raster into one surface, scripted input, PNGs + `summary.json` + `checks.txt`; exit code = checks. |
| GPU check | `platform/gpu_selftest.*` | `"Fortuan Native" --selftest <dir>`: 240 frames into one offscreen GPU surface, UI ms and GPU ms, PNG. `--selftest-window <dir>`: real window for 4 s, writes fps. |

### The window has no title bar (Ilja, 23 Dec 2026)

- The song tabs' row is the top of the window. Mac: the system's own close, minimize and zoom buttons stand left of the first tab; in full screen the tabs go to the left edge. Windows: its three buttons at the right, and the menu bar behind ≡, Alt or F10. `core/window_top.cpp` places them, the platform files say how much room they take (`Host::windowTop()`).
- Empty places in the row move the window (`View::movesWindow`); a double-click there does what the system is set to. Tabs and buttons never move it.
- The first start opens at 85 % of the screen's free area, later ones as the window was left: size, place, display, full screen (`platform/window_place.*`, `window-place.json` in the settings folder). Settings > General > Always start in full screen is off by default.
- Test: `fortuan_native_windowtop_test --out DIR` (also draws the pictures).

## Rules the later stages keep

- One GPU surface and one frame clock per window. Nothing else may draw, own a timer or own a canvas: the view tree of
  stage 4 replaces `TestScene` inside `AppCore::draw`, and dirty areas replace the whole-frame redraw.
- No frame is drawn when nothing changed: `needsFrame()` false stops the display link (Mac) or the loop waits for messages
  (Windows). The headless check proves it ("paused and unchanged: no frame is drawn").
- Everything in the core is in points; the platform passes pixels per point.
- GPU time comes from Skia's GPU stats (`GpuStatsFlags::kElapsedTime`) when the backend reports it; the HUD shows "-" otherwise.

## Build and run

    SK=$(tools/native-app/fetch_skia.sh linux-Release-x64 ~/skia)       # or macos-Release-arm64 / -x64, windows-Release-x64
    cmake -S native/app -B build-app -DSKIA_DIR="$SK" && cmake --build build-app
    build-app/fortuan_native_headless --out out                         # Linux / any platform
    tools/native-app/build_mac.sh ~/skia out                             # Mac: out/Fortuan Native.app (universal)

In the app (stage 4: the widget gallery, docs/native-ui/ui-toolkit.md): Cmd/Ctrl+Shift+H HUD, Cmd/Ctrl+2 shape test
(Cmd/Ctrl+P pause, Cmd/Ctrl+Shift+= / - shapes +/- 1,000), Cmd/Ctrl+= / - / 0 interface size, Cmd/Ctrl+Shift+F full screen.

## Working without a full native build

Three ways to see a change quickly, all in `tools/native-app/dev.sh` (downloads go to `~/.cache/fortuan-native`):

- `tools/native-app/dev.sh`: the native app. Builds incrementally (Ninja), starts it, and on every save under
  `native/app/` rebuilds and restarts it (a failed build keeps the running app). On the Mac mini this is the main loop;
  a Remote Control session can run it too. Needs Xcode command line tools and `brew install cmake ninja` (fswatch optional).
- `tools/native-app/dev.sh web`: the same C++ code built with Emscripten 4.0.10 to WebAssembly, Skia on WebGL 2, served on
  http://localhost:8766/. After each save it rebuilds and the open page reloads by itself. Fonts (Inter, JetBrains Mono)
  are bundled, since a page has no system fonts. Audio is not in the browser build yet.
- `tools/native-app/dev.sh preview`: no compiler at all. Downloads CI's browser build (`Fortuan-Native-web.zip` from
  `fortuan-native-preview`) and serves it on the same port.

Add `--once` to build once without watching. The browser build runs the same core code as the app, so what it shows is
what the app shows (frame rate differs: the browser draws through WebGL, the app through Metal / Direct3D).
CI job `web` builds it, runs the headless checks in Node and `tools/native-app/web_check.py` in Chrome.

## CI and the preview download

`.github/workflows/native-ui.yml`, separate from the Electron app's builds (native/app/ is excluded from native-app.yml,
native-ci.yml and tools/native-lab/shell_changed.js). Linux: headless checks. Windows: headless + Direct3D (WARP) + window.
Mac (hosted macos-15, or the Mac mini when started by hand with machine: own): both slices, headless, Metal, window.
On main it replaces the pre-release `fortuan-native-preview` (Mac universal zip, Windows zip, browser zip); its tag never matches
`native-app-<run>`, so the Electron app's updater ignores it.

## Not in stage 3

- Installer: zips only (the Mac app is ad hoc signed, not notarized: right-click > Open the first time).
- Real caret rectangles for the input-method candidate window (stage 4 text fields).
- Window position memory on Windows (Mac keeps it through the frame autosave name).
- Several windows: the code is per window, but only the main window is opened.
- Perf numbers on Ilja's machines: open the preview, read the HUD (fps, UI ms, GPU ms) and send a screenshot.
