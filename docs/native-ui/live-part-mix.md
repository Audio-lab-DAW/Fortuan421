# Live: each part with its own mix

Ilja, 25 December 2026 (LM2, LM3, LM4, LM6, LM8): own ideas for "automations or device modulators" per part of Live. The parts and the engine
are in [live-engine.md](live-engine.md), the Stage window and the macros in [live-stage.md](live-stage.md).

All of this sounds only while Live is on. The song's own values are never changed: with Live off, or in an export, the song is what it was.

## What is there

- **Its own mix.** "Store the mix in this part" (the part's right-click menu, "Own mix" in the Stage window, command `live.mix.store`) takes
  every level, pan, open send and Mute as they stand. "Choose what it holds" (`live.mix.choose`) opens the list: click any knob or fader
  to put it in or take it out, set its place there, or remove it. A device's dial has "Live > Store in ..." in its own menu. The values
  come back on the part's first sample, or glide in over the part's glide. A fader, pan or Mute moved while such a part plays goes into the part.
- **Live automation.** A lane of its own next to the song's ("Live > Show Live automation" on a dial, "Live automation" in the add-lane
  menu). It is drawn and edited like any lane, a line per part, marked with the parts' colours and "Live only". It goes round with the part.
  A knob turned by hand follows the hand; let go, the line goes on.
- **Modulators by the part** (Modulators tab). Restart has "With the part". Then the rate has one more place, "Part": once a part. The
  shape menu has "Ramp over the part" (it sets both). A new modulator, **Pass count**, goes up a step each time the part comes round, up
  to a chosen number, then stays or starts again; another part begins at nothing. Without Live they go by the parts of the song.
- **Chance** on a macro (right-click its dial in the Stage window): in every round the macro stands somewhere else inside the range. All of its
  knobs go together. The dial shows the range and where this round has put it.
- **A take has all of it** (Record in Live): values and picks are written out as automation, a track muted in a part has no clips there, and
  the modulators know which rounds they were in.

What holds a knob, the first one counts: the Fill, the hand, Live automation, a macro or the XY pad, the part's own mix, the song.

A modulator's own dials (Amount, Depth and so on) can be held by a part too. Those go over at once, without the glide, and chance on a macro
leaves them in the middle of its range. A Rate that goes "With the part" shows no lane and no modulator on its dial. The Sigil's Restart
menu has no "With the part" yet (the engine can do it).

Effect switches (on, off) are not in the mix a part stores.

## In the file

- a section: `snap` = `{knob: 0..1, "t:<track>:mute": 0 or 1}`; `lanes` = `{knob: dots}`, in beats from the part's start; a macro's `r` = half
  the width of its chance;
- in a take's sections: `laps` = `{"": [[at, into the round, its length, which round], ...], "<a track that was held>": ...}`;
- a modulator: `rt` 3 = with the part, `sync` 0 then = once a part; type `pass` with `n`, `mode` (0 stays, 1 starts again), `amt`.

## In the code

- song/part_macros.*: `partMix(i)` = what a part brings, worked out once per state of the song. `partValueAt` = where it puts a knob at a beat in a
  round. `setPartSnap`, `mixNow`, `partLane`, `setPartLanes`, `partSpans`. The typed song has all parts' lanes of a knob as
  `pauto["live|<knob>"]` in beats of the song, so the lane code works on them; `laneKnob()` gives the knob.
- `Song::hearParts`: the typed tracks show the Mutes of the parts that are heard. For the engine a Mute is a level of 0 in that stretch.
- A round has a number, `al::partPass(the part's number, round)`. The pick of a macro is `al::randPick(pass, 0, chanceSalt(part, macro))`:
  screen, engine and take work it out by themselves and agree. A held track counts on in the part it was held in.
- 421Thalamus (alengine 1.81): `"rt":3`, `"t":"pass"` and, without Live, `"sp"` = where the song's parts are (core/mod_graph.h).
- arrange/part_hands.cpp: `touchPartKnob`, `storePartMix`, `storePartKnob`, `partMixItems`, `partAtNow`.

## What it costs

Nothing at rest. A part's values are steps in the engine's list, no messages while it plays. The dials are drawn once more when a round begins
and a macro has chance. A Live lane costs what a lane costs.

Test: `fortuan_native_live_mix_test --out DIR [--theme NAME]`, and `--engine 1` = a take with all of it against what
was heard. The two are the same, except for about 3 ms where a level jumps between two parts: the engine's blocks lie elsewhere in an export.
