# Performance plan: 240 fps (task PX, the performance lead)

The user, 5 Dec 2026: "performance is one of the most important things. I want this software to run at 240 frames plus."
Start: 40 fps on his Mac (docs/perf/report-2026-12-05.txt). Goal while playing at 4K, zoom 1.5, mixer and devices open:
**page work (scripts + style/layout/paint) under 2.5 ms a frame; an idle frame costs nothing.** Budget file: tools/perf/budget.json.
Rule for every item: what is seen and heard stays the same; measure before and after; a change that does not help is reverted.

## Where every millisecond goes (the Mac, v0.692, 24.6 ms a frame) and where it must end
| Part | Now | Budget | Why it costs | Lane |
|---|---|---|---|---|
| arrangement | 6.0 | 0.7 | the view follows the playhead, so the whole 8.3 million pixel canvas is drawn again every frame | PA |
| other: paTick | 1.69 | 0.05 | every 33 ms it lists and reads EVERY parameter of the song (paEnum + get), playing or not | PM |
| other: w9PanTick | 1.02 | 0.1 | the mixer's pan stereoscopes: querySelectorAll + one small canvas per strip | PM |
| other: lfMvTick | 0.84 | 0.05 | its own animation frame, runs when nothing moves too | PM |
| other: the rest | 1.45 | 0.05 | uvPRun, NI_hrAfter, hxTick, smTick, dsT1Tick: many small loops, 179 requestAnimationFrame call sites | PX |
| devices panel | 1.89 | 0.25 | every device display redrawn 30 times a second, changed or not | PM |
| meters and scopes | 1.23 | 0.35 | one canvas per meter, drawn up to 120 times a second | PM |
| mixer | 0.62 | 0.2 | drawMixer every other frame, idle too (1.4 to 1.8 ms an idle frame in the harness) | PM |
| glass | 0.57 | 0.1 | glfTick each frame; every change under a glass panel repaints its blur | PX |
| style, layout, paint | 7.0 | 0.6 | 8853 elements, 3 to 7 style recalcs and 3 layouts A FRAME (harness), reads after writes, 128 canvases as layers | PX |
| unseen (compositor, GPU) | 2.5 | 1.5 | 128 canvases + blur at 4K: fewer layers, smaller damage | PX, PA |
| web engine (audio thread) | 38 % | 0 | 20 worklet processors render sound nobody hears while 421Brain plays; analysers feed the meters | PW |

## The ranked list (biggest first; each item is one release with before/after numbers)
1. **PA1 arrangement scrolls on the compositor (about -5.5 ms).** Draw the clips once into a strip wider than the view
   (lane O's tile cache); following = one transform a frame; redraw only when zoom, data or the strip's edge changes.
   The playhead is its own composited line moved by a transform, never a canvas redraw. Same for ruler and overview.
   **Run 13 (PX 2j) proved how:** anything moved by a transform WRITTEN EACH FRAME (playhead layer PHL, even with will-change)
   or by left/bottom/clip-path makes Chromium redo its layer list each commit (Layerize, ~8 ms in the cloud); the same line moved by a
   Web Animation (element.animate, linear in time, retargeted only on tempo/zoom/scroll/play changes) costs 0.6. So the playhead
   layer, the time flag (#phFlag, `left`) and the follow scroll (arr's SUBPX transform) must run as compositor animations.
2. **PX1 one frame scheduler (about -1.5 ms scripts, -3 ms style/layout).** `pxFrame`: the page's only
   requestAnimationFrame. Areas register {name, dirty, budget, read(), write()}; all reads run before all writes; a clean
   area is skipped; over budget, heavy areas draw every other frame. The existing loops (frame0's parts, lfMvTick, smTick,
   lfTk, s1Loop, glfTick, the 30/60/120 Hz gates) move in one by one, each its own release. Idle: no area dirty, no work.
   **1a done (v0.722): the idle frame.** `PXF`/`pxRest`: at rest (stopped, silent, nothing to redraw, no input for 3 s) a frame
   skips the frame function (only counters + the logo's 30 Hz animation); 4 full frames every 400 ms; `PX_HOOKS.busy`/`.wake`.
   **1b done (v0.731):** `pxDecide(now)` = one rest decision a frame (cached by time stamp); lfMvTick and s1Loop skip rest frames too.
   **2c-read done (v0.738):** `pxReadPhase` first in each full frame: stale ltOP reads move there (`PX_HOOKS.read` for other lanes' reads).
   **2e done (v0.751):** `pxSoon(key,fn)` queues a box-reading call for the next read phase (ufScTick, ovReach's 1 s check, lfCtlFade's fade).
   Next 1c: smTick (logo) and the cable dots wait for the user's answer; then the playing side: one callback for frame + loops.
3. **PW1 the web engine stops while 421Brain plays (-38 % of a core, and the audio thread stops fighting the page).**
   Suspend the AudioContext (or never build the graph) when NBE.on; meters, scopes and the report read 421Brain.
4. **PM1 paTick by subscription (-1.6 ms).** Read only parameters with an automation lane, an armed owner or a macro;
   the full scan only on a change of the song (changed()), never per frame. Unchanged values = unchanged playback.
5. **PX2 style, layout and paint (-3 ms; 2a done in v0.713, 2b in v0.723: the mixer's cables are their own layer).** No rule may anchor `:has()` on body or html (test taskPX_2a checks it). No layout read after a write in a frame (389 getBoundingClientRect and 74
   getComputedStyle call sites: cache per frame in the scheduler); text and meter updates only when the value changed;
   `content-visibility:auto` + `contain:strict` for hidden or off-screen panels, mixer strips, device cards.
6. **PM2 devices panel and meters draw on change (-2.5 ms).** A display redraws when its input moved (hash of the level
   or the parameter), meters share one canvas per panel (a meter is two rects), peak lines as transforms.
7. **PM3 mixer + pans (-1.4 ms).** drawMixer only for strips whose level changed; w9PanTick keeps its element list
   and draws the visible strips into one canvas layer; nothing at all when the mixer is silent.
8. **PX3 fewer canvases (unseen -1 ms).** 128 on the Mac (197 with the harness's 31 tracks, 82 shown, 17 million canvas
   pixels at 4K): one canvas layer per area (headers' meters, mixer strips, device displays).
9. **PX4 Electron and Chromium at 240 Hz.** Check that the Mac shell really presents at 240 (CVDisplayLink rate, no 120 cap),
   frame rate switches, GPU rasterisation and zero copy are already on (desktop/main.js 57 to 63). Needs a native build.
10. **PX5 glass.** A glass panel's blur is redone only when what lies under it changed: with 1, 6 and 7 this falls away.

## The harness (every lane uses it; numbers go into each log entry)
- `python3 tools/perf/frame_budget.py` : Fractals, 3840x2160 zoom 1.5 and 2194x1139 at 1.75x, 16 bars across with
  follow on, mixer + devices open, plays 10 s then idles: ms a frame per area (the app's recorder), style/layout/paint,
  Chromium's own counters, elements, canvases, web engine load; JSON in tools/perf/out/. `--size small` is a quick look.
- **Before/after of one change: `--ab old.html new.html`** (interleaved rounds, medians). Use this, not two single runs.
- **Who restyles the page: `python3 tools/perf/style_trace.py [--idle] [--why]`** (a Chromium trace): style and layout in ms a
  second by the code that FORCED them (box read or canvas font change after a write), elements restyled, and why. Use it before guessing.
- **What the compositor carries: `python3 tools/perf/layer_census.py [--idle]`**: layers by reason and element, pixels.
- **Who asks for frames: `python3 tools/perf/raf_census.py [--play] [--cpu 40]`**: every animation-frame loop and timer by name
  (calls a frame, ms a frame) and a CPU profile by function. Six loops run every frame today, idle too.
- `--settings` (frame_budget.py, style_trace.py) also opens the Settings window: the user's 21:47 report (mixer + Settings open: 41 fps).
- `--check` prints 'PERF WARN' lines (budget.json, and more than 15 % over tools/perf/baseline.json, scaled by 'bench');
  exit 0 always. `.github/workflows/perf-budget.yml` runs it twice a day and by hand; it never blocks the gate.
- `node tools/perf/frame_budget_electron.js [--engine build/alengine]`: the same in the real shell, with 421Brain (PW).
- **Read it right:** the cloud has no GPU (software glass) and 2 slow cores, so fps, style/paint and 'unseen' there are not
  the Mac's, and time-gated work (30/60/120 times a second) looks bigger per frame at 5 fps. Compare ms a SECOND and use
  `--glass solid` when you measure script areas. The truth is a report recorded on the Mac after each native build.

## Latest numbers
| When | Version | Where | Playing: page work | Idle: page work | Notes |
|---|---|---|---|---|---|
| 5 Dec 14:44 | 0.692 | the user's Mac, 4K | 22.1 ms a frame, 40 fps | not recorded | the start |
| 5 Dec 14:33 UTC | 0.701 | cloud harness, 4k | 164 ms a frame = 886 ms a second | 58 ms a frame = 493 ms a second | baseline.json; 7.3 style recalcs a frame |
| 5 Dec 14:33 UTC | 0.701 | cloud harness, gate | 227 ms a frame = 943 ms a second | 39 ms a frame = 700 ms a second | the idle app keeps a core busy |
| 5 Dec 15:50 UTC | 0.713 | cloud harness, 4k, glass solid, A/B of the change alone | scripts 30.2 -> 10.8 ms a frame (devices panel 14.1 -> 1.1, meters 7.1 -> 1.8) | scripts 7.6 -> 4.4 | PX 2a; trace: style 273 -> 52 ms a second |
| 5 Dec 18:50 UTC | 0.731 | cloud, idle, 1600x900, all frame loops, A/B 3 rounds (medians) | (playing unchanged) | 1.52 -> 1.10 ms a frame, 62 -> 50 ms a second; lfMvTick 0.45 -> 0.19, smTick 0.16 -> 0.08 | PX 1b |
| 5 Dec 20:50 UTC | 0.738 | cloud, 4k playing, glass solid, A/B 2 rounds | 753 -> 724 ms a second; glass 3.01 -> 0.14 ms a frame | | PX 2c |
| 5 Dec 22:35 UTC | 0.745 | cloud, 4k playing, glass solid, MIXER + SETTINGS + devices open, A/B 2 rounds | scripts 15.6 -> 12.1 ms a frame (other 7.6 -> 5.3); page work 77.4 -> 72.3 ms a frame | other 2.7 -> 2.1 | PX 2d; trace: FORCED layout from setLoop gone (24 ms a second) |
| 6 Dec 00:55 UTC | 0.751 | cloud, 4k playing, mixer + Settings + devices, pointer moving, A/B 2 rounds | forced style/layout in scripts 92 -> 35 ms a second; main thread 887 -> 862 ms a second; script calls 275 -> 228 | | PX 2e; without the pointer: ufScTick/ovReach forced 6.6 -> 1 ms a second, total within noise |
| 6 Dec 02:50 UTC | 0.755 | cloud, 4k playing, mixer + Settings + devices (style_trace) | main thread 869 ms a second: Commit 310 (8.6 a second; 8 ms each with #arr hidden), Layerize 112 (8.4 ms each), scripts ~375, style+layout 91 | | before PX 2f (no speed change) |
| 5 Dec 17:20 UTC | 0.722 | cloud, idle 8 s, the frame function alone, A/B | (playing unchanged) | 1600x900 at 40 fps: 57.2 -> 35.0 ms a second, an idle frame 1.53 -> 0.14 ms; 4k at 15 fps: 38.3 -> 34.7 | PX 1a; the cloud is too slow to show it at 4k (only 3 of 7 frames can rest; at 240 Hz 92 of 96) |
| 6 Dec 12:40 UTC | 0.793 | cloud, 4k, Settings + devices, follow off (layerize_bisect) | Layerize + Commit 334 -> 267 ms a second with only the playhead moving; full page within noise | | PX 3a |
| 6 Dec 17:00 UTC | 0.806 | cloud, 4k playing, Animations off (glass zero), mixer + devices, style_trace A/B 7 rounds (medians) | main thread 94.8 -> 84.4 ms a frame, style 10.5 -> 8.1, fps 8.8 -> 10.4; transitions started 81 -> ~2 a second | | PX 2k |

## What each lane did
- PX (5 Dec): harness, budget check, this plan. PX 2a v0.713: one `body:has()` rule made Chromium restyle every span and select of the page (1400 elements) about 14 times a second, paid inside the next canvas font change (device displays, meters): style 273 -> 52 ms a second playing (4k trace), scripts 30.2 -> 10.8 ms a frame. Tool: tools/perf/style_trace.py. Next: PX 2b (what still restyles each frame: 34 cable-dot paths 30 times a second, meter bars; canvas font changes still force a small restyle), then PX1 the scheduler (docs/lanes/px-next.md).
- PX 1a v0.722: the idle frame (the scheduler's first step): at rest most frames skip the frame function; an idle frame 1.53 -> 0.14 ms (cloud, 1600x900), frame function 57 -> 35 ms a second at 40 fps. Tool: tools/perf/raf_census.py. Found on the way: at rest the page still draws frames for the mixer's cable dots (34 paths restyled 30 times a second) and the logo, and lfMvTick costs 0.6 to 0.9 ms a frame idle (PM). Next: PX 2b cable dots, PX 1b the other loops.
- PX 2b v0.723: the mixer's cables (svg.cabs) on their own compositor layer: the dots' 30 steps a second no longer raster the mixer under them; raster 159 -> 107 and 195 -> 136 ms a second at rest, 91 -> 67 and 133 -> 116 playing (4k, cloud, software raster, 2 rounds); same pixels.
- PX 2c v0.738: the frame's read phase: the devices glass's offsetParent read no longer forces a page layout ~3 times a second: glass 3.01 -> 0.14 ms a frame, forced style/layout in scripts 39 -> 27 ms a second (cloud, 4k). Tool: tools/perf/layer_census.py.
- PX 2d v0.745: with Settings open, AB2.tick measured its hidden About-card canvas every frame (the card shows the FB mark, the canvas is display:none, so it never cleared its dirty flag) and forced a page layout each frame: now it returns while the mark is shown. Scripts 15.6 -> 12.1 ms a frame with mixer + Settings + devices open (cloud, 4k). Harness: `--settings` opens the Settings window (frame_budget.py, style_trace.py).
- PX 2e v0.751: three box reads go to the frame's read phase (`pxSoon`): lfCtlFade's fade (the Mac's 'upd 0.60 ms a frame' while the mouse moves), the pans' scopes (ufScTick) and ovReach: with the pointer moving, forced style/layout inside scripts 92 -> 35 ms a second (cloud, 4k, Settings open). Layers checked (layer_census --settings): 133 layers, the 31 pan-scope canvases are not the commit cost (hiding them changed nothing; reverted).
- PX 2f v0.757: the report names anonymous animation-frame callbacks while it records ('anon: fn'), for the Mac's 'unnamed 0.71 ms'. Found with style_trace `--eval` (cloud, 4k, Settings open): Commit 36 ms each = the arrangement canvas (hidden: 8 ms; mixer, Settings, devices: no change) -> PA 1b; Layerize 8.4 ms a frame comes from frame0 (off: 0.5) but not meters, mixer, visualisers, glow, read-outs, glass, drawArr (each and all off: unchanged): bisect the rest next.
- PX 2h to 2j (tools, not applied): Layerize is all-or-nothing per commit (any box changing bounds, clip-path, filter or a written transform); ready: px2h_edit.py, px2j_edit.py. PX 2l (tried 6 Dec 20:40 UTC, NOT applied): the header pans' stereo fan loop read each box after the last one's writes (24.6 forced layouts a second, the biggest forced row); boxes first, then writes (px2l_edit.py): forced layout gone, but the same layout moves into the frame (style+layout 125 -> 107 ms a second, page work a second 725 -> 698 and reversed 727 -> 700: noise). Forced reads only cost when the dirt differs: do not retry.
- PX 2k v0.806: Animations off ('body.fxstill *' gives every element a 0.01 ms transition of every property): the frame's own writes (meters, arr's transform, time display, Play glow, time flag) no longer start ~one transition each a frame: main thread 94.8 -> 84.4 ms a frame (cloud 4k, zero mode).
- PX 3a v0.793: the playhead layer and its time flag glide by Web Animations while they travel (follow off, Edge): on the playhead's own frame Layerize 88 -> 12 ms a second (cloud 4k); the full page unchanged until the last triggers go: with 3a + px2h + px2j (follow off, mixer closed) Layerize 6.4 ms a commit, of it the Play button's glow ('filter' each frame) 6.4 -> 2.3 when knocked out; center follow: arr's SUBPX transform. PX 3b (run 15, not applied): restarts and lag fixed (px3b_edit.py, px3b_test.py 8/8); cloud: Layerize 8.1 -> 6.3/7.1 ms each with 2h+2j, Commit does not grow with #arr hidden (its growth was the software copy of the arrangement canvas), main thread within noise: apply 2h+2j+3b after PA 1b (Center follow by compositor).
- PX 1b v0.731: the Map strip's analysers (lfMvTick) and the device strip's width field (s1Loop) rest with the frame function (one decision a frame, `pxDecide`); smStill keeps one MediaQueryList: idle frame loops 1.52 -> 1.10 ms a frame (cloud, 3 rounds).
- PA 1a v0.708: no whole-canvas kept copy (uvKeep) and no tile preparation while Center/Stay follow plays: arrangement 19.5 -> 2.2 ms a frame (4k, tiles on as on the Mac), 22.7 -> 4.2 (gate). Next: PA 1b follow by compositor (docs/lanes/pa-next.md).
- PA 2 v0.715 / PA 3 v0.725: dock heights kept (ResizeObserver); header column placing skips unchanged writes: arrangement 2.60 -> 2.03 and 2.60 -> 2.36 ms a frame (4k).
- PM 1 v0.710: paTick keeps its parameter list (rebuilt on a structure change or once a second): paTick 9.2 -> 2.7 ms a second playing (4k), 7.0 -> 2.9 (gate). Next: lfMvTick, then PM2 (docs/lanes/pm-next.md).
- PM 1b v0.720: lfMvTick at rest: the Map strip's analysers stop redrawing once nothing shown changes, no forced layout from lfMvVis, stereo dots in one pass: lfMvTick at rest 8.4 -> 2.8 ms a second (4k, profiler). Next: PM2 (docs/lanes/pm-next.md).
- PM 3a v0.733: the mixer at rest: once every strip is silent and settled, drawMixer skips the strips' pictures and the fader veils (wake on sound, input, resize, rebuild): idle drawMixer 8.4 -> 4.9 ms a second (4k), 9.1 -> 4.4 (gate), cloud profile. PM 3b v0.747: mxsTick, pans, inmVis rest too, master read-outs on change (~0.08 ms a pass).
- PM 2a v0.740: the Compressor's display draws its still part once (grid, scale, curve) and copies it in: a draw 0.56 -> 0.33 ms at 4k incl. raster, same pixels. Finding for PX: every canvas font change after a DOM write forces a restyle; moving one painter just moves it to the next. Next: PM2b the other displays.
- PM 2b v0.752: the Pro EQ's display keeps its still part (grid, labels) in the page-hosted still canvas (pm2Host: outside the page Inter draws differently): a draw 1.30 -> 0.92 ms at 4k incl. raster, same pixels. Next: PM3 playing (drawMixer per changed strip, w9PanTick).
- PM 3c v0.758: the pans' stereoscope while playing keeps its strip list and measures a pan only when its box changed (ResizeObserver): a pass with the frame's layout 2.51 -> 0.56 ms at 4k, 2.46 -> 0.63 at the gate size, same pixels. Next: drawMixer per changed strip, then lfMvTick playing.
- PM 4a v0.765: lfMvInit returns before its page search once built; the mixer's row and master box kept (pm4Q): at 4k lfMvTick -12 %, drawMixer -18 % (cloud profile). Next: drawMixer per changed strip, lfMvTick's FFT and keyboard.
- PW 1 v0.702: no notes or background renders into the web engine while 421Brain plays: notes 233 -> 0, audio nodes 490 -> 6 per 4 s.
- PW 2 to 12 (v0.709 to v0.798): 421Thalamus-played tracks sleep in the web engine, the AudioContext is suspended while it plays (own clock), the dynamics and Ducker displays, the click, armed tracks, LFO wakes, loop passes, the stopped state, Play, Stop and an engine restart no longer wake it: live worklet processors 8 -> 0, web engine load 31 % -> 0 (headless, stand-in engine). PW 4a/4b: knob checks and automation on change only (main thread 20 -> 4.5 and ~150 -> ~27 ms a second).
- PA 5 v0.768: the Map (overview) skips frames where following alone moved it under one device pixel (30 a second floor): drawMap 0.078 -> 0.018 ms a frame at 240 Hz in page (pa_hz.py, 4k); cloud 10 fps unchanged. Next: PA 1b follow by compositor (docs/lanes/pa-next.md).
- PM 3d v0.773: the meters' box heights from one ResizeObserver instead of a clientHeight read mid-pass: 4k 2.12 -> 1.89 layouts and 6.88 -> 6.10 restyles a frame (gate within noise). Next: lfMvTick's FFT and keyboard (docs/lanes/pm-next.md).
- PM 4b v0.779: the spectra of 421Thalamus's samples (nbMSpec, nbTpSpec) with kept arrays, a window table and sqrt: 0.65 -> 0.33 ms a frame at 4k, 0.62 -> 0.29 at the gate size (cloud, stand-in engine), identical Float32 values. Next: lfMvTick's keyboard (NI_hrDraw) and wave, then other displays' still parts (docs/lanes/pm-next.md).
- PM 5a v0.787: the harmonic ruler's piano strip (NI_hrDraw, drawn under the Map strip's spectrum 120 times a second at 240 Hz) replays a kept list: 0.386 -> 0.330 ms a draw at 4k, 0.398 -> 0.346 at the gate size (in-page A/B, raster counted), same pixels. Next: skip Map strip draws without new engine data (docs/lanes/pm-next.md).
- PA 7 v0.782: Lead and a chasing Edge get PA 1a (no tile kept copy) and PA 6 (paFollowX, Edge eases a true view PAFX.ex): Edge drawArr 6.5 -> 2.1 ms a frame, Lead 10.9 -> 4.1 (4k, 240 Hz in page, tiles on; tools/perf/pa/pa7_hz.py). Next: PA 1b follow by compositor (docs/lanes/pa-next.md).
