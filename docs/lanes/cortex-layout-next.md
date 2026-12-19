# Task CXL cheat sheet (Cortex layout, microphone, touchable picture)
- Block `task CXL` after `end task CX-U2` (it must come after CX-U2, which sets CRXR.paint again). Source tools/edits/cxl/ (cxl_block.js + apply.py).
- Test tools/ui-tests/taskCXL.py (14 checks, Chrome fake microphone). taskCXU1.py and taskCXM.py were updated for the new tabs.
- Tabs: Sound (Microphone, Model, Real instruments, Pitch over Tone, Output), Playing (Tracking, Loudness, Performer, Voices), Layers, Map, Train.
- Listen on sets inst.src='Audio' (task CXM did that); Listen off sets it back to 'MIDI' (CXL). "Plays from" menu in Tracking for sidechain.
- Picture: pointerdown on #fxin (capture), pointer captured by the canvas. Drag = morph (2 models) or mapx/mapy (3 or 4); press on a corner =
  model menu (openMenu, built from the device's select[data-phs=m?]); Harmonics view drag = hcount. Dials follow through paintCtl.
- Geometry in cxlGeo must match crxPaint2 (top 26, map 62 % wide). CXL_HOOKS={geo,state}. Off: UI.cxlX=false + reload.
- Not done: the effect version of Cortex gets the paint marks and the touch, but its panel layout is the kit's. Not tried on a Mac with a real microphone.
- Left from the device round: long dial labels can touch (Prism "Sweep depth").
