# BH4 (Black Hole panel, page side, 'bhole') cheat sheet (at most 40 lines)

Owns: the 'task BH4' block in index.html (after Echo Tape's style block, never inside NB's block), tools/feature-lab/bh4/,
tools/ui-tests/taskBH4_<n>.py. Never native/ (BH2). Contract: docs/black-hole-device.md section 4 (ids), 5 (display).
Top-level names start with bh; the block's object is BH4.

## Done
- P1 (v0.754): ND('bhole') with every contract id (BH4.p knobs [min,max,def,unit,log], BH4.init switches + b:{}), group
  'Space & time' after Echo Tape, icon FXIC.bhole, logo, FXDESC getter (421Thalamus only note), pass-through web node,
  units via a small fmt wrap ('bh:off', 'bh:st', 'bh:oct', 'bh:bands', 'bh:turn', 'bh:inf'), Set B / A/B (btn + act,
  bhSetB, bhAB), commands fx.blackHole.add / setB / ab (XT_CMD_DYN), ids in docs/ids-devices.txt, resting picture bhDrawP1.
  f.p reaches 421Thalamus through nbFx as it is. Test taskBH4_1.py (16 checks). Edit: tools/feature-lab/bh4/p1.py + p1_block.js.

- P2 (v0.764): bhArrange (dv4 wrap) puts every control as a knob into .bhsecs > .bhs sections (BH4P.sec), switches in .bhsw
  grids; folds in UI.bhFold (first time BH4P.fold0); bhVis hides note pickers when Free and Grid unless trig Grid/Both.
  Tooltips BH4P.tip. Display vw 560. Device panel stays dark in light themes: colours from currentColor, not --tm-ink.
  Test taskBH4_2.py (15). Edit: p2.py (re-runs p1.py first) + p2_block.js.

- P3 (v0.775): BHP3 report store (nbMIn wrap, [n,56] or 56), VIZX.bhole=bhp3Draw: paints a cached canvas only on a new
  report or shown knob (key), else one drawImage; drawViz wrap sets BHP3.vt, bhp3Busy in PX_HOOKS.busy. BH_HOOKS.feed/stat.
  Test taskBH4_3.py (12). Edit: p3.py (runs p2.py only when P2 is missing; p1.py no longer re-runs on main) + p3_block.js.
  BH2 has no drRead for bhole yet (logged 'BH2 needs').

- P4 (v0.786): bhDisplay (tools/bh-lab/bh-display.js pasted by p4.py between marks; never edit in index.html) into a kept
  OffscreenCanvas per display (BHP4.cache), copied each frame; k=2 redraws capped 60/s; bhp4Busy; lod by own cost; bhp4Hole
  (BH_HOOKS.hole) for QS3. Test taskBH4_4.py (11). Edit: p4.py (runs p3.py only when P3 is missing) + p4_block.js.

- P5 (v0.797): FXPRE.bhole from the json (BH5.pre, slugs from names; 0/1 switches as booleans), FXMETA tips; Key track (f.p.src,
  bhPickSrc) in Horizon, Hawking to (f.p.hto, bhPickHto, bhHtoNew) in Hawking, nbScene wrap adds {from,dev}; nbFxP wrap sends dshow
  (bhShown: VIZ + cvVis). Defaults 12/1/13.6 in P1 (p5.py swaps them). Test taskBH4_5.py (17). Edit: p5.py + p5_block.js.

- P6 (v0.805, QS3's request): bhp4Hole(g,w,h,p,sc,{bare:true}) without read-out rows; returns {cx,cy,shadow,horizon,top,bottom}
  in points. Test taskBH4_6.py (11). Edit: p4_block.js, then p4.py and p5.py.
## Next
- task BH4 complete logged (6 Dec 20:30): end at once unless the log holds new notes for BH4 after that entry.

## Notes
- Sidechain key: P5 uses f.p.src (Ducker style).
- Screenshots: devices panel shows after AudioLab.build with fx [{type:'bhole'}] (do not click #fxHide: it hides it).
- Smoke: xvfb-run ... smoke_electron.js --secs 20 --scen none,keyboard (run in background, several minutes).
