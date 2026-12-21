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
Stages: 0 parity (done) | 1 libthalamus | 2 C++ document + undo | 3 skeleton + Skia | 4 UI toolkit | 5 materials | 6 transport +
arrangement plays (first milestone) | 7 arrangement editing | 8 Mixer | 9 devices + browser | 10 piano roll | 11 Clips/Live + loop dock
| 12 controllers | 13 plug-ins | 14 app frame | 15 analysis + AI | 16 export + switch-over.

Open after stage 0: Ilja to skim the switch list (toggle rows: keep or drop) and the stage groups.
