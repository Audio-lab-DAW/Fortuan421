# The universal controls (dials, sliders, faders, tempo)

Ilja's picks of 24 December 2026 (the dial system of `design-language.md`, "Dials, sliders and how a device is laid
out"). They replace the bar dial, the quiet bar and the old small dial of 22 December. One design for the controls of
the whole app, in every theme. Read this before drawing a control in a device or a window: use these, do not draw an
own dial or slider. Every control below is shown in the gallery (`core/ui/gallery.cpp`, sections DIALS and SLIDERS).

Flat: no control gives light, none has a screen behind it, none glows. Colours come from the theme's tokens only: the
well is `display`, a cap is the one control face (`btnTop` / `btnBot`), a track is a step lighter than `line`, the value
is the control's `color` (a device's own colour; 0 = the accent).

## Dial (`ui::Dial`, core/ui/widgets.h)

Every shape means one thing, so a dial is read before its name.

| Face | Means | How it comes about |
|---|---|---|
| Cap and pointer (`Cap`) | the standard: an amount | any dial |
| Notch and ring (`Lead`) | the control the device is played with: one for each device or group at most | size `Dial::kLead` |
| Cap and scale (`Scale`) | fixed positions, it clicks: one mark for each, the pointer on the chosen one | `steps` 2 to 12 |
| Number in the cap (`Count`) | whole numbers with too many steps to mark | `steps` over 12 and the read-out a bare number |
| Cap with its bar (`Moved`) | a lane or a modulator moves it: the dial is what is set, the bar what it does now | `setLook(DialLook)` with a lane that rules or a modulator |
| Needle (`Needle`) | a balance between two names; the hand points at the side that gets more, that name is brighter | `dryWet = true` (Dry, Wet) or `setSides("L", "R")` |

- `Auto` (the default) chooses in this order: needle, scale, count, lead, moved, cap. `setStyle(face)` forces one.
- **Three sizes only**: lead 44 (`kLead`), standard 30 (`kStd`), trim 22 (`kTrim`). The size asked for is rounded to the
  nearest (42 and up, 27 and up, less). A trim is a standard dial for what matters less; its number is as quiet as its
  name. A needle is never a trim.
- **Room**: a dial is its ring, then its name, then its number: 72, 58 and 50 points high, 62, 48 and 40 wide (a needle:
  wider by its two names, `Dial::room`). Every dial of a size is equally high whatever its face, so a dial that gets a
  modulator moves nothing around it. `DialRow` (materials.h) is the group a row of dials stands in; it draws nothing.
- **The number** stands under the name, in the text face. Only a count has it in its cap. While the hand turns a dial,
  how far it was turned stands in the cap (`turnNumber`; under the hub of a needle). Never a bubble, never the same
  number twice.
- **The ruler** (`core/ui/dial_ruler.h`, Ilja, 26 Dec 2026): while the hand turns a dial, a ruler goes by under it. Its
  marks stand at round values of what the dial says (long at 50 and 60, shorter at 55; a lead has a short one for each
  unit, too) and the value is at the small needle in the middle, so at 53 % the needle stands between 50 and 55. The
  marks come from the dial's own `format`, so Hz get a log ruler and dB theirs; nothing has to be set. A dial that says
  names gets a mark for each twentieth of its travel. A scale, a count, a closed ring and a moved dial have none.
- **Other ways to read**: `bipolar` (the arc grows from the top), `rev` (from the right end: what is cut away),
  `endless` (a closed ring; marks appear around it while it is turned).
- **Clicks**: with `steps`, drag, wheel and arrow keys go from state to state, and the pointer eases from mark to mark.
- **Automation and modulators** (`Dial::setLook`, `DialLook`): a red dot at the top right when the dial has a lane
  (hollow when the lane is off). The bar under the cap is the whole travel: a band as far as the modulators push the
  dial, a thin line where it is set, a block where it is now. A lead keeps its ring and carries a second thin arc
  outside it, with a dot where it is now. The curve of the modulators over one cycle (`DialLook::wave`) runs in the foot
  of the cap, where the pointer never stands (the gap of the travel): one thin line in the modulator's colour, a dot in
  its middle for now. It fades out while the change number is written in the cap.
- **Always moving**: `song::modReach` gives `shown` beside `live`. While the song stands the modulators are read by the
  clock (`ArrangeScreen::knobLook`), an LFO in Hz by seconds; playing, by the song. Standing, `DevicesDock` asks only
  the shown modulated dials, 30 times a second at most (`DevicesDock::tick`), and only the bar (the dial's box of a
  lead) is drawn again. Envelope followers and sidechains follow the sound, so only the engine knows them: they show
  the range only.
- **Motion**: all of it through `animate()`, only while something moves. The arc and the pointer follow the hand at
  once; a stepped pointer eases to the next mark in 0.09 s; a dial that is switched off (`setEnabled(false)`) fades to grey in 0.16 s.

Panels built from the catalog (devices/panel.cpp) set `steps` from `ParamDef::count`, the needle from the labels Mix,
Wet and Dry/Wet (and L, R for a two-way Pan or Balance), and the size from the design's marks (`key!` lead, `key*`
standard, unmarked trim).

## Slider (`ui::Slider`)

One family: a bar on the well that fills in the control's `color`, the number inside at its right end.
`setLook(look, name)`; the read-out is `format`, or `setRead(text)` when the text comes from outside.

| Look | Means | Height |
|---|---|---|
| `Plain` (the default) | the bar alone, its texts stand beside it (Settings rows, tool windows) | 18 |
| `Named` | the standard slider of a device: the name in front, the bar with the number inside | 18 |
| `Under` | two ways from the middle: the number over a thin line that grows out of the middle mark | 18 |
| `Blocks` | a choice: one block for each of `options`, the chosen one filled. Without options an amount in `steps` steps: the blocks fill up to the value, the number stands behind them | 18 |
| `Text` | narrow places: the name inside the bar | 18 |
| `Flat` | the same, taller | 24 |

- **A column of sliders** shares one name width, so the bars begin on one line: `nameWidth`, from `Slider::nameRoom`.
- `steps` makes any look click from state to state (faint marks in the bar up to 24 states).
- `bipolar` fills from the middle. `number` (Plain only) writes the number in the bar while it is dragged.
- **Dials to play, sliders to set**: what is turned while listening is a dial; what is set and left, and lists of the
  same kind of value, are sliders.

Used: `Text` in the note editor's Quantize and Feel windows and one Settings row, `Flat` in the Generate window and the
note editor's bars, `Named`, `Under` and `Blocks` for a device's parameters, `Plain` everywhere else.
A name inside gives way to the number: it is cut where the number begins, so the two never lie over each other.

## Typing a value

Ilja, 25 Dec 2026: typing should work "with pretty much all sliders". One way everywhere (`core/ui/type_value.h`), as in Bitwig:

- A click on the number opens a field over it, with the number marked. Enter, Tab or a click elsewhere takes it, Escape leaves it.
- Cmd- or Ctrl-click opens it anywhere on the control (a `Count` dial and a `Plain` slider have no number of their own to click).
- A drag that begins on the number still turns the control. A double-click on the control itself is its default, as before.
- What was typed is found through the control's own `format`, so a new control needs nothing but a `format`: "800", "1.2k", "-6", "250 ms",
  "50%" (half of the travel, where the control does not count in percent), "20 L", "1/8", or the beginning of a name. A slider with
  only `setRead` can be typed when what stands there is its value in percent; else give it a `format` too.
- Own drawn controls call `typeOver()` and `readNumber()`: a track's volume and the trim fader in the headers, the Mixer's volume
  number, the tiles of the Automation editor.
- `NumberField` and the tempo open on a click too.

Test: `fortuan_native_trim_test --out DIR`.

## Fader

`ui::drawFader(canvas, theme, travel, value, rest, kind, hot)`: `FaderKind::Narrow` (a sunk groove with a thin line;
the device strip's Gain) and `FaderKind::Bar` (a flat bar that fills, where there is room). The Mixer keeps its own
22 fader looks (mixer/fader_looks.h).

## Tempo

The transport's tempo (`TempoLcd`, arrange/frame_bars.cpp): the number, a ruler under it with one tick a BPM that
scrolls as the tempo changes (the mark in the middle is the tempo), and − and + at its sides.

The number stands still (Ilja, 24 Dec 2026: "doesn't flicker and move around", decimals "smaller and faded", "more
precise"). Always three decimals, at 0.66 of the whole number's size and 60 % of its ink; every digit has a cell of its
own, with room for three whole digits, so the point and BPM never move, whatever the tempo is. Never leave decimals out
because they are 0: that was the flicker. The two parts are dragged on their own, as in Ableton Live and FL Studio: the
whole number by 1 BPM (its decimals stay), the decimals by 0.01, one step every two points; Shift makes either ten times
finer (0.1 and 0.001) and may be pressed during the drag. − and + go to the next whole BPM. A drag is one undo step
(`Song::setBpm(v, live)`), and while the number is held the playhead's tempo does not write into it (`fTempoGrab`).
The song keeps a tempo as a double (tempo changes to a millionth of a BPM), and so does 421Thalamus.

## Unchanged by Ilja's pick

The switch (`ui::Toggle`) and the step chooser (the sunk-in row) stay as they are.

## Cost

No control has a timer. A dial at rest draws nothing. A turned dial redraws only itself: no control is a lamp, so
nothing near it is drawn again. A modulated dial that is shown is asked 30 times a second while the song stands
(knobs_test counts it) and redraws only its bar.

## A slider as a device's parameter

Where a row of small dials takes too much height, or a value is set once and left, a parameter is a slider
(`key=` in the design line, `DevicePanel::wireSlider`). Its look follows what it is for: `Named` for an amount, `Under`
for a value that goes two ways from the middle, `Blocks` for a count of two to six steps; a longer count is `Named`
and clicks. `Slider::setMarks(DialLook)` gives it the red lane dot, the modulators' range (a thin line along its lower
edge) and a block where they hold it now, from the same `DialLook` a dial gets. `onPress`, `onLetGo` and `onMenu`
(right-click) are as on a dial.

## Note lengths on dials that count ms, seconds or Hz

`devices/note_lengths.*`. Right-click such a dial (or one-line slider) > **Note length**: straight, dotted and triplet, 1/512 to
512 bars, only what the dial can reach, each with its number at the song's tempo. A rate is one turn a note. The dial then reads
`1/8`, `1/8D` or `1/8T`.

- **It follows the tempo.** The song keeps the number (what the engine plays, so nothing changes there) and beside it the length in
  beats: `noteLen: {"time": 0.75}` on the effect, the instrument or the modulator. `dev::followTempo` runs in `Store::prepare`, before every
  edit is written, and gives held dials their new number when the tempo changed: tempo and dials are one undo step, whichever way the
  tempo came (typed, tapped, tempo row, a clip, Capture). Nothing runs while the tempo stays.
- **It lets go by itself**: a turn by hand, a preset or any number from elsewhere wins. A length only counts while the number is that
  length. The tick "Follow the tempo" in the menu takes it off and leaves the number.
- **A device with its own rhythm list** (Echo delay, Chorus, Black Hole and others) is put on Free, because the list would play instead of the dial. A new
  device with such a list needs its line in `freeChoice` (note_lengths.cpp); extras_test checks that the entry exists.
- **Outside the travel**: after a tempo change the dial waits at its end and comes back when the length fits again.
- With tempo changes inside a song the first tempo counts; the menu says so.
- Only the number, once: the Pro EQ's bands and the Grid's modules. Not at all: plug-in dials (their units are their own words).
- An LFO's rate goes to its own synced rate when that knows the length.
- A bar is 4 beats, as in every rhythm list of the devices.
