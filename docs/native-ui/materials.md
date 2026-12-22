# Fortuan Native, stage 5: shared materials (task NUI5)

Code: `native/app/core/ui/materials.{h,cpp}` (engine), `materials_demo.{h,cpp}` (gallery tab "Materials").
One owner per kind of look; nothing owns a timer, loop or canvas (docs/perf/cpu-rules.md). Per window: `Window::materials()`.

| Part | How | Page original |
| --- | --- | --- |
| Light engine `LightEngine` | Lamps are numbers (place, colour, power, spread). Raised bands, sunk-in walls and surface pools are ONE SkSL runtime shader (GPU; the CPU raster backend runs it in tests), up to 8 nearest lamps as uniforms. Brightness `power/(1+(d/s)^3)`, flattened `.62*I^.6*(1-.4I)`, faint glint < 7 pt, fade 3-6 spreads (= reach). Relight (`setPower/move/setColor`) invalidates only receivers that were painted and lie in reach, only the part the lamp reaches. | LSP light engine (light-engine-2: bands, flattened top, no blur) |
| `LitButton` | Button that is a lamp while on (face in the lamp colour, 0.15 s fade on the frame clock) and is lit by the others (own lamp skipped). | lit transport/M/S buttons |
| Light of flat buttons `Lit` (task LGT, 22 Dec) | The light of every button drawn with `flatFace` / `Button` / `WebButton`: tracks (M, S, record, R, lanes, Mixer), Mixer strips (M, S, Guard), device strip, bars, windows. A view makes a `Lit` in its paint, names its lit rectangles (`lamp`), calls `ready()`, then `halo()` on its background, `button()` for buttons, `screen()` for sunk-in boxes. The engine keeps lamps per view in that view's own points, so hiding, scrolling or freeing a view leaves no light behind; light stays inside its `View::lightRoom` (Mixer, track headers, devices dock, browser). Nothing is drawn while nothing changes: a change redraws only what the lamp reaches. A light drawn twice is kept as a small picture (`drawLight`, at most 16 MB), so zooming, scrolling and dragging cost the same as without light. `LightEngine::power` = 0.8 (20% dimmer than the web), 0 in the lightest look. **The transport buttons take no part** (`WebButton::lit = false`; Ilja, 22 Dec). Test: `fortuan_native_light_test`. | LSP on tracks, Mixer, bars, windows |
| Textures `drawTexture` | Grain (device bodies) and paper (Mixer) tiles made once per process (256 px at ~0.65 scale), repeating image shaders. Darker darks x1.5, lights x.69 (TXR). | TXR grain / Mixer paper |
| `drawWell`, `MeterWell` | Sunk-in well: crisp dark top wall + short cast shadow (gradients, no blur), faint side walls, lit bottom lip, lit far wall from the lamps. | track screen walls |
| `Glass` | `saveLayer` with a backdrop blur, tint, grain, lit top edge, two offset shadows. `Window::invalidateWin` grows every dirty area touching a glass (also merged / bounding boxes) to the whole glass + 4 sigma, so partial frames equal a full redraw. | glass engine (frost) |
| `DialRow` | One sunk-in screen per row of dials: well, picture under the glass (grain), each dial's value lights soft pools in its colour (`Dial::color`), wall shade + vignette as plain gradients, glass edge, lit far wall. A dial change redraws only its row (`ValueView::onLook`). | KRW dial screens (Ilja's picks 14 Dec) |
| Meters `MeterView` + `MeterPass` | Bars (mono/stereo, green-yellow-red, peak hold 1.2 s then falls) and stereoscopes never draw their values: a painted meter hands matrix + clip to the pass, which draws every meter of the redrawn area in ONE `drawVertices` (device-pixel quads, vertex colours) after the tree, under menus. A `Glass` flushes the pass first so meters under it blur. Values are taken on a 30/s grid of the frame clock (all meters change in the same frames). | GMC WebGL meter canvases, SSE stereoscopes |

Dirty areas (stage 4) now also merge neighbours of the same height in one row (a row of meters becomes one band instead of
collapsing the window into one box).

## Tests (fortuan_native_headless, golden `materials.png`)
Idle tab draws nothing; 5 lamps; Rec relights 17 receivers / 6.5 % of the window; partial = full after lamps, meters, glass
drag; a dial redraws only its row; meters change 30 of 60 frames; one draw per area (+1 under glass); 64 meters + 10 scopes
= 1,275 quads; idle after stop; chart theme shot.

CPU raster numbers (Linux CI box, 2560x1600, no GPU; only a relative measure): full redraw ~85 ms, meter frame ~66 ms
(27 % of the window: the glass band), relight fade frame ~130 ms (the runtime shader on the CPU). The GPU numbers (target:
Heavy meter scene < 1 ms GPU on Apple Silicon) need the Mac preview (HUD, Cmd/Ctrl+Shift+H, Materials tab, Meters running).

## Not yet
- Side-by-side pictures against the Electron page (Ilja 21 Dec: must work, need not match).
- Thrown shadows are offset shapes; row holders/pinch of the page come with the arrangement (stage 6), where rows exist.
- Meter order (task NPF, 21 Dec): a view with `coversMeters` (an opaque panel over meters, e.g. the Mixer over the track
  header meters) flushes the pass before it paints, a view with `paintsOverMeters` (fader caps, pan lines in its
  `paintOver`) flushes its own children's meters before `paintOver`, and each layer flushes after itself. Cost: one
  small extra draw per such view. A new view that draws over a meter must set one of the two flags.

## Scrolling pictures (`HistoryView`, task NPF)
Wave, stereo field and spectrogram history views. One column per engine meter line (`song::Meter::cols`: the engine keeps
every line since the UI last looked, so none is lost when the UI polls at 30/s). Columns are drawn once each into a small
ring surface (the view's own, made on first paint); every frame draws that image as one quad moved by a sub-pixel
amount that follows the measured column rate, 1.5 columns behind the newest (jitter never shows a hole). Scroll redraws
are capped by `HistoryView::fps` (60) and stop 0.6 s after the last column (idle = no frames). The spectrogram is a
256-point FFT of the line's frames in 24 log bands. Used in the Mixer pan screen (Settings > Picture in the pan screen).
