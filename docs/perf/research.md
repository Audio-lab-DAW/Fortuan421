# Speed research: rows 15 to 25 of docs/perf/later.md, and extra techniques (task API, 7 Dec 2026)

The user (7 Dec 02:00): "do deep research online on how to do all of these the best way ... I'm looking for the best performance we can have while still keeping all the effects."
Part 1 of the BIG FIRST line. Written for THIS app: Electron 45 (Chromium) on macOS, a 4K 240 Hz screen, index.html as one page, the native engine (421Thalamus) in its own process behind desktop/native-engine.js.

## What the app already has (checked in the code, 7 Dec)
- **Cross-origin isolation is already on.** desktop/main.js serves the page from a private scheme with `Cross-Origin-Opener-Policy: same-origin`, `Cross-Origin-Embedder-Policy: require-corp`, `Cross-Origin-Resource-Policy: same-origin` (main.js 162-179). So `self.crossOriginIsolated` is true in the app, and SharedArrayBuffer, Atomics, OffscreenCanvas in workers and precise timers all work. Nothing to enable. (The browser copy of the page on GitHub Pages is NOT isolated: every shared-memory path needs a fallback, like the meter path at index.html ~12035 already has.)
- **Throttling is already off** (`disable-renderer-backgrounding`, `disable-background-timer-throttling`, `backgroundThrottling:false`), GPU rasterization and zero-copy are on (main.js 71-77).
- **The glass engine (AudioLabGlass, index.html ~23720) already uses a dual Kawase pyramid** (blur cost grows with levels, not radius: the best known method) and draws every glass surface as one quad in one shader. There are up to 5 separate engines, each with its OWN WebGL2 context and its own pyramid: GLE (arrangement), GLF layers (up to 3, `GLF.max`), DVG (devices). PR2 measured: playing, mixer + devices open, cloud: GPU ~885 ms a second busy, almost all glass; Glass -> Solid 1.9 -> 20 fps.
- One OffscreenCanvas in a worker exists already (export particles, ~10375): the pattern works in this app.
- Engine read-outs arrive as `meters` events: engine process -> main process -> `webContents.send('al:native-ev')` -> preload callback -> several listeners (nbMIn, nbTpIn, mdHgNat). Each event is a structured clone of a plain object, copied twice.
- 178 requestAnimationFrame call sites, 133 2D canvases, 2 `contain:` rules, no `content-visibility`, no `desynchronized` canvas.

## Row by row: the best way here, what can go wrong, how to measure

### 15. Glass and light engine (do first: by far the biggest measured cost)
Best way, in order of gain:
1. **Draw only on change.** Each engine renders only when its inputs changed: panel rects, light position, the backdrop under a panel (scene version number from the arrangement / mixer), level of the sound behind it when a light follows the sound. Keep a dirty flag per engine and a `sig` of the inputs; `render()` returns at once when the sig is unchanged. While idle: zero GL calls (check with the GPU timer below).
2. **Cache the blurred backdrop.** The pyramid of a still backdrop is the same every frame: keep the last pyramid texture and redo it only when the backdrop's version changes (scroll, zoom, clip edit, theme). While playing, only the playhead strip changes: redo the pyramid only for the dirty rectangle (scissor + viewport on the dirty rect, levels padded by the blur radius), not the whole 4 MP.
3. **Blur at lower resolution on 4K.** Blur is low frequency: the deepest levels already run at 1/4 to 1/16. The first level can start at half size on a DPR 2 screen with no visible change; only the sharp copy and edges stay full size (PR2's `sharpRegs` already limits the sharp copy to the faces).
4. **One context instead of five** (later step, bigger change): one full-window WebGL2 canvas above the page, every glass panel drawn there with `gl.viewport` + `gl.scissor` per panel (webglfundamentals 'multiple views'). Saves duplicate pyramids where layers overlap, removes 4 compositor layers and stays far from Chromium's limit of 16 live WebGL contexts (the 17th makes the oldest one lose its context). Risk: z-order with DOM between glass layers (GLF layers sit between DOM layers on purpose); so do 1 to 3 first and measure before trying 4.
5. **Light cache (the user, 01:56).** Glows, pulses, beat flashes: render each to a small texture keyed by (effect, size step, colour, strength step, theme), reuse; LRU with a fixed byte limit (e.g. 32 MB of textures), cleared on theme or zoom change; beat-synced loops reuse frames per bar position (key includes the 1/32-bar step). Count hits and misses and show the hit rate in the Performance report.
6. **Level of detail only when late:** when PX's frame scheduler sees the frame over budget, drop the pyramid one level (cheaper blur) for that frame; never drop an effect.
What can go wrong: a stale cache (forgetting an input in the sig) shows an old backdrop: make the sig include everything `render()` reads and test by changing each input once; GPU memory: count texture bytes in `stats`; context loss: every cache must rebuild after `webglcontextrestored` (the engine already has onLost/onRestored).
Measure: tools/perf/frame_budget.py --report (per-area times), GPU process ms a second (PR2's report), and `EXT_disjoint_timer_query_webgl2` GPU timers around each pass (where available; null on SwiftShader), the engine's own `stats.draws / pyramids` per second, idle check: draws per second must be 0 when nothing moves.

### 16. Drawing off the main thread (OffscreenCanvas in a worker)
Best way: `canvas.transferControlToOffscreen()`, post the OffscreenCanvas to a dedicated worker, draw there with the worker's own `requestAnimationFrame` (Chrome 69+, dedicated workers only). The main thread keeps only input and layout. Good first targets: canvases that draw every frame from data, not from DOM: meters, scopes, spectrum, the Visualizer. The glass engines can move too (WebGL2 works in workers) but their backdrop comes from the page's scene: move them after row 15.
What can go wrong: a transferred canvas can no longer be read or resized from the page (resize by message); worker start costs ~tens of ms and memory per worker: use ONE drawing worker for all moved canvases, not one each; code inside a worker cannot touch LOOK, DOM or fonts loaded by CSS (load fonts with FontFace in the worker, send theme tokens by message on theme change); a canvas inside the glass backdrop (sampled by the engine) cannot be read after transfer, so keep those on the page; screenshots in tests still work (the compositor shows the canvas).
Measure: main-thread script ms per frame before/after (frame_budget.py), the worker's own frame time, and that a busy main thread (e.g. 200 ms loop in a test) no longer stops the meters.

### 17. Engine data through shared memory
Finding: a SharedArrayBuffer cannot cross processes. The engine runs in another process, so "shared memory from the bridge" is only possible between the page and its own workers. Best way here:
- Replace the double relay with a **direct MessagePort**: main.js creates a `MessageChannelMain`, gives one port to the engine side and one to the page (`webContents.postMessage('port', null, [port])`); the page forwards the port to the drawing worker of row 16 (MessagePorts can be sent on to workers). Meter blocks travel as one Float32Array per event (transferable, no object per track), straight into the worker: no main-process hop, no parsing on the page's thread. This is 'NB needs' work (native-engine.js and the engine's event format).
- Inside the page: the worker that receives the data writes it into a SharedArrayBuffer ring (Atomics for the write index) that any page-side reader can read without messages, as the web meter path already does (~12035).
What can go wrong: the preload is sandboxed (contextIsolation, sandbox: true): ports come in through ipcRenderer and must be handed to the page with `window.postMessage(..., [port])` from the preload (Electron's documented pattern); keep the old event path as fallback for one release; the browser copy has no engine anyway.
Measure: main process CPU per second while playing, renderer script time in the `meters` listeners (frame_budget --report by name), garbage per second (performance.memory / trace).

### 18. One GPU renderer for all meters and scopes
Best way: one WebGL2 canvas per panel (mixer, header strip), every meter bar and peak line as an instance (`drawArraysInstanced`, per-instance attributes: x, width, level, peak, colour index), one draw call per panel; scopes as line strips from a data texture. Instancing is the documented way to draw many same-shaped things in one call (developer.chrome.com 'rendering scenes with thousands of objects', webglfundamentals 'instanced drawing').
What can go wrong: each new canvas is a new WebGL context: with 5 glass contexts already, put meters in the SAME context as row 15's step 4 or keep them in 2D with row 19 (fewer draws); text (dB numbers) stays 2D or uses row 21's digit atlas; colours must come from theme tokens (upload as a small uniform array on theme change).
Measure: number of canvases and layers (tools/perf/layer_census.py), draws per frame, frame time with the mixer open.

### 19. Tiered refresh
Best way: one scheduler (PX's `pxSoon` / read phase) owns the single rAF; each client registers a tier: 'every frame' (playhead, follow), 'half' (meters, scopes: every 2nd frame at 240 Hz = 120 a second), 'slow' (numbers and text: 30 a second), 'on change' (still parts). The scheduler calls a tier only on its frame slot and staggers the slots (meters on even frames, scopes on odd) so the work spreads. Use the frame timestamp, not a counter, so 120 Hz and 60 Hz screens get the same visual rates.
What can go wrong: meters that look stepped: keep peak-hold and falloff computed from time, not frames; one-off loops that call rAF directly bypass the tiers (raf_census.py finds them: 178 call sites).
Measure: rAF callbacks per second by name (raf_census.py), script ms per frame, visually the same in a 240 Hz recording.

### 20. Picture atlases
Best way: pre-draw knobs, buttons and icons once per theme and size into one canvas (or ImageBitmap via `createImageBitmap`) per theme, then `drawImage` from it at integer device pixels with no scaling (MDN 'Optimizing canvas', web.dev 'canvas performance'). For knobs, draw the still parts (ring, ticks, cap) from the atlas and only the moving pointer arc with a path.
What can go wrong: blur from fractional positions or from drawing at a different DPR: key the atlas by DPR and size and round positions; memory: one atlas per theme and DPR, rebuild on theme change, drop old ones; drawing many small paths in one batched path can be faster than sprites for simple shapes (ag-grid benchmark: batched path 15 ms vs sprites 67 ms for 100k points): measure, keep paths where they win.
Measure: device redraw time (frame_budget per area) with all knobs moving.

### 21. Number-text cache
Best way: per (font, size, colour, DPR) a small atlas of the glyphs '0-9 . - + , : dB Hz ms % k' drawn once; read-outs built by copying glyphs with tabular (equal-width) digits (the app's font scale already uses equal-width digits). Plus a cheap rule everywhere: never assign `ctx.font` (or fillStyle) when it equals the last value set on that context; Chromium caches parsed font strings, but a miss parses CSS and, for the first use, can force a style recalculation.
What can go wrong: kerning and units with letters (use the cache only for digits and the fixed unit set; other text stays fillText); theme change: clear the cache.
Measure: restyles per frame (tools/perf/style_trace.py), 'Recalculate style' in the trace, device display time.

### 22. Waveform levels of detail
Best way: per audio clip a min/max peak pyramid at fixed samples per pixel (e.g. 64, 256, 1024, 4096, 16384), built once in a worker after load and kept with the clip; drawing picks the nearest finer level and draws only the visible part (the BBC peaks.js / waveform-data.js pattern; wavesurfer draws only the visible window). Store as Int8 or Int16 arrays (small, transferable).
What can go wrong: memory on long files (5 levels of Int16 min/max add ~2.7 % of the sample data); edits and stretched clips must rebuild or map levels; lane A owns waveform drawing: build the levels as data with a hook and let lane A's drawer read them.
Measure: zoom and scroll frame time on a 10-minute stereo clip.

### 23. Virtual lists
Best way: build only the rows in view plus a small margin for the track list, browser and long menus (a fixed row height makes it a simple index range; a spacer element keeps the scrollbar right). For lists that are long but not huge, `content-visibility: auto` with `contain-intrinsic-size` gives most of the gain with no code change (web.dev: ~7x faster rendering on chunked content).
What can go wrong: find-in-page and keyboard focus need the row to exist (create on focus); screen readers: keep `aria-rowcount`/`aria-rowindex`; `content-visibility:auto` must not be put on things in view at start-up.
Measure: element count (8853 measured), layout ms when opening the browser.

### 24. No garbage in the frame
Best way: in every per-frame path reuse arrays and objects (allocate once, fill in place), typed arrays for numbers, no closures, `.map`, template strings or spread created per frame, no `getBoundingClientRect` objects kept. V8's minor GC ("scavenge") is short (about 1 ms) but stops the thread and cannot be split; fewer allocations = fewer scavenges.
What can go wrong: pooled objects that keep old data: reset on reuse; do not pool where nothing is measured (web.dev: pools are not a silver bullet).
Measure: 'Minor GC' events per second and their ms in a trace while playing; allocation profile in DevTools; long frames from the Long Animation Frames API (row 27).

### 25. CSS containment
Best way: `contain: layout paint style` (or `strict` with an explicit size) on every fixed-size panel: mixer, device dock, header column, browser, piano roll, each device frame; `contain: size layout paint` on canvases' wrappers so a canvas resize stays local. `content-visibility: hidden` for closed panels that are kept in the DOM (keeps their render state, costs nothing while hidden).
What can go wrong: `contain: paint` clips children (tooltips and menus that hang out of a panel must be outside it); `size` containment collapses a box without an explicit size; `contain` creates a stacking context and a containing block for fixed children (glass `position:fixed` children move): test each panel with screenshots.
Measure: 'Recalculate style' and 'Layout' ms per frame and the number of elements each recalculation touches (style_trace.py).

## Extra techniques found (new rows 26 and up in later.md, ranked by expected gain)
| # | What | Why it fits here | Expected gain |
|---|---|---|---|
| 26 | Idle means idle: every rAF loop stops itself when nothing changes and restarts on the event that changes it (uf-next already lists lfMvTick, s1Loop, loop, frame running at 60 fps while idle) | the cheapest big win for battery and the 240 Hz screen; raf_census.py finds them | idle CPU to near 0; frees every frame while playing too |
| 27 | Long Animation Frames observer in the Performance report (`PerformanceObserver` type `long-animation-frame`, Chrome 123+): which script made each frame over 50 ms (or over 4.2 ms at 240 Hz, from its own timings) | gives every later row a before/after by name in the user's own app | measuring tool (no direct gain) |
| 28 | Engine events by direct MessagePort with one transferable Float32Array (row 17's first half), so the main process no longer copies every meter event | removes one process hop and object building per event | main-process CPU while playing, less garbage |
| 29 | GPU timers (`EXT_disjoint_timer_query_webgl2`) per glass pass in the engine's stats | shows which pass costs what on the real Mac GPU | measuring tool for row 15 |
| 30 | Canvas state cache: skip setting font, fillStyle, strokeStyle, lineWidth, globalAlpha when unchanged (a thin wrapper per hot context) | many device and meter draws set the same font each frame | fewer restyles (row 11) |
| 31 | Integer-pixel drawImage, no scaling in drawImage, tightly sized offscreen canvases | cheaper copies; no blur | small, everywhere |
| 32 | `desynchronized: true` for one opaque fast canvas (the playhead line or the meter strip) | bypasses the compositor's queue: lower latency, less work per frame | try and measure; can tear, keep only if it looks the same |
| 33 | `content-visibility: hidden` for closed panels and pages kept in the DOM (Settings pages, hidden docks) | no style or layout for things you do not see | smaller style work while they are closed |

## Recommended build order (one row per session, each measured, reverted when no gain)
15 (steps 1, 2, 3, 5; then 4 if still needed) -> 26 -> 19 -> 24 -> 30/21 -> 25/33 -> 20 -> 18 -> 16 -> 28/17 (NB needs) -> 22 -> 23 -> 31, 32. Rows 27 and 29 are measuring tools: add them with the first row that needs them.

## Sources
- OffscreenCanvas in a worker: https://web.dev/articles/offscreen-canvas , https://developer.mozilla.org/docs/Web/API/OffscreenCanvas
- rAF in dedicated workers (Chrome 69): https://developer.mozilla.org/docs/Web/API/DedicatedWorkerGlobalScope/requestAnimationFrame , https://groups.google.com/a/chromium.org/g/blink-dev/c/hRZ_P2o-aEk
- Cross-origin isolation, SharedArrayBuffer: https://web.dev/articles/coop-coep , https://developer.chrome.com/blog/enabling-shared-array-buffer
- Electron MessagePorts (direct channels, no relay through main): https://www.electronjs.org/docs/latest/tutorial/message-ports , https://www.electronjs.org/docs/api/message-channel-main
- WebGL context limit (16, oldest lost): https://groups.google.com/a/chromium.org/g/graphics-dev/c/fmNedEEAYpA , https://webkit.googlesource.com/WebKit/+/70e10861eb2fbd9d0862fd8702874c25ae5d8bfd%5E%21
- Many views in one WebGL context (viewport + scissor): https://webgl2fundamentals.org/webgl/lessons/webgl-multiple-views.html
- Instancing, draw calls: https://developer.chrome.com/docs/modern-web-guidance/guides/performance/large-scene-rendering , https://webglfundamentals.org/webgl/lessons/webgl-instanced-drawing.html , https://developer.mozilla.org/docs/Web/API/WebGL_API/WebGL_best_practices
- Dual Kawase blur: https://community.arm.com/cfs-file/__key/communityserver-blogs-components-weblogfiles/00-00-00-20-66/siggraph2015_2D00_mmg_2D00_marius_2D00_notes.pdf , https://blog.frost.kiwi/dual-kawase/ , https://www.intel.com/content/www/us/en/developer/articles/technical/an-investigation-of-fast-real-time-gpu-based-image-blur-algorithms.html
- Canvas performance, pre-rendering, integers: https://web.dev/articles/canvas-performance , https://developer.mozilla.org/en-US/docs/Web/API/Canvas_API/Tutorial/Optimizing_canvas , https://blog.ag-grid.com/optimising-html5-canvas-rendering-best-practices-and-techniques
- Canvas font cache in Chromium: https://codereview.chromium.org/1188663005 , https://developer.mozilla.org/docs/Web/API/CanvasRenderingContext2D/font
- Low-latency canvas: https://developer.chrome.com/blog/desynchronized
- Layers and compositor-only properties: https://web.dev/articles/stick-to-compositor-only-properties-and-manage-layer-count , https://www.chromium.org/developers/design-documents/gpu-accelerated-compositing-in-chrome/
- CSS containment, content-visibility: https://developer.mozilla.org/docs/Web/CSS/Guides/Containment/Using , https://web.dev/articles/content-visibility , https://developer.chrome.com/docs/modern-web-guidance/guides/performance/defer-rendering-heavy-content
- Garbage collection: https://v8.dev/blog/trash-talk , https://v8.dev/blog/orinoco , https://web.dev/articles/speed-static-mem-pools
- Long Animation Frames: https://developer.chrome.com/docs/web-platform/long-animation-frames , https://developer.mozilla.org/en-US/docs/Web/API/Performance_API/Long_animation_frame_timing
- Waveform levels: https://github.com/bbc/peaks.js , https://github.com/bbc/waveform-data.js
