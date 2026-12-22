# task NUI: native C++ app (cheat sheet, max 40 lines)
Plan: docs/native-ui/README.md (short) and the Claude Doc https://claude.ai/artifact/MNAkynWLsL3gfggK4xRa9s. Briefs per stage:
/mnt/project-files/cpp-ui/stage-briefs.md (COMMON PART + stage section). Code goes in native/app/, docs in docs/native-ui/.

Rules (all stages):
- Skia (Ganesh: Metal / D3D, CPU raster headless), one GPU surface + one frame clock per window, retained view tree, dirty areas.
- Own platform layer (Cocoa/Metal, Win32/DXGI, headless); Yoga; Skia paragraph + HarfBuzz + ICU. No JUCE, Qt or browser.
- GPL-3.0-or-later (PR 1025): every new library GPLv3-compatible + a line in NOTICE.md.
- No own loops/timers/canvases per feature (docs/perf/cpu-rules.md); decided switches dropped (parity.md switch audit).
- Report UI ms / GPU ms / fps in every PR that adds a screen; headless screenshot test per screen.
- Draft PR, then merge it yourself when ready (Ilja's rule). No Co-Authored / Claude lines in commits or PR bodies (CLAUDE.md).

Parity list (stage 0, PR see below):
- docs/native-ui/parity.md: ~1,100 lines by stage + switch audit (368 switches). parity.json = same with ids and `done`.
- Start a stage by reading its section; tick lines in parity.json (`done: true`) and rebuild, or edit both by hand.
- Rebuild: `AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/parity_scan.py --runtime --out docs/native-ui/scan.json`
  then `python3 tools/native-ui/parity_build.py docs/native-ui/scan.json` (keeps ticks). pip playwright; Chrome at /usr/bin.
- Move a line: docs/native-ui/stage_overrides.tsv `<id>\t<stage>`. Add a behaviour: docs/native-ui/behaviours.tsv.
- Gotchas: top-level consts are not on window: read them with `AudioLab.run('expr')`. The Settings walk clicks every visible
  checkbox twice (on, off) to learn which UI key it flips. app.test proxy warnings in the headless run are harmless (routed).

Stage 1 libthalamus (docs/native-ui/thalamus.md, PR 1027, alengine 1.70): engine = native/engine/thalamus/ (engine.cpp over
parts/*.inc, API thalamus.h); alengine = native/engine/alengine_main.cpp. Dispatch, 'caps', ready line: thalamus/parts/commands.inc.
Link with al_link_thalamus() (whole archive, or every instrument is dropped). Check: tools/native-lab/thal_lib_check.py (ci_local).
Stage 3 skeleton (native/app/, docs/native-ui/app-skeleton.md): Skia m144 prebuilt pinned in native/app/skia.lock
(tools/native-app/fetch_skia.sh). Core = platform-free (core/), platform/{mac,win,headless}; contract in platform/platform.h.
Build: `cmake -S native/app -B b -DSKIA_DIR=$(tools/native-app/fetch_skia.sh linux-Release-x64 ~/skia)`; `b/fortuan_native_headless --out o`.
CI: .github/workflows/native-ui.yml (own workflow; native/app/ is excluded from native-app.yml/native-ci.yml/shell_changed.js);
main publishes the rolling pre-release fortuan-native-preview. Linux skia: old std::string ABI + -fno-rtti (set in Skia.cmake).
D3D: GrD3DTextureResourceInfo's constructor ADOPTS the resource: fill fields and .retain() instead.
Dev loops: tools/native-app/dev.sh (native: rebuild + restart on save) | dev.sh web (WASM, WebGL 2, localhost:8766, page reloads)
| dev.sh preview (CI's web zip, no compiler). WASM: emsdk 4.0.10, -fno-exceptions, fonts bundled (fetch_fonts.sh), CI job 'web'.

Stage 4 toolkit (native/app/core/ui/, docs/native-ui/ui-toolkit.md): View (Yoga layout, paint, events) + Window (layers,
focus, shortcuts, one frame clock, dirty areas into a retained backing). Never add a timer: animate()/wakeAt(). Fonts and
themes are compiled in (cmake/Embed.cmake). Yoga pinned by commit (FetchContent; offline: -DFN_YOGA_DIR). Headless checks
drive the gallery; Linux CI compares native/app/tests/golden (refresh: --update-golden, only after looking at the PNGs).
Stage 5 materials (core/ui/materials.*, docs/native-ui/materials.md): Window::materials() = LightEngine (lamps as numbers,
one SkSL shader for bands/walls/pools), MeterPass (all meters of a dirty area = one drawVertices, 30/s grid), glass backdrops.
New looks join these; LitButton, MatPanel, Glass, DialRow, MeterWell, MeterView are the building blocks.
Stage 8 Mixer (native/app/mixer/, docs/native-ui/mixer.md): MixerPanel floats over ArrangeScreen (X / Mixer button); one
self-painting MixerStrip per track, meters+scopes = MeterViews in the one pass; live values via Engine::params(), song on release.
Check: build/fortuan_native_mixer_test --out DIR [--song F]. Effect table: python3 tools/native-app/mixer_fx_table.py.
Stages: 0 parity (done) | 1 libthalamus | 2 C++ document + undo | 3 skeleton + Skia | 4 UI toolkit | 5 materials | 6 transport +
arrangement plays (first milestone) | 7 arrangement editing | 8 Mixer | 9 devices + browser | 10 piano roll | 11 Clips/Live + loop dock
| 12 controllers | 13 plug-ins | 14 app frame | 15 analysis + AI | 16 export + switch-over.

Open after stage 0: Ilja to skim the switch list (toggle rows: keep or drop) and the stage groups.

## Stage 2 (song model, native/model/, thread "C++ stage 2: build song document")
- Design + as-built notes: docs/native-ui/song-model.md (section 14). Code only in native/model/, lines at the end of native/CMakeLists.txt, steps in native-ci.yml (job linux, after aldoc).
- Header-only `fortuan_model` (namespace `fm`), tool `almodel` (text, bench, fuzz, ...). doc.h and alengine untouched.
- Text check: `node native/model/tests/text_test.js build/almodel` (1M numbers, key order, escapes, ref songs, big50.421 pieces, .audiolab JSON).
- Edits check: `build/almodel selftest`, `build/almodel fuzz song.json... --runs 1000 --steps 20` (refs: gunzip tools/native-lab/ref/doc/*.json.gz).
- Signals check: `build/almodel signals songs... --runs 100 --steps 60`, `almodel edits song.json`, `almodel fields songs...`.
- File check: `almodel roundtrip FILES`, `almodel pfcheck`, `almodel save IN OUT.421`, `node native/model/tests/pf_read_check.js build/almodel songs`.
- Ilja 21 Dec: native must work, need not be bit-for-bit with the web app (no bounce compares).
- Params check: `almodel params song.json native/model/params.json`; `almodel stress 3 song.json` (TSan build in the tsan job). Regenerate params.json with tools/native-lab/model_params_dump.js when FXDEF changes.
- Scene check: `almodel scene SONG out.json`, `python3 tools/native-lab/model_scene_check.py build/almodel build/albus build/alengine OUT songs...`.
- Status: T1 values+text, T2 ops/store/history, T3 signals/index/views/edits, T4 .421 file, T5 params+snapshot, T6 scene (plays in alengine). Stage 2 built; next: audio clips in the scene when decoding lands, mfxNotes.

Stage 14 app frame (native/app/frame/, docs/native-ui/app-frame.md): AppFrame owned by AppCore = Prefs, Registry (ONE command list: menus, palette Cmd/Ctrl+K,
shortcuts), Settings as data (settings_schema.cpp: add a row, read Prefs::get), start screen, About, history, Time Machine, Notices gate, Updater logic (IO injected), PerfRecorder + Benchmark,
CrashGuard, Session. Check: build/fortuan_native_frame_test --out DIR (ctest `frame`). Gallery tests build AppCore(host, n, false).
Stage 12 controllers (native/app/ctl/, docs/native-ui/controllers.md): Hub over MidiSystem (Core MIDI / WinMM / VirtualMidi), ctl::Model is the
app side, Push1 paints wanted state and sends diffs, pulses stepped on the frame clock (no MIDI clock). Check: build/fortuan_native_ctl_test --out DIR.

Stage 6 arrangement (native/app/song/, native/app/arrange/, docs/native-ui/arrangement.md): Song (fm value + typed copy, .421 audio -> WAV),
Engine (SimEngine | thal_engine.cpp = libthalamus in-process, FN_ENGINE), ArrangeScreen (top bar, map, headers, ruler, timeline).
Checks: fortuan_native_arrange_test --out D --song F; fortuan_native_play_test F (Linux null device); make_fractals_421.py.
Linux: the engine lab is built with _GLIBCXX_USE_CXX11_ABI=0 inside the app build (Skia's ABI). Windows: RUSTFLAGS crt-static (/MT).
Stage 7 editing (docs/native-ui/arrangement.md, "Stage 7"): edits in song/edit.cpp as fm::Store transactions (live = one
step per drag, Song::endGesture), gestures/menus/lanes in arrange/arrange_edit.cpp. Test: ctest `arrange` (real pointer events).
Stage 9 devices (native/app/devices/, docs/native-ui/devices.md): catalog.json from the page (tools/native-ui/devices_dump.py, compiled in),
DevicePanel = the one panel engine (picture left, presets + tabs top of the parameter side), family pictures, BrowserDrawer.
Check: build/fortuan_native_devices_test --out DIR --ids docs/ids-devices.txt (every device, every tab fits, browser, chain).
Stage 13 plug-ins (native/app/plugins/, docs/native-ui/plugins.md): PluginHost over Engine::send (protocol lines, answers on the UI
thread), scan list in plugins.json, pluginDef -> the one panel engine, PluginDevice (+ Remote Controls), EditorFrame (engine panel over
a hole, Host::screenPoint). UI thread never enters the engine lock (ThalEngine's one engine thread). Check: fortuan_native_plugins_test
--out D; fortuan_native_play_test --plugins build/VST3/Release (Linux, -DVST3_SDK_ROOT, -DAL_SDK_EXAMPLES=ON, target al-strict-synth).
Stage 11 (native/app/clips/, song/ses.cpp + launcher.cpp, docs/native-ui/arrangement.md 'Stage 11'): Song::ses = S.ses; Launcher sends the 'clips' command with the quantised beat; ClipsView / LoopDock / LiveView; Latency Off/Auto/On. Test: fortuan_native_clips_test.
Stage 10 piano roll (native/app/pianoroll/, docs/native-ui/pianoroll.md): PianoRoll docked in ArrangeScreen, notes via
Song::clipNotes/setClipNotes (song/notes.cpp), pure note_ops (quantize...), Engine::note -> thal 'live'. Test: ctest `pianoroll`.
Stage 15 analysis + AI (native/app/ai/, docs/native-ui/analysis-ai.md): AiServices owned by AppCore (commands help.assistant, note.generate,
note.sing, audio.splitStems, smp.panel, ni.*); Jobs = 2 worker threads, results back on the UI thread; ONNX Runtime 1.22 loaded at run time
(downloaded once, pinned SHA-256); stems (6 models), Cortex store, sample listening (aj_listen.h), mix check, Generate, axolotl chat (Skills registry).
Check: build/fortuan_native_ai_test --out DIR [--song F] (stand-in models; FN_ORT_LIB/FN_STEM_MODEL/FN_STEM_WAV run a real model).
Stage 15b: stems -> new audio tracks (bridge addAudio, one undo via Song::amendNext), AI voices ai/voice.cpp (OpenVoice V2, command audio.voiceAi).
Stage 16 (native/app/files/, docs/native-ui/files-export.md): FileServices = Export window (Settings › Export rows) + Exporter (engine bounce -> loudness/limiter/dither -> WAV/FLAC/MP3, stems), Save As, place audio, Record (R), Electron hand-over. Test: fortuan_native_files_test [--engine].
- NUI16 switch-over (21 Dec): web app, Electron shell and page tools removed; only native/ remains. Old app's MG1 folder imported at start.
Moving windows (task MWA): Window::pointer moves any layer by a press nobody uses (title row, empty space); View::movable / floats / winId,
Window::places (pref view.windowPlaces). New windows get it for free: never write a drag per window. Frame-rate read-out: AppCore::hudPointer.

One maths code (task ONE, 22 Dec 2026): use native/dsp/, never write a new FFT or resampler. al_fft.h `RealFft` (real input, n / 2 + 1 bins, one
object per job or thread) and `ComplexFft` (two real signals at once, in place: the spectral devices and Cortex), al_resample.h `Resampler` (whole buffers, off the audio thread), al_sincread.h (reads at play time),
al_loudness.h (LUFS and true peak: every meter and report), al_biquad.h (fixed filters; a device with its own state takes the shape with `coefs()`), al_level.h (peak, power),
al_peaks.h `PeakLevels` (waveforms: ask `pick(framesPerPixel)`, never draw every sample; the song keeps them in `song::Peaks::levels`).
Only Chromium's ported nodes keep their own (webnodes.h, biquad.h), and the clock follower (engine/follow.h) and Cortex's 16 kHz input their streaming resamplers.
Check: `aldspcheck` (native/tests/dsp_check.cpp).
Shaders kept between runs (task ONE): core/shader_cache.h, <settings>/shader-cache.bin; built before the first frame on Metal, reused as HLSL on Direct3D.
