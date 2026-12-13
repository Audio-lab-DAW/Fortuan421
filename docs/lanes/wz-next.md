# Task WZ: warp in the arrangement (Warp tool + magnifier)
Ilja 13 Dec 2026 19:00: mix of the Warp tool (C) and the magnifier (D), menu floating under the clip. Plan by Fable: /mnt/project-files/warp-arrange/magnifier-plan.md.
- Source: tools/edits/wz/wz_block.js + wz_edit.py (re-runnable: `python3 tools/edits/wz/wz_edit.py index.html <version>`). One hook in lane A: the warp-marker drag calls `wzSnapB` (unchanged when closed).
- Test: `python3 tools/ui-tests/taskWZ.py index.html [shot.png]` (opens, 60 % middle, double-click top/bottom, 1/16 drag snap, right-click removes, side press closes).
- How: the middle IS the normal view (V.x/V.ppb set on enter, kept by a clampV wrapper); sides = two pictures from `ovwBase` with a swapped view (`wzSides`), pasted after each draw (`wzBlit`), refreshed when V.y/sizes/undo count change (never during a drag, at most every 120 ms). Tiles forced full while open (UVT.force).
- Off: UI.wzX=false; never opens in Lightest. Snap: UI.wzSnap ('song' default, '1','0.5','0.25','0.125','t16','hits','free'), UI.wzHits (also snap to other tracks' hits).
- Headless numbers v1.325 (1500x800, dpr 1, software): full draw closed 5.1 ms, open 7.3 ms (side blits + rails), side refresh 8.2 ms.
- v1.326 stages 2+3: glide (WZ.a, wzGlide: N = picture before, M = after, 180 ms, off with reduced motion / Live mode); drag frame draws only the clip box (canvas clip + PACR, tiles off for the call): headless 5.1 ms vs 10.6 ms full; time tag (wzTag) + #wzLine compositor line through all tracks.
## Next
- Check on the Mac: playhead crossing a side border (pxPhStop restart), glide smoothness.
- v1.327: live waveform while dragging (wzPrev: source peaks + bands laid out through the new points, drawing only; srcView wrapper only while WZ.dr; UI.wzLive=false off). Left: clickable sides, locked multi-clip warp.
- Make the drag frame cheaper still (the inner drawArr chain's fixed cost is most of the 5 ms).
- Stage 4: clickable sides (arrHit/laneAt swap), hairline through all tracks, locked multi-clip warp.
- Ideas list waiting on Ilja: doc https://claude.ai/artifact/KTUCB6EUJ9VfiFbtNJuGmU (Round 2).

## 13 Dec round 3-4 (v1.340, v1.342)
- v1.340: WZ.sel multi-select, Find hits panel #wzHits (c.warp.hs), suggestions wzSug, playhead to clip start, Shift slide (WZ.sl, wzSl*).
- v1.342: drafts per clip (WZ.org/WZ.dft by clip id, wzBegin/wzPark/wzApply), Apply + ✕ in the bar, click another audio clip (WZ.oc), taller track (lgzTh wrapper, UI.wzTall), loop follows clip (wzLoop, UI.wzLoop), restore wrapper keeps the view on undo, smhWarpItem wrapper adds the on/off switch, edit 1c grey marker lines in normal view.
- Next: locked multi-clip warp (research first), dragging clips in the squeezed sides, Fable design thread's simplification picks.

## v1.353 task WG: linked warp of several clips (Ilja 13 Dec: "Stay linked until Unlink")
- Block tools/edits/wg/wg_block.js + wg_edit.py (after the WQ block; run wz, wq, then wg), test tools/ui-tests/taskWG.py (port 8809, viewport 1500x1100).
- Data: c.wg={g,o,r}; o = source seconds against the group (from the unwarped clips at link time), r = star reference. Sync lives in a changed() wrapper (the member whose pts moved leads; the open clip first). Moving a clip is not a sync trigger.
- Wraps wzEnter (picked clips link; same-group click = switch), wzPark/wzBegin/wzApply (whole group), wzGeom/wzLoop (union), lgzTh (member tracks a bit taller), wzSug (merged or reference hits), warpQuantize, wzBarAct/wzBarPaint ("Linked: n ▾" menu: star, Unlink), wzDeco (shared lines + "linked" tag), wzSide (⌘-click). WZ_HOOKS.enter/leave/apply now point at the wrapped functions. Off: UI.wgX=false.
- Not done: member lines do not move live during a drag (only the open clip's box redraws), clip copies keep c.wg (they join the group).
