# task CHL: clip corner handles + selection look (Ilja, 13 Dec 2026)
- Edit script: `python3 tools/edits/chl/chl_edit.py .` (idempotent; block chl_block.js goes after the CRP block). Off switch: `UI.chl=false`.
- Handles (Ilja's pick H1, Logic): no corner notches (ftS2Mark no-op). Side edges split: upper half = repeat (loopn/loopl, loop cursor), lower half = resize (res/resl). Repeat groups: inner seams stay moves, outer edges always repeat.
- Fade handle = round dot on the name-strip line, 11 px in from the edge (chlDot/chlFz); drags keep the grab offset (chlOff).
- Hover hint (chlEdges): dotted line + loop arrow on the upper half, plain line + bracket on the lower half, inside the clip.
- Selection (pick S1, Logic): light name strip with dark text (chlName), body +5.5 % white only; no frame.
- Test: `python3 tools/ui-tests/taskCHL.py index.html [shot.png]` (port 8797).
