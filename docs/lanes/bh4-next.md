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

## Next
- P2 panel layout: wide display + named sections (Mass, Horizon, Freeze, Redshift, Tidal, Spin, Disk, Photon ring, Hawking,
  Orbit, Space, global row Listen Mix Level Morph Set B A/B), folding sections, tooltips (black hole + sound terms),
  dark and Light, AA text. Today the frame puts all ~70 controls on one rail: the device is 2792 px wide at 2194x1139.
- P3 own simple display from the report ('dr', 56 numbers, order in docs/lanes/bh3-next.md), PX_HOOKS scheduler.
- P4 BH3's drawing (docs/black-hole-display.md). P5 presets (docs/black-hole-presets.json), sidechain picker, Hawking out.

## Notes
- Sidechain key: the engine reads f.p.sc.src (lane K's row) or f.p.src (Ducker style); P5 picks one (tell BH2).
- Screenshots: devices panel shows after AudioLab.build with fx [{type:'bhole'}] (do not click #fxHide: it hides it).
- Smoke: xvfb-run ... smoke_electron.js --secs 20 --scen none,keyboard (run in background, several minutes).
