# CPU rules for new features (task CPR, Ilja, 11 Dec 2026)

Ilja, 11 Dec 15:27: "everything should join in to the right spots where everything is consolidated ... if you make new buttons
with different lighting, it doesn't become a separate engine ... I want to use it live in front of an audience, and if it's
lagging, that's going to be a problem." Read this before you add anything that draws, moves, lights up or measures.

**Ilja's answers (11 Dec 16:38 Brussels):**
- If a feature cannot be built cheaply inside an engine, do not pick for him: ask first, with two or three concrete ways to build it and what each costs.
- Rates: ambient effects 30/s, meters and scopes 30/s. The playhead, dragging and moving around run at the screen's full rate (240 Hz or more, never capped).
  - The Mixer's own levels and pictures are the exception (Ilja, 23 Dec 2026: "it should probably be at maximum frame rate, unless you want it lower"): with every frame the screen shows, or 120 / 60 / 30 a second by Settings > Performance > "Mixer levels and pictures" (`ui::MixerRate`, docs/native-ui/mixer.md). Meters outside the Mixer keep 30/s on the window's beat.
- What matters most: stable, smooth and snappy.
- Latency (was "Live mode"; renamed 16 Dec because Live is now the clip/pad view; ids `UI.lvm`, `LVM_HOOKS`, `body.lvmL` unchanged): task LVM, manual only since 13 Dec (small LATENCY button on the transport bar: click = on/off, right-click = CPU saving slider Gentle / Balanced / Strong / Very strong / Maximum; also in Settings > Performance).

**The rule in one line:** a new feature plugs into the engine that already does its kind of work. It never brings its own
loop, timer, canvas, light, meter reading or glass. If no engine fits, stop and ask Ilja before building one.

## 1. Which engine to join

| You are adding | Join | How (names in index.html) | Never |
|---|---|---|---|
| Anything that moves or redraws per frame | The one frame batch (task AO + PCU, top of the 3rd `<script>`: `pcuFire`) | Plain `requestAnimationFrame` already goes into the one batch. Wake the loop on an event and let it STOP when nothing changes (pattern: `sseKick` / `sseFrame`). Box reads first in the frame: `pcuFirst(f)`. With the Mixer open, DOM writes only on `pr3Dom()` / `pr3DomAt(ts)` frames. | `setInterval` for visuals; a loop that runs while nothing changes; a second scheduler |
| Ambient visuals (glows, pulses, scopes, pictures) | The rate gates (task PCU 10/11) | `pcuCap(f, 31)` = at most 30/s; `pcuSkip(f)` / `pcuThr(f, ms)` pause it while the arrangement is zoomed or scrolled (`pcuGest()`); held CSS animations step through `pcuAnGap` while stopped | Full-rate ambient drawing; drawing during a zoom/scroll gesture |
| Button lighting, glow, bevels, shadows | The light engine (task LSP, `window.LSP_HOOKS`) | `LSP_HOOKS.material(sel,'glass'\|'matte')`, `relief(sel,h)`, `room({sel})` for a new window, `touch()` / `refresh()` after a change. Track-screen walls use the shared `::after` rule. | Own box-shadow stacks for light, `filter:blur` glows, own light layers or lamp maths |
| Level meters, peak, loudness | The shared reading `mtrPeak(analyser)` (one reading per analyser per frame) | Read through `mtrPeak`; bars are the existing DOM-mask designs in fixed boxes | Own `getFloatTimeDomainData` / `getByteFrequencyData` loop; meters that change an element's height/left |
| Stereoscopes, goniometers, per-track pictures | The stereoscope engine (task SSE: `SSE`, `sseOff`, `sseFrame`) | One read, one offscreen picture per track (`sseOff(id)`), copied with one `drawImage` to every screen of that track | A second sample read or draw of the same track |
| Frosted / see-through panels | The glass engine (docs/glass-engine-module.md: `gbLayout`, `gleSync`) | Register the surface with the engine | `backdrop-filter` on new elements |
| Size or visibility of something | `ResizeObserver` / `IntersectionObserver` (as `ufScTick`, PCU 12) | Cache the box; re-measure only when the observer fires | `getBoundingClientRect` / `offsetWidth` / `getComputedStyle` inside a frame loop |
| Background / hidden window | The activity gate (`AO`, `document.hidden`) | Nothing to do if you use the frame batch; check `document.hidden` in timers | Work while hidden. (In front the app never rests: task IFG) |
| Offline rendering (Map, bounces) | PCU 9 path (offline `addModule` waits for the running render) | Use `renderMix` | A new `OfflineAudioContext` while another renders: it froze the page for 1-2 s |

## 2. What may change every frame (the browser's own costs)

From our own traces (perf-layerize notes, task PR3/PCU) and the browser docs:
- **Cheap per frame:** canvas drawing, `opacity` (with `will-change:opacity`), colours / background-position inside a box that
  keeps its size, `transform` on an element that holds a paused animation (the "held animation" trick, PR 62).
- **Expensive per frame (rebuilds the whole layer list, ~4 ms on the Mac):** changing height/width/left/top, `clip-path`,
  `filter`, SVG `cx`/`cy`, adding or removing elements, `transform` without the held animation. Use a canvas or a fixed box
  with a mask/background instead.
- **Read, then write.** Never read a box (`getBoundingClientRect`, `offsetHeight`, `getComputedStyle`) after writing a style
  in the same frame: that forces a full restyle (we had ~6 per frame from ~30 features in 1.091). Reads go in `pcuFirst`.
- **Canvas:** draw into an existing canvas; size it (DPR) only on resize; keep a picture that rarely changes in an offscreen
  canvas and copy it with `drawImage`; redraw only the changed part; set `ctx.font` only when it changes (each set flushes style).
- **Pixels (task GMC, rendering tricks #8 and #9):** never call `getImageData` in a frame: on a GPU canvas it copies the picture back
  from the GPU and stalls the pipeline. Read pixels once (or create the canvas with `{willReadFrequently:true}` so it stays on the CPU).
  `putImageData` uploads CPU pixels on every call: fine for one thin column per frame (the spectrogram painters), not for a whole
  picture each frame; build such a picture once and copy it with `drawImage`. The ratchet counts both.
- **No new layer for decoration:** `will-change`, `filter`, `backdrop-filter`, large `box-shadow` blurs and masks each cost
  raster or compositor time. Static shading belongs in the light engine or a baked picture.

## 3. Every new feature must also

1. **Switch off in Lightest** (`body.fxmin`), and **follow Live mode** (task LVM): decoration gets lighter at `body.lvm2` / `body.lvm3` (slider levels) and purely decorative extras are off whenever `body.lvmL` is set (Live on; also `LVM_HOOKS.extrasOff()` and the `lvmchange` event on window). Meters, stereoscopes and the Visualizer are never slowed by it.
2. **Have an off switch** `UI.<prefix>X=false` that restores the old behaviour, so a slowdown can be found in one try.
3. **Cost nothing when idle:** stopped, nothing touched = no frames, no timers from your feature.
4. **Pass the check** `python3 tools/perf/cpu_rules_check.py` before the push (section 4).
5. For anything per frame: one `python3 tools/perf/frame_budget.py --ab old.html new.html --size small` and, if it moves,
   `raf_census.py` / `style_trace.py` / `layer_census.py` (docs/perf/plan.md, 'The harness'). Put the numbers in the PR.

## 4. The ratchet check

`tools/perf/cpu_rules_check.py` counts the costly building blocks in index.html (timers, frame requests, canvases, observers,
style/box reads, box-shadows, blur/backdrop filters, masks, will-change, canvas shadows) and compares with
`tools/perf/cpu_rules_baseline.json`. A count that grew fails it (exit 1) and names the pattern. Then either join the engine
instead, or, if the addition is truly needed, run `--accept "PR/task: why"`: the baseline moves and the reason is logged in the
file. A drop is good: `--accept` records it too. It reads one file, takes under a second and needs no browser.

## Sources
- web.dev, [Avoid large, complex layouts and layout thrashing](https://web.dev/articles/avoid-large-complex-layouts-and-layout-thrashing) (read-then-write, batching)
- web.dev, [Improving HTML5 Canvas performance](https://web.dev/articles/canvas-performance) and MDN, [Optimizing canvas](https://developer.mozilla.org/en-US/docs/Web/API/Canvas_API/Tutorial/Optimizing_canvas) (offscreen pre-render, layered canvases, dirty regions, state changes)
- web.dev, [OffscreenCanvas](https://web.dev/articles/offscreen-canvas); fastdom ([github](https://github.com/wilsonpage/fastdom)) for the single read/write scheduler idea
- Our own: docs/perf/plan.md, tools/perf/pcu/pcu_edit.py, tools/perf/pr3/, the 1.033-1.115 Mac traces (PRs 205, 262-283)
