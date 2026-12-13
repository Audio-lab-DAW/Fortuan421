# Task WZ: warp in the arrangement (Warp tool + magnifier)
Ilja 13 Dec 2026 19:00: mix of the Warp tool (C) and the magnifier (D), menu floating under the clip. Plan by Fable: /mnt/project-files/warp-arrange/magnifier-plan.md.
- Source: tools/edits/wz/wz_block.js + wz_edit.py (re-runnable: `python3 tools/edits/wz/wz_edit.py index.html <version>`). One hook in lane A: the warp-marker drag calls `wzSnapB` (unchanged when closed).
- Test: `python3 tools/ui-tests/taskWZ.py index.html [shot.png]` (opens, 60 % middle, double-click top/bottom, 1/16 drag snap, right-click removes, side press closes).
- How: the middle IS the normal view (V.x/V.ppb set on enter, kept by a clampV wrapper); sides = two pictures from `ovwBase` with a swapped view (`wzSides`), pasted after each draw (`wzBlit`), refreshed when V.y/sizes/undo count change (not during a drag, 250 ms apart). Tiles forced full while open (UVT.force).
- Off: UI.wzX=false; never opens in Lightest. Snap: UI.wzSnap ('song' default, '1','0.5','0.25','0.125','t16','hits','free'), UI.wzHits (also snap to other tracks' hits).
- Headless numbers v1.325 (1500x800, dpr 1, software): full draw closed 5.1 ms, open 7.3 ms (side blits + rails), side refresh 8.2 ms.
## Next
- Stage 2: glide in/out from two snapshots (about 180 ms, three drawImage a frame), playhead border restart check on the Mac.
- Stage 3: drag frame repaints only the clip box (Fable measured 0.8 ms); live rubber-band waveform while dragging; time tag.
- Stage 4: clickable sides (arrHit/laneAt swap), hairline through all tracks, locked multi-clip warp.
- Ideas list waiting on Ilja: doc https://claude.ai/artifact/KTUCB6EUJ9VfiFbtNJuGmU (Round 2).
