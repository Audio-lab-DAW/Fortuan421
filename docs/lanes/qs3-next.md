# QS3 (Quasar panel, page side, 'quasar') cheat sheet (at most 40 lines)

Owns: the 'task QS3' block in index.html (just before NB's "task NB FX run 47" note, after BH4's block), tools/feature-lab/qs3/,
tools/ui-tests/taskQS3_<n>.py. Never native/ (QS2). Contract: docs/quasar-instrument.md section 4 (+ docs/black-hole-device.md
section 4 for the hole's ids, read from BH4.p / BH4.lab / BH4.init, never copied). Top-level names start with qs; object QS.

## Done
- Q1 (v0.758): PRESETS.quasar (cat Drums, browser right after the Kick designer), LOGO, IPRE (5 starter presets: Init Merge,
  Ringdown pluck, Perseus drone, Kepler disk, Star falls in), PZDEV.quasar = qsDev, every id on t.inst (qsParams; the effect's
  0/1 switches as numbers, trig/gnote/gsync/listen left out), units 'qs:*' via a fmt wrap, synth0/voiceOn: silent on the web
  engine + one toast, knobs 'fx:qs:<id>' -> automation 'c:<track>:qs:<id>' for every Quasar track (paEnum wrap, NBA_INST 'qs'),
  commands inst.quasar.add / setB / ab, still SVG picture (qsPic) with the 421Thalamus-only note. Test taskQS3_1.py (21 checks).
  Edit: tools/feature-lab/qs3/q1.py + q1_block.js (re-runnable, replaces the block).

## Layout facts
- The device frame (lane I) moves .devb's children into .dfv and forces flex column: '#fxin .qsd .dfv>div.qsbody' sets row.
- Device strip is ~246 css px high at 2194x1139: sections are columns of knobs, 3 rows each (grid-auto-flow column).
- In Light themes the device panel stays dark: use color inherit / var(--mut), not --tm-ink, inside the panel.

## Next
- Q2 panel polish: Fate and Event big; generators each with level first; hole sections fold (UI.qsFold); tooltips (real black
  hole + what you hear) for every knob; global row; AA text; Real scale read-out. BH4 P2 not built yet: reuse its section
  builder when it lands (BH4 needs: a shared section/knob builder function).
- Q3 display: PX_HOOKS frame scheduler, report from QS2 (NB needs an instrument report path, see qs2-next.md), BH3's drawing.
- Q4 presets (docs/quasar-presets.json by QS1), Render (as the Kick designer), preview key.

## Notes
- Screenshots: AudioLab.build + runCommand('inst.quasar.add'); light theme via TM_HOOKS.list().find(light) and tmApply.
- Smoke: NODE_PATH=.deps/node_modules xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js
  --secs 20 --scen none,keyboard (needs .deps playwright@1.63.0 + desktop npm ci; run in background, several minutes).
