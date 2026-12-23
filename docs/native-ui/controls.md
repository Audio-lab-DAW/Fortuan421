# The universal controls (dials, sliders, faders, tempo)

Ilja's picks of 22 December 2026 (thread "Design universal dials and sliders"). One design for the controls of the whole
app. Read this before drawing a control in a device or a window: use these, do not draw an own dial or slider.
Every control below is shown in the gallery (`core/ui/gallery.cpp`, sections DIALS and SLIDERS AND NUMBERS).

## Dial (`ui::Dial`, core/ui/widgets.h)

| What | How |
|---|---|
| The bar dial: a slim bar that fills, a white line where it stands, the number inside | any dial of 36 pt or more |
| Small dial: the old simple dial (disc, ring, pointer), number under it | under 36 pt |
| Both ways from the top | `bipolar = true` |
| Few states: the bar is in pieces (up to 16) and the dial stops only on its states | `steps = N` |
| A choice: only the chosen piece is lit, its name stands inside | `steps = N; pick = true` |
| Endless: a full ring with only the line; ticks appear around it while it is turned | `endless = true` |
| Dry and wet: the rest of the bar is lit grey | `dryWet = true` |
| The quiet bar: greyer, gives no light (for settings beside the sound's own dials) | `setStyle(Dial::Quiet)` |
| The main dial of a device: larger, the bar keeps its thickness | size 56 to 60 |
| Force the old dial | `setStyle(Dial::Old)` |

- **Room**: a bar dial of size S is S + 8 wide (the old dial is S + 16) and has no value line under its name. So a bar
  dial 8 pt larger stands exactly in the room of the old dial. `DialRow::addDial` does this itself: sizes from 28 up
  become a bar dial 8 larger, 24 stays the old dial. Panels built from the catalog (devices/panel.cpp) get `steps` from
  `ParamDef::count` and `dryWet` from the label Mix.
- **The number inside** is the dial's `format` text; what follows the last space is the unit and stands under the
  number in the unit colour. While the hand turns the dial, how far it was turned stands in the unit's place
  (`turnNumber`). Never a bubble, never the same number twice.
- **Clicks**: with `steps`, drag, wheel and arrow keys go from state to state. While a dial is turned, ticks scroll in
  the opening at the bottom, one tick a state.
- **Light**: a bar dial is a lamp of the light engine (`Lit`, materials.h). Up to six lamps lie along its travel (eight
  on an endless dial), each as bright as its 45 degrees of the bar are lit, in four steps. So a dial at 10 % shines only
  from the bottom left and a full one all round, and buttons and dial screens near it catch that light like the light of
  any lit button. The steps keep the light tiles few: the light changes 24 times over the whole travel. `Dial::lamps =
  false` switches the dials' light off.
- **Automation and modulators** (`Dial::setLook`, `DialLook`): a red dot at the top right when a lane rules the dial
  (hollow when the lane is off); the modulators' range as a thin ring outside; a dot that rides on the bar where they
  hold the dial now; their curve over one cycle in the opening at the bottom, with a dot at now.
- **Always moving**: `song::modReach` gives `shown` and `wave` beside `live`. While the song stands the modulators are
  read by the clock (`ArrangeScreen::knobLook`), an LFO in Hz by seconds; playing, by the song. Standing, `DevicesDock`
  asks only the shown modulated dials, 30 times a second at most (`DevicesDock::tick`), and only those dials are drawn
  again. Envelope followers and sidechains follow the sound, so only the engine knows them: they show the range only.

## Slider (`ui::Slider`)

`setLook(look, name)`; the read-out is `format`, or `setRead(text)` when the text comes from outside.

| Look | For | Height |
|---|---|---|
| `Plain` (the default) | little room, texts beside it: a sunk groove, the bar, a thin light line | 18 |
| `Text` | little room: the same height, the name and the number inside | 18 |
| `Flat` | more room: a flat bar with the name and the number inside | 24 |
| `Sunk` | more room: the same as a well | 26 |

Used: `Text` in the note editor's Quantize and Feel windows, `Flat` in the Generate window, `Plain` everywhere else.
The name gives way to the number: it is cut where the number begins, so the two never lie over each other.

## Fader

`ui::drawFader(canvas, theme, travel, value, rest, kind, hot)`: `FaderKind::Narrow` (a sunk groove with a thin line;
the device strip's Gain) and `FaderKind::Bar` (a flat bar that fills, where there is room). The Mixer keeps its own
22 fader looks (mixer/fader_looks.h).

## Tempo

The transport's tempo (`TempoLcd`, arrange/frame_bars.cpp): the number, a ruler under it with one tick a BPM that
scrolls as the tempo changes (the mark in the middle is the tempo), and − and + at its sides.

## Unchanged by Ilja's pick

The switch (`ui::Toggle`) and the step chooser (the sunk-in row) stay as they are.

## Cost

No control has a timer. A dial at rest draws nothing. A turned dial redraws itself; its neighbours are relit only when
one of its six lamps changes a step. A modulated dial that is shown is asked 30 times a second while the song stands
(knobs_test counts it).

## A slider as a device's parameter

Where a row of small dials takes too much height, a parameter can be a `Slider` with `setLook(Slider::Text, name)`:
one line of 18 pt with the name, the bar and the number. `Slider::setMarks(DialLook)` gives it the red lane dot, the
modulators' range (a thin line along its lower edge) and the dot where they hold it now, from the same `DialLook` a dial
gets. `onPress`, `onLetGo` and `onMenu` (right-click) are as on a dial. A slider gives no light.
