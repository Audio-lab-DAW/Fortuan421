# Live with parts: the screen

Ilja's pick of 25 December 2026 (LW1, LS1 with LS2 as a setting, LK1 beside Low latency, LK2, LX1, LX4, LX5, LX6, LX9). The engine,
the song's side and the commands are in [live-engine.md](live-engine.md). `fn::partsLive` (core/parts_live.h) is true since this is in.

## What is there

- **The Live button** (`transport.live`, `ArrangeScreen::liveButton()`) in the transport bar beside Low latency: three parts, the middle
  one plays. Click = `live.on`, right-click = `liveItems()`: when a part takes over, Zoom to the playing part, Low latency while Live is on.
- **The row of parts** (`LiveRow`, arrange/live_row.*) above the ruler, only while Live is on, 44 points high. One button a part: its colour,
  name, bars (or when it takes over), its number key. A edge in the loop's colour and a line along the foot = it plays; a dashed blue edge = it waits; a
  dashed grey edge = it stands beside the song. Click = play it. A part of the song answers the press, one beside the song the release,
  because it can be dragged down into the song (`Song::sideIntoSong`). Plus = a new empty part of 4, 8 or 16 bars, or a copy of the playing
  one. Right-click = `partMenu`: how often it plays and what comes then, name, colour, length, copy, remove.
- At its right end a place for recording (task 5): shown when there is a command `live.record`; `ArrangeScreen::liveRec` says what it shows.
- **Left of the row** (`LiveCell`) the word "Live" and when a part takes over; a click opens `liveMenu`.
- **Hold** (`HoldCol`): one button a track in a column between the headers and the arrangement. It is the gap of 4 points while Live is
  off and 52 wide in Live, so nothing is covered. Returns have none. A held track shows its own thin playhead (`ArrTimeline::paintHeld`).
- **In the tracks** two hairlines in the loop's colour stand at the ends of the playing part, behind the clips; a held track has them at its
  own part (`ArrTimeline::paintRound`). No shade over the rest, as for the loop (Ilja, 25 December 2026). **In the ruler** the
  loop's band is the playing part; it can't be dragged there, a click still moves the playhead. The song's own loop rests.
- **On a part's name** in the row of sections the pointer brings a play arrow: Live from that part. In the ruler the name with its arrow comes
  when the pointer rests on the part's coloured line for 0.2 s; only the arrow starts Live, a click beside it moves the playhead.
- **Keys**: Shift+L = Live (L alone is the loop and stays that). 1 to 9 = the parts while Live is on, not while something is
  typed or the note editor has the keyboard (`AppCore::partKey`).

- **On the Push** (task 6): Session, see [controllers.md](controllers.md) "Live on the Push".
- **The set list** (task 6): several songs in a row, [set-list.md](set-list.md). The next song has a button at the right end of the row
  (`ArrangeScreen::liveNext`), its key is Shift + N.

## The view

The song stays (`liveFollow`): a part that fits is brought into sight once, then the view rests; a longer one turns page by page.
With the setting `live.zoom` the view glides to the part that starts to play (0.3 s) and back when Live goes off.
`live.lowLatency` lets Low latency go on and off with Live. Both are in Settings > Arrange > Live.

## For the tasks that build on it

- `ArrangeScreen::livePartsChanged()` is called for every change (`LivePlay::onState`, an edit of the song, `liveRec`); it redraws the row,
  the Hold buttons, the tracks and the ruler. `onParts` comes after it and is free. The Stage window ([live-stage.md](live-stage.md)) is told in the same places.
- `liveSpan(a, b)` = what goes round now, `liveSpanOf(track, a, b)` = for one track. `partMenu`, `newPartMenu`, `liveItems` can be opened
  from any window. `LiveRow::drawLayers` draws the red dot with the number of layers.
- `rowsTop()` = from the top of the body to the first track, with the row of parts.

## What it costs

At rest nothing. While it plays the button's line is an overlay that moves when it lands on another pixel; the row is painted again when a
part, a round or a second of a recording changes. Sliding in and out is a layout for 0.2 s, the zoom a redraw of the tracks for 0.3 s.

Test: `fortuan_native_live_screen_test --out DIR [--theme NAME]`.
