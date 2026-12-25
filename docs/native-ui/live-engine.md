# Live with parts: the engine, the song model and the commands

Ilja's pick of 25 December 2026 (LW1): Live plays the parts of the song. The part you are in goes round, one you choose takes
over on the next bar. This is task 1 of seven; the screen (task 2, [live-screen.md](live-screen.md)) and the rest build on it. All of it is
behind one switch, `fn::partsLive` in `native/app/core/parts_live.h`, true since the screen is in. While it is false there is no command,
and a song's old scenes, Live pages and docked loops stay as they are. It is not `fn::liveParts` (the old Live that was put away).
What a part brings by itself (its own mix, Live automation, chance, modulators by the part): [live-part-mix.md](live-part-mix.md).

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

## The engine (421Thalamus, alengine 1.79)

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

## Recording (native/app/files/live_rec.h)

Record while Live is on does one of two things, or both at once. The setting `live.recordTo` says which: `auto` (layers when a
track is armed, else a new song), `song`, `part`; it is chosen in the Record button's right-click menu. Record again ends all of it,
so do Stop, a rule that stops and Live switched off; Live itself plays on.

**A new song.** `ArrangeScreen::liveLog` (song/live_log.h) writes down what plays, always, from the moment Live plays: one look a
frame, taken with the look LivePlay takes anyway: which part from which beat, held tracks, the song's value when it changed, knobs
turned by hand. Its time is the engine's tick, which no jump interrupts. `makeTake` (song/live_take.h) makes a plain song of it:
the parts one after the other as sections, each track's clips where they were heard (a held track round its own part), a track left
out while it was muted, lanes as they ran, a part's own values, macros and glide and your hand's movements as automation, tempo and
time signatures. What the Stage window moves (`onPartHand`: macros, the XY pad, the Fill) is written down like a knob in your hand;
the new song has it as automation and no macros of its own. It begins on a bar line. The song gets a tab of its own, "<song> live take N" (core/live_takes.cpp), at once and
without interrupting; its file is written when nothing plays, at the latest when a tab changes or the app ends. `live.keep` makes a
song of what was just played when Record was not pressed.

**Layers.** What you play on the armed tracks goes into the part that plays (into its own part for a held track). A round is a
layer and one undo step ("Layer"): notes are added to the clip, a sound becomes a clip on top of a take of the older one. A round
is written 0.45 s before its end when it is longer than 1.5 s, so that the next one plays it from the first beat, and again when it
is over with what still came; if you pressed Undo in between it stays away. The sound is cut from the running recording's file
(`{"cmd":"record","now":true}`), packed on another thread; only the track's clips go to the engine, nothing is loaded again. A
silent round (below -56 dB) makes no layer.

`ArrangeScreen::liveRec` tells the screen: `take`, `layers`, `seconds`, `layerCount`; `onParts` and `livePartsChanged()` are
called when one changes, but not for `seconds`: the row of parts looks at it once a frame and draws a new second.
Commands: `live.record`, `live.layers`, `live.keep`, `live.recordTo.auto|song|part`.

Where the tempo changes, a held track keeps its own: its notes are moved, a recording is cut to the time it had. Limits: an LFO that runs free follows the new song's
own time; a track deleted during the take is not in it; a take is lost when the app crashes before the playing stops.

## Tests

`tools/native-lab/nb_parts_check.py` (the engine on its null device against a song written out, with one path and two buffers) and
`fortuan_native_parts_test` (the model, Live on the test clock, the commands, the app with the real engine against the song
written out; `--engine tempo`: a part with a tempo change inside it). The engine starts once in a process, so it is one or the other.

`fortuan_native_liverec_test`: the song made of what was played on the test clock (parts, a held track, rules, mutes, a knob, a part's
own value, tempo, lanes), layers of notes and sound with their undo, the tab; with the engine the new song's export against what was
heard (`--engine take`; `--engine stage` with macros and a glide) and a recorded tone round by round (`--engine layers`).
