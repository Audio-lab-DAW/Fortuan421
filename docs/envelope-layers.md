# Clip envelopes: one layer model (task TLA, 12 December 2026)

Why: overlapping envelopes kept coming back because the old model stored ONE dot list per clip plus four side records
(`envBox`, `envCov`, `envFull`, edge dots) that every operation had to keep in step by hand. Any operation that forgot one
(clip move, repeat, paste, edge resize, multi-move) left two envelopes drawn over each other.

## The model
- `clip.envL[k] = [{id, z, pts, s?, e?}]` is the only source of truth. `pts` = all dots of the layer (clip-local beats).
  `s`/`e` = its window when it was moved or resized by hand; without them the window is the whole clip and follows its length.
- A lane (one track, one parameter) shows and plays, at each moment, the layer with the highest `z` whose window is there
  (same `z`: the clip that starts later). Moving, dropping or resizing an envelope gives it the top `z`.
- Covering, shrinking, splitting and trimming never delete dots. They are hidden and return when the cover or edge moves away.
- `clip.env[k]` (visible dots, with an edge dot `{x:1}` at a cut), `clip.envBox[k]`, `tlPieces`, `tlDraw`, `tlPlay`, `tlGaps`
  are all derived by `tlLane`. `envCov` and `envFull` are retired and removed on sight.

## Rules that hold after `tlNormAll()` (checked by `tools/edits/tla/tla_layers_test.py` after every operation)
1. No two visible pieces of a lane overlap.
2. A clip's visible dots are exactly its pieces' dots, in time order.
3. Every visible dot (not an edge dot) is in exactly one layer; edge dots are never stored in a layer.
4. What a clip plays (`tlPlay`) equals what the lane shows over it, including a neighbour clip's block that lies over it.
5. Layer ids are unique in the project; no layer is empty.
6. Undo, redo, save and reopen give back the same layers.

## How code must touch envelopes
- Old code may keep editing `clip.env[k]` (add, move, delete dots, replace the list). `changed()` runs `tlNormAll()` before and
  after, and `tlBack` writes the edit into the layers: kept dots by identity, new dots into the piece under them, a dot where the
  clip shows nothing joins the nearest own block or starts a new top layer. Deleting the key or assigning an empty list deletes
  the clip's layers of that parameter.
- Layer-aware code edits `clip.envL` and calls `tlDirty(clip,k)` then `tlNormAll()` (or `changed()`).
- Anything that shifts or scales envelope time for a whole clip must go through `tlSplit`, `tlTrimL`, `tlScale`, `tlBpm` or
  `tlCopyExtra` (see `tla_lay_edit.py`); a new operation of that kind needs its own helper.
- Never write `envBox`, never read `envCov`/`envFull`.

## Known limits
- A bent or shaped segment that crosses a cut is drawn and played from the edge dot as a plain bend, not as the exact part of the curve.
- Dots of a block that lies over ANOTHER clip can be grabbed only by moving the block; drawing there starts a new block on that clip.
- Knob envelopes (`e:` keys) reach 421Thalamus through `mlMerged`, which reads the visible dots of each clip only (no neighbour blocks).

## Selecting several envelopes and merging them (task EVS, 13 December 2026)
- A right-drag box that starts outside every envelope of a clip-envelope lane selects the whole envelopes it touches (label "Envelopes" in the box);
  one that starts inside an envelope picks dots as before (label "Dots"). Shift/Cmd-click on name strips adds or removes envelopes.
- `TL.ep` values may be a Set of layer ids (several envelopes of one clip on one lane): test with `evsOk(key,id)`, count with `evsN()`.
- Right-click on one of several selected envelopes: Merge into one envelope (`evsMerge`: per lane, one new top layer on the earliest envelope's clip covering
  first to last, filled with what plays there now, so the sound stays the same; gaps get the default value; looped knob envelopes are written out), Bypass, Delete.
- Block tools/edits/evs/evs_block.js via evs_edit.py; test tools/edits/evs/evs_headless_test.py. Off switch `UI.evsX=false`.
