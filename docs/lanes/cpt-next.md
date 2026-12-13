# CPT (Pitch tool on the clip) cheat sheet
- Block tools/edits/cpt/cpt_block.js after `end of task CPE` (cpt_edit.py, idempotent; also puts "On the clip" in the CPE device header,
  which is in cpe_block.js too). Test tools/ui-tests/taskCPT.py (port 8803). Docs: docs/clip-devices.md "Pitch tool on the clip".
- Wrappers: lgzTh, lgzHdr, drawClipC, drawClip, drawArr, lgtAct, cdmItems. Never edit those functions themselves.
- Off UI.cptX=false. State CPT {on,c,t,v:{p0,p1},G,mode:'p'|'fm'|'g'}.
- Next ideas: move/stretch notes in time on the clip, pitch drawing pen, clip-only redraw while dragging (like WZ stage 3), warped clips
  (the time map is linear like the device's), looped clips show notes on the first pass only.
