# Speed work left for later (task API, 6 Dec 2026, 21:30 Brussels)

Plain list from docs/perf/plan.md, the speed lanes' cheat sheets (docs/lanes/px-next.md, pm-next.md, pw-next.md, pa-next.md)
and their 'complete' log entries. "Saves" is the lane's own measured or expected number (cloud, 4k unless said).
State on 6 Dec 21:30: PM and PW have logged complete; PA was reopened at 16:45 for its four items; PX has wind-down runs left.
The API lane takes only items of a lane that has logged complete (and not reopened); the others stay with their lane.

| # | What | Saves (about) | Lane | Can API take it now? |
|---|---|---|---|---|
| 1 | Arrangement drawing culled to the redrawn rectangles (drawArr skips what is outside) | first step of 2; less script per follow frame | PA (reopened, item 1) | DONE by PA 10 (v0.838): clip loop 6.6 -> 0.15 ms at 4K |
| 2 | PA 1b: follow scrolling moved on the compositor, not a redraw | follow frames 2 ms -> near 0 script; ends Layerize per frame | PA (item 2) | DONE as tried (API, 7 Dec): pa4.py re-applied on v0.866, gate size, cloud: page CPU 310 -> 505 ms a frame, fps 1.8 -> 1.1: worse, not applied (as PA found); only worth a retry measured on the Mac GPU |
| 3 | Ruler and overview cached the same way | part of the ruler's and overview's draw per frame | PA (item 3) | SKIPPED (API, 7 Dec): 'the same way' is row 2's strip method, which measured worse; the overview while following was already cut by PA 5 |
| 4 | No forced restyle at the start of an arrangement redraw (first canvas font set); no ~88 % canvas copies per frame scrolling with follow off | restyle ~3.7 ms a frame; two big copies a frame | PA (item 4), needs PX's write phase | No: PA's |
| 5 | PX 3b (Play button glow on the compositor) + 2h + 2j (meters in fixed boxes) applied together | Layerize 8.1 -> 6.3/7.1 ms each | PX, after PA 1b | No: PX's |
| 6 | Center follow's per-frame SUBPX transform as a Web Animation | the last per-frame Layerize trigger | PX or PA 1b | No |
| 7 | Cloud Commit: the software copy of the arrangement canvas (compare with #arr hidden: 20 -> 13 ms) | up to 7 ms a commit (cloud only) | PX | No |
| 8 | paTick, clockTick, refSync, drawAtom, hxTick box reads into pxSoon (read phase) | restyle 3.7 ms each | PX | 8a DONE v0.877 (API, 7 Dec): the live fix timer for the header pan fans read each header's box after the previous header's writes (one forced layout per header, ~20-49 a second); now all reads first: ~2 a second (style_trace, gate). Next forced ones (style_trace): canvas font set in drawArr (set:31012), lspFadTick, ingComp font, fxGlassSync, inlMx. |
| 9 | PX4 flags (Chromium switches) | unknown, measure first | PX | No |
| 10 | Map strip's wave and stereo dots at 120 draws a second | Map strip ~0.84 ms a frame at 240 Hz | PM (complete) | No: needs a look decision by the user first |
| 11 | Device displays' font changes forcing restyles | part of restyles 6.1 ms a frame | PM (complete) | No: needs PX's write phase (PX running) |
| 12 | lfMvTick onto PX's frame scheduler | lfMvTick 2.8 ms a second at rest | PM (complete) | No: the scheduler does not exist yet (PX) |
| 13 | Meters in one canvas per panel (PX3) | fewer layers and draws per frame | PM / PX | No: PX's |
| 14 | PW 3c: the EQ spectrum read from 421Thalamus | web analyser off while the engine plays | PW (complete), belongs to task EQS | No: task EQS's |

## What waits on what
- 1 -> 2 -> 3 (PA), then 5 and 6 (PX). 4, 8, 11 need PX's read/write phases. 12 needs PX's frame scheduler.
- When PX logs 'task PX complete' and PA logs complete again, the API lane's standing 'speed work left for later' line takes the
  first open row here with that lane's rules (tools/perf/frame_budget.py before and after; no gain = revert; same picture).
- 10: APPROVED by the user (7 Dec 01:53): "yes, you can redo it 60 times a second if it will save a lot of CPU and frames".
- 10 needed the user: "may the Map strip's wave and stereo dots move at 60 draws a second instead of 120?" (looks a little less smooth).

## Added by the user (7 Dec 01:53)
| 15 | The glass and light engine (GL engine: the glass panels, the lights, reflections and glows that follow the pointer and the sound): measure what it costs per frame while playing and while idle (tools/perf/frame_budget.py, per area), then make it cheap without changing how it looks: draw only when a light, a panel's position or the sound behind it changed; cache the still parts (blur, backgrounds, reflections) and reuse them; one shared GL context and one pass for all glass instead of one per panel; nothing per frame while idle; a lower level of detail only when the frame scheduler is over budget. | the user expects a lot: "that's probably taking up a lot of frames" | API lane | IN PROGRESS: 15a done v0.871 (flats pyramid only around its faces: graphics -14 %, page -5 % a frame playing, gate size, cloud); 15b tried, NOT applied (band rebuild of the arrangement glass when only the playhead moves: same pixels, no measurable gain; tools/perf/api/api15b.py); the light cache belongs to task LSP's light engine while LSP is active (note in the log); what is left in 15: the mixer layer's per-frame work (meter pictures change every frame), one shared context |
- 15, the user (7 Dec 01:56): a CACHE for recurring light effects: "when you have the same thing happening over and over again, or the same light reflecting". Keep a small cache of finished light pictures keyed by what makes them (effect, size, colour, strength, position step, theme), so a repeating glow, pulse, beat flash or reflection is drawn once and then reused; loops in time with the music reuse their frames each bar; a fixed memory limit with the least used dropped first; cleared on theme or zoom change; measure the hit rate and the ms saved, and show the hit rate in the performance report.

## More techniques (scheduling chat with the user, 7 Dec 02:05); the API lane takes them after row 15, each measured, reverted when no gain, same look
| 16 | Drawing OFF the main thread: meters, scopes, spectrum and the glass layer drawn by a Web Worker into an OffscreenCanvas (transferControlToOffscreen), so the page's own thread only handles clicks and layout | the biggest structural win: script per frame on the main thread drops by what those areas cost | API |
| 17 | Engine data through SHARED MEMORY (SharedArrayBuffer ring buffers with Atomics, filled by the bridge), read straight by the drawing worker: no message parsing or object creation per frame | removes per-frame parsing and garbage | API with an 'NB needs' for the bridge side |
| 18 | ONE GPU renderer for all meters and scopes: every meter bar, peak line and scope trace drawn as instances in one WebGL draw call per panel instead of one canvas each | fewer canvases and layers (128 canvases measured) | API |
| 19 | TIERED refresh: the playhead and what follows the music at 240 a second, meters and scopes at 120, numbers and text read-outs at 30, still parts only on change | most areas draw half or a quarter as often | API |
| 20 | Picture ATLASES: knobs, buttons and icons pre-drawn once into one sprite sheet per theme and size, then copied, not drawn with paths each time | cheaper device and mixer redraws | API |
| 21 | A NUMBER-TEXT cache: digits and units pre-drawn as small pictures, read-outs built from them (no font layout per change) | ends the restyles from font changes (row 11) | API |
| 22 | WAVEFORM levels of detail: each audio clip's peaks kept at several zoom levels (like map tiles), so zooming and scrolling pick the ready level | smooth zoom on long audio | API |
| 23 | VIRTUAL lists: the track list, browser and long menus build only the rows you can see | fewer of the 8853 elements | API |
| 24 | No garbage in the frame: reuse arrays and objects (pools, typed arrays), so the garbage collector never pauses a frame | removes random long frames | API  24a DONE v0.875 (7 Dec): measured with heap sampling while playing (gate, solid): biggest single source was lane A's mapKey (~45 KB a frame), now two 32-bit hashes, not visible in the sample any more. Next sources (heap.py in the log): audio schedule, lfSgRec/wave/lfMvDots (Map strip), mxsTick, dbN destructuring in paTick, dsA1Lines, ingComp, bgfKey (each 0.2-0.9 MB in 16 s). |
| 25 | CSS containment (contain: strict, content-visibility) on every panel, so a change inside one panel never makes the browser re-check the others | smaller style and layout work | API |

## Row 15 measurements from task PR2 (7 Dec 2026, 02:00 Brussels; PR 40, v0.864)
- Cloud (SwiftShader), gate size, playing, mixer + devices open: the GPU process is ~885 ms a second busy and almost all of it is WebGL command buffers, i.e. the glass engine. Glass -> Solid: 1.9 -> 20 fps (GPU 885 -> 2 ms/s). Light engine layers hidden: no change. Page copies (UVP) off: no change. Mixer closed: 1.9 -> 4.1 fps. Sharp copy off (sharp:0): 1.9 -> 2.6 fps.
- Per frame while playing every engine re-renders: GLE pyramid + faces, the mixer's GLF layer two scene draws (pyramid + sharp copy at up to 4 MP) + flat pyramid + faces. Cheap next targets: the GLF scene/flat pyramid only where faces are (like sharpRegs), and faces redrawn only where the backdrop under them changed.
- Done in PR 40: `sharpRegs` (the sharp copy only under the faces that use it, same pixels). Measure with the in-app report (Performance > Record 60 s, now with by-name times, long frames, per-second CPU of page/GPU/audio, and a Chromium trace in the desktop app) or /tmp-free: `AL_CHROME=/usr/bin/google-chrome python3 tools/perf/frame_budget.py --size gate --secs 8 --report`.


## Extra techniques from the research (task API, 7 Dec; details and sources in docs/perf/research.md), ranked by expected gain
Build order for everything (research.md): 15 -> 26 -> 19 -> 24 -> 30/21 -> 25/33 -> 20 -> 18 -> 16 -> 28/17 -> 22 -> 23 -> 31, 32; 27 and 29 are measuring tools added with the first row that needs them.
| 26 | Idle means idle: every rAF loop stops when nothing changes (lfMvTick, s1Loop, loop, frame still run at 60 fps idle) | idle CPU near 0 | API  26a tried 7 Dec, not applied: the biggest idle cost found is lane O's ruler copy for the glass, uvRPaint, reading the ruler strip back from the GPU (getImageData) to hash it, ~720 ms a second idle in the cloud (raf_census --cpu); letting it wait for a redraw did not help because the arrangement redraws every ~4 s idle. Next: the hash without a read-back (or none), measured; and what sets dirty every ~4 s idle. smTick (Fractal rotation) is a visible animation: kept. 26b DONE v0.873 (7 Dec): the ruler copy stays on the GPU (no getImageData hash; copied again only after the arrangement redrew, its signature or size changed, or 10 s): idle getImageData 797 -> 0 ms a second, main thread idle 0 -> 645 ms a second (raf_census --cpu, gate, Glass); cloud fps too noisy (GPU-bound, <1 fps playing) to show it. Left in 26: lfMvTick, s1Loop, loop, frame idle loops. |
| 27 | Long Animation Frames observer in the Performance report (which script made a frame late) | measuring tool | API |
| 28 | Engine events by a direct MessagePort with one transferable Float32Array (no main-process relay) | main-process CPU and garbage while playing | API + NB needs |
| 29 | GPU timers per glass pass (EXT_disjoint_timer_query_webgl2) in the glass engine's stats | measuring tool for 15 | API |
| 30 | Canvas state cache: skip font/fillStyle/strokeStyle/lineWidth/globalAlpha sets that do not change | fewer restyles (row 11) | API |
| 31 | Integer-pixel drawImage, no scaling in drawImage, tightly sized offscreen canvases | small, everywhere | API |
| 32 | desynchronized canvas for one opaque fast canvas (playhead or meter strip) | lower latency; keep only if it looks the same | API |
| 33 | content-visibility: hidden for closed panels kept in the DOM | no style/layout for hidden parts | API |
- Note for row 17: a SharedArrayBuffer cannot cross processes; the engine's data reaches the page by MessagePort (row 28) and is shared only between the page and its workers.
- Light engine (task LSP thread, 7 Dec 02:50 Brussels, v0.867 -> PR 44 v0.870): engine script while playing is ~0 (a few 1.5 ms passes). The cost was Chromium's Layerize every frame (5.6 -> 8.8 ms a frame), 80 % from ~220 `.lspR` highlights with CSS masks on two pseudo-elements; PR 44 made them one box-shadow, no mask (now within noise). Lesson: static DOM with mask, mask-composite or filter costs Layerize on every repainting frame: hunt masked elements elsewhere (tools/perf/layer_census.py; hide a class, read Layerize from a devtools.timeline trace). Left: lit grain = 4 masked `b` per lamp (128 in headers), pools ~15 overlap layers / 4.8 MP GPU memory (a canvas per room would remove both). `lspFadTick` now ~30 a second instead of every frame.
