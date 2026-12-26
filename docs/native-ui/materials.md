# Fortuan Native, stage 5: shared materials (task NUI5)

Code: `native/app/core/ui/materials.{h,cpp}` (engine), `materials_demo.{h,cpp}` (gallery tab "Materials").
One owner per kind of look; nothing owns a timer, loop or canvas (docs/perf/cpu-rules.md). Per window: `Window::materials()`.

| Part | How | Page original |
| --- | --- | --- |
| Light engine `LightEngine` | Lamps are numbers (place, colour, power, spread). Raised bands, sunk-in walls and surface pools are ONE SkSL runtime shader (GPU; the CPU raster backend runs it in tests), up to 8 nearest lamps as uniforms. Brightness `power/(1+(d/s)^3)`, flattened `.62*I^.6*(1-.4I)`, faint glint < 7 pt, fade 3-6 spreads (= reach). Relight (`setPower/move/setColor`) invalidates only receivers that were painted and lie in reach, only the part the lamp reaches. | LSP light engine (light-engine-2: bands, flattened top, no blur) |
| `LitButton` | Button that is a lamp while on (face in the lamp colour, 0.15 s fade on the frame clock) and is lit by the others (own lamp skipped). | lit transport/M/S buttons |
| Light of flat buttons `Lit` (task LGT, 22 Dec) | The light of every button drawn with `flatFace` / `Button` / `WebButton`: tracks (M, S, record, R, lanes, Mixer), Mixer strips (M, S, Guard), device strip, bars, windows. A view makes a `Lit` in its paint, names its lit rectangles (`lamp`), calls `ready()`, then `halo()` on its background, `button()` for buttons, `screen()` for sunk-in boxes. The engine keeps lamps per view in that view's own points, so hiding, scrolling or freeing a view leaves no light behind; light stays inside its `View::lightRoom` (Mixer, track headers, devices dock, browser). Nothing is drawn while nothing changes: a change redraws only what the lamp reaches. A light drawn twice is kept as a small picture (`drawLight`, at most 16 MB), so zooming, scrolling and dragging cost the same as without light. `LightEngine::power` = `kPower` 1.08 (35% more than the 0.8 of 22 Dec; Ilja, 23 Dec: "a little bit too dim"), 0 in the lightest look. It is the one value for all of it: glow, lit edges and lit walls. The strengths and the falloff are in "Light model of lit buttons" below. **The transport buttons take no part** (`WebButton::lit = false`; Ilja, 22 Dec). Test: `fortuan_native_light_test`. | LSP on tracks, Mixer, bars, windows |
| Textures `drawTexture` | Grain (device bodies) and paper (Mixer) tiles made once per process (256 px at ~0.65 scale), repeating image shaders. Darker darks x1.5, lights x.69 (TXR). The flat look has none: in a theme with `flat` it draws nothing. | TXR grain / Mixer paper |
| `drawWell`, `MeterWell` | Sunk-in well: crisp dark top wall + short cast shadow (gradients, no blur), faint side walls, lit bottom lip, lit far wall from the lamps. In the flat look only the theme's `display` grey: sunk is one grey step darker. | track screen walls |
| `Glass` | `saveLayer` with a backdrop blur, tint, grain, lit top edge, two offset shadows. `Window::invalidateWin` grows every dirty area touching a glass (also merged / bounding boxes) to the whole glass + 4 sigma, so partial frames equal a full redraw. | glass engine (frost) |
| `DialRow` | One sunk-in screen per row of dials: well, picture under the glass (grain), each dial's value lights soft pools in its colour (`Dial::color`), wall shade + vignette as plain gradients, glass edge, lit far wall. A dial change redraws only its row (`ValueView::onLook`). | KRW dial screens (Ilja's picks 14 Dec) |
| Meters `MeterView` + `MeterPass` | Bars (mono/stereo, green-yellow-red, peak hold 1.2 s then falls) and stereoscopes never draw their values: a painted meter hands matrix + clip to the pass, which draws every meter of the redrawn area in ONE `drawVertices` (device-pixel quads, vertex colours) after the tree, under menus. A `Glass` flushes the pass first so meters under it blur. Values are taken on a 30/s grid of the frame clock (all meters change in the same frames); the Mixer's own meters (`MeterView::mixer`) go as often as `MixerRate` says, by default with every frame of the screen (docs/native-ui/mixer.md, "How often the Mixer moves"). | GMC WebGL meter canvases, SSE stereoscopes |

Dirty areas (stage 4) now also merge neighbours of the same height in one row (a row of meters becomes one band instead of
collapsing the window into one box).

## Light model of lit buttons (redone 22 Dec 2026)
Ilja, 22 Dec: the glow 80% weaker, light that lands on things 20% weaker and without a glow of its own, the glow gone at
once when a button goes off, and a more real look. Flat buttons stay flat, the transport takes no part. One shader
(`kLitSkSL`), the same number of draws as before; the small cached pictures are unchanged.

| Part | Model | Why (source) |
| --- | --- | --- |
| Glow on the panel (`Lit::halo`, mode 2) | The cap shines from 3.5 pt above the panel: `h^3 / (d^2 + h^2)^1.5`, times `kGlow` 0.176 (was .88 at the edge). Bright only right at the cap, a long faint tail, a smooth window `(1 - (d/20)^2)^2` to nothing. The total is also a fifth of the old one. | A point light over a matte plane is inverse square times the cosine of the angle (hyperknot, "Area lights in shaders"). Real bloom is a small share of the light, 4 to 15% (LearnOpenGL, "Physically based bloom"). |
| Light caught by an edge / wall (`Lit::edge`, `screen`, modes 0 / 1) | `1 / (1 + (d/s)^2)` with the lamp's size `s`, Lambert's cosine for how far the edge faces the lamp, window `(1 - (d/reach)^4)^2`, times `kCast` 0.644 (was .805 at the lamp). | Inverse square with a source radius and a smooth window (Karis, "Real shading in Unreal Engine 4"). An emitter does not light its neighbours by itself, they must be lit as surfaces (McCurdy, "Emission and bloom"). |
| No glow of its own | The caught light is one hairline that fades inwards and ends exactly at the shape's edge (`px` = one device pixel; it used to spill half a point outside, a full pixel on retina). It is scaled by what the surface gives back: a sunk-in black screen `kScreen` 0.6, a button that is lit itself `kOnFace` 0.35. | A reflection is the light times the surface; a dark screen absorbs most of it, and a lamp's own light drowns what falls on it. |
| Live | A lamp must be named from the same state as the button's face. Every face drawn on through `Lit::button` needs its lamp: record on the devices' track strip and the six extra buttons of a grid track layout (freeze, FX off, output, sends, phase, mono; colours in `hdrOnColor`) were drawn on without one until 23 Dec (Ilja: "the record button and the phase flip also need to be part of the light engine"). `Lit::button` counts a button drawn off while named a lamp (`Lit::stale`, light_test keeps it 0). R (Read) on a track followed its lanes instead of the button, so its glow stayed. | |

The strengths above are multiplied by `LightEngine::power` (0.8 on 22 Dec, 1.08 since 23 Dec: everything 35% stronger, same
reach, same number of draws). The value light of the small dials (`DialRow`) went up by the same 35%.

## Light on edges only (24 Dec 2026)
Ilja, 24 Dec: "I don't want any glow at all. I just want it to cast light on nearby buttons" and "it should just light
up the edges and not have a glow effect or a gradient effect ... as realistic as possible. So it makes sense how the
light falls and how far it goes and diffuses." This replaces the table above from the second row on; the first row
(the glow) is switched off: `Lit::kGlow` is 0 and `Lit::halo` draws nothing. Views keep calling `halo()`.

What is drawn: one line on the edge of a control that looks at a lit button, `Lit::kEdge` = 1 point wide, sharp on both
sides, with no fade into the face. Nothing else changes colour: not the panel, not the face.

How bright the line is at each point of the edge (`kLitSkSL`, the same one draw as before):

| Part | Model | Why |
| --- | --- | --- |
| Width of the lamp as the point sees it | For every side of the lit button that looks at the point: `(sin tb - sin ta) / 2`, the two angles to the side's ends taken from the edge's normal, cut off at the horizon. | The exact light an evenly shining strip throws on a matte wall (Lambert's cosine law summed over the strip, the radiosity form factor of a strip in the plane). It is 1 when the lamp fills the whole view, falls with the cosine when the lamp is off to one side, and is 0 behind the edge, so no extra facing term or guess is needed and round corners take the light round with them. |
| Height of the lamp | `cap / sqrt(cap^2 + d^2)`, `cap` = 4 points, `d` the distance to the lamp. | A lit cap is low. From close by it fills the view upwards, from further away only `cap / d` of it. |
| Together | Even light where two buttons almost touch, then about `1 / d`, then `1 / d^2`. | Width and height both shrink with distance: the inverse square law comes out by itself. A button two places away gets about a twentieth, which is why no shadow of the button in between is drawn. |
| The end | Window `(1 - (d/reach)^4)^2`, reach as before (2.6 spreads). | Only so that a redraw has an end; the light is under 3% there. |
| Strength | `kCast` 0.8 (it was .644 with the glow) times `LightEngine::power`; `kScreen` and `kOnFace` unchanged. | The edge is the only light left. |

`light_test` checks: nothing changes on the panel around a lit button, the buttons beside it catch its light, the light
is gone when the button goes off, partial frames equal a full redraw. Cost: 72 lit edges, a full redraw of the test
window 109 ms with light and 107 ms without on the CPU raster (as before the change); light seen a second time is a
small cached picture, as before.

### Every button drawn on is a lamp (26 Dec 2026)
Ilja, 26 Dec, about "=" beside Dry, A and B: "on, but blue, but not casting any light with the light engine. So make sure
no buttons are missed." The rule: a view that draws a button on names it a lamp, from the same state as its face and on
every paint (also before an early return), then calls `Lit::ready()`. Faces come from `Lit::button`; a face drawn by hand
calls `Lit::edge(r, radius, on)` after its fill, so it catches light too. A sign without a face catches none, but shines
while it is on. Not lamps: buttons that are always coloured (an action, not a state) and the bars (top, tools, bottom,
transport). `Lit::dark` counts faces drawn on through `Lit::button` without a lamp, as `Lit::stale` counts the opposite;
both must stay 0 (`light_test`, `Lit::darkLog` names the views). Hand-drawn faces are not counted: check those by eye.
Done that day: "=" (track strip), P and Before / After of the Mixer's sends, signs in window titles (the Mixer's A and B),
`FaceButton` (Choice, Drop, a narrow Tick), Fold, the waveform button and the lane's name (note editor), Difference, macros
(Design, On / Off, link), `LitButton`, the Mixer's compare bar and Stage, Live Hold and Fill, the way back to the song (Clips),
the spectrum's Peak and pin, track control layouts, the grid's Editor, Export presets, song templates, analyser modules.

Not changed on 22 Dec: dial screens' value light (`DialRow`), the gallery's point lamps (`LightEngine::band/pool`).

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
are capped by `HistoryView::fps` (60; the Mixer's by `MixerRate`, so with every frame of the screen) and stop 0.6 s after the last column (idle = no frames). The spectrogram is a
256-point FFT of the line's frames in 24 log bands. Used in the Mixer pan screen (Settings > Picture in the pan screen).

## Frosted glass panel (the transport bar, 23 Dec 2026)
`FloatHolder::Panel::frost` (arrange/float_glass.cpp) turns a floating panel into etched glass: one SkSL shader reads the
kept soft picture once, at a place moved by a grain tile made once (256 device pixels, one texel a device pixel, noise
with everything slower than a few pixels taken out). Within 9 points of the rim the pane curves and pulls the picture in
along the rim's normal. Then a black see-through tint (0.42; Ilja, round 4: black instead of the white veil it had), the matt surface's own
fine light. The white hairline on the upper rim is off for the transport bar since Ilja's pick of 23 Dec ("I don't like the
white outline around it"): `Panel::rim = 0` darkens the pane's very edge instead, and the soft shadow shows it. Ilja's three rounds: no colour is split anywhere (rainbow rim rejected), it must be
see-through, and the grain must be perfectly even and fine (smooth noise in two sizes and uneven milk read as "dirty
glass"). The kept picture is a quarter of the size with 8 points of blur (was an eighth and 14: "a little sharper"); at 6
points the track levels behind the devices panel got too clear for the float test. Every button group and read-out on
the bar is solid. It draws only the pixels a frame paints anyway; nothing moves by itself. The lightest look keeps plain
panels. `FloatHolder::frostOn = false` gives the plain soft glass (the float test prints both costs);
`FN_TEST_SCALE=2` makes the extras test's pictures as a Retina screen shows them (its pixel checks then fail).
