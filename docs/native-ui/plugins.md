# Fortuan Native: VST3 plug-ins (task NUI stage 13)

421Thalamus hosts the plug-ins (native/engine/plug/, built with the VST 3 SDK) and is linked into the app, so the
plug-ins run in the app's own process. The app side is native/app/plugins/ (one module, one owner).

## How it fits together
- Threads: the app's main thread is the plug-ins' UI thread (`thal::attachWindows()` -> `plugUiAttach()`; Mac: the app's
  NSApp loop, Windows: a message-only window on the app's thread). Plug-in calls inside the engine wait for that thread,
  so the UI thread never enters the engine's command lock itself: `ThalEngine` runs loads, transport and protocol lines
  in order on ONE engine thread and hands answers and events back through `poll()` (song/thal_engine.cpp).
- `Engine::send(line, done)`: any line of the engine protocol (docs/native-state-protocol.md) with its own `req` number;
  the answer reaches `done` on the UI thread. `Engine::onEvent`: `{"ev":"editor"}` and `{"ev":"plug"}` lines.
- `PluginHost` (plugins.h): scan (each bundle in a child process = this same program: mains call
  `song::pluginScannerChild` first), scan list kept in `<settings>/plugins.json`, `pluglist`, `plugparams`, `plugset`,
  `plugvals`, `plugpreset`, `editor` (open, close, frame, size, zoom, behind, front, app). Safe mode (AppFrame::safeMode)
  -> `thal::pluginsOff(true)`: no plug-in loads (songs name them as left out), no scan, no windows.
- `pluginDef()`: the plug-in's parameters as a device description, so the one panel engine (devices/panel.h) draws them:
  groups by name prefix (`Osc 1: Pitch`, or a first word shared by 3) become tabs (24 per tab), on/off parameters a switch,
  the rest dials with the plug-in's own texts; presets at the top left as on every device.
- `PluginDevice`: that panel + Remote Controls (pages of 8 dials, a page per group by default, `+ Page`, Map = the next
  parameter touched goes into the selected slot; `RcState::toJson()` is the page's `rc` format) + "Plug-in window".
  The plug-in's own edits arrive as `{"ev":"plug"}`: begin -> values read once per display frame until end. No polling.
- `EditorFrame`: the in-app window (tab with name, zoom %, close; grip resizes resizable plug-ins, zooms fixed ones). The
  plug-in's view is a borderless panel the engine puts over the frame's black hole: `Host::screenPoint` gives the screen
  place (Mac points top-left of the main screen, Windows pixels); `place()` sends `frame` only when the place changed
  (layout, layer move, `AppCore::windowMoved` from windowDidMove / WM_MOVE).
- Cover rules (AppCore::plugCovered): a layer above an editor frame that overlaps it (menu, palette, Settings) sends
  `behind`, closing it `front`; the app in the background / minimised sends `app` shown false.
- Menus no longer close floating windows (Window::closeLayersAbove skips layers opened with closeOutside = false).
- ARA: Settings > Audio > "Play audio clips through ARA plug-ins" -> `song::setAraFilter`: the first plug-in on an audio
  track that the scan says offers ARA gets `"ara":true` in the scene (as the page's nbAraFx); the engine binds it.
- Commands: `plugins.list` (VST3 plug-ins window: the song's plug-ins with Open, everything found, what did not load and
  why: Intel only / too slow / crashed), `plugins.scan`.

## Checks
- `build/fortuan_native_plugins_test --out DIR` (36 checks, fake engine answering like 421Thalamus; PNGs
  plugins-window, plugin-device, editor).
- `build/fortuan_native_play_test --plugins build/VST3/Release` (Linux CI, configure with `-DVST3_SDK_ROOT=...
  -DAL_SDK_EXAMPLES=ON`, target `al-strict-synth`): scan, load in a scene, pluglist, params, set, preset through the
  linked engine.

## Not done yet
- The device chain in the arrangement (stage 9 follow-up) should show `PluginDevice` for `vst3` devices; today a song's
  plug-ins open from the VST3 plug-ins window. Remote Controls and zoom are not yet written into the song (`rc`,
  `vpwZoom`): needs the Song device write API.
- Plug-in state is saved by the engine (`plugstate`) but the native app does not save songs yet (stage 16).
- Mac and Windows window code is compiled in CI only; the in-app panels need Ilja's test on a real Mac.
