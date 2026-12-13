# Task WQ: quiet warp view ("Quiet until you reach", Ilja 13 Dec 2026 20:25)
Look only, on top of task WZ (which keeps every press, drag and key). Proposal page: https://claude.ai/artifact/UUTKJbrfxmaVG89TBcmVeZ (Ilja picked A).
- Source: tools/edits/wq/wq_block.js + wq_edit.py (`python3 tools/edits/wq/wq_edit.py index.html <version>`, run after wz_edit.py; the block sits right after task WZ's block).
- How: `wzDeco` is reassigned to `wqDeco` when `wqOk()`; `wzBarPaint` is wrapped (moves the setting buttons into `.wqm > .wqr`, adds the `.wqs` summary, lights Apply with `.wqd`). One guard in drawClip (`wqHide(c)`) hides the clip's own dark warp strip while that clip is in the warp view.
- Reveal state: `WQ.near` (marker under the pointer), `WQ.zone` ('top' = grid + ghost, 'bot' = hits + ghost), `WQ.gb` (ghost beat); set in `wqMove` (pointermove), one `dirty=true` only when it changes. WZ's rail y-bands are unchanged (top 12 px, bottom 16 px), just not painted. Reveal zones: top 22 px, bottom 24 px.
- Off: UI.wqX=false (v1.345 look); never on in Lightest. Test: `python3 tools/ui-tests/taskWQ.py index.html [shot-prefix]` (port 8806).
- Headless (1500x800, software), median of 5 alternating rounds: full frame 5.7 ms quiet vs 5.6 ms old look, so the same cost (an earlier single run that showed 5.9 vs 7.8 was noise).
## Next (not built)
- v1.349: on the warped clip the gain badge, bar count, edge signs, fade dots and gain square are hidden (drawClip wrapper sets WQ.h, small `wqH()` guards in drawClip, dsClipName, chlName, chlDeco, chlFadeH). The fade corners still react to a drag there.
- Still shown: the yellow border lines of the squeezed sides (wzBlit, task WZ).
- From the proposal page: stretch colour strip (Ilja did not pick it), cursor shapes, hold-key A/B, crowded markers merge, first-visits hint.
