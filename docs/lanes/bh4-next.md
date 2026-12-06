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

## Next
- P3 finds (6 Dec): drawViz (near 'function drawViz') draws every VIZ canvas each frame through VIZX[type]; report comes in
  via a wrap of nbMIn (e.dr[fxId], like pwgIn of task PW 3); PX_HOOKS={busy:[],read:[],wake,stat}. BH2: drRead holds 8 today.
- P3 own simple display from the report ('dr', 56 numbers, order in docs/lanes/bh3-next.md), PX_HOOKS scheduler.
- P4 BH3's drawing (docs/black-hole-display.md). P5 presets (docs/black-hole-presets.json), sidechain picker, Hawking out.

## Notes
- Sidechain key: the engine reads f.p.sc.src (lane K's row) or f.p.src (Ducker style); P5 picks one (tell BH2).
- Screenshots: devices panel shows after AudioLab.build with fx [{type:'bhole'}] (do not click #fxHide: it hides it).
- Smoke: xvfb-run ... smoke_electron.js --secs 20 --scen none,keyboard (run in background, several minutes).
