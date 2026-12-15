# Baking audit (task BAK, 15 Dec 2026)

Ilja: "analyze the whole DAW and see if you can bake in more things like this ... this should have been baked in all along."
Goal: find what the app or the browser draws again and again although it never (or rarely) changes, and draw it once.
Split with the other threads: blurred shadows, canvas shadowBlur and the Mixer canvas rate = task NLC; meters, the Visualizer
worker and putImageData colour strips = task GMC ("GPU meter canvas"); level-of-detail while zooming = NLC.

## How it was measured
- Headless Chrome (swiftshader), B1 benchmark song "normal", 1680x1050, playing; Mixer open and idle as extra states.
- Per layer: repaint count (CDP LayerTree paintCount over 4 s) x full raster cost (LayerTree.profileSnapshot, median of 3-5 replays),
  and per drawing command (snapshotCommandLog + per-command timings) to see WHAT inside a layer is expensive.
- Page scans: every element and ::before/::after whose computed gradient is fully transparent; drawImage/fillText time per caller.
- Ilja's 1.352 Mac trace (M4, Mixer open): GPU tile raster per layer id (tools/trace/zip2.py). Result: no single layer dominates
  there; raster is spread over many small layers (top layer about 7 % of raster). So on the M4 the gains below are moderate; on the
  fill-bound 2017 MacBook (Radeon) fewer drawn pixels matter more.
- Headless frames are dominated by software raster and commit, so headless fps moves little; the per-layer numbers are the useful ones.

## Ranked list

| # | Area | What is drawn again and again | Measured (headless) | Bake | Status |
|---|---|---|---|---|---|
| 1 | Glass panels (dock, track header glass, transport, Mixer and every window) | the edge light ring (::before, xor mask over the whole panel) and inner glow (::after), drawn from colours x `--edge`; edge light is 0 by default, so fully transparent, but rastered over the panel's whole area on every repaint | dock layer 34.3 -> 13.3 ms per repaint; Mixer window layer 55.8 -> 26.4 ms; its 1572x532 ring layer (35 ms) gone | not drawn while `--edge` is 0 | **PR 771, v1.555** (`UI.bakEdge`) |
| 2 | Device dials (`#fxin .kn`) | SVG arc and pointer geometry re-laid out at each value step (LFO, automation, drag) | 17 dials moving every frame: Layout 49.5 -> 38.7 ms/s; fps same (the dial text and lights cost more) | filmstrip: 256 positions pre-drawn once per look, value = background-position step | **PR 774, v1.558**, on at Retina, opt-in at 1x (`UI.bakDial`) |
| 3 | Arrangement canvas `#arr` | the full-size glass canvas under it is composited although `#arr` covers every pixel (holes for glass are a clip-path) | `#arr` fully opaque in all 8 themes and 5 Performance looks; screenshots identical; headless fps 16.4 -> 17.0 (noise; the gain is on the GPU side) | `alpha:false` at its first getContext | **PR 776, v1.560** (`UI.bakSolid`, from next start) |
| 4 | Light engine pictures (`i.lspP`, `i.lspR`) | lamp pools as many radial gradients (7 stops each, ~1,250 commands per header picture) rastered whenever their layer repaints | 6-16 ms per repaint of a header/Mixer light picture | render each picture once into an image when its lamps change | proposed; light engine is shared with NLC, ask before |
| 5 | Header glass strip (`#lfhrb`, lfHrFeed) | blurred copy of the ruler strip under the track headers, made on every full arrangement draw | follows scrolling, so it is new content most frames while following; memo would only help when not scrolling | skip when the strip's inputs did not change | small, later |
| 6 | Canvas text (research item 10, text atlas) | ruler numbers, names | all `fillText` together 2.6 ms/s self time playing | glyph/label atlas | **not built**: measured too small to pay for the risk (fonts, themes, DPR) |
| 7 | Transport clock text | thought to repaint the whole page each frame (1.352 note "#document repaint 53/s") | the clock boxes already have their own layers (3/s small repaints); the per-frame "#document" Paint event is the paint pass itself, not a root re-raster | none needed | checked, nothing to do |
| 8 | Remaining fully transparent backgrounds | after PR 771 only `#tr`'s own background (1660x39) | about 65k px | same switch as 1 | small, later |

## What the switches do
`UI.bakX=false` turns all of task BAK off. Pieces: `UI.bakEdge`, `UI.bakDial` (false = off, true = also on 1x screens),
`UI.bakSolid` (from the next start). Counters: `BAK_HOOKS.n()`.

## For Ilja to test on the Mac
- Look: the dials in a device panel, the dock and the windows should look exactly as before.
- Speed: one benchmark run (Settings > General > Developer > Start, B1) on the MacBook, ideally with the trace switch on, to see the GPU side of 1 and 3.
