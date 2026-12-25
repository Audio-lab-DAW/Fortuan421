# Fortuan Native: plug-ins (VST3, CLAP, and Audio Units on the Mac)

421Thalamus hosts the plug-ins (native/engine/plug/, built with the VST 3 SDK) and is linked into the app, so the
plug-ins run in the app's own process. The app side is native/app/plugins/ (one module, one owner).

## Formats
- One interface, `al::PluginInstance` (native/host/plugin_api.h), with three implementations: `vst3_format.cpp`,
  `clap_format.cpp` (CLAP's own C headers in third_party/clap, MIT) and `au_format.mm` (Mac; the version 2 C interface, which
  also reaches version 3 units). Nothing above it knows formats: the path tells which one it is (`formatOf`: `.clap`, `au:` and
  24 hexadecimal digits, else VST3), and in a song every plug-in is a device of type `vst3`, whatever its format.
- A plug-in that is there in several formats shows once, VST3 before CLAP before AU (`browserDefs`; Settings > Plug-ins,
  "Show a plug-in once for each format").
- `native/testapp/claptest`: a small CLAP plug-in for the checks (target `al-clap-test`).

## Finding plug-ins
- `PluginHost::look` opens only files that are new or changed: the list keeps each file's time stamp (`bundleStamp`: the time and
  size of the program inside) and gives them to the engine (`known`), which answers `"same":true` for the rest. `scan` opens all.
  Up to four child processes run side by side, at low priority. macOS lists Audio Units itself, none is opened.
- After each start `AppCore::ScanClock` looks once: after 1 second when nothing is known yet, else after 15; never while a song
  plays. Off in Settings > Plug-ins. Only new plug-ins get a message.
- Settings > Plug-ins (plugins/settings_page.cpp): how many of each format (a click leaves a format out), how far a look is,
  folders (`plugins.folders` adds your own), what did not load with the reason and Try again.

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
- Size: the plug-in's view is in the screen's points, the frame around it in the window's (Interface size): `holeRect()` turns
  one into the other. The gear has the scale (50 to 250 %, as big as the interface) and what the corner does: more room
  (the plug-in's own resize) or scaling. Kept per plug-in name in the pref `plugwin.looks`, and the scale per song (`zm`).
  Mac: the view is shown scaled by its parent (`plugUiZoom`); Windows: `PluginInstance::scaleEditor` (VST3 content scale,
  CLAP set_scale; one that has neither says so). A drag sends one request at a time (`EditorFrame::ask`).
- `EditorFrame`: the in-app window. It has no header of its own (Ilja, 23 Dec 2026): its name, gear and X are the two
  pills that float above its upper edge (`addFloatPill`) and go behind it while the pointer is away; the strip under the
  plug-in moves it and its corner resizes or scales. The
  plug-in's view is a borderless panel the engine puts over the frame's black hole: `Host::screenPoint` gives the screen
  place (Mac points top-left of the main screen, Windows pixels); `place()` sends `frame` only when the place changed
  (layout, layer move, `AppCore::windowMoved` from windowDidMove / WM_MOVE).
- The top of the window: three pills (`WinTab::addSideTool`): the name; on/off (`Song::plugOn`, `setPlugOn`) with the
  preset arrows and list of a plug-in that has presets (they come when its face is read); gear and X.
- Opening (Ilja, 23 Dec 2026; core/plug_keep.cpp, "a plug-in's window and its device"): the device's picture shows the
  plug-in (`drawPlugPic`) and is the door (`PlugDoor` in devices/panel.cpp: a click opens, the next closes, an accent rim
  while open). On the track that is shown the windows of its plug-ins open by themselves (`AppCore::plugWindowsFollow`,
  Settings > Plug-ins, `plugins.windowsFollow`); they go with their track (`EditorFrame::hideAway`) and come back where they stood. One closed
  by hand stays closed: the song keeps `shut` beside `zm` in the view value `plugs` (`Song::plugShut`).
- A window the app opened by itself is no hand on the plug-in (`PluginHost::quietWindow`): what the plug-in reports while
  it loads, and the window going with its track, do not make the song count as changed. The first click, key or scroll
  in the plug-in's own view ends that (`plugUiHand` -> `{"ev":"editor","hand":true}`): from then on it is a hand again.
- Every click in the plug-in's own view (keys and scrolls once a second) also has its settings read once it rests: many
  plug-ins do not report a knob that is no parameter (Phase Plant), and the song did not count as changed. Settings that are
  the same as before mark nothing. VST3's `IComponentHandler2::setDirty` counts like the end of a gesture.
- Mac: 0.2 s after the last size a plug-in is given it once more, one point less and then the size itself
  (`sizeAgain` in `plug_ui_mac.mm`): Melodyne otherwise kept a picture from the middle of the pull, with black strips.
- A window is never bigger than the app (`EditorFrame::mostInApp`: it leaves the app's top row free): the corner stops at the
  app's edge, a scale is capped, and a window that got too big or lost its corner (the plug-in's own doing, a smaller app
  window, a remembered place) is fitted in again (`refit`, `tuckIn`).
- The opening animation (`plug::flyOpen`): the window grows out of the device's picture in 0.2 s, a touch past its size
  and back; the plug-in's own view shows when it has landed. Not with the computer's "Reduce motion".
- Cover rules (AppCore::plugCovered): a layer above an editor frame that overlaps it (menu, palette, Settings) sends
  `behind`, closing it `front`; the app in the background / minimised sends `app` shown false.
- Menus no longer close floating windows (Window::closeLayersAbove skips layers opened with closeOutside = false).
- ARA (Melodyne...): docs/ara-plan.md, "ARA in Fortuan Native". Settings > Audio > "ARA plug-ins edit audio clips" (on) -> `song::setAraFilter`:
  the first ARA effect on an audio track gets `"ara":true` in the scene; `plugins/ara_host.h` keeps its edits in the song, `core/ara_keep.cpp` wires it.
- Commands: `plugins.add` (the device browser with only the plug-ins), `plugins.list` (VST3 plug-ins window: the song's
  plug-ins with Open, everything found with Add, what did not load and why: Intel only / too slow / crashed), `plugins.scan`.
- In the browser: the scan list becomes device definitions (`browserDefs` -> `Catalog::setPlugins`), type `vst3~<hash of path
  and class>`, in groups "VST3 · EQ". In a song every plug-in is a device of type (or preset) `vst3` with `{path, uid, name,
  key}`; `dev::songPlug`, `dev::deviceType` (devices/song_link.h) turn one into the other.

## A plug-in's own settings (song/plugs.cpp, core/plug_keep.cpp)
- They are one long text only the plug-in reads. They lie beside the tracks in the saved file (view value `plugs` =
  `{key: {st: base64}}`) and are never an undo step.
- One key = one instance in the engine. `Song::settlePlugs` (before every commit) gives a duplicate a key of its own; the
  scene names its original as `from`, so the engine copies the live settings.
- What a plug-in reports by itself in the first 30 s after it was loaded (`"new":1` in the engine's event), without a window and
  without a knob in the app, is taken into the song but does not mark it changed (`Song::setPlugState(..., byItself)`). Big
  samplers do that at every opening. After that, or with a hand on it, it is an edit.
- The scene carries `open`, the number of the opened song: the engine applies the saved settings once per opened song. After
  that the plug-in itself knows best, and no edit or undo sets it back.
- Touched plug-ins (a parameter, a preset, their window) are read two seconds after the last touch, never while the song
  plays; a save, another tab and quitting read first (`AppCore::settlePlugs`; it waits with `Engine::waitFor`, which runs the
  engine's calls to the main thread meanwhile, so it cannot deadlock). An instance the engine lets go sends `plugstate`.
- A device that leaves the song (copy, template, own track preset) carries its settings inside as `state`.
- A processor hears of a value only with a block; `Vst3Instance::flush` sends a few silent frames when the engine is idle.

## A plug-in as a device (devices/plug_face.h, plugins/faces.h)
- A plug-in's values are not in the song, so a *face* per key holds them: its parameters as a `DeviceDef`, where each stands,
  the plug-in's words for it and the preset picked last. `dev::defOf(state)` gives the face's description for a plug-in and the
  catalog's for every other device; panels, lanes and modulators ask it. While a face is not read, the chain shows a slim card
  and `plugKnob` makes a plain 0..1 knob, so lanes and modulators load with the song.
- `plug::Faces` reads a plug-in when a panel first shows it (tried again a few times while the song loads), then follows its
  events: values once per edit, at most 30 times a second while a hand is on it in its own window. No polling. Another opened
  song starts with none (`Song::plugsOpened`).
- A parameter is the key `p<id>`, 0..1. `dev::turnPlug` sets it (`plugset`); the song is not written. Gain (`og`), on/off,
  Remote Controls (`rc`) and modulators are the song's, as for every device.
- Lanes and modulators: the engine calls `PluginInstance::automate` on the audio thread that plays the plug-in (no lock, no
  memory). VST3 gets it as a parameter change of the next block, CLAP as an event, AU by AudioUnitSetParameter. The plug-in's
  own window does not follow a lane in VST3: its controller keeps the value of the hand.
- A modulated knob: the plug-in only knows where it is *now*, so the face's `base` holds where the hand left it, and the song
  keeps it (`b` beside `st` in the view value `plugs`, `AppCore::plugBases`). A modulator waits until its plug-in is read.
- The user's own presets hold all settings (`plugstate` / `plugload`), kept per plug-in class under its browser type, up to 4 MB.
- The scale of its window is `zm` beside `st` in the view value `plugs`.

## A window that opens (`EditorFrame::begin`)

As the user left it: the scale (this song's, else the last one used), then the size the corner gave (`plugwin.looks`: z, drag, and
w and h at 100 %). One bigger than the app is asked for a size that fits; a plug-in with only one size is scaled down when nobody
chose a scale. A size given before the Mac's panel is on screen is given once more when it is seen (`sizeAgain` in
plug_ui_mac.mm): Melodyne came out black without it. When a look for plug-ins changes what is known about ARA, the open song goes
to the engine again (`PluginHost::onList`): opened before the first look, Melodyne would play as a plain effect.

## Pictures in the Browser (plugins/pics.*, plugins/pic_keeper.*, plugins/logo_net.*, devices/plug_pics.*, devices/plug_marks.*, engine/plug/plug_snap*)

Ilja, 24 Dec 2026: every VST shows "an actual logo or anything that is related to what the VST does. Not just a picture of
the VST itself, like a mini picture", with graphics of our own and many of them pre-made. So there are two tiles
(`PlugTile`):

- **Logo**, in the Browser: the plug-in's own logo when it has one (an icon that is its own: the bundle's, the Audio Unit's,
  or that of its maker's app with the same name). Else a tile in its maker's colour with the **mark of what it does**, and the
  maker's logo at its left when there is one (an icon several of the maker's plug-ins share, or one from the web). A large tile
  also says the plug-in's and the maker's name. No tile is ever empty, and none shows a window.
- **Window**, on the device in the song (the door to its window): the picture of its window (VST3 `Resources/Snapshots`, or one
  Fortuan took), else the Logo tile.

What a plug-in does (`plugKind`, devices/plug_marks.*), the first that knows:
1. the list of well-known plug-ins, `native/app/plugins/plug_catalog.txt` (compiled in; about 120 makers and 1,700 names, with
   each maker's web site and a tile colour of our choice). `Pro-Q*` fits "Pro-Q 4"; a name under another maker's name or none
   only counts when it is long enough to be no accident.
2. its name's words (`kRules`: "...Verb", "Comp", "EQ") and its category (VST3 sub-categories, CLAP features). The category is
   the firmer word; the name wins where it only says it more exactly (a limiter among the dynamics) and for instruments.
3. the list's `* = kind` for the maker, then `fx` or `inst`.

The 45 marks are drawn by `tools/native-app/make_plug_marks.py` (`plug_marks.inc`; `--sheet F` writes a page of all of them).
To add a kind: draw it there, add it to the list's header line and, if names should find it, to `kRules`. Plug-ins of one maker
differ a little in hue and some stand on the solid colour (by the name's hash), so a maker's row is no wall of one tile.

**No logo of another maker is in the app or the repository.** The list holds names only, to recognise what the user installed.

Online (`LogoNet`, on by default, Ilja 24 Dec 2026: Settings > Plug-ins > "Look online for makers' logos", `plugins.onlineLogos`;
PRIVACY.md has its row): for each listed maker whose plug-ins are installed, the maker's own site is asked once for its page and its icon
(touch icon, large PNG, favicon; square enough, 32 px at least, not one colour), kept as `<settings>/plug-pics/makers/<maker>.png`.
A site without a usable icon is asked again after 30 days. Once a week the list is fetched from GitHub
(`kPlugListUrl`, kept as `plug-pics/catalogue.txt`) and taken when the number in its first line is higher: **raise that
number with every change of the list**. Only https, only the list's sites (a plug-in can not make the app ask an address),
3 MB at most, 12 seconds per request, one thread that ends when it is done. Kept logos and a kept list are read without the switch.

The pictures of windows, best first: a picture the plug-in brings along (VST3 `Resources/Snapshots`), a picture of its own
window that Fortuan took. An icon that several makers share says nothing and is dropped.

- `PicWork` does all of it on one low-priority thread, once per plug-in and version; the results are small PNGs in
  `<settings>/plug-pics/`. `drawPlugPic` only draws an image that is ready; `plugPicVersion()` tells a list kept as a
  picture that it is out of date. The large image is read when a large picture first shows.
- The window: `editor` action `snap`, two seconds after a window opened and never while the song plays. The Mac's window
  server gives a window of Fortuan's own process without the screen-recording permission (`plugSnapWindow`, macOS 14.4), with
  what Metal and OpenGL drew. Before that, or when it gives nothing, the view draws itself into a bitmap
  (`cacheDisplayInRect`), and an empty one is dropped. Windows: `PrintWindow`.
- Settings > Plug-ins > Take the missing pictures: one plug-in after the other in a process of its own (`--al-shot-one`), out of
  sight, 25 seconds at most; Stop ends the one that is open too. One that crashes or hangs ends only that process.
  On the Mac that process is a background program (`plugShotStart`): no Dock icon, it never takes
  the keyboard from Fortuan, and all windows in it lie under the desktop picture (beside the screen many plug-ins don't draw).
  Questions that would wait for an answer are taken back at once.
  `index.json` there says under `why` what kept a plug-in from having its picture.
  Apple's AUNetSend and AUNetReceive are left out: they use the network when opened, and macOS asks for it.

## Presets in the Browser (devices/plug_presets.*, plugins/preset_files.*, plugins/preset_keeper.*, engine/plug/plug_snap*)

Ilja, 25 Dec 2026: the Browser lists all presets of all scanned plug-ins, with the plug-in's own logo, and titles that look odd
(all capitals, underscores) are cleaned up.

Where they come from (`PresetWork`, one low-priority thread that ends when it is done):
- **Preset files** in the system's preset folders: `.vstpreset` (its first bytes name the plug-in, so the folder's name does not
  matter; the part "Info" may name the kind of sound), on the Mac also `.aupreset` (by its two folders, maker and plug-in).
- **The plug-in's own list** (VST3 program list, Audio Unit factory presets). The plug-in is opened for it once per version, in a
  process of its own, without a window (`--al-presets-one`, `plugPresets`), one at a time, never while a song plays, never
  `PicKeeper::leftOut` ones. What was read is in `<settings>/plug-presets/`: a file per plug-in, `files.txt` for the preset files.

**A plug-in that keeps its presets in a format of its own tells a host nothing** (many large synths): its presets stay in its own
window. Not read yet: CLAP's preset discovery, NKS.

What a preset is called: `presetRefs` (host/plugin_api.h), `list:<name>` or `file:<path>`, the plug-in's own words. It is the
preset's id in the Browser, the panels, favourites and tags, in `plugpreset` (`"ref"`) and in the song: a device made from a
preset has `"prs"` beside its `path` and `uid`. The engine loads it into the new plug-in once (`obtain`), and only while the song
has no settings (`state`) for that plug-in; from then on the settings are what counts. So undo, copies and saving need nothing more.

What is shown (`showPresets`, only names into names, tests/plug_presets_test.cpp has a table): separators become spaces, endings go,
capitals and small letters become a title, but short forms and machines keep theirs (LFO, TB-303, DX7). Over a whole list: running
numbers in front go, the plug-in's or a pack's name in front goes, a maker's codes (BA, LD, PD) become the sound group. Two that
would look the same keep their own names. Entries that only count ("Program 12") are left out. The group: what the file says, its
folder, the code, else the words of the name. The search finds the shown and the own name; the line below the list tells the own one.

- `Catalog`'s devices do not hold these presets (it keeps old lists for good): the store is `plugPresets(type)`, with a version.
- The device panel shows the names of the store, then what the plug-in lists besides (`Faces::read`).
- Change: the first preset brings the plug-in in, the next ones go into the same one (`DevicesDock::swapDevice`).
- Listen on click: an instance of its own (`kListenKey`), let go with the next change of the song. A plug-in still loading its
  sounds is silent, so a silent one is asked again up to three times.
- Settings > Plug-ins: `plugins.presets`, `plugins.tidyPresets`, and the card with the count and "Read again".
- Cost: 50,000 presets take about 10 ms for a letter in the search; nothing runs once all are read.

## Checks
- `build/fortuan_native_plug_pics_test --out DIR`: pretend plug-ins with every kind of picture, drawn to `plug-pics.png`;
  the kinds of 50 names, every mark, the logos from a pretend web, and a browser's worth of logo tiles in `plug-logos.png`.
- `build/fortuan_native_plugins_test --out DIR` (fake engine answering like 421Thalamus; PNGs
  plugins-window, plugin-device, editor).
- `build/fortuan_native_play_test --plugins build/VST3/Release` (Linux CI, configure with `-DVST3_SDK_ROOT=...
  -DAL_SDK_EXAMPLES=ON`, target `al-strict-synth`): scan, load in a scene, pluglist, params, set, preset, settings
  saved, opened again and duplicated, through the linked engine. `--plugin-lanes FOLDER`: a lane on each plug-in's level, heard
  in the meters.

## Not done yet
- Mac and Windows window code is compiled in CI only; the in-app panels need Ilja's test on a real Mac.
