# Warp on repeated clips: audit (15 Dec 2026, v1.575)

Ilja, 15 Dec 20:56: "I clearly moved the marker for the warp. And it didn't warp ... this is also a clip that repeats, and it should have all the warping be identical with all the other parts of the repeating clip. I don't see that mirroring." 20:58: "It doesn't show the large wave file and small wave file as in the second picture ... so it's not really grabbing the warp at all."

Analysis only: no app code was changed. Everything below was reproduced headless with `tools/edits/wra/wra_repro.py` (prints, asserts nothing; `python3 tools/edits/wra/wra_repro.py index.html <preview|picked|click|leave|second|long>`). Line numbers are `index.html` at v1.575, after the warp fixes of PR 790 to 794.

## Short answer

The marker data is fine: a marker moved on one repeat is copied to every repeat when the mouse is released, and all repeats share one render. What is broken is everything around it, because the warp view and the render queue think in single clip objects while a repeated clip is a chain of clip objects:

1. **The drag preview never starts on a repeat.** A repeat is drawn from a throw-away copy of the clip, and the preview asks "is this exactly the open clip?". The copy is not, so the open repeat keeps showing the old picture during the whole drag.
2. **While the new render is made, the other repeats fall back to the unwarped file.** Only the open repeat keeps its last render. So for the length of the render the open repeat and the rest show different waves.
3. **A click on another repeat throws the edit away.** To the warp view the next repeat is "another clip": it parks the edit as an unapplied draft of the first repeat and puts the old warp back, and that revert is then mirrored to all repeats. The marker move is gone from every repeat. Opening the view again on the first repeat brings it back; opening it on any other repeat does not.
4. **"One render per clip, newest wins" (PR 791) counts per clip object.** A chain of N repeats can queue N stale renders. Measured: 6 quick edits on a 3-minute file in Complex: 6 s until the final warp shows on one clip, 19 s on 4 repeats (5 full renders instead of 2).

I cannot tell from the screenshots which of 2, 3 and 4 Ilja hit; 1 is certain (it is exactly the missing "large wave behind, small wave on top"). All four give "I moved the marker and it did not warp".

## What was reproduced

Test song: a 16-beat drum loop, one clip, repeated to 3 (or 4) with the corner notch code (`crpStart` / `crpLay`). Warp view opened on the first repeat, a marker dragged on the wave.

| Test | Result |
|---|---|
| `preview`, single clip | during the drag the clip draws the live preview (`wzPrev`), then the new render |
| `preview`, 3 repeats | the open repeat draws the OLD render during the drag and while waiting, never the preview; repeats 2 and 3 draw the RAW SOURCE while waiting; all three draw the new render when it is back |
| marker data | mid-drag only the open repeat has the new marker; on release all three have identical `warp.pts` and the same `warpKey` (one render serves all) |
| `click` | after the drag all repeats are warped; one click on repeat 2: view switches to repeat 2, `WZ.dft` holds a draft for repeat 1, all three repeats are back to the old warp |
| `leave` | leaving without Apply reverts all repeats (by design since 13 Dec); re-enter on repeat 2: edit not back; re-enter on repeat 1: edit back on all three; Apply then leave: stays on all three |
| `second` | dragging on the second repeat works and mirrors to the others on release |
| `long`, 3-minute source, Complex, 6 edits 0.45 s apart | 1 clip: renders posted for edit 1 and edit 6, final after 6.2 s. 4 repeats: renders posted under four different clip ids for four in-between states, then the final one, each about 4.5 s, final after 19.1 s |
| `picked` (chain selected, then Warp) | the three repeats are also made a linked warp group (`c.wg`, "3 clips linked", "Linked: 3", "Apply (3 clips)"); see C5 |

## Causes

### C1. The preview and other view code compare clip objects; a repeat is drawn from a copy

- CRP's `drawClip` wrapper (line 65959) draws every repeat of a chain from `k=Object.assign({},c,{start,off,len})` so the wave runs a little past the seam. Every repeat of a chain of two or more goes this way, the first one too.
- The live preview is the `srcView` wrapper at line 70357: `if(WZ.dr&&WZ.pvOn&&WZ.on&&c===WZ.c&&...)return wzPrev(c)`. It gets `k`, and `k!==WZ.c`. Measured: `WZ.pvOn` is 1 during the drag, `WZ.pvV` stays empty.
- Same test, same miss, in the base `drawClip` at line 6899 (`if(!(WZ.on&&WZ.c===c))` draws the plain grey marker hairlines): on a repeat the open clip gets those too, under the view's own lines.
- The time tag, the percent labels and the yellow line come from `wzDeco` / `wzTag`, which use `WZ.c` itself. That is why Ilja's picture shows "23 %" and the tag but no preview waves.

### C2. The "last render" fallback is kept per clip id

- `srcView` (line 5944): the render for the clip's `warpKey`, else `WRPLAST.get(c.id)`, else the source file.
- `warpDone` (line 5989) stores `WRPLAST` only under `d.cid`, the one clip the job was posted for. The other repeats have no entry.
- A marker edit changes the key of every repeat at once (linked copy). Until the worker answers, the open repeat shows the previous render and every other repeat shows the unwarped file. On a short loop that is a flicker; on a long file in Complex it lasts seconds and looks like "the repeats are not warped".

### C3. The warp view treats each repeat as a different clip

- `wzEnter(c)` (line 70293) with another clip while the view is open runs `wzPark(WZ.c)` (line 70422): the open clip's warp is saved in `WZ.dft` under its id and its original warp is put back.
- `changed()` then runs the linked-copy check (`lkCheck`, line 44912): the open clip differs from its baseline, so its (reverted) warp is copied to every repeat.
- A plain click on a later repeat inside the warp view reaches `wzEnter` for that repeat. Result: the edit disappears from all repeats and lives on only as a draft of the first one. `WZ.org` and `WZ.dft` are keyed by clip id, so the draft is not found from any other repeat.
- The view box (`wzGeom`, line 70283) is the one repeat's bars. The rest of the chain looks like the same clip (CRP draws it as one) but is outside the view: no rails, no marker handles, and a click there is the switch above.

### C4. The render guard of PR 791 is per clip id

- `warpRun` (line 5979): `if(wfxRunning(c.id)){WFX.wait.add(c.id);return}`. `WFX.run` and `WFX.wait` are keyed by clip id.
- `warpSync` walks every clip. After edit 1 the open repeat posts a render. Edit 2 arrives while it runs: the open repeat waits, but repeat 2 is "not running" and its key is new, so it posts the same content again; edit 3 goes out under repeat 3, and so on. The single worker runs every one of them to the end.
- So on a chain the queue is as long as the chain, which is the state before PR 791. Each render is the whole source file (audit R4, item 10 is still open), so a short loop cut from a long stem pays the full file every time.

### C5. Two engines can own the same repeats (risk, seen in `picked`)

- A click on a repeat selects the whole chain (`SELCS`). `wgPicked` (line 70622) then sees "several audio clips picked" and `wgLink` makes them a linked warp group (`c.wg`), whose rule is "same song time" with an offset per clip (here 0, -8 s, -16 s).
- Linked copies (`LK.AUD` includes `warp`) have the opposite rule: same content time, copied verbatim. In the test the result stayed identical on all repeats, but the bar shows "Linked: 3" and "Apply (3 clips)", and Unlink or a starred reference now act on repeats. The two sync passes run in the same `changed()` and which one wins depends on wrapper order.

### Read from the code, not run

- With a tempo map on, `warpKey` contains `c.start-c.off`, so every repeat needs its own render (N whole-file renders per edit), and `WARPBUF` holds 24 entries: a chain of more than 24 repeats would evict and re-render in a loop. With a tempo map the repeats also cannot be sample-identical; that is correct, the markers are still shared.
- `lkCands` (line 44916) checks the selected clips at once and everything else 250 ms later. If the open clip is not the selected one, the other repeats get the markers a quarter second after release.

## How warp should be mirrored on repeats

The rule: **a chain of repeats is one warp unit.** One set of markers, one render, one draft, one view.

- Data stays as it is (`c.warp` on every repeat, copied by the linked-copy engine, so saving, undo, export and 421Thalamus do not change). Linked copies already give "identical on every repeat"; nothing new is needed in the file.
- What changes is identity. Add one helper and use it wherever warp code now uses a clip id or `===`:
  `wrpUnit(c)` = `c.link` when the clip is an audio clip with a link, else `c.id`. (The link covers repeats and also linked copies elsewhere in the song, which share warp today.)
- "Make this repeat a single clip" (`crpUnlock`) drops the link, so that repeat gets its own warp from then on, as now.

## Fix plan (for the Opus thread)

Order: 1 and 2 first (they are what Ilja saw), then 3, then 4 to 6. Each is small; none changes sound.

1. **Preview on repeats (C1).** In CRP's `drawClip` wrapper set `k._of=c` on the copy. Add `wzIs(c)`: true for `WZ.c`, for a copy whose `_of` is `WZ.c`, and for any clip (or copy) of the same unit as `WZ.c`. Use it in the `srcView` wrapper at 70357 and hand out `wzPrev(WZ.c)`, so every visible repeat shows the live preview during the drag: that is the mirroring Ilja expects to see while moving. Use it at 6899 too. The fast drag path at 70369 redraws only `WZ.G`; widen its clip rectangle and `PACR` to the visible part of the chain (one rectangle, still no full redraw).
2. **One unit in the view (C3).** `wzEnter`: when the new clip is in the same unit as `WZ.c`, switch without parking (the branch at 70630 for linked groups does exactly this; add `wrpUnit(c)===wrpUnit(WZ.c)` to its test). Key `WZ.org` and `WZ.dft` by `wrpUnit(c)`; `wzClipById` resolves a unit to any of its clips; `wzApply` writes the draft to one member and lets the linked-copy engine carry it. Then a draft is found from any repeat. Better still for the look: make the view box the whole chain (`wzGeom` from the chain's first start to its last end, via `crpChain`) and draw the rails in each repeat (`wqDeco` once per visible repeat with that repeat's origin); a marker grabbed in any repeat edits the shared markers.
3. **Fallback picture (C2).** In `warpDone` store `WRPLAST` under `wrpUnit` (and read it that way in `srcView`), or set it for every clip that had the job's old key. Repeats then keep the previous render while waiting, never the raw file.
4. **One render per unit (C4).** Key `WFX.run` and `WFX.wait` by `wrpUnit(c)`; post `oid` with the job and use it in `wfxDone`; `wfxClip` returns any live member. Result: one running and one waiting render for a whole chain.
5. **No second owner (C5).** `wgPicked` and `wgLink` count clips of one unit as one member (skip clips whose unit is the open clip's). A chain plus a clip on another track still links, as one member plus one.
6. **Small ones.** Add `WZ.c` to `lkCands` so the copy to the other repeats is immediate on release. Note in `docs/warp/warp-audit.md` item 10 (render only the used part of the file) that repeats of a short loop from a long stem gain the most from it.

Where: 1 touches CRP (one line) and the WZ block; 2 the WZ and WG blocks; 3 and 4 lane A's `warpDone` / `warpRun` plus the WFX block; 5 the WG block. Off switch: keep `UI.wfxX`; add `UI.wraX=false` for the unit rule.

Gate test `tools/ui-tests/taskWRA.py` (from `wra_repro.py`):
- 3 repeats, drag a marker: during the drag every visible repeat draws the preview; nothing ever draws the raw source while a render is pending.
- After release all repeats have identical `warp.pts`; after the render all draw the same render.
- Click another repeat in the view: no draft, no revert, markers unchanged on all.
- Leave without Apply, open on repeat 2: the edit is back on all repeats.
- 6 quick edits on 4 repeats: at most 2 renders posted.
- Chain selected, then Warp: no `c.wg` on the repeats; bar says "Apply", not "Apply (3 clips)".

## Fixed (task WFX stage 7, v1.581)

Items 1 to 6 built in `tools/edits/wfx/wfx7_edit.py` + `wfx7_block.js` (`wrpUnit`, `wzIs`, `wraFastG`, `wraMove`, `WFX.ru`; off switch `UI.wraX=false`). The warp view keeps one repeat as its box (the clip is fitted to the width); the other repeats show the live preview in the same drag redraw. Gate test `tools/ui-tests/taskWRA.py` (port 8828): all six checks pass; six quick Complex edits on 4 repeats of a 3-minute file: 2 renders, final after 5.3 s (was 19.1 s). Item 10 of warp-audit.md (render only the used part of a long file) still helps repeats of a short loop from a long stem most.
