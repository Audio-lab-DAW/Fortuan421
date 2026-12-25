# Live with parts: the engine, the song model and the commands

Ilja's pick of 25 December 2026 (LW1): Live plays the parts of the song. The part you are in goes round, one you choose takes
over on the next bar. This is task 1 of seven; the screen (task 2, [live-screen.md](live-screen.md)) and the rest build on it. All of it is
behind one switch, `fn::partsLive` in `native/app/core/parts_live.h`, true since the screen is in. While it is false there is no command,
and a song's old scenes, Live pages and docked loops stay as they are. It is not `fn::liveParts` (the old Live that was put away).

## The song (native/app/song/parts.cpp, song.h)

A part is a section (`S.sections`). New keys of a section, all optional:

| key | meaning | in `song::Section` |
|---|---|---|
| `side` | it stands beside the song | `side` |
| `play` `{n, stop}` | plays n times, then the next part, or stops | `times`, `thenStop` |
| `glide` | beats over which the values it brings move there | `glide` |
| `macros`, `snap`, `lanes` | kept for tasks 4 and 7, see below | `partValue`, `setPartValue` |

**Beside the song.** Such a part lies on the same tracks and the same time line, 2 bars behind the song's end, 1 bar between two of
them. `Song::sideFrom` is where they begin; a clip that starts there or later belongs to them. `endBeat` is the song's own end,
`allEnd` the end of everything. Normal Play and every export leave them out (`withoutSides`); while Live is on
(`playSides`) the engine has them. When the song grows into them they move on by whole bars in the same undo step
(`settleParts`), at the end of a drag, not during it. A section marked behind them becomes one of them. Automation steps at their
starts, no line runs from the song into them (`partEdges`).

`setPartLength` (a part of the song takes from or gives to the next one; beside the song the later parts move on), `addSidePart`, `copyBeside`, `sideIntoSong` (into the song, what follows moves back), `removePart`, `setPartRule`, `setPartGlide`,
`partOrder` (the row: by start), `partById`. When a part takes over is kept as `S.lv.when` (`liveWhen`): bar, beat, end, now.

**Old songs.** `partsFromOld` turns every scene, every Live page and every docked loop that holds something into a part beside
the song, once per song (`S.lv.old`), when the song opens and the switch is on. No undo step. Loops of 3 and 4 bars make a part of
12 (at most 32, then the longest one counts). What they were made from stays in the song. Parked clips are not touched.

## Live (native/app/song/live_play.h)

`ArrangeScreen::livePlay()`: `on`, `part`, `waiting`, `following`, `left` (beats until the next part), `held`, `heldBeat`, `now`
(round, beat, tick), `onRound` (a new part or round is heard). `ArrangeScreen::onParts` is called when what plays, waits or is held
changed. Between two parts the stretch between them goes round, and `part()` is "". While Live is on the song's own loop rests.

Rules of a click: a part waits for its moment; the waiting one again, or the playing one, and nothing waits. While the song
stands the part starts from its beginning. A part you choose goes before the playing part's rule. Leaving Live lets go of every
held track; the song plays on from there, from its start when a part beside the song played.

Commands (group "Live"): `live.on`, `live.part.1` to `.9`, `live.next`, `live.prev`, `live.cancel`, `live.hold` (the selected
track), `live.release`, `live.when.bar|beat|end|now`, `live.new.4|8|16`, `live.copy`, `live.times.0|1|2|4`, `live.thenStop`.

## The engine (421Thalamus, alengine 1.78)

`Engine::setParts(LiveSet)` gives the whole state each time; `liveNow` says what is heard, `made` what is rendered already. The
line is `{"cmd":"parts"}`, described at the top of `native/engine/thalamus/parts/live.inc`. The clock alone is
`native/engine/mix/part_clock.h`; the test clock (SimEngine) uses the same one.

- The app's part numbers rise as long as Live is on; each time Live goes on they may begin at 1 again (`PartCfg::turn`).
- Quanta stay whole. A seam lies at any frame in one: the first frames are the old place's, the rest the new one's. Notes end and
  start at that frame; tails, delays, devices and keys held by hand go on. A recording cut in the middle fades out over 5 ms.
- The path that renders ahead steps the clock, every queued quantum carries it, so with two buffers both paths make the same
  seam. A change takes effect about 40 ms ahead of the sound. Nothing is loaded again.
- A held track runs on the clock's tick, which never jumps, round its own part.
- Lanes and modulators read the place of their own track.

**Room for tasks 4 and 7.** A lane in the automation list with `"part":1` glides to the value the new part brings, over the
part's `glide`. A value of a part is a step in such a lane between the part's start and end. The song's own values come
back when the list is sent without them. Modulators: restart `rt` 3 = with the part, `per` 0 = once a part; a ramp is an LFO with
`sh` 2, `uni` 1, `rt` 3, `per` 0; the source `"t":"pass"` counts the rounds up to `n`, `mode` 0 holds there, 1 starts again.
Formats: `macros` 8 of `{n, v, to:[{id, a, b}]}`, `snap` `{control id: value}`, `lanes` `{control id: dots}` in beats from the
part's start.

## Tests

`tools/native-lab/nb_parts_check.py` (the engine on its null device against a song written out, with one path and two buffers) and
`fortuan_native_parts_test` (the model, Live on the test clock, the commands, the app with the real engine against the song
written out; `--engine tempo`: a part with a tempo change inside it). The engine starts once in a process, so it is one or the other.
