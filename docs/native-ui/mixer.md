# Fortuan Native, stage 8: the Mixer

Task NUI stage 8 (21 Dec 2026). Code `native/app/mixer/` (`mixer.h/.cpp`, `fx_table.inc`), check `fortuan_native_mixer_test`.

## What is there
- `MixerPanel`: floats over the arrangement (under the top bar and overview), full width. Open/close: top bar **Mixer**
  button or **X**. Header: Level meters, Settings, close. Its **bottom border** drags the height; every pointer move lays
  the strips out again (no rebuild), so it follows smoothly. Strips scroll sideways (wheel/trackpad); the **Master** sits
  outside the scrolling row, pinned on the right.
- `MixerStrip`: ONE view per track that paints itself and hit-tests its parts: colour band, group bridge (the group's
  colour under the members) and folder tab on group strips, name, effect slots (power dot + short name, `+ Add`), sends
  (return name, level bar, **P** = before the fader), output button, pan screen (stereo picture + pan line), fader with
  dB ticks, meter, value, M / S. Only the meter and the stereo picture are child views (`MeterView`), drawn by the
  window's one meter pass, 30 a second.
- Short Mixer: parts drop in this order as the strip gets shorter: sends, effects, output, pan screen. The **Master
  becomes one fader with its levels inside** below a body height of 200 points (Ilja's rule).
- Per-strip width: grip on the strip's right edge (56-260), double-click = the Mixer's width again; saved as `t.mxw`
  like the page. Compact ignores it. Settings pop-up: Effects, Sends, Output, Level meters view, Compact, Strip width
  (Narrow 64 / Normal 84 / Wide 120), Reset strip widths.
- Add-effect grid: tiles by category from the page's `FXCAT` + `SDL_FX` short names (+ the effects FXCAT does not list,
  in their device group); defaults from `native/model/params.json` where known. Rebuild the table with
  `python3 tools/native-app/mixer_fx_table.py`. Slot menu: turn on/off, move up/down, add after, remove.
- Output menu: default (group or Master), Master, any group or return. Send right-click: pre / post.

## Values and the engine
- While a fader, pan or send moves: `Engine::params()` = 421Thalamus' `params` command (`vol`, `pan`, `send`, master
  `gain` with the scene's -6 dB headroom), no new scene. On release the value goes into the song (`Song::setTrackNum`,
  `setSend`...). Effects, outputs, mute/solo, pre/post and a send that did not exist yet send a new scene.
- Meters: the engine's meter line gives per-track peaks, correlation and (while the Mixer is open, `Engine::scopes(true)`)
  the last 256 frames per node (`ts`); the master as id `@master`. The stereo picture uses 64 of the 256 frames.
- `native/model/scene.h` now passes a pre-fader send as `"pre":true` (alengine `sendPre`).

## Numbers (Linux, CPU raster, 1440x900, Fractals 30 tracks, Mixer 420 pt tall)
Full redraw 16-23 ms (CPU raster; GPU is far less). Playing frame median 1.1-1.3 ms, 0.4-0.9 % of the window redrawn
(meters + stereo pictures + playhead strips). Fader drag frame 1.4-2 ms. Width drag / bottom-border drag 12-16 ms
(they move every strip: a full Mixer redraw on CPU raster). Idle with the Mixer open: 0 frames.

## Part 2: cables, VCA, snapshots, routing, guard, loudness, undo
- **Undo**: every Mixer setter in Song is one step in stage 7's `fm::Store` history (`mixSet`, or `commitRoot` for
  changes over many keys such as a snapshot recall), named by `label()`; `amendNext()` merges a VCA drag or the guard's
  slow moves into the newest step. Cmd/Ctrl+Z and Shift+Cmd/Ctrl+Z, Edit menu and
  palette. The guard's own slow moves amend the last step quietly.
- **Cables**: drag from a strip's Out part onto another strip: onto a group or bus it re-routes the output, with Alt
  onto a return it makes a send. The cable is drawn over the strips while dragging.
  A click on a Ducker's cable opens the Ducker's own window (`MixerPanel::openDuck`), on every other cable the cable's small window.
- **VCA faders** (header VCA, palette "VCA faders"): `S.vca [{id,n,db,mute}]`, members carry `t.vca`. The scene
  multiplies member volume by the VCA gain; moving the VCA slider sends live params.
- **Snapshots** (header Snapshots): save/recall/update/delete, with ticks for levels, pan, mute and solo, sends,
  inserts. Same `S.snaps` format as the page.
- **A mix of its own for a section** (`song/section_mix.{h,cpp}`, `arrange/section_mixes.cpp`): `S.sections[i].mix` names a
  snapshot, `S.mixFade` is the fade in bars (0 to 1, a sixteenth when it is not there). While the playhead is in the section
  volume, pan, sends, Mute, Solo, the Master's level and the effects' switches and dials stand as the snapshot has them.
  Ways in: right-click a section, "Use this mix here"; `arr.secMix`, `arr.secMixOff`; "Use in…" in the Snapshots window.
  - Sound: `Song::autoListJson` lowers the mixes into steps of the engine's list of lanes, so playing, exports, stems and
    bounces are the same. A lane that rules wins; only a Mute of the section still silences its track. An effect that is not on
    in every mix carries `f.sx` and gets a gate in the engine (`ChainSlot::Gate`, core/graph.h; the list's knob is `@on`).
  - Read `Song::shown()` (not `value()`) for what a fader or a dial shows; the typed copy (`tracks`, `masterDb`) is the shown mix
    too. `value()` is the song's own. Write through the song's setters: `Song::putMix` puts it into the mix that shows.
  - Not in it: instruments, routing, the Master's effects, settings that are names or lists (a filter's type, an EQ's bands),
    plug-ins' dials, before / after the fader of a send, whether a pan is split (its two places are in the mix), the switches of
    devices that change notes, what the assistant writes (it changes the song's own mix). Tracks and effects added
    after the snapshot stand as in the song. The Live page plays without section mixes.
  - Test: `fortuan_native_section_mix_test` (with the engine built it also listens to exports).
- **Routing map** (header Routing): tracks left, groups and returns in the middle, Master right; lines for outputs,
  dashed for sends. Drag a track name onto a target to re-route.
- **Headroom guard** (header Guard, `mix.guardToggle`, `mix.guardReset`): when the master peak goes over -1 dB it
  turns the master down slowly (`S.hg.g`, down to -24 dB); reset puts it back in one undo step.
- **Loudness**: the Master strip shows momentary and short-term LUFS, true peak and the guard amount, from the
  engine's master meter line; correlation bar in each pan screen.

- **Touch / Latch**: Mixer faders and pan go through ArrangeScreen::touchParam (stage 7b) while recording or when the lane has
automation.

- **Pan screen picture** (Settings > Picture in the pan screen, task NPF): scrolling wave (default), scrolling stereo
  field, scrolling spectrogram, or the stereo dots. `HistoryView` (docs/native-ui/materials.md), smooth at the screen's rate.
- **Order** (task NPF): fader caps and pan lines are drawn over the levels (`paintsOverMeters`), and the Mixer covers
  the track header meters under it (`coversMeters`; those meters are not updated while covered).

## Not done (follow-ups)
Clipping map, the Mixer button screen, device pictures in the strips, the Master picture, Settings-tab rows for the
Mixer (the pop-up holds them for now), per-strip pan/fader looks (studio themes), track icons, sidechain cables.

## The web look (task WLP stream 4, 21 Dec 2026, v1.792)

Ilja (21 Dec): the native Mixer takes the web Mixer's look, simplified. Strips are dark rounded cards with the paper grain
and the track's colour along the top; the header is fold chip (groups), number in the track colour, name. The inserts are
a black well: the instrument as a chip in the track's colour (`inst.preset`, short name from `kInstShort`), effects as
dark rows with a power dot, a dashed "+ Add effect" row; every strip shows the same number of rows (`MixerPanel::wellRows`,
at most 6) so outputs, pictures and faders line up. Output = a drop-down with the target's colour dot. The picture
(stereo dots or the scrolling pictures of PR 1092) has its own black well; the pan is a small box with a white line under
the fader. The fader is a black well with the levels inside it (behind the cap, PR 1092) and a dB scale on the left; the
cap is the web's white bar with a pointer. Top-level groups get a rounded frame in their colour with the name on its top
edge, drawn by the strips area behind the strips (strips carry Yoga margins for it).

The Master is a panel: LUFS (short term) and true peak, its effects, a wider fader, then Guard (+ turn-down, reset),
Fit to headroom (registry command `mix.mfit` through `MixerPanel::runCmd`), VCA, Snapshots, Routing. The header keeps
only Level meters, settings (⚙, which also lists VCA, Snapshots, Routing, Guard, Fit) and close.

Left out as clutter: the dB number under every fader (shown beside the cap while dragging), the pan number (shown while
dragging), sends by default (Settings > Sends), the web's record dot (the song has no record arm yet), Master Mono / Dim /
L<->R / Loss and A/B (no native function behind them). Mixer/strip opts are not saved between starts.

## Floating again (task MFL, 22 Dec 2026)

Ilja (22 Dec): the Mixer floats over the arrangement again, as in the web app. MixerPanel is still a child view of
ArrangeScreen, but absolute at (fX, fY) with its own width: a rounded window with a ring shadow (stroked rings, no blur,
nothing drawn twice under the body). Its tab (MixerTab, top right, grip dots + MIXER + ⚙ + ✕) is the only place that
moves it; the right edge sizes the width, the bottom edge the height, the corner both. clampPlace() keeps the whole tab
and at least 160 points inside the arrangement screen. The Level meters button stays on the tab (Ilja: no button moves).
Place and size are kept in settings.json as "window.mixer" {x, y, w, h} (outside "mixer." so the rows' observer ignores
it), written on release (MixerPanel::onPlace) and read at start (setPlace).
Other windows get their own shared move helper (thread "Make windows movable again").

## EQ curve picture and gain reduction bars

- **EQ curve**: picture 7, id `eq` (`MixerOpts::kEq`), drawn by `MixerStrip::drawEq` with `dev::drawEqCurve`; all EQs of the channel added up.
  It is worked out once per change of the effects, never while playing (`eqDrawn` counts). The Master uses its own effects.
- **Gain reduction**: `MeterView::Reduction` (falls from the top, 24 dB high) beside the level meter of a channel with an effect that turns
  the sound down (`song::reducesGain`), and on the side rail of a folded device. The engine link reads what the effect measured
  (`Engine::watchReductions` / `reductions`) and it joins the window's one meter pass. Setting: Mixer, `mixer.showReduction`, on.
- Tests: `tests/mixer_test.cpp`, `tests/devices_test.cpp`, and `fortuan_native_play_test --reductions` for the nine effects in the real engine.

## The ⚙ menu and Settings > Mixer (22 Dec 2026)

Both are made of the same drawn controls, `mixer/mixer_look.*`: `ChannelMap` (a channel or the Master as a picture, a click on
a part shows or hides it), `LookTile` (a picture with its name: a choice, a switch with a lamp, or a tool) and the shared rows of
tiles for the level speed, the pictures and the fader designs. They read and write options by their Settings id through a
`MixBind`; the menu binds it to `MixerOpts` (`mixer/mixer_menu.cpp`), the page to the stored settings (`frame/settings_mixer.cpp`).
- The menu stays open while things are switched; the tools (VCA, Snapshots, Routing, Fit, Mono loss) close it and open.
- The level speed (`mixer.meterBallistics`) is the first thing in both. A speed tile lets a level fall once at its own speed while
  the mouse is over it; nothing else here moves. How often the levels move is no longer here: see "How often the Mixer moves".
- A new Mixer setting needs a row in the schema (search and "Reset this page" use it) and a place on the page: settings_test
  checks that every row of the "mixer" tab is on it.
- Since 23 Dec 2026 (Ilja: fewer squares in Settings) the page keeps the pictures that are to be clicked (the channel and the
  Master with their parts, the pictures above the fader, the fader designs) and shows every plain switch, choice and size as one
  line in a strip beside the channel (`addStripSection`, docs/native-ui/ui-toolkit.md, last section).
- The menu was made new on 24 Dec 2026: see "The ⚙ menu, compact" at the end.

## As wide as its channels (22 Dec 2026)

- The window is never wider than its channels and the Master (`MixerPanel::fullWidth`), so there is no empty space between
  them. It follows when tracks come or go, fold, get another width or change size (`placeAll`, `fitWidth`); with more
  channels than fit, the row scrolls. A width the user made narrower stays; dragged fully open, the saved width is 0 =
  follow the channels. The Master keeps its own width with few channels too; see "A narrow Mixer" at the end.
- `View::stilled()` runs when a view is hidden, because hiding drops its ticks and wakes. A view that remembers that it
  is ticking must forget it there, or it stands still after it is shown again (the scrolling waves after Level meters).

## Groups: box, bridge and folder tab; output volume (22 Dec 2026)

- **Look** (Ilja's picks of 16 Dec 2026, the old PRs 926 to 930): one box behind a group and its channels, a bridge over them with the
  folder and the group's name in its line, a folder tab that grows out of the group's own strip. Nothing is tinted inside the
  channels. All of it is drawn by `StripsArea::paint`, behind the strips; it costs nothing while playing. A group inside a group has its
  own tab and a thinner line. The name stays in view while a long group scrolls by.
- `MixerPanel::groupRuns()` is made with the strips: one entry per stretch of channels of a top-level group (a loose channel in between
  splits it). `groupBox(i)` is its rectangle in the strips area.
- **Width**: a channel in a group has no edge of its own (`gripRect()` is empty). The box's right edge resizes all its channels by the
  same share, folded ones too, in one undo step; a double-click brings back the normal widths. The group's own channel is thinner (84 %)
  unless it has a width of its own.
- **Speaker button** on the tab: a small panel above the Mixer with the output's name, a slider and the percent. It moves the
  device's own volume (`SoundPage::setVolume`, the same as Settings > Audio). A device with a fixed level gets Fortuan's own level instead
  (the engine's `outlevel`), and the panel says so. The song and exports never change. Fortuan's level goes back to normal with "Normal
  level" in Settings, when another device is chosen, and at the next start.
- **Track pictures:** every channel's head has its track's picture before the number, the same one as in the track list
  (`drawTrackIcon`, arrange/arrange_edit.cpp). A group has its folder on the tab and the bridge instead. A channel whose name
  has less than 56 points (`kIconMinName`) leaves the picture out.


## The Level meters view (22 Dec 2026)

Ilja: the button becomes a small drawn icon, and the view fills the window, with each channel's name and the numbers one needs.
Code: `mixer/levels.cpp` (layout, numbers, drawing) and the widths in `mixer.cpp`; the helpers shared with it are in `mixer/strip_draw.h`.
- The window keeps its size and the channels share it (`MixerPanel::levelWidth`), so all of them are in view down to 36 points each;
  more than that scroll. Widths set by hand and Compact count in the normal view only. Here the window may be made wider than its
  channels: they grow with it, so no space stays empty.
- A channel: number and name (thin channels get two rows of name under the number), the highest peak (amber near 0 dB, red over it;
  click = again, Shift = all), the bars with a dB scale, gain reduction, the average level, the volume (drag it), M, S and record.
  Channels that are not heard (muted, or another one is soloed) are dimmed. All bars have the same top and bottom, the Master's too.
- The Master: LUFS now, of the whole song, range, true peak, distance to the loudness target (click = another target), left/right match.
- Average = the RMS 421Thalamus measures (`Meter::rms`), smoothed over 0.8 s; it stays after a stop, as the peaks and the song's LUFS do.
- Cost: bars go through the one meter pass; the numbers change at most four times a second and redraw their own boxes only.
- Sends, effects, faders, pan and a return's Throw button are in the normal view.

## Where the ⚙ menu stands (23 Dec 2026)

Ilja: the settings stand next to the Mixer when there is room, so everything one changes is seen on it.
- `MixerMenu::settle` tries three shapes of the same parts on each side of the Mixer and takes the first that covers none of it:
  `Wide` and `Tall` (narrower) right or left, then `Wide` and `Low` (long) under or over it. It may cover the
  devices and the transport bar. With no room anywhere it stands where it covers the least of the Mixer.
- A choice that makes the Mixer bigger moves the menu out of its way (`stepAside`): to another side, or in another shape on the next
  frame. Otherwise it stays where it is, under the pointer.
- Beside the Mixer it stays open while one works on the Mixer: the first press moves a fader. Its X, Escape, the gear and closing the
  Mixer close it. Where it covers some of the Mixer, a press outside closes it (`Window::standLayer`).
- `MixerPanel::settingsFollow()` runs after a change of an option, place or size; the menu follows on the next frame, once nothing is
  being dragged. Dragged by hand it stays where it was put.
- `MixerPanel::floatRect()` is the Mixer's place right after a change, before the next layout.
- A new part goes into `build()`, which makes all three shapes.

## How often the Mixer moves (23 Dec 2026)

Ilja: "the way the mixer updates, it should probably be at maximum frame rate, unless you want it lower ... a different menu where
you can pick 120 or 60 or 30 ... and it should be more hidden."
- `ui::MixerRate::hz` (core/ui/materials.h): 0 = with every frame the screen shows (the window's frame limit still applies), else
  times a second. One drop-down, Settings > Performance > Drawing > "Mixer levels and pictures" (`performance.mixerRate`: As fast
  as the screen, 120, 60, 30). The 10 to 60 slider `performance.meterRate` and the "Updates" slider of the ⚙ menu are gone; a value
  stored for the old row is not read. Lightest look: 15 a second; resting in the back: 8.
- It governs the Mixer's own views only: the strips' meters, gain reduction bars and stereo dots (`MeterView::mixer`), the
  scrolling pictures (`HistoryView::mixer`) and `PicView`. Every other meter keeps 30 a second on the window's beat
  (`MeterView::rate`, docs/perf/cpu-rules.md), so the arrangement costs what it did.
- The sound engine measures 60 times a second (meters.inc, 16.667 ms), so there are at most 60 new levels a second. Between two of
  them a level falls and a peak line sinks by the time that passed (`fall / per` in `MeterView::take`), scrolling pictures scroll and
  the moving pictures move on, in every frame. With "Fast" level speed a level has nothing to fall by: it then changes 60 times a second.
- The peak line (26 Dec 2026): it stands `kPeakHold` seconds, then comes down by itself; `take` books its own wake for that, because no
  more levels come once the sound has stopped (it used to stay for good). The pass rounds a line's thickness, and the width of a
  pair's two bars, as a size and not by its two edges, so equal things are equal at every screen size (`MeterView::quads`, `lines`).
  A track level the Mixer or the song overview covers catches up when it shows again (`ArrHeaders::metersBehind`).
- The Mixer's meters use an interval (that long after they last moved), not the 30/s grid: a grid as fast as the screen misses a
  frame whenever a frame's time falls just short of a grid line. Up to 60 a second they still wait for the window's beat.
- Tests: mixer_test "how often the levels move" (frames in which a falling level moved on a 120 Hz screen, at each rate, and the
  same fall at every rate), settings_test (the row sets `MixerRate::hz`, Lightest and the back cap it).

## The Console (24 Dec 2026, Mixer redesign part 1)

Ilja's picks of 23 Dec 2026 (design base M3; hand-over in the project's mixer-redesign folder): "Let's have the names on the top.
And let's have the columns. For the effect tiles, we'll have tiles." "I like column the most ... but I like the numbers to be on the
bottom." "make sure the buttons that are part of the light engine don't have too much glow. And stay the same size when you turn
them on and off." Selected channel: "like K3, the dark chip, but without the black, so just like a different color that's like a
bit darker." This is the look of the Mixer's channels now; the Level meters view keeps its own look. Code: `mixer/console.cpp`
(`placeConsole`, `paintConsole`, `paintConsoleOver`, `paintKey`), colours and sizes in `mixer/strip_draw.h`.

- **One slate ground**, no card per channel. A channel reads from the top: its **key** (the name on the channel's solid colour, 20
  points; the track's number left, the picture of the track only where the whole name still fits), picture, effect **tiles** (a
  small sign of the kind of effect and the short name; an off effect is the label grey, its dot dark), sends, output, pan screen, the highest peak as a
  number, the **level column**, the volume number under it, then M, S and record as flat buttons.
- **Level column** (`MeterView::Column`, core/ui/materials.*): the peak in a light tone of the channel's colour, the average solid
  in front of it (about 0.3 s), a held peak tick, and a thin line beside it for the range of the last seconds. The part over 0 dB
  is white, its tick red. The fader's cap is **a plain line across the column** (in the accent while the channel is selected), so the
  column is the fader's groove: the level is drawn on the fader's own scale (`faderPos`, 0 dB at 0.707 of the height), so a level
  that reaches the line of 0 dB is at 0 dB. No mark of the other mix on the fader.
- Fader designs (⚙ menu, `mixer.fader`): 24. **Column** (7, the standard), **Twin column** (23: two slim columns, left and
  right) and **Colour bars** (24: the earlier flat bars with the bar-and-pointer cap) are drawn by the Console itself
  (`ownFaderLook`, `columnSize`); the others keep their groove, levels and cap from `fader_looks.cpp` in the same place.
- **The orange bar** (what the channel's compressors, gates and limiters take away) stands right of the column, from the top.
- **Selected**: the number moves onto a chip in a darker shade of the channel's colour (66 % colour, 34 % black), the key stays
  solid and keeps its size, no outline. The channel stands on an even ground of its own from top to bottom (a good half step of grey in
  the flat look, 8 % of its colour in the other themes; it was a gradient until 24 December), and a 2 point line in the accent
  under the buttons, without glow.
- **Selecting** (Ilja: "you should only be able to select multiple channels with Shift. Otherwise, it just goes from one channel
  to the other. And you select the same channel as it's on the track."): a click on a key selects that channel alone, Shift adds or
  removes one, a click on the only selected key clears the selection (`ArrangeScreen::selectNoTrack`). The Mixer's selection is
  the arrangement's track selection (`selTrack`, `trackSel`), both ways. Ctrl or Cmd does not add in the Mixer.
- **Linked faders**: with two or more channels selected, dragging one fader (or its wheel or double-click) moves the others by the
  same dB, in one undo step (`MixerPanel::linkStart`, `linkMove`). The pill's left side then says "N linked".
  Pans and sends of the selected channels go along too, by the same way. Mute, Solo and record held and moved on over other channels
  switch them as well, and Alt-click on Solo leaves only that channel soloed: arrangement.md, "Many tracks at once".
- **Groups** are thin outlines in the group's colour with the name set into the line (`StripsArea::paint`, `groupBox`); members
  stand without a gap, a hairline between them (`setGaps`). The Master has its own outline (`paintMasterBox`).
- **Master**: the loudness as a big number with its bar, the highest peak, then (as the ⚙ menu has them on) the headroom guard's
  turn-down (a click puts it back), true peak, target and stereo rows; tiles, column, and Mono, Dim and L/R as lit buttons. Headroom
  guard, Fit, VCA, snapshots, routing, mono loss and copy A/B are in the ⚙ menu only.
- **Lit buttons** in the Mixer (M, S, record, Mono, Dim, L/R, A and B on the pill) get half the app's glow
  (`Lit::halo(area, 0.5)`) and the same rectangle on and off; `Lit::stale` stays 0.
- **The title** (`WinTab`, set into the window's upper line since 25 Dec 2026): "Picture <name>" with a small arrow opens the picture menu for all channels, then Level meters, Cables,
  Output volume, A and B (lamp tools: `TabTool::lamp`), ⚙ and X. The arrow is drawn as a path (`TabTool::arrow`), not from a font.
  The Mixer's title never hides (`WinTab::stays`), because it shows states (A/B, linked, picture). The views switch (Console, Focus, Stage)
  stands beside the name, see "The Focus view"; the compare arrow, Ref and the history are described with part 3.
- **A part redrawn equals a full redraw**: a key's round corners are straight pieces (`strip::roundBox`), because Skia draws the
  curve of a round rect that a redraw cuts through a little differently (the lit A on the pill shines on the Master's key, so such
  a redraw happens). The Master's loudness block is drawn from the values as shown, to one decimal, and redrawn only when one
  changes. The Master's ground is painted once more as a plain box, as the row paints its own.
- Defaults: the peak number and the volume number are on (`mixer.showPeak`, `mixer.showValue`).
- Cost (CPU raster, 1440x900, Fractals 30 tracks, before and after): full redraw 31.4 and 27.0 ms, a playing frame (median) 4.8
  and 3.6 ms, a frame of a fader drag 4.5 and 3.3 ms. One `MeterView` per channel as before, no new timers; the Master's loudness
  block redraws only when a shown tenth changes.
- Tests: mixer_test (selecting rules, linked faders in one undo, the column's average and range, 24 designs, the guard's read-out),
  light_test (Mono, Dim, L/R, A and B light up, keep their size).

## Over everything except Settings (24 Dec 2026)

Ilja (24 Dec): "Make sure the mixer stays on top and doesn't go behind the devices or anything. It does need to stay behind
settings, but the mixer goes over everything." The Mixer was a child of ArrangeScreen, and the devices (DevicesDock), the
transport bar's holder, the bar's second row and the Map's handle are later children of the window's root, so they were
drawn over it.

- MixerPanel is now the child of `OverFrame` (core/app_core.cpp), the root's LAST view: as large as the window, takes no
  pointer itself, reports what the Mixer covers (`covers`), hidden while the arrangement is hidden. The second row and the
  Map's handle join the root at the first layout, so `onLaidOut` puts OverFrame last again. A key the Mixer does not use goes
  on to the arrangement (`OverFrame::keys`).
- The Mixer's coordinates are unchanged (points of the arrangement screen, which starts at the window's upper left corner).
- `MixerPanel::room()` is what it may fill: the screen and what the devices cover below it, down to the transport bar. So
  opening the devices neither moves the Mixer nor makes it shorter (before, it was fitted back above them).
- The Mixer among the floating windows (`Window::over`, core/ui/view.h, set to OverFrame by AppCore). Ilja: "Unless you have
  a VST window, when you grab it, you can put it over the mixer." So the one touched last is in front:
  - When the Mixer opens, or is pressed, every floating window (plug-in windows, Loudness once pinned, Chord Match, Push,
    assistant, analysers, floating devices) goes behind it (`raiseOver`). They stay open and keep their order.
  - A window that is pressed, opened or asked for again comes in front of it (`raiseLayer`, `openLayer`, `bringBack`).
  - Never behind: menus, pop-ups that a press outside closes, dialogs, notices, and layers with `View::onTop` (Settings also
    when it was moved aside, the Mixer's own ⚙ menu, the lesson card, the MIDI learn outlines).
  - How: `Layer::behind`; those layers are always the first ones in the list and are painted between the rest of the tree and
    the Mixer (`paintAll`), hit-tested in the same order. With none behind, painting is what it was. Keys and Escape pass a
    window that is behind. What changes in a window where the Mixer hides it paints nothing.
  - Plug-ins' own system windows: the Mixer's shape is cut out of one that is behind it (`AppCore::plugCovered`), and a
    click on the rest of it goes to the app and brings it in front.
  - A command that closes its window when run again (Time Machine, Loudness, Feel, Chance, Slide) first brings it in front if
    it stands behind the Mixer. A new such window should ask `bringBack` too.
- The note window (PR 1328: a child of the root, `Window::sheet`) stands under the Mixer.
- Tests: mixer_test "with the devices open the Mixer keeps its height and stands over them", the pointer is on the Mixer
  there, its ground is what shows, a part drawn again is the same, it stands over the transport bar, back at its size.

## The Add effect window in the tiles' look (24 Dec 2026)

Ilja (24 Dec): "they should look exactly like how they would look on the mixer, at the same size and the same visuals. And
I will also save some space". An entry is a channel's effect tile: `strip::fxTile` (console.cpp) draws both, 80 x 16 (the
tile of a channel at the standard width), power dot, short name, the small picture of its kind; lighter under the pointer.
The full name is the tile's tip. Ground: the Console's slate. The kind's name stands left of its tiles, six tiles in a row,
kinds and order as before (`fxCategories`). 622 x 367 points with all kinds (it was 560 x 880). Plug-ins: the same button,
in the last line.
## The pictures (24 Dec 2026, Mixer redesign part 2)

Ilja's picks of 23 Dec 2026: nine pictures in two halves, eight stereo pictures with Cross as the standard, a finer spectrogram.
The Fun pictures, Level meters as a picture and the scrolling stereo field are gone.

- **The nine** (`MixerOpts::Pic`, order `kPicOrder`). Tell you something: **Tone** (three outlined bands: how loud the low, the
  middle and the high part are), **Clash** (Tone plus the channel that sits in the same place: its bands as dashed lines, red
  hatching and the channel's number where both are strong), **Punch** (the body from the left, the hit on top of it, the gap in
  dB), **Ride** (the level of the last 8 seconds against a band of 3 dB to each side of its average; red where it leaves it).
  Show the sound: **Wave**, **Spectrum** (one curve), **Spectrogram**, **EQ curve**, **Stereoscope**.
  Tone, Clash, Punch, Ride, Spectrum and the Stereoscope are a `PicView` (`mixer/pic_view.*`); Wave and Spectrogram a
  `HistoryView`; the EQ curve is drawn by the strip. Without a colour scheme a picture has the channel's colour (the Wave too:
  its heat colours are the scheme "Temperature heat map" under Colours), the stereoscope is blue with red for out of phase.
- **Numbers kept.** `mixer.picture` stays the picture's number + 1 and a song's own picture its old id. 2, 4 and 6 (stereo field,
  level meters, fun) are gone: `MixerOpts::picLive` gives what stands in their place (the stereoscope, the Wave, the Wave); a
  song's `field` is the stereoscope, `meter` and `fun` follow the Mixer again (`MixerPanel::picOf`).
- **What is measured**, all from the 256 frames (5.3 ms) each meter line carries, in `core/ui/pic_colors.*`: `picTone` (one
  256-point transform: up to about 470 Hz is low, to 3.8 kHz middle, above high), `picFine` (the spectrogram), `picStereoBands`
  (By pitch). Punch and Ride use the meter's peak and average: Punch's body is the average calmed to about half a second, its
  hit the highest peak held half a second; Ride takes one point every 0.2 s. No engine change, no new threads or timers.
- **Clash** (`MixerPanel::clashStep`): only while a channel shows Clash (`clashLive`), every channel keeps its three bands
  calmed to about a second (`MixerStrip::meter`). Four times a second each Clash picture gets the channel (no group, no return,
  not the Master, audible, not its own member) whose strongest shared band is highest. They fight when both are above about
  -30 dB there and within about 12 dB of each other; a rival is kept a little longer than it is taken, so it does not flicker.
  Clash marks on every picture are part 3.
- **Spectrogram** (`HistoryView`, kind Spectrum; the Map's is the same view): 64 pitches from 120 Hz to 21 kHz instead of 8
  bands, read from the 256 frames padded to 1024 points, each column one strip of triangles with a colour per corner (smooth
  from row to row), a column blended with the one before. The limit is the look's length: 5.3 ms holds one cycle of 190 Hz, so
  pitches are told apart from about 400 Hz up and everything below is one soft band at the bottom. More would need a longer
  look from the engine (its spectrum taps are for 8 channels at a time).
- **Stereo pictures** (`PicView::Scope`, setting `mixer.stereoPicture`, standard `cross`): Dots, Outline, Rays, Cross, Bar,
  Curve, Over time, By pitch. Small in every pan screen, large as the Stereoscope picture. In the pan screen Dots and Cross are
  dots in the Mixer's one meter pass (`MeterView::Scope`: `folded` = Dots, `marksPhase` = Cross, 32 dots of a look, the strip
  draws the ground with `PicView::drawGround`, kept as one picture per size); the six others are a small `PicView`
  (`MixerStrip::panPic`). Cross: across is (right - left) / 2, up is (left + right) / 2, so a dot never leaves the diamond; red
  dots have more difference than middle. Outline, Rays, Curve and Over time are drawn from 45 places from far left (out of
  phase) over left, the middle and right to far right.
- **The pan under the large stereoscope** is a plain line, 13 points high (`MixerStrip::panPlain`). Otherwise the pan's mark is
  short and stands at the screen's foot, so it does not hide the Cross's upright line.
- **The picture menu** (`mixer/pic_menu.cpp`, `MixerPanel::openPictures`): two halves, "Tells you something" and "Shows the
  sound", each entry a small picture, its name and one line; under them "Colours and look" and "Stereo picture: <kind>" as
  drop-downs (`picLookItems`, `scopeItems`, each kind with its small picture). From the pill's Picture button it sets every
  channel (with Off), from a right-click on one channel's picture that channel's own (with "Like the Mixer").
  `picItems` is the same as a plain list. The ⚙ menu has the pictures and the stereo pictures behind a drop-down arrow each;
  Settings > Mixer has two rows of picture tiles, and "Stereo picture" as a drop-down line under Channels, each kind with
  its small picture in the list (`frame/settings.cpp` `openChoices`, `settings_visual.cpp` `pictogram`).
- **Coming to rest**: a picture moves only while there is sound and until it has fallen (`PicView::tick`), as often as the
  Mixer's levels (`MixerRate`), and asks for a redraw only when a shown step changed (`follow`). When the sound last came is
  counted on the tick's clock, so a first look after the app rested is not lost.
- Cost (CPU raster, 1440x900, the Fractals test song, while playing, the whole window a frame): between 10.8 and 12.2 ms with
  each of the nine pictures, against 11.6 ms with the pan screens off. The pan screens: Dots and Cross about 12 ms (they are
  in the meter pass), the six other kinds 12.3 to 13.4 ms, By pitch 13 to 17 ms over three runs (it is the dearest: two
  transforms and a filled shape for every channel). Two runs of the same thing differ by about 1 ms. Full redraw 25 ms, a playing frame (median) 3.0 ms, a frame of a
  fader drag 3.3 ms (part 1 wrote 27.0, 3.6 and 3.3; not measured side by side on one machine).
- Tests: mixer_test (each picture moves and rests, the measurements on sounds with a known answer, Clash finds the two channels
  with the same sound, 64 spectrogram rows, the eight kinds large at three widths and small in the pan, the pan as a plain line,
  the menu's two halves, settings both ways, pictures that are gone).


## Compare, Ref, history, notes, Clash marks (24 Dec 2026, Mixer redesign part 3)

Ilja's picks of 23 Dec 2026 (rounds 4 to 6). Code: `mixer/compare.cpp`; the pill's buttons in `MixerPanel`'s constructor.

- **The pill's end**, between the gear and the X: **A** and **B** (lit buttons that keep their size), a **square arrow** that
  opens the compare bar (`TabTool::square`, down while closed, up while open, same size), and **Ref**. Left of the gear, after
  Picture: the **history** button. `WinTab::addEndTool` puts a tool into the end pill.
- **Two mixes.** A mix is volume, pan, mute, solo and the Master's level (`mixCapture`). They live in the song as
  `mxab {cur, other, names}`: which one is on, the settings of the other, and their names. A switch is one undo step
  (`Song::recallMix` takes the `mxab` key along). The first switch to B starts B as a copy of A.
- **The compare bar** (`CompareBar`, 30 points, takes 36 from the channels) reads, left to right: how many channels differ
  between A and B (the Master counts as one), the two mixes with their names and their loudness, Copy A to B (or B to A),
  Match loudness, Blind test, Switch on the bar, Keep as a version. A click on a mix switches to it, a double-click or a
  right-click names it. In a narrow Mixer the texts get shorter in four steps (`CompareBar::lay`).
- **Loudness of a mix**: the mean of the Master's short-term LUFS while that mix plays, over about the last ten seconds,
  starting 3.2 s after a switch (the short-term window must hold only that mix). Kept per session, not in the song.
- **Match loudness** (on to begin with): the louder mix plays quieter by the difference, at most 12 dB. The turn-down is
  the engine's listening stage (`{"cmd":"listen",...,"trim":dB}`, `native/engine/mix/np_listen.h`, sent by
  `AppCore::sendListen` from `MixerPanel::matchDb`): behind the Master's effects and behind the meters. So the mix sounds
  the same only quieter, the measuring never sees its own turn-down, and the song, exports and bounces are untouched. It is
  released while the reference sounds and when the Mixer closes. With Settings > Audio > Bit perfect nothing may stand
  behind the Master, so nothing is turned down (`matchCan`).
- **Blind test**: A and B become 1 and 2 in an order drawn by chance, the channels are covered (`BlindCover`), the bar and
  the ⚙ menu stop saying which mix is on, and the notices too. Switching it off (or closing the bar, or the Mixer) says
  which was which.
  Nothing outside the Mixer may tell them apart either (found by hand in 1.845: the track headers showed the volumes):
  while it runs, `ui::mixHidden()` (`mixer/blind.h`, one flag for the window, set in `setBlind`) makes the track headers
  (`ArrHeaders::paint`) and the strip beside the devices (`dev::TrackStrip::paint`, told by `MixerPanel::onBlind`) draw a
  cover with only the track's name, hides their meters, takes no presses there, and the arrangement, the clip tabs and
  the song overview draw the clips of muted tracks like the others. The tips of 1 and 2 stop naming a mix, and the tip of
  Match loudness stops saying that the mix that is on is the louder one. Not covered: the Map, the Track controls
  window, a Push's display, and the Master's level and loudness in the transport bar (Match loudness turns down behind
  the meters, so they still show the louder mix as louder). A new thing that shows volume, pan, mute or solo outside the
  Mixer must ask `mixHidden()`; mixer_test compares the window's pixels outside the Mixer across a switch.
- **Switch on the bar**: while the song plays, a switch waits for the next bar line (`Song::sigs.barEnd`); the waiting
  mix has a dashed outline. The mix that is on is solid in the accent, the three settings are tick boxes. It also comes when the song stops or jumps back. A click on the mix that is on calls it off.
- **Keep as a version** asks for a name and adds the mix that is on to the snapshots (`S.snaps`, ⚙ menu, Snapshots).
- **Ref** runs the command `ref.flip` (the reference song in place of the mix, `rest/references.cpp`); a right-click opens
  the reference songs (`ref.panel`). While the reference sounds (`ArrangeScreen::refIsOn`) the channels are dimmed and the
  Master's key reads "Ref · name" (`MixerPanel::refName`), because only the Master carries what you hear.
  The reference is brought to the mix's loudness, which is measured by rendering the mix once the song stands still.
  Pressed while the song plays before that, it is matched to the mix as it sounds (`Run::live` in `references.cpp`: the
  Mixer's measure of the mix that is on, `mixLufs`, else the Master's short-term loudness, else its momentary one, not
  within 3.2 s after a reference sounded); the stopped measurement replaces it. Only with neither is -14 LUFS assumed (in 1.845 it always was:
  a mix at -31 LUFS got a reference 17 dB too loud).
- **The Mixer's own history** (`MixerPanel::history`, the pill's clock button): a list of the Mixer's moves, newest first,
  each as a line that says what moved ("Kick -1.9 → -2.9 dB", "Bass muted", "3 faders together +1.5 dB", "Mix B on"). It
  follows volume, pan, mute, solo, sends, send before/after the fader and effects on/off, not effect settings. The same
  control moved again within a second stays one line; back where it was leaves no line. A click on a line puts the Mixer
  back as it stood then, as one undo step, and keeps the later lines (they are pale). The arrangement's undo and redo walk
  the same lines (`noteStep(nullptr, true)` looks for a state it knows). 80 lines, this session only, a new song starts anew.
  The first state is taken when the Mixer opens and before a switch, and a switch is a line even while the two mixes are
  still equal (B right after a song is opened: in 1.845 that switch left no line).
- The x on the pill closes the Mixer through `ArrangeScreen::toggleMixer`, like the Mixer button in the transport bar,
  so that button goes out.
- The loudness of the mix that is not on belongs to what that mix holds (`MixerPanel::mixHeardLook`): Copy takes the
  loudness of the mix that is on along, an undo of the copy gives the other mix its own loudness back (or none), a redo
  the copied one, and another song starts with none. In 1.846 the numbers stayed as they were through undo and a new song.
- After a switch of the mix or a click on a history line, `MixerPanel::onRecall` has AppCore give the devices the song's
  tracks again: the strip beside the devices kept showing the mix from before. Still open (read in the code, not tried):
  a fader, mute or solo moved in the Mixer or in a track header reaches that strip only with the next change of the song,
  because `ArrangeScreen::soundChanged` and `toggleTrack` do not call `onSongChanged`.
- **Notes on channels**: Settings > Mixer > Notes (`mixer.notes`, off to begin with) gives every channel a line under its
  name. A click writes the note (`MixerPanel::editNote`, `Song::setNote`, track key `note`, saved with the song).
- **Clash marks** (`mixer.clashMarks`, on to begin with; the switch is under the left half of the picture menu, in the ⚙
  menu's channel map and in Settings > Mixer): on every picture but Clash itself, the number of the channel that fights this
  one for the same part of the sound, in red at the picture's upper right. The marks need the same measuring as the Clash
  picture, so `clashLive` is on while they are (`MixerPanel::clashMarked`): three bands per sounding channel four times a second.
- Tests: `tests/mixer_compare_checks.h` (run by mixer_test): the pill, the bar and its parts, A/B in the song with undo, save
  and reopen, names, Match loudness with a fed Master meter, Switch on the bar, Blind test, Keep as a version, Ref, the
  history with its window, notes, the marks and their switch. The engine's trim: `tools/native-lab/np_listen_check.py`.

## An opened channel (24 Dec 2026, Mixer redesign part 3)

A click on a section of a channel opens that channel: it stands 134 points wide (`MixerPanel::handWidth`) and shows that
section's larger controls. One channel at a time with one section (`MixerPanel::openSection(track, sec, fx)`,
`openTrack`, `openSec`); the same click again closes it. The channel is selected like any other. Code: `mixer/open_strip.cpp`.

- **Picture** (a click on it): the picture 108 points high.
- **Effects** (a click on an effect's tile): every effect as a block with its name, its on/off dot in front, and dials for
  its first three settings (`song::knobsOf`), as many blocks with dials as the height holds, the clicked one first. No effect
  is left out: when the names alone are higher than the box can be, they scroll inside it with the wheel (a thin mark at the
  right edge shows where; "+ effect" stays at the foot, the clicked effect is brought into view; `MixerStrip::scrollOpen`,
  `MixerPanel::openScroll`). A channel opened at another section has a tile for each effect while there is room, and
  "+N more" only below that. A dial
  is 26 points; dragging it turns the knob (`ArrangeScreen::turnKnob`, one undo step for a turn). The name is dragged like a
  tile (reorder, to another channel, Alt copies); a right-click opens the effect's menu. "+ effect" adds one. A double-click
  on a tile still goes to the device: its second click means the tile clicked first, wherever the channels moved to.
- **Sends** (a click on a send's name): each send with a dial, its amount and Before / After the fader; "+ send to a new
  return". A click on a send's name used to set it to 0; that is gone.
- **Level** (a click on the dB numbers beside the fader): Peak, Average, Range and, with a compressor on the channel, Comp
  as numbers beside the level (also shown with the other sections), and finer dB ticks. The level keeps its width.
- Opening is done after the click (`openLater`, in `wake`), because the widths change under the pointer. The Level meters
  view opens nothing.

Cost of part 3 (mixer_test, 1440 x 900, CPU raster, Linux container, two runs side by side on the same machine, the bar
closed and no channel opened, as the Mixer stands most of the time): a frame while the song plays 6.09 ms with the Clash
marks and 6.11 ms without, a fader drag frame 6.35 and 6.38 ms, a full redraw 42.3 and 42.1 ms. So the marks cost nothing
that can be measured; the notes, the history and the compare bar draw only when they change. Not measured against a build
of part 2 on the same machine (part 2's own numbers, 3.0 / 3.3 / 25 ms, come from another one).

A and B in the window's title are plain filled squares while on (since 25 Dec 2026): they shine on nothing, so only they are
drawn again when they change.

## Live effect signs (24 Dec 2026, Mixer redesign part 4)

A channel shows its effects at work. Ilja's wish of 24 Dec: nothing that shows live today may be lost, and a compressor in
the Mixer shows that it compresses. The design (round 6, "likes all seven") gives every effect tile a small bar.

- **The bar**: 2 points high along the lower edge of an effect's tile, between the round corners; in an opened channel
  under the effect's name. Its length says how much the effect does right now, its colour what it does
  (`song::Sign`, `strip::signColor`):
  - orange, the sound is turned down: Compressor, Limiter, Gate, Ducker, Glue Compressor, Drum Bus, OTT, Multiband Dynamics,
    De-Esser, Sidechain, Volume Shaper, LFO Shaper on the volume, Step FX with a Gate step, Resonance Suppressor. Full at
    24 dB (a square root scale, so 6 dB is half a bar).
  - blue, the sound is shaped or sound is added: a Pro EQ with a band that reacts (full when a band moves 12 dB), the delays
    (Echo delay, Timeless delay, Bounce Delay, Vector Delay, Echo Tape) and the reverbs (Space reverb, Hall, Convolution
    Reverb, Clouds, Blur):
    how loud is what they add, from -54 dB to -6 dB. Also the Multi Shaper, an LFO Shaper on the filter or the pan and a Step
    FX without a Gate step: how far the curve is from rest, or how much of the step is heard (full = all the way). None of
    them turns the sound down; `song::signType` reads an effect's settings and says which of the two it is.
  - yellow, drive: Drive and Saturate, how hard the sound goes into the curve, times Mix.
  - red: the Clipper, how much it cuts off; full at 12 dB.
  - A Pro EQ that stands still, an effect that is off and every effect that always does the same (Utility, Chorus, a filter)
    have no bar: a bar that never moves would say nothing.
- **The Master's Clipper** also lies over the Master's level: a line where the Clipper's ceiling comes out on the level
  (through the Master's own fader) and a red wash above it, both as strong as the Clipper cuts (`MeterView::Cut`).
- **A Pro EQ with a band that reacts** draws its real curve on its tile instead of the kind's picture, with the bands where
  they stand right now (`MixerStrip::drawLiveEq`, straight pieces), and the EQ curve picture above the channel follows
  too. Both are drawn again only when a band has moved by half a dB.
- **Off switch**: Live effect signs in the small channel of Settings > Mixer and of the ⚙ menu (`mixer.effectSigns`, on). The bar beside the level
  (`mixer.showReduction`) is its own thing and stays.

How it runs:

- The engine's display reports carry it (`Processor::drRead`, collected by `drCollect`, sent on the meters' clock only
  when a window of 512 frames has passed). New reports: Clipper (dB cut), Drive and Saturate (peak into the curve, mix),
  Sidechain and Volume Shaper (lowest gain), Resonance Suppressor (dB down), LFO Shaper and Step FX (lowest gain, and how far
  they move the sound), Multi Shaper (how far its curves are from rest). The delays and reverbs need none of their own:
  the chain measures what comes out minus what went in (`ChainSlot::wetMeasure` in `engine/core/graph.h`), with the input
  delayed for a device that hands its sound on late. None of this touches the sound; `play_test --reductions` reads every
  one of them from the real engine, loud and faint.
- `ArrangeScreen::signWatch` keeps the list of effects that show a sign (the engine's watch list), `takeReductions`
  takes the values on the meters' clock and lets them fall like the reduction bars, `MixerPanel::reductionsIn` hands them
  to the channels (`MixerStrip::signsIn`).
- Each bar is a `MeterView::Sign`, drawn by the window's one meter pass as one rectangle; a channel keeps as many as it
  ever needed and hides the spare ones (`placeSigns`). No timer, no thread, nothing of its own.
- A bar that moves asks for a redraw of its two rows. `paintConsole` sees a redraw that reaches the effect tiles only and
  draws only them (`paintTiles`), and a tile outside the redraw is skipped.
- Cost (mixer_test, 1440 x 900, CPU raster, Linux container, Fractals with 16 signs in view, eight runs side by side with
  `--signs 0` and `--signs 1`): a second of playing takes about 380 ms of drawing without the signs and about 395 ms with
  them, so about 0.2 ms a frame. Nothing while the song stands still (the test counts 0 frames), nothing when switched off.

The device rail's reduction meter (devices/panel.cpp) now also shows for Sidechain, Volume Shaper and Resonance
Suppressor, since they report how far they turn the sound down.

Not done: a sign on effects inside a plug-in (a plug-in does not say what it does), and a sign on the Level meters view,
which shows no effects.

## The ⚙ menu, compact (24 Dec 2026, Mixer redesign part 5)

Ilja's words for it: compact, the channel with all its parts to click stays at the left, the fader designs behind a
drop-down that shows them all as pictures, the stereo pictures behind a drop-down arrow, the channel presets a bit hidden.
Nothing that could be set in the old menu is gone.

- **At the left the small channel** (`ChannelMap`, also in Settings > Mixer), drawn as the Mixer shows it now: its picture,
  its stereo picture, its fader design, the look of its effect tiles, the name on top or at the foot. From each part a dot
  and a line lead to a tick box (`drawTick`, the one of a `Toggle`), right before the part's name. A part that is off is a
  dashed place with a faint picture. Fifteen parts: channel number, notes, picture, clash marks, effects, live effect signs,
  sends, output, pan and stereo picture, highest peak, dB scale, gain reduction, volume number, mute / solo / record, cables.
  Picture is no setting of its own (`pic.on`): off is `mixer.picture` 0, on brings the last picture back.
- **At the right what is chosen now** (`LookDrop`): Fader and level, Stereo picture, Picture over the effects. A click opens
  the choices inside the menu as pictures, one drop-down at a time; a second click closes them. It stays open while one
  tries several.
- **Names** (`mixer.names`, `MixerOpts::nameLow`): On top or At the bottom. At the bottom the name key is the last thing of a
  channel, under M / S / record; the note's line and the group's band stand over it, a group's own name stays on its outline (`placeConsole`). The Level meters view keeps its names on top.
- **Effect tiles** (`mixer.tileLook`, `strip::TileLook`): Tiles (as before), Well (one well with thin lines), Edge (a coloured
  left edge says on or off), Picture (the small picture in front, in the channel's colour), Line (a line from the instrument
  with a dot for every effect; the line is one even colour). `strip::fxTile`, `instTile` and `tileGround` draw all five for the channels, the Add effect
  window and the small channel; `tilePicture` and `tileSign` say where the live curve and the live sign stand in each.
- **More**: Level speed (with Hold peaks and Big meters), Strip width (with Compact and Reset widths), Listen (Mono, Dim,
  Swap L/R), Tools (Mix A / B and copy, Headroom guard, Fit to headroom, VCA, Snapshots, Routing, Mono loss), Channel
  presets, All settings.
- **Channel presets** (`core/track_presets.*`): a channel's effects, sends, pan and the modulators that move its effects, as a
  small .421 in the user's library (`Channels`, see devices.md), so impulse responses and the like travel along. The volume, instrument, clips
  and output stay out of it. A click puts one on the selected channel, or on all selected ones: their effects are
  replaced, the sends go to the returns of the same name, one undo step (`applyChannel`). Also in a channel's right-click
  menu and as the command `mixer.channelPresets`. The Master has none.
- **Shapes**: `Wide`, `Tall` and `Low`; in `Low` the open drop-down has a column of its own at the right (the faders when
  none was opened), so a menu under the Mixer never gets higher. A drop-down that opens lets the menu grow where it stands;
  when it would cover more of the Mixer it goes to another side or shape (`grown`).
- Nothing in it moves by itself and nothing has a timer; the list of presets is read from the folder only while it is open.
- Tests: mixer_test (every part, every drop-down, names and tile looks both ways, where it stands), settings_test (the page,
  channel presets with sends, ids, modulators and undo).

## The calmer Mixer (25 Dec 2026)

Ilja: "make it less busy ... keep all the functionality". The picks came from a page with a working drawing; where this section
and an older one differ, this one counts.

- **Channels**: the instrument is a tile like the effects with a small square of the channel's colour. Faint lines between
  channels, and two faint greys behind the effects and behind the level (`fxBlock`, `levelBlock`, `channelLine`). Groups are thin
  outlines without a name on them. New channels are 88 points wide. The names of the parts stand sideways once, at the left
  (`PartNames`), not on every channel.
- **M, S, record, Mono, Dim, L/R** (`calmBtn`): plain grey without an outline, lighter on a selected channel. Rule (Ilja): their
  shape must always show, whatever stands behind them.
- **Fader**: Column with an arrow at its left. In the settings and the ⚙ menu first: Cap, Block, Lamps, Zones, Number cap, Dots
  and seven more versions of the Column (`kFirstLooks`); the older designs follow in Settings.
- **Stereo and pan are one part** (`mixer/pan_screen.cpp`): the pan is a line inside the stereo picture with a small foot.
  Sideways = pan, up and down = width, double-click = the middle. The value stands small in the free corner while it is dragged,
  nothing for the middle. While automation or a modulator moves the pan, a flat, very faint ghost over the full height runs to
  where it was a moment ago, longer when it moves faster (`paintGhost`; white at 4.2 %).
- **The Master** stands on a lighter panel with a bright line where it begins; channels that go on under it lie in a light
  shadow (`StripsArea::paintOver`: black, 20 % over 12 points), only while there are more.
- **The top row**: one **Show** button holds Picture, Level meters, Cables, Output volume and History (`MixerPanel::showItems`).
- **Settings > Mixer**: what the level shows (peak and average, peak, average, VU, PPM, K-14), the dB numbers (faint, small, with
  marks, only three), the pan control, the ghost. LUFS and true peak on every channel need the engine to measure them there.
- Settings from before this look are set to it once (`window.mixerCalm`).

## The Focus view (24 Dec 2026, Mixer redesign part 6)

The Mixer has views, chosen on its pill beside the name: **Console** (everything above), **Focus** and **Stage** (part 7,
"The Stage view"). The Focus view shows every channel as a row and the selected one large in a panel under them (Ilja's pick of
25 Dec 2026, "The calmer Mixer").

**The switch.** `MixerOpts::view` (`kConsole`, `kFocus`, `kStage`), one `TabTool` for each of `MixerOpts::kViews` views
(`MixerPanel::viewButton`), `MixerPanel::setView`; `view()` is -1 while Level meters is on. Level meters stays the switch it
was and stands over the views: it goes off when a view is chosen, and switched off by its own button it gives the last view
back. The view is saved (`window.mixerView`: `view`, and `picture` for a Mixer whose channels show none). Commands:
`mix.view.console`, `mix.view.focus`, `mix.view.stage`. A view that shows channels scrolls to the selected one when it is
chosen (`MixerPanel::fShowTrack`, `StripsArea::laidOut`).

**The rows** (`mixer/row.cpp`, since 25 Dec 2026; thin columns before that). Every channel is one row, `MixerPanel::kRowH`
(24 points) high, the Master the last one, and they scroll up and down (the wheel scrolls here, it changes no value). From the
left: a group's arrow and its colour, the name, M, S and record, a bar as wide as the sound with the pan on it, the level with
the fader lying down (`MeterView::across`, `MixerStrip::along`), the volume, the highest peak, the performance impact when it
is on, the instrument and the effects with their live signs ("+3" lists those that do not fit), and where it goes. A narrow
Mixer leaves out parts from the right end (`Cols`). The rows are the same `MixerStrip`s with `MixerPanel::fSlim` for their
options, so everything that moves a fader works as before. A click selects, a drag on the level moves the volume from where it
is. A click on an effect opens its dials in the panel, on its dot it goes on or off. No channel opens in this view.

**The panel** (`FocusPane`, `mixer/focus.h`, `mixer/focus.cpp`) stands under the rows over the whole width and takes the height
they leave (`MixerPanel::focusHeight`). It shows the selected channel, the Master and groups too; with nothing selected it keeps
the last one.

- Head: the number, the name, where the channel goes ("to Drums"; a click opens the outputs), and at the right end its note.
- The picture, and one button under it: its name opens the list, the arrows go through all nine. It changes the picture of the
  whole Mixer; a channel with a picture of its own changes that one. The Clash mark says "fights 5" here.
- Effects: each with its dot, its whole name, its small picture and its live sign. Drag a name to move the effect, double-click
  it for the device, right-click for its menu, "+ effect" adds one.
- The dials of one effect, the one that was clicked last (`openFx`).
- Stereo and pan: the stereo picture with the line of the pan (drag it sideways, up and down for the width: the row's own pan
  does the work), under it Pan and Width as dials.
- Sends as bars in their return's colour (`SendBar`, a `Dial` that is drawn as a bar; right-click: before or after the fader,
  remove), "+ return" makes a new one.

What a small window leaves out: the sends go under the pan below 900 points of room, the dials go under the list of effects
where there is no room beside it, then the pan and the sends go (below 480), then all but the picture (below 300).

How it runs: the panel paints itself; dials are `ui::Dial`, turned through `ArrangeScreen::turnKnob` (lanes, modulators
and recording as everywhere, one undo step for a turn). `sync()` follows every change of the selection and the values; the
parts are made again only when the channel, its list of effects or the returns change (`plan()`), never while a dial is held.
The picture gets the channel's meter lines from `MixerStrip::meter`. Dials that a lane or a modulator moves follow at most
31 times a second while the song plays; a modulated one goes on moving while the song stands, as in the devices (`tick`,
only while such a dial shows). Otherwise nothing is drawn while the song stands.

## The Stage view (24 Dec 2026, Mixer redesign part 7)

A room with the listener in it, and every channel as a ball where it is heard from. How it sounds is in
[docs/stage-space.md](../stage-space.md); this is the picture and the hand. Ilja picked the view in the design's rounds; what
is listed under "Chosen while building it" was decided here.

**What stands where.** The room, the selected channel as a whole strip, a panel for that channel and for the room, the
Master. In a narrow window the strip goes first (its fader's work is done by dragging), then the panel; a low one leaves
out the lanes, then the test sound; the bars turn into drop-downs. Files: `mixer/stage.{h,cpp}` (`StagePane`, the room),
`mixer/stage_panel.cpp` (`StagePanel` and what the Mixer does for the Stage), `mixer/stage_song.{h,cpp}` (places,
placements, rooms and moves in the song, no drawing), `mixer/room_cam.h` (the camera).

**Space off** is the first state of every song: the picture shows pan (sideways) and level (nearer is louder), nothing is
added to the sound, and a dragged ball changes just these two. **Space on** puts the song into the room. The first time every
sound is placed "As mixed", with no pan and no volume changed; kick, bass and sub stay dry and in front, as flat discs.

**The bars.** Space; the rooms (Booth, Studio, Club, Hall, Church, Open air: a click turns Space on too); Outside, Inside,
Top; zoom. Under them the walls, the ready-made placements (As mixed, Around you, Band on stage, Wall of sound, Wide open;
the one that fits the places now is lit, else "By hand") and Echoes (where the first echoes of the picked sound meet the
walls). Another room takes every place and every move along, scaled to its size. In the lower right corner the test sound:
play, its sound, Goes round, and a marker that can be dragged; it stops when the Stage closes.

**The hand.** A click picks a sound. A drag moves it on its own height, Alt-drag moves it up and down, from Inside a drag
turns it round the head. It stops 15 cm before a wall. The pan follows the place (x / distance) and, while "Fader moves it"
is on, so does the volume: twice as far away is 6 dB quieter. All of it is one undo step. While it is dragged only the engine
hears it, the song is written when the hand lets go (`StagePane::turn`, `Drag::light`); a sound with a lane on one of these
goes through the song at every step, because the lane has to be switched off. A drag on the ground turns the room, the wheel
zooms, a double-click puts the camera back.

**The other way round** (`MixerPanel::along...`): a volume or a pan moved anywhere in the app (any Mixer view, linked
channels, a controller, a device's strip) moves the place in the same undo step. Distance times volume stays the same, a
pan turns the sound round the listener. Where a wall stops it, the song keeps where the volume would have put it (`sp.fk`,
`sp.fd`), so the same fader brings it back. A place with a lane of its own is left alone.

**A move through the song** is three lanes, `t:TRACK:sx|sy|sz`, like any other automation; they show under the room and in
the arrangement (a click on one there shows it). Draw a path: a line on the floor becomes one round of 1 to 16 bars at an
even pace, over the loop or from the bar at the playhead, repeated to the song's end or not. Record: grab the sound and move
it; the song starts if it stands, the loop's jump begins a new pass, letting go ends it. The app's own automation recording
takes a drag in the room the same way. Each is one undo step, Clear takes the lanes out.

**Groups and returns.** A group's channels stand in the room by themselves; "In the room" on the group makes it one sound
and one ball. Returns have no place.

**Saved with the song**: `S.space` (docs/stage-space.md, plus `pbars` and `prep`, a path's length and Repeat) and a
track's `sp` (plus `fol`, "Fader moves it", and `fk`, `fd`). **Saved in the settings** (`window.mixerView`): the camera and
Echoes. The test sound is not saved; it stops with the Stage, whatever hides it.

**What it costs.** `StagePane` paints itself. Floor and walls are one kept picture, the lanes another; a level redraws the
circle round its ball, and only when it changed by 1/28; the playhead is the window's overlay. Levels and moves follow the
Mixer's meter step; it asks for frames of its own only while a room or a placement glides (0.35 s) and while the test sound
goes round. Names that would lie on others are left out, the pointer on a ball shows its own. Measured with
`fortuan_native_mixer_test --view 0|1|2` (CPU raster, noisy container): Console 389 ms of drawing a second while playing,
Focus 326, Stage 232 with Space off, 258 with it on, 264 from inside. A frame while a sound is dragged: 13 ms.

**Tests**: `tests/mixer_stage_checks.h`, alone with `fortuan_native_mixer_test --only stage`. `--only engine` (a build with the sound
engine, `tests/stage_engine_checks.h`, half a minute) listens in: a sound dragged to the left is louder on the left while it
is still held. Round shapes cut by the edge
of a partial redraw may differ by a shade, so its comparison of partial and full redraws allows 24 of 255.

**Chosen while building it**: "As mixed" orders the sounds by loudness as well as by dB (most channels of a song are about
equally loud and would stand in one heap); many sounds have smaller balls; open air is drawn as 24 by 24 m; placements leave
the pans alone; Amount and Tail are heard when the hand lets go, because the ring is built anew; Cables goes back to the
Console, since no channels stand here for them; mix A and B share the places, a switch changes the volumes and leaves the
sounds where they are.

## The flat look

24 Dec 2026, step 6 of design-language.md. Ilja's words for the look and the picks are there; where each one is used in the
Mixer was chosen while building it. Helpers: `mixer/strip_draw.h`.

- **In every theme**: names and quiet numbers are the label grey (`labC`), values the full ink (`inkC`), and nothing you read
  stands under the label grey or, in a channel, under 9 points (a longer word shrinks to 8 before it is cut, `drawFit`). The dB
  numbers beside the level, the peak and the read-outs were 7.5 to 8.5 points and dimmer. `pageC(0xff8a8e9b)` is for marks only.
- What is chosen is solid in the accent (`accentFill` with `onAccent`): the picture in Focus, the mix that is on, the line of the
  history, the pre switch of a send, Before / After. On and off settings are tick boxes (`drawTick`): the compare bar, the
  switches among the menu's picture tiles, Clash marks in the picture menu. The mute, solo and record buttons keep their own
  colours, they are buttons.
- One accent: the selected channel's fader line and foot line, A and B, and a waiting mix are no longer yellow. A note is
  written in the ink.
- **Dials**: an opened channel's and the pan dials are the cap and pointer of the dial system (`capDial`, the drawing of
  `ui::Dial`). The sends of a channel are sliders with the name inside (`sendBar`): a click on the name still opens the sends, a
  drag from anywhere sets the amount.
- **Only in the flat theme** (`flatLook()`): corners of 1, 2 and 3 points (`corner(own, flat)`), the level's well in plain well
  grey, no shadow round the Mixer, fader caps in one even colour without a shadow, and track colours inside the theme's band
  (`shownCol`), as in the arrangement.
- No live display changed: the compressor's bar, the effect signs, the Clipper's line, the live EQ, the levels and every picture
  show what they showed. In the flat theme the compressor's bar and the Clipper's red are one even colour each (`MeterView::quads`).
  Gradients that are data (a level's green to red, a picture's own colour scheme) stay.

## A narrow Mixer (24 Dec 2026)

Ilja, with two channels in 1.851: the pill was cut off at the right, "so I'm unable to close it", and "why is the master channel
so wide? That's unnecessary." Both had one cause. The Master stretched until the whole row of pills had room above the window, and
that room was counted without the buttons between the gear and the X (A, B, the arrow, Ref), so the last of them and the X fell off.

- The window follows its channels, and the **pills follow the window**. `WinTab::fit` lets go of buttons step by step
  (`TabTool::goes`): the word "Picture"; the three views become one button that offers them; history and volume; level meters and
  cables; the picture; the name; Ref; "2 linked"; the compare arrow. What went stands in the "…" button's menu, with its tick
  when it is on ("…" is lit then). A, B, the gear and the X never go. What such a button opens (pictures, history, volume)
  opens at the "…" then (`MixerPanel::toolRect`).
- **Least width** 240 points (`kLeastW`): the pills at their shortest. Only a song with one channel is narrower; the Master takes
  those few points, so there is still no empty space. Moved to the right, the window gets narrower down to that and goes no
  further, so the X cannot leave the screen.
- The **Master** is as wide as Settings > Mixer says, in Console, Focus and Stage, whatever the number of channels.
- The **compare bar** takes a second row where its shortest texts do not fit in one (`MixerPanel::compareTakes`); the cables'
  legend gets short names, then samples only (`CableLane::fitLegend`).
- **The handle above the cables** changes the height of the channels: levels, faders and pictures (Ilja: "this top tab should be
  resizing the levels and everything themselves"). The Mixer grows or shrinks with it and the cables take what they need
  (`CableLane::need`), so the height dragged by hand (`cableH`) is gone. The Mixer's lower edge does the same from below.
- Checks: `tests/mixer_narrow_checks.h` (part of mixer_test; alone with pictures: `--only narrow`): one to six channels, five
  views, five interface sizes, every width from 900 to 240 points.

## Performance impact (24 Dec 2026)

Ilja asked for Ableton's performance impact in the Mixer, but better: more to see, and still simple. Off at first
(`mixer.impact`). Three ways in: the arrow beside CPU in the transport bar (or a right-click on it), Settings > Mixer and
the ⚙ menu's small channel, and Mix > Performance Impact in the menu bar.

What a channel shows at its foot (`MixerStrip::paintImpact`, mixer/impact.cpp):

- **A number**: how much of ONE processor core the channel needs. The channels run on several cores at once, so together
  they can be more than the CPU number in the transport bar, which is how busy the busiest thread is.
- **A name**: the device in the channel that needs the most.
- **A bar**: it compares the channels. The heaviest one fills it (from 10 % of a core on, so a light song looks light); the
  strong part is the instrument, the paler one the effects and the rest. Blue up to 15 %, yellow from 15 %, red from 40 %
  of a core (`Impact::heat`).
- A frozen track (also one that is frozen in the background) has the snowflake and says Frozen. A folded group stands for
  everything in it and names its heaviest track. The Master shows the CPU number and, for ten seconds, "3 gaps" in red when
  the sound came too late.
- The rows of the Focus view show the number and the bar; the Level meters view has it over the buttons. A Mixer
  too low for it grows when it is switched on.
- **A click** lists what is in the channel from heavy to light, each with a bar; a row goes to that device. Under it Freeze
  or Unfreeze this track. On the Master: the heaviest tracks and the Master's own effects.

The arrow beside CPU (`ArrangeScreen::cpuMenu`): the load, the three heaviest tracks (a click shows the channel), the
switch for the performance impact, Buffer, Processing threads, Low latency mode, Freeze heavy tracks in the background,
Frame limit, Mixer levels and pictures, Lightest look, the CPU boxes, Performance settings. A click on the number itself
still opens the CPU and frame box.

How it runs: `thal::trackCosts` gives running totals of the times 421Thalamus measures anyway (new: the Master's devices);
it never waits for the engine's lock, it skips the reading. `ThalEngine::trackLoads` makes shares of a core out of two
readings, `Impact::step` reads at most twice a second and halves the way to the new number. `AppCore::feedDock` asks with
the frames that are drawn anyway, so there is no timer: a standing song, a closed Mixer or the switch off read nothing. Only
a channel whose words or bar change is drawn again.

A row with a number and a thin bar is a general part of the menus now (`MenuItem::value`, `bar`, `barCol`).

Checks: `mixer_test --only impact` (made-up times), `mixer_test --only impactEngine` (421Thalamus).

## Split stereo pan (24 Dec 2026)

Right-click a pan (track header, Mixer, Focus panel, the strip beside the devices) and choose **Split stereo pan**: the left and
the right channel of the track each have a place of their own, as in Live and Logic. Several selected tracks go together. Also
Edit commands "Split stereo pan on or off" (`track.splitPan`) and Track > Split Stereo Pan.

- The box shows `[` for the left channel, `]` for the right one, a band between; orange while they have changed places. Drag a
  bracket: that channel. Drag the band, or Alt anywhere: both, which is the track's `pan` (so its lanes, the controllers and the
  Stage's "Fader moves it" work as before). Shift: fine. Double-click a bracket or the band: back. A split pan is a slider also
  where the pan is set to a dial.
- The menu also has Swap left and right, Both to one place, Reset pan and the automation lanes (both, left, right).
- Switching it on or off never jumps: `Song::splitTurned` puts the two sides where the pan had them (0.4 to the right is left at
  -0.2 and right at 1, exactly the engine's old law) and the pan to 0; off, the pan stands in their middle. A pan with a lane, an
  envelope or a modulator stays as it is and moves the two over the whole width.
- In the song: `split: {on, l, r}` beside `pan` (-1..1). In the engine's scene: `panl`, `panr` (`dsp/al_mix.h` splitGains,
  `BusNode::panL/panR`); a track without them takes the old path, sample for sample. Knob ids `t:<track>:panl` and `:panr`, only
  while the split is on; a lane rests when it is off.
- A mono sound sits in the middle of the two. A sound in the Stage's room uses the middle too.
- Code: `song/split_pan.cpp` (the song), `arrange/split_pan.{h,cpp}` (the box, the hand, the menu; one for all four places).
  Test: `fortuan_native_split_pan_test`, with `--engine` for the sound.
