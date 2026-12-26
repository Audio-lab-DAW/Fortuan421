# The design language (flat look)

One look for the whole app: flat, uniform, less busy, easier to look at. Ilja asked for it on 24 December 2026
("it looks a lot like a mobile app"). This page is the reference for everyone who draws something in `native/app/`.
The review page with the live picture and the dials is linked from project memory `design-language.md`.

State: the language is the look of **every theme** since 24 December 2026; a theme only chooses its colours (themes.md:
five sliders, saved themes, a theme code). The app starts in **Dark** (`Theme::kDefault`), the greys and the blue below.
Where this file says "the flat theme" it means every theme; "Orbit night" and "the other themes" mean the old look, which
is left only as the hidden id `classic` for the tests of glass and soft shadows. The light (no glow, only edges, rule 7), the tick boxes, the numbers
and the labels are the same in every theme. The app's parts take the look one after another (the list at the end).

## The rules

Above all of them: **no function, no button and no live display goes away** (Ilja, 24 December: the song still scrolls
past every edge and zooms like a picture, the Mixer still shows a compressor working, sound clips keep their double
wave). The language changes how things are drawn, never what they do.

1. **Flat panels over one song.** Track headers, devices, the Mixer and the transport bar keep floating over the
   arrangement, which scrolls past every edge. They are drawn flat: one grey, one thin line, no grain, no bevel.
2. **Grey for the tools, colour for the music.** Buttons and menus are grey. Colour belongs to tracks and clips, to
   a device's own colour, and to the states that must be seen at once: selected, mute, solo, record. A setting's value
   (a slider, a tick) fills with the accent.
3. **One accent.** One colour means selected or switched on (`Theme::accent`).
4. **Track colours in few places.** A track's colour shows on its clips, its header mark and its Mixer key, and in
   the Mixer's level and pictures, nowhere else. Ilja keeps the vivid colours of today; a theme can ask for one band
   instead, every colour at the same lightness and strength (`Theme::trackCol`, OKLCH, keys `lkBandL`, `lkBandC`).
5. **One scale of corners.** Sharp, Ilja's pick: small marks 1, controls 2 (`flatFace`'s default,
   `Theme::radius + 1`), menus 3 (`Theme::radiusL`), windows 4. No new sizes.
6. **Thin lines only.** Every line is one pixel. A group gets a thin outline in its colour with its name set into the
   line (Ilja's pick for the Mixer, 23 December), never a thick frame.
7. **Depth by grey steps; nothing glows.** Raised is one step lighter, sunk one step darker. A lit button (Mute,
   Solo, Record) is a solid colour and throws no glow on the panel around it; only the edges of the buttons beside it
   catch its light, as one sharp line whose strength follows how real light falls off (Ilja, 24 December; `Lit`,
   docs/native-ui/materials.md, "Light on edges only"). No new glow, grain, vignette, gradient or inner shadow.
   The device pictures, the browser's device marks and the plug-in tiles follow it in this theme: where another theme
   runs from one colour to another they take the one in the middle (`ui::flatRun`), a soft light is left out, and every
   moving part stays. The helpers of `devices/inst_pics_kit.h` (`down`, `glowLine`, `spot`) do it by themselves;
   `devices_test` looks at every paint of every picture.
8. **Glass only where something is behind it.** A window that floats over the song may be glass. The bars and panels
   are solid.
9. **One face per kind of control.** One button (`ui::flatFace`), one choice (`SegRow`), one list, one tick box or
   switch (`Toggle`). Dials and sliders are one small family in which every shape means one thing ("Dials, sliders
   and how a device is laid out" below). Use the shared widget; never draw a local copy.
10. **Desktop sizes.** Buttons 22 points high, rows 28, spacing in steps of 4, icons 16; Ilja works at the roomy
    Density (26 and 32).
11. **Quiet writing.** Sizes from the theme (`fs1` 11, `fs2` 12, `fs3` 13, `fs4` 15), weights 400 and 600, section
    names in normal writing and not in capitals. Numbers are set in the text's own typeface with digits of equal
    width (Ilja, 24 December: "a normal font", on every read-out), not in a typewriter face.
12. **Calm icons, and motion kept.** Icons are line drawings with no box until the pointer is on them; menus, Settings
    and the browser keep their family colours.
    The animations stay (Ilja: "I still want a lot of animations"): short, eased, and each with a reason, such as
    something opened, moved or changed. They run through `animate()` and stop when nothing moves
    (docs/perf/cpu-rules.md).

## Colours

Never write a new literal colour in drawing code. Take a theme token (`ui::Theme`) or pass a page grey through
`pageC()`, which maps it onto the theme's grey steps. 1.841 holds 1,014 different literal colours; they move into the
theme part by part, and adding one makes that longer.

| Token | Meaning in the flat theme |
| --- | --- |
| `display` | a well: something sunk in (value fields, pictures) |
| `bg` | the ground of the song |
| `chrome`, `panel` | a panel |
| `panel2` | half a step above a panel |
| `strip` | a control's face |
| `line` | the one-pixel line |
| `ink`, `lab`, `mut`, `dis` | text, label, quiet, not available |
| `accent`, `onAccent`, `accentFill` | selected or on, the writing on it, its darker fill |
| `rec`, `warn`, `ok` | record and over, warning, fine |
| `unit` | units beside numbers: the label grey, not amber |

They are made by `core/ui/theme_maker.cpp` from the five sliders and never typed by hand (themes.md). The greys and the
track colours are made in OKLCH, so equal lightness looks equally light for every hue.

A theme with Colour below 100 (`lkBandL`, `lkBandC`, `lkBandMix`) shows every track colour inside one band: `Theme::trackCol(color)` keeps the hue
and sets lightness and strength (yellows get a little more light, greys stay grey); `clipCol` gives the same colour
for clips. The song's own colours are not changed. `Theme::flat` is true for the flat theme; drawing code may ask it
where the flat look needs another branch.

## Decided and open

Ilja's picks of 24 December (his line of codes on the review page: PN2 CO1 TO2 TI1 AC0 CC3 CS2 SW1 LI4 DL2 DI2 CP2 SE2
GS2 IC2 LB1 NU1 DN3):

| What | His pick | In the app |
| --- | --- | --- |
| Panels | float, drawn flat | built in the flat theme (step 2, "The main window" below) |
| Corners | sharp: marks 1, controls 2, menus 3, windows 4 | `radius` 1, `radiusL` 3, `radiusW` 4 in the flat theme; every window, menu and card through the helpers of step 4 |
| Greys | medium, neutral | the flat theme |
| Accent | the blue of Orbit night | the flat theme |
| Track colours | vivid, as now | the flat theme keeps the song's colours (`lkBandL` 0) |
| Setting controls | filled with the accent, tick boxes in place of switches | built, every theme (step 3, "Tick boxes, values, numbers and labels" below) |
| Light | no glow, only the edges beside a lit button | built, every theme (materials.md) |
| Devices | their own colours; cap and pointer as the standard dial, the others by purpose | step 5, the section below |
| Clips | a soft title bar, selected as now | the flat theme (`lkHead` -0.38) |
| Glass | windows only: bars and panels solid | built in the flat theme (step 2) |
| Icons | family colours kept | no change |
| Small labels | normal writing, no capitals | built, every theme (step 3; the note editors and the captions inside device pictures after it; the Mixer with step 6) |
| Numbers | the text typeface, digits of equal width (`fn::utf8::drawDigits`, core/safe_text.h) | built, every theme (step 3: `TextKit::mono()` and `Label::mono()` give it) |
| Size | roomy | the Density setting |

Kept as they are: the tempo box and the clock with ticks and T+, the loop ends' section colours, the cartouche pill, the
animated assistant, the animations.

Nothing is open. Until a part below is built, the app keeps today's dials and sliders.

## Dials, sliders and how a device is laid out

Ilja picked the parts on 24 December (05:19) and left the placing open ("You decide where to put it", "it should all be
practical", "visually explain things with the design language ... so someone understands visually what something is
and does"). He approved the placing below the same morning (06:29: "everything looks really good for the dials ... all
the rules look good ... This is what I wanted"). Every shape means one thing, so a control can be read before its
name. Not built yet (step 5); the review page draws all of it, with five devices laid out by these rules.

| Control (code on the review page) | Means | Where |
| --- | --- | --- |
| Cap and pointer (DI2) | the standard | any value that moves smoothly; a small one is a trim that is set once |
| Notch and ring, big (DI9) | the lead | the one value of a device reached for first; one in a device, at most one in a group |
| Cap and scale (DI12) | steps | 3 to 12 fixed positions: wave shape, slope, note lengths. One mark a position, the pointer clicks |
| Number in the cap (DI11) | a count | whole numbers with too many steps to mark (semitones, voices, steps), and rows too tight for a line of numbers |
| Cap with its bar (DI13) | moved by something | a value an LFO, an envelope or automation moves: the cap is the setting, the bar shows where it is now and how far it gets moved |
| Needle (DI8) | a balance | between two things: dry and wet, left and right, A and B. It points at the side that gets more |
| Fill slider (VS1) | the standard slider | values set once, and lists of the same kind of value |
| Blocks (VS6) | a choice | one block an option; amounts in steps fill up to the value |
| Underline (VS3) | two ways | values that go both ways from the middle: pan, offset, detune |
| Name inside (VS4) | narrow places | the Mixer channel and the track header |

Out, because Ilja did not pick them: the sunk-in screen dials of 12 December (DI5), the thin ring, the thick arc, the
two-step cap, the fill with an end line, the track with a handle.

The rules for arranging them (codes AR1 to AR9 on the review page):

1. **Left to right, as the sound passes.** In, what is done to it, out. Mix and Output are the last controls of every
   device, in the same place.
2. **One lead, three sizes.** The lead is the big dial and stands first in its group. Three sizes and no more: lead,
   standard, trim.
3. **Groups by distance, not boxes.** 8 points inside a group, 20 between groups, one small name above each. A group
   gets an outline only when it can be switched off; its tick box then sits in the line (rule 6 above).
4. **A control stands under its part of the picture.** Where a device has a picture, each control sits under the part
   it changes, and the picture moves with it (an envelope's four dials under its four parts).
5. **Pairs face each other.** Low cut and High cut colour the part that passes, so their arcs face each other, with
   the band between them; Attack and Release stand either side of the curve they shape.
6. **A balance is a needle between its two names**; the name that gets more is the brighter one.
7. **What moves by itself shows it**: its bar, or a second thin arc on a lead dial; the mover names what it moves.
8. **Steps look like steps**: a scale or blocks, never a smooth dial. A smooth value has no marks. A two-way value
   starts from the middle.
9. **Dials to play, sliders to set.** What is turned while listening is a dial, five in a group at most; what is set
   and left, and lists of the same kind of value, are sliders.

What they lean on: the FAA Human Factors Design Standard, chapter 6 (controls used together are grouped with their
displays, a fixed sequence runs left to right, no more than three sizes, steps get a selector with a moving pointer
and a fixed scale); Nielsen Norman Group on natural mappings, proximity and common region; a study that found no
difference in speed between knobs and sliders (Gelineck and Serafin, NIME 2009), so room and meaning decide.

Sound waves (Ilja, 24 December): the double wave stays; its outer layer gets lighter where a hit lands and fades back
over the tail. How much: halfway between the two strengths he compared ("a mix between soft and strong"), at the
hardest hit 54 % white mixed into the wave's colour and an alpha of 0.89. Hit marks stand on warped clips only. The
recipe is in the project files (design-language/wave-impact-recipe.md) and is built by its own thread.

## Where a device's controls stand: less mouse travel (rules MT1 to MT11)

Ilja, 26 Dec 2026: the Fractal's Draw button stood in the parameters' top row, a long way from the picture it draws on. "If
there's things that have to do with the visual part, they should be closer to each other." The rules below come from that,
from Fitts's law (the time to reach a control grows with its distance and shrinks with its size), from the law of proximity
(what stands together is read as belonging together) and from how Bitwig and Ableton Live 12 lay out their devices (tools as
signs on the display, values dragged in the display, one fixed place per kind of thing). "Picture" = the visual left part of
a device, "panel" = the parameter side. The codes are stable.

- **MT1** A switch that changes what a drag on the picture does, or what the picture shows, lives on the picture: Draw, Erase,
  Snap, Grid, Zoom, which curve is shown, Reset of what was drawn. Never in the panel.
- **MT2** Picture buttons stand in one fixed corner, the top left, in one row, 20 pt high and at least 24 pt wide. The top
  right 26 pt stay free for the twin button. A picture keeps its own writing clear of the row (`PicUi::tools` is its width).
- **MT3** A sign where a known one exists (pencil, eraser, magnet, grid, round arrow, magnifier), a word where none does. Every
  sign has a tip that starts with its name. Lit = the mode is on, and the pointer changes while it is.
- **MT4** What the picture shows can be grabbed in the picture. Its dial stays as the exact twin.
- **MT5** A control that changes one part of the picture stands on the side nearest that part.
- **MT6** The most used controls stand nearest the border between picture and panel; rare settings go to the far side or a
  later tab.
- **MT7** Controls used one after another stand next to each other in order of use. A time and its Sync choice are never in
  two groups.
- **MT8** A one-step action costs no trip: double-click resets in place, right-click opens the menu at the pointer.
- **MT9** The same thing stands in the same place on every device: presets at the panel's top left beside the tabs, picture
  buttons at the picture's top left, tabs on top.
- **MT10** Grouping wins over travel. A control moves to the picture only when it acts on the picture; a sound setting stays in
  its group. One home per control, no copies apart from MT4's twins.
- **MT11** Nothing is removed or renamed and no sound changes: a moved control keeps its key, value and automation.

When two rules pull apart: MT11, MT10, MT9, then the rest.

In code: `PicSwitch` and `picSwitchRow` (devices/pic_switch.h) and `DevicePanel::buildPen` (devices/panel.cpp) are the model, the Kick designer's Pitch / Amp / Draw /
Reset, the Fractal's Draw / Reset and the Sigil modulator's Draw / Draw second (devices/mods.cpp). A row of picture tools
that stays in the panel (`c:@tools`) stands in the panel's first group, at the picture's border (MT6). A test finds such a button by its name (`describe()`), as it found the old text button.

## The main window in the flat theme (step 2)

Only a theme with `flat` (key `lkFlat`) does what follows; Orbit night and the other themes look as before.

- **Solid panes.** `FloatHolder::collect` (arrange/float_glass.cpp) turns every pane of the window's foot into a solid
  one: tint 1, no frost, no rim, no soft shadow, the theme's `panel` grey, one thin `line` around it (`Panel::line`),
  corners no rounder than `radiusL`. A part names its panes as before, so the layout, what scrolls behind and the
  pointer rules are the same: the song still goes on behind the panels. With no pane to see through no picture of what
  is behind is taken or kept, and a change behind a pane asks for nothing (`FloatHolder::pictures` stays where it is;
  `theme_test` scrolls the song and checks it). A flat pane costs one filled rectangle and one line.
- **Cards that paint themselves** (a device, the Macros, the empty slot, a pinned device, the track strip) ask
  `cardBody`, `cardEdge` and `cardCorner` (core/ui/theme.h): the panel grey, the thin line and the panel corner in the
  flat look, their own values elsewhere. The track strip's coloured upper edge is not drawn; the dot beside the name
  carries the colour.
- **The top bar** is the panel grey, ended by one thin line. The ruler has the same grey.
- **No grain, paper or bevel.** `drawTexture` draws nothing, `drawWell` and the faders' groove are the theme's `display`
  grey and nothing else (no walls, no cast shadow, no lit lip): raised is one grey step lighter, sunk one darker.
- **Window corners.** `Theme::radiusW` (key `lkCornerW`; 13 where a theme names none; 4 in the flat
  theme) is every window's corner: `windowCorner()` and `WinTab::corner()` read it from the theme in use. A window's Box
  made with `kWindowCorner` follows it by itself.
- Not part of step 2: the parts on the transport bar, the inside of a device (its picture, its parameter card, dials
  and sliders: step 5), windows that draw their own body (step 4, below), the Mixer and the note
  editors (step 6).

## The tracks and the clips in the flat theme

As in the drawing Ilja picked from. Everything below is `Theme::flat` only; every other theme is drawn as before.

- **A track's header** is one surface: the panel grey with 28 % of the track's colour (`ArrHeaders::rowGround`), groups and
  tracks alike. The rows stand edge to edge with a thin dark line between them. The 18 wide colour block is a 3 wide bar;
  the number, the kind and a group's count and fold arrow stand beside it in the label grey.
- **What has a box:** the picture, M, S and record (the raised grey, corner 2, no rim), volume and pan (the well grey, no rim).
  **What has none:** e, R, the lanes button, and in a layout of its own Output, Sends, Mono and Track colour. On, such a sign
  takes a colour (R green, the others the accent). `hdrBare()` decides, for the face and for the lamp. Writing automation, a
  heard input, Effects off, Phase and Freeze are a solid button while they are on, because they have to be seen at once.
- The same parts draw the normal look, a layout of its own and the thin rows (`drawHdrPart`); `hdrWell()` is every sunk field.
- **Lane heads:** the panel grey, the track's bar runs on, the line's own colour beside it, a green dot for on and an empty
  ring for off, plus and cross without a box.
- **The add-track row (Ilja, 25 and 26 Dec 2026):** a line of 46 points between the tracks and the Master, with room above
  and below. Plus Add track stands in one faint box (`masterRect(10)`: between the song's ground and a control's grey, a
  1 px line around it), so it does not float. Near the pointer (`ArrHeaders::addZone`, a little above and below the row) the
  box stays and only what is in it changes: a line grows from its middle and parts it into plus Audio and plus Instrument,
  the first plus never moves, the words fade into one another (`ArrHeaders::addHover`). The half under the pointer is a
  control's grey. Words are Inter regular, never the thickened letters of `textAt(bold)`. Write and Lanes beside it are signs
  without a box; Write is a solid red button while it is on, Lanes takes the accent.
- **The row above the tracks and the Master row** are plain raised buttons. Letters (M, S) and signs
  are label grey, words are in the text colour. The Master's level is a solid bar in the accent's fill.
- **One blue:** `litColor()` turns every blue that a part names itself into the accent's fill, in `flatFace` and in the light
  of `Lit`. The old blues (`#3b6fd8`, `#4c6fd8`, `#4c7fe0`) looked violet on the Mac's screen.
- **Clips:** a body of 36 % colour, a darker header of the same colour, and a line of the ground's grey just inside the edge
  (`ArrTimeline::clipEdge`). A selected clip has its light header and no frame. A group's row in the song has 10 % of its
  colour, and the bars in it are solid.

## The top row, the ruler, the transport bar and the Map in the flat theme

Built 24 December from the drawing on the review page. Other themes keep their shapes. Nothing was taken away.

- **Song tabs** (`SongTab`, arrange/frame_bars.cpp): as high as the row and square. The song that shows is a piece of
  the song ground (`bg`) between two thin lines, its name in the text colour and semibold. The others stand on the bar
  in the label grey. No blue line.
- **`WebButton::ground`** says what a bar's button stands on. `Ghost` (top row): nothing until the pointer is over it.
  `Well` (Arrange / Clips / Live, the loudness): a sunk row, the chosen one a solid block. `Own` (everything else): the
  control grey of its group, one line of the panel between two buttons. On is a solid colour in all three:
  `litColor(theme, litTop)`, with `inkOn` for the writing, so an old blue is the accent and the loop stays violet.
- **Light**: no button of the bars takes part in it: the top row and the tools over the tracks since 23 December, the
  transport's own since 25 December. A lit edge on the neighbours made a button look bigger while it was on. On and off
  have the same size: what changes stays inside the button's own cell (`bar_test`).
- **The transport while it is on** (`TransportButton`, Ilja's picks B4 and W2, 25 December): what runs, Play and Record,
  is a solid block with a dark sign; what is only switched on, the loop, is a soft tint with its sign in the full colour,
  and the tint gets stronger from the left with the pass. They fade in and out in 0.12 s. A strip of 4 points along the
  bottom in a darker tone is live: under Play one block for each beat of the bar (in a long bar one for each quarter),
  under Record the level of the loudest track that records, in steps of a twentieth. Each is drawn only when it changes.
  Before a recording a very faint red strip there shows the level of an input that is open already (a track you hear
  through, an armed audio track, Capture on Input): the microphone works. It never opens one (`FileServices::hear`).
- **Ruler**: one even grey, no dark line between bars and time; in-between bar numbers are dimmer. The loop is
  a soft band in its own colour with very faint diagonal lines beside it (arrangement.md, "The loop").
- **Loop ends**: no box. The part's name in its own colour with the mark chosen in Settings, the position under it;
  "Loop start" and "Loop end" where the loop begins or ends outside every part.
- **Read-outs** (`drawLcd`): the `display` grey and nothing else. Numbers in the text colour, words in the muted grey,
  T+ in `warn`. The ticks, the tempo's ruler and its gliding stay.
- **Metronome**: no face; a solid accent block while it is on. **Assistant**: the same bubble and movement, one grey, the
  axolotl in pink.
- **Map**: `mapGround` and `mapLine` (arrange/draw_util.h), its switches with the app's own tick (`drawTick`).

## Tick boxes, values, numbers and labels (step 3, every theme)

- **Tick box** (SW1): `ui::Toggle` is a box of 14 points. Off: the field's sunk grey with a thin edge; on: `accentFill`
  with a tick in `onAccent`. The fill fades and the tick draws itself in 0.12 s through `animate()`. A press up to 4
  points beside the box counts, as does one on its row where the row takes clicks.
- **Chosen values** (CS2): in Settings the chosen block of a choice is solid `accentFill` with `onAccent` writing.
  The page tabs keep their page's colour as a tint and an outline: a tab is a place, not a value.
- **Numbers** (NU1): every value and read-out is Inter. `utf8::draw` and `utf8::width` (core/safe_text.h) set a text in
  the number font in cells of one width, so a running number stands still. JetBrains Mono (`TextKit::typewriter()`,
  `Label::table()`) is left for the Push's own display, the performance report, the developer read-out, and ids,
  addresses and other code. A list of names and values that is written as text (the two CPU windows) is a
  `ui::ValueTable` (core/ui/value_table.h).
- **Labels** (LB1): one capital first letter, semibold, no letter spacing. Drawn labels go through `labelAt`
  (core/ui/label_text.h), which sets a label smaller when it would leave its room; `labelCase` gives a name its first
  capital. Units and abbreviations are written as they are: dB, dBFS, Hz, ms, LUFS, BPM, MIDI, EQ, FX, LFO, and BAR and
  T+ on the transport bar. Never upper-case a text in code.
- What differs from the picks: labels on the dark displays (the Map, the visualizer, the clip pictures) keep the
  display's own colours and a size of 8 to 10 points instead of the theme's label colour and 11, because they stand
  on a picture that is dark in every theme.
- **Note editors**: the same, see "Flat controls" in pianoroll.md.
- **Captions inside device pictures**: `text(..., bold)` in devices/inst_pics_kit.h is semibold; a caption is written
  normally and one point larger than its capitals were ("Reaction", "Fire control"). They keep the picture's colours.
- **The Mixer**: the same, see "The flat look" in mixer.md.
- Not part of it: the Push's display, the widget gallery.

## Clips view, docks, sound clip bars, lanes and the keyboard (flat theme)

Only the flat theme changes; every button, sign and moving line of the other themes is there.

- **A clip outside the arrangement** (a slot of the Clips view, a docked or parked clip, a clip of the Live page's dock, a
  clip on the small Push panel) goes through `flatClip` (arrange/flat_clip.h): body, name strip and edge are the
  arrangement's own (`ArrTimeline::clipFace`, `clipEdge`), below 28 points without the name strip. States: playing = the
  whole clip in its full colour, waiting for its bar = a dashed light line around it, being recorded = the record red, selected =
  the accent's outline.
- **Clips view**: scenes and Stop are plain button faces with drawn play and stop signs, an empty slot is the panel grey,
  Back is the theme's `warn`, the record dot its `rec`.
- **Space before and after the song**: the dock's grid is the text's grey. "Fade out" goes in one step a bar, as the song's
  own grid does there, instead of a run of colour.
- **Bars of the sound clip editors** (warp, audio, pitch, slices, clip modes): `paintPicBar` (pianoroll/pic_look.h) paints
  the bar, a solid panel in one line; `PicPill` is a plain key, the accent while on. Markers and cuts in a clip are the
  text's light grey, the one in use has the accent. Notes of the pitch editor stand on the theme's greys.
- **Clip devices** are cards like the track devices (`cardBody`, `cardEdge`, `cardCorner`); their pictures keep their colours
  on the theme's `display` grey.
- **Automation lanes** are wells: the theme's `display` over the track. Writing on a lit name bar is `inkOn` of its colour.
- **Keyboard piano**: window corner 4, held keys and roots in the accent, keys in the theme's greys; the drum pads keep a
  colour a kind. **Small Push panel**: the pads show the Push's own lights; the buttons beside them are square.

## Moving signs: something plays, records or is being made (every theme)

Ilja's picks from 32 designs, 25 Dec 2026. One file draws them all, `native/app/core/ui/live_sign.{h,cpp}`; a new sign joins it.

| Where | Sign | It shows |
|---|---|---|
| Browser (Files, Samples, Splice) | Cassette, in the row of the sound that is heard | turns until the sound is over (`HeardSound`, `song::Engine::soundingPreview`) |
| The open song's tab | Cartouche | turns while the song plays; its tape is wound as far as the song is. Always there, so no tab moves at Play |
| Capture | Reel and roller, beside the small picture of the notes | turns only while Capture takes something in: a key is held, or sound over -54 dBFS comes into what it keeps (the mix or the input) |
| Export window | Cartouche, 32 high (`SignView`) | its tape winds from left to right with the progress |
| Split into stems | Prism | one colour after the other comes out with the progress; the dish while the model is downloaded |
| Track header, freezing | Ice crystal, in the picture box as the microphone below | grows with the progress until the track is frozen (`ArrangeScreen::making`) |
| Track header, bouncing (Bounce, Bounce in place, Consolidate, Join) and the Bounce window | Record press | works until the bounce is there |
| Look for plug-ins (Settings, the Plug-ins window, the browser) | Radar | sweeps while it looks |
| Downloads (a new version, the stem and voice models, the models of Cortex) | Satellite dish | fills up with the download |
| Assistant | Newton's cradle, beside "thinking…" | swings until the answer is there |
| Convert to MIDI | Piano roll | its paper runs while it listens |
| Mastering page (album) | Record player | turns while the album is made |
| Track header | Microphone in the record colour, in the picture box while the track records (before the name where a layout has no picture) | fills with the level: the input's for sound, the track's own meter for notes |

- A window's sign is hidden until its work begins: `SignView::work(sign, how far)`, then `rest()`. Every `rest::Sheet` has one before its note.
- A sign stands still when nothing runs. With Fewer animations nothing turns; level and progress still show.
- No timer and no layer: `SignRun` lets 30 pictures a second through, and only the sign's own small rectangle is drawn.
- The input's level is the loudest of all its channels. Two tracks that record two inputs at once show the same level.

## Moving buttons: the top row and the transport bar (every theme)

Ilja's picks of round four, 25 Dec 2026: subtle, and moving only when there is a reason. `native/app/arrange/live_icons.{h,cpp}`
draws them and holds their short moves (`MovingButton`), `arrange/live_moves.cpp` says when they move.

| Button | Picture | It moves |
|---|---|---|
| Settings | the logo (settings_mark.cpp) | the wave runs while the pointer is on it, and softly for 2.4 s about twice a minute |
| Assistant | the axolotl | blinks, looks around, its gills wave: 2.8 s, three or four times a minute |
| Keyboard window | hollow keys | a key fills while its note is held, from any keyboard or pad |
| Mixer | three upright sliders, hollow rings (`drawSliders`; `look.mixerButton`) | they stand where the Mixer's faders stand and stay there (`ArrangeScreen::mixerFadersSync`): each is a third of the tracks and shows the fader moved last there, else its first track that is no group (`faderTrack`); the master takes all three with it; held still in a Blind test. Under the pointer the same three faders stand over the button, with levels, names and dB, and are moved there (`arrange/mini_mixer`), only while the Mixer is closed. Pressed, the button is down at once. A short move when the Mixer opens (0.26 s); when it goes back in, the button lights up shortly (0.3 s). The Mixer itself flows out and in within 0.09 s (Ilja's picks, 26 Dec 2026) |
| Low latency | solid bolt | two faint streaks every three seconds, only while the mode acts |
| Metronome | case with a solid foot, arm with a weight | with the beat while it is on and the song plays; once over and back under the pointer |
| Record automation | the line of the automation that plays, the last second and a half | with that automation (`curvePick`: the one that moves most, the selected track's first); while a control is written the dot is a red pen |
| Clock | T+ while the song stands, a moon round its planet while it plays (once in four bars) | the T becomes the planet and the + the moon, 0.7 s |
| Messages | bell | rings once for an error; rings again every few seconds only for `ui::kMustSee` (a song that could not be saved or loaded) until the list is opened |
| Time Machine | clock with an arrow back | its hands run back once when the song changes, under the pointer, and when another version is picked in its window |
| Snap | magnet | two pieces jump to it in 0.16 s when what is dragged snaps to another place |
| Browser | books on a shelf | a book slides out while the Browser is open, a little under the pointer |
| Archive | box | the lid lifts under the pointer; something goes in when a track or an automation is archived |

- At rest there is no frame. What moves by itself waits on the platform (`Host::callLater`, `AppCore::nowAndThen`), never on
  the frame clock (`wakeAt` keeps it awake), and not behind another app.
- While Low latency mode acts, everything that only decorates stands still (`MovingButton::calm`). With Fewer animations all
  of it does; keys, pen, moon and the open book still show.
- `notify(text, ui::kMustSee)` is for the very few errors that cost work if nobody sees them. An error is kind 3.

### The picture on a button

Ilja, 25 Dec 2026: "options to change the different icons with different animations", a little hidden. Nine buttons have 6 to
13 pictures each (`native/app/arrange/bar_pics.{h,cpp}`): Settings, the assistant, the Mixer, Capture, the metronome, Record
automation, the keyboard, Low latency and the clock. Right-click > Change the picture, or the blue corner a button has while
everything can be moved. The first of a list is the one in the table above; the button draws it itself, with everything it knows
(the notes, the real automation). Another one is the setting `ui.picture.<control id>` and is kept in a saved bar.

- A chosen picture moves for the same reasons as the button's own (`ArrangeScreen::pictureMoves`), 30 times a second at most;
  the metronome and the clock take their time from the song's beat. One small view holds the clock for all of them.
- A new picture is one function on a field 24 high: `ink` for the lines, `kCut` for what is cut out. t = 0 has to be a good
  still picture.
- The logo of the app stays the cartouche. The other pictures of the Settings button are the user's own choice for that button.

## Windows, menus, dialogs and notices (step 4, the flat theme)

- **One corner scale in code.** `markCorner(own)`, `ctlCorner(own)`, `cardCorner(own)` and `winCorner(own)`
  (core/ui/theme.h) give 1, 2, 3 and 4 in the flat theme and `own` in every other one. A rounded box in a window goes
  through one of them; a round thing (a dial, a dot) does not.
- **One ground, one accent.** `winBody` and `winEdge` are a window's fill and its one-pixel line, `wellBody` something
  sunk in (a picture, a graph, a field), `faceBody` a control's face or the row under the pointer, `accentBody` a chosen
  thing and `accentInk` a line or a writing in the accent. Each takes the colour the other themes keep.
- **Buttons.** `ui::flatFace` is one even colour, `strip` or `accentFill` when on, with no rim and no run of colour.
  `LitButton` uses the same face in its lamp's colour, with writing that reads on it (`inkOn`).
- **Windows.** A window's Box is the panel grey with one line and the corner 4, and so is a list that
  floats without a title (the commands, the notices). A group inside a window is an outline on the same grey, so the
  buttons in it stand out. The windows that paint their own body (Time Machine, Loudness, the
  Visualizer, the Push, the assistant, the
  guided tour) do the same. A window's title has no face
  of its own: grey writing in the first row, or set into the upper line on the window's ground (Ilja, 25 Dec 2026).
- **Menus.** A button's grey, one line, corner 3; the row under the pointer is solid accent, set in 4 points. An
  entry that switches something is a tick box. Swatches, small buttons and key names have a mark's or a control's corner.
- **Dialogs, notices, tips** follow by themselves: they are made of the same Box and the same buttons.
- **The assistant's chat.** What the person said is accent, answers a button's grey, what a tool did a well, an error
  the record red mixed into the panel.
- **The Push's focus frame** is one accent line without the wider glow behind it.
- Colours that carry a meaning stay: the Time Machine's lanes, a part's role in a chord, early and late notes, the
  loudness targets, the pictures in Settings.

## The Browser (step 4, the flat theme)

- **`ui::FaceButton`** (core/ui/face_button.h) is a button that says what kind of control it is, and draws that kind in
  the flat theme; in every other theme it is the plain button. `Tab`: no face, the open one stands in a box.
  `Choice` inside a `ChoiceBox`: one of a few, solid accent in a sunk row. `Tick`: a tick box. `Drop`: a face with an
  arrow, opens a menu. `Main`: the one thing to do, solid accent. `Key`: an ordinary button.
- **Parts** (Ilja's picks on a page of drawings, 26 Dec 2026: `PA5 HD2 GR1 RW1 TR2 SE3 TB3 SR1 PV1 DN1 IC1 CL1 PT2 CT3 HV2`;
  `devices/browse_part.*`). Every tab, in the panel and in the window, is made of parts that run from edge to edge:
  - `PartHead`: a part's heading, bold, 26 high, on a band in the theme's `strip`, with an arrow that is always there. A click folds
    the part. `ListHead` is the same with the names of a List's columns beside the arrow. The tabs and the search row have no band.
  - `drawGroupHead`: a group inside a list, 22 high: arrow, its dot, a bold name; no band.
  - `drawCount`: a number in a badge, beside headings and folders and at the right end of a filter's row.
  - `PathLine`: where you are, 24 high, between the heading and the rows; a click on a step goes back to it.
  - `BrowsePart`: a faint outline round the part under the pointer. It comes and goes with `hoverWithin`; only its four edges are drawn again.
  - Between two parts one thin line, 7 points to take it by, blue under the pointer.
- **Lists.** A row is 21 high (`kBrowseRow`), without lines or stripes. `drawBrowseRow` and `drawBrowsePlace`: the chosen one is solid
  in the accent from edge to edge; its writing is `browseInk`, what is less important `browseQuiet`. A card (`drawBrowseCard`,
  Pictures and Gallery) keeps a tint of the accent inside one accent line, so its picture shows. Trees have faint lines.
- **The folder** (Ilja, 26 Dec 2026: "So only this part solid, not the flap behind it"): the Files tab's sign, `tab.files`, is every
  folder in the Browser. Its front is filled, the flap behind it only drawn round. No other tab has a solid sign.
- **Colour tags** are boxes with one line in their own colour, filled while open; Favourites and a tag show their colour
  as the line under the tabs.
- More in devices.md, "Browser drawer". The tests run in both looks: `--theme flat` and `--theme orbit`.

## Order of the roll-out

1. The base: the theme's greys, text, accent, corners and clip title bar, thin group outlines, a band for track
   colours for themes that ask for one; in every theme the light on edges only. (built)
2. The main window: headers, devices, bar, groups. (built for the flat theme: solid panes, cards, top bar, no grain,
   window corners, track headers, clips)
3. Controls and Settings: tick boxes, choices, value bars, numbers and labels. (built, every theme)
4. Windows and menus: built ("Windows, menus, dialogs and notices" above); the Browser: built ("The Browser" above).
5. Devices and instruments. (built in the flat theme: the picture is one well from the side strip to the controls, no card
   inside the card, corners of the scale, neutral greys in the pictures; the same for the analyser)
6. Mixer and note editors, with the threads that redesign them. (note editors built, every theme; the Mixer's
   Console and Focus views, compare bar and menus built, its corners and greys in the flat theme)
7. The clean-up: literal colours into the theme, and a check in the build that refuses new ones.
   (`tools/native-app/check_colours.py`, run by native-ui.yml: `colours.txt` holds how many literal colours each file
   still has, a file may only go down. Black, white, a helper's own value and the other themes' side of `th.flat ? a : b`
   don't count; a colour that means the same everywhere gets `// colour: why` on its line. After a clean-up run it with
   `--write`)

## Code that draws its own shapes

`core/ui/theme.h` and `core/ui/flat.h` hold what such code asks for. Every other theme gets back the value the caller names.

- `cornered(rect, own)`: the rounded box with the flat scale's corner; windows take `winCorner(own)`.
- `winBody`, `winEdge`, `cardBody`, `cardEdge`: a window's or a card's ground and line.
- `wellGround(own)`: what a picture, a scale or a value stands on. `boxEdge(own)`: the thin line around a box.
- `flatPage(grey)`: a literal grey as the flat theme's own step of grey. `flatOr(&Theme::token, own)`: any other token.
- `flatRun(a, b)`: the one colour where other themes run from one into another.
