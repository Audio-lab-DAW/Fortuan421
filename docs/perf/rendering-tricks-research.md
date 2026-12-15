# Baking and rendering tricks: online research for Fortuan (15 Dec 2026)

Ilja asked (15 Dec, 14:00): "Any other things we can bake in or similar tricks? Do some research online." This list skips what is already
built (GPU raster + zero-copy, Graphite switch, discrete-GPU switch, half resolution / Extra light Dpr, frame caps and rate gates, the
stereoscope atlas, the shared header-scope canvas, mask-stop meters, held animations, one rAF batch, off-screen row culling, sleeping
Mixer strips with `content-visibility:hidden`, the #xltSoft shadow sheet). Two threads already work on part of this: "Bake static drawing
into cached pictures" (task BAK) and "Port invisible light-mode cuts" (task NLC: blurred shadows, canvas `shadowBlur`, Mixer canvas rate
and size). Ideas that fall in their areas are marked and were sent to them.

Target machine: 2017 MacBook Pro, i7-7700HQ, Radeon Pro 555/560, 1680x1050 at 2x. What we know: it is fill-rate bound (7.1 M drawn px,
GPU 80-136 % even in Lightest), and the page thread is busy with JS (lspPass, krwScan, uvPRun, vizFrame).

## Ranked list (gain for us / effort / risk)

| # | Trick | Expected gain | Effort | Risk | Owner |
|---|---|---|---|---|---|
| 1 | Graphics backend test switch: ANGLE OpenGL vs Metal on Intel/AMD Macs | unknown, can be large either way on old AMD drivers | tiny (built in this PR, off by default) | none while off | this thread |
| 2 | Find out whether Graphite is even on for the MacBook (Chrome shipped Graphite on Apple Silicon only) | tells us if the "Graphite" switch does anything there | tiny | none | report thread |
| 3 | Dials as pre-rendered filmstrips (sprite strips) instead of live SVG + light boxes | big: dial ticks were 16 % of all compositor property nodes; each turn re-rasters SVG | medium | DPR/size per design, memory (keep strips small, one atlas) | BAK |
| 4 | Motion level-of-detail: while zooming, scrolling or dragging, drop shadows, light bands and glass copies; bring them back 150-300 ms after rest | big during motion (the light engine re-adds boxes during zoom) | medium | a visible "snap" back to full look; keep it soft | NLC (light engine owner decides) |
| 5 | One WebGL canvas for all level meters and peak marks (instanced quads), instead of DOM bars | big for the page thread and layer rebuilds: no per-frame DOM writes for meters at all | large | must join the meter engine (cpu-rules), look must match | later, ask Ilja |
| 6 | Opaque canvases: `getContext('2d',{alpha:false})` for full-bleed canvases (arrangement `arr`, Mixer shared canvas) | medium on GPU fill: the compositor can skip blending under an opaque layer | small | glass copies read `arr`: check holes stay holes; the canvas must paint its own background | arr = BAK, Mixer canvas = NLC |
| 7 | Keep the closed Mixer alive under `content-visibility:hidden` and update only what changed on open, instead of rebuilding it (renderMixer ~830 ms + mxFit loop) | big for Mixer open time | medium | stale strips if an update is missed; memory stays used | Mixer owner (MXO area) |
| 8 | Rule: no `getImageData` on a GPU canvas in anything that runs while playing (checked: the old `uvRPaint` hash read-back is already replaced by task API 26b; the 5 other calls are one-off) | keeps it that way | none | none | everyone (cpu-rules) |
| 9 | Per-frame `putImageData` (30 sites, e.g. the spectrogram column painter) uploads CPU pixels each call: pre-render a 256-step colour strip once and `drawImage` slices of it | small-medium | small | none | BAK / lane E |
| 10 | Text as pictures: cache repeated canvas `fillText` (ruler numbers, meter dB labels, names) in a glyph/label atlas; draw with `drawImage` | medium (canvas text is one of the slowest 2D calls; ctx.font already caused style flushes) | small-medium | DPR, colour per theme | BAK |
| 11 | Visualizer / Map wave / spectrum drawing in a worker with `transferControlToOffscreen` (already used for one particle view) | medium for the page thread (vizFrame ~49 ms/s on the MacBook); no GPU gain | medium | worker cannot read the DOM; messages must stay small | lane E, later |
| 12 | Layout/paint containment (`contain: layout paint`, or `strict` with a fixed size) on Mixer strips, device panels and track header rows | small-medium: limits how far a size or text change re-lays out | small | `paint` clips overflow (glows that leak outside the box get cut) | NLC / owners |
| 13 | Freeze raster scale during zoom animations (`will-change: transform` while a pinch/zoom runs, removed at rest) | small-medium during zoom | small | blurry until rest (that is the trade) | lane O |
| 14 | Fewer canvases: every canvas is its own texture and compositor layer (170 2D contexts in the code); merge small display canvases into shared ones as was done for header scopes | medium on GPU memory and composite time | medium each | none if pixel-identical | BAK |

Not recommended for us: `desynchronized` canvases (lower latency but can tear, and only one canvas may skip the compositor); WebGPU rewrite
now (Figma got gains only after years of work, and old AMD Macs are exactly where WebGPU falls back); forcing Graphite on Intel by flag
(reports of stale repaint regions on resize/sleep).

## Details and sources

### 1 + 2. Graphics backend (ANGLE) and Graphite on old Intel/AMD Macs
- Chrome renders WebGL and its own compositing through ANGLE; on macOS the default backend is Metal, with OpenGL still selectable by the
  `use-angle` switch (values `gl`, `metal`): [Chromium gl_switches.cc](https://chromium.googlesource.com/chromium/src/+/HEAD/ui/gl/gl_switches.cc),
  [Electron/Chrome patcher that forces ANGLE OpenGL](https://gist.github.com/matthew-mclaren/7373d551ebb11c38a6f7cb8702998dc3).
- ANGLE Metal has been measured slower than ANGLE GL for some WebGL content: [angleproject group thread](https://groups.google.com/g/angleproject/c/fzOgBCPtpnU).
  Old Intel/AMD Macs also show big rendering slowdowns that depend on the backend: [Apple discussions](https://discussions.apple.com/thread/255738148),
  [Babylon.js forum: Chrome Mac extremely slow](https://forum.babylonjs.com/t/chrome-mac-extremely-slow/48492). There is no general winner, so
  we measure: the switch built here lets Ilja run the same benchmark with OpenGL and with the default.
- Skia Graphite launched in Chrome on **Apple Silicon** Macs (July 2025): [Chromium blog: Introducing Skia Graphite](https://blog.google/chromium/introducing-skia-graphite-chromes/)
  (depth testing to skip overdraw, fewer precompiled pipelines, MSAA). Whether it is on for the Intel MacBook is not stated anywhere; if not,
  the View > Graphics Renderer switch does nothing there. A known Graphite risk on macOS: stale regions after resize/sleep
  ([2026 note](https://gayakaci.duckdns.org/blog/skia-graphite-chromium-macos)). A forum report finds Graphite+Metal much more responsive on
  Intel/AMD Vega Macs: [NootedRed discussion](https://github.com/ChefKissInc/NootedRed/discussions/387). Check: add `app.getGPUFeatureStatus()`
  and the ANGLE backend to the performance report.

### 3. Filmstrip dials (pre-rendered sprite strips)
- Audio plug-ins have done this for decades: a knob is a vertical strip of N pre-rendered angles, and turning it only moves which frame is
  shown. JUCE threads on spritesheet sizes and on caching components as images (`setBufferedToImage`) and "decals":
  [JUCE: spritesheet specs for PNG knobs](https://forum.juce.com/t/whats-the-recommended-specifications-of-a-spritesheet-for-png-knobs/54725/8),
  [JUCE: decals for graphics performance](https://forum.juce.com/t/decals-for-increased-graphics-performance/47348),
  [JUCE: graphics best practice](https://forum.juce.com/t/graphics-best-practice/42916).
- For us: per dial design and size, render 64-128 angles once (with the static part of its light) into one atlas canvas; the dial becomes
  one element with `background-position` steps (a moving background inside a box-sized gradient does not force a layer rebuild, see
  main-thread notes), or a `drawImage` from the atlas. The live light band stays a separate thin overlay. Trade-off named in the JUCE thread:
  a DPR or size change needs a re-render of the strip.

### 4. Motion level-of-detail
- tldraw simplifies shapes at low zoom and while the camera moves (drops shadows, solid instead of dashed strokes, holds a stable zoom
  value during camera movement above 500 shapes): [tldraw performance](https://tldraw.dev/sdk-features/performance).
- For us: a body class while a zoom/scroll/drag gesture runs (the view engine already knows), under which light bands, cast shadows and glass
  refresh pause; one relight after rest.

### 5. One WebGL canvas for meters
- Confluence whiteboards: DOM+React p50 9.5 ms per frame vs raw WebGL 2.9 ms on a 50k-element board, using instancing (1,000 rectangles = 1
  draw call), one interleaved buffer per primitive and partial `bufferSubData` updates: [Atlassian: Rendering like butter](https://www.atlassian.com/engineering/rendering-like-butter-a-confluence-whiteboards-story) (2023).
- Chrome guidance for many objects: one instanced draw in WebGL 2, cull on the CPU, render from a worker with OffscreenCanvas:
  [Chrome: Rendering scenes with thousands of objects](https://developer.chrome.com/docs/modern-web-guidance/guides/performance/large-scene-rendering) (updated Nov 2026).
- Each meter is a few rectangles, so all header + Mixer meters fit in one instanced draw per frame. Large change, must become the meter engine.

### 6. Opaque canvases
- `alpha:false` lets the browser treat the canvas layer as opaque; attributes are fixed on the first `getContext` call:
  [Chrome: desynchronized hint (context attributes)](https://developer.chrome.com/blog/desynchronized), [MDN: WebGL best practices](https://developer.mozilla.org/docs/Web/API/WebGL_API/WebGL_best_practices).
  Already used by a few small canvases (PR3F, one display), not by `arr` (9 `arr.getContext('2d')` calls share one context).

### 7. Mixer kept alive
- `content-visibility:hidden` keeps an element's rendering state so showing it again is cheaper than `display:none` + rebuild:
  [web.dev: content-visibility](https://web.dev/articles/content-visibility), [Chrome: Defer rendering heavy content](https://developer.chrome.com/docs/modern-web-guidance/guides/performance/defer-rendering-heavy-content) (updated Nov 2026).
  The Mixer already sleeps off-screen strips this way (task MXO); the next step is the whole window while closed.

### 8 + 9. Read-backs and uploads
- `getImageData` on a GPU canvas forces a GPU-to-CPU copy and a pipeline stall; `willReadFrequently` moves the canvas to the CPU instead:
  [Chromium graphics-dev: ReadPixels stalling the pipeline](https://groups.google.com/a/chromium.org/g/graphics-dev/c/Q_29VVa-Vfc),
  [Chromium change: willReadFrequently logic](https://chromium.googlesource.com/chromium/src/+/69f0ef63b068cf49abe69bf65ed5a19e29a012e3).
  Checked 15 Dec: the only per-frame read-back (`uvRPaint`'s QA 25 hash) is already overridden by task API 26b; the rest run once.
- `putImageData` / texture uploads cost CPU and bus time per call: [Chrome: GPU acceleration in the 2D canvas](https://developer.chrome.com/blog/taking-advantage-of-gpu-acceleration-in-the-2d-canvas).

### 10. Text atlas
- Canvas text is costly and Chrome's own guidance is to cache static content off-screen; JUCE/Melatonin cache shadow and text layers and only
  redraw on size change: [melatonin_blur](https://github.com/sudara/melatonin_blur) (10-30x over Stack Blur, multi-layer caching),
  [JUCE: VU meter rendering strategies](https://forum.juce.com/t/vu-meter-rendering-stratagies/29313) (buffer the static art, repaint only the needle, skip tiny moves, mark opaque).

### 11. Worker canvases
- [web.dev: OffscreenCanvas](https://web.dev/articles/offscreen-canvas), [MDN: OffscreenCanvas](https://developer.mozilla.org/docs/Web/API/OffscreenCanvas).

### 12. Containment
- [MDN: Using CSS containment](https://developer.mozilla.org/docs/Web/CSS/Guides/Containment/Using). `paint` containment clips descendants
  to the box, so glows that reach outside a strip would be cut.

### 13. Raster scale freeze
- With `will-change: transform`, Chrome rasters the layer once and does not re-raster on script-driven scale changes (blurry until removed);
  remove and re-add it in a later frame to get a sharp raster at rest: [Chrome: Re-rastering composited layers on scale change](https://developer.chrome.com/blog/re-rastering-composite).

### Other context
- Figma's WebGPU move: batch uniform uploads per submit, cache bind groups, automatic fallback to WebGL on bad drivers, blocklist devices:
  [Figma: rendering powered by WebGPU](https://www.figma.com/blog/figma-rendering-powered-by-webgpu/).
- Ableton draws its UI with Metal on macOS since Live 11.2 and keeps a switch back to the old renderer for driver problems:
  [Ableton: Metal-based GPU rendering](https://help.ableton.com/hc/en-us/articles/6012665671836-Metal-based-GPU-Rendering-in-Live-11-2-on-macOS).
  Same idea as our View > Graphics switches.
- Electron's macOS 26 `_cornerMask` slowdown is fixed from Electron 36; we are on 45: [The Register](https://www.theregister.com/2025/10/02/macos_26_electron_slowdown/).
- [web.dev: CSS paint times](https://web.dev/articles/css-paint-times): large blurred box-shadows are among the most costly paints (NLC area).
