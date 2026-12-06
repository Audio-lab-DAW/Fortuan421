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
  Edit scripts q1.py..q3.py re-runnable (q3.py re-puts all).
- Q2 (v0.770): qsPanel (block 'task QS3 Q2', q2.py + q2_block.js; q2.py re-puts Q1 first): Fate first (6 big buttons, a plain line
  for the chosen Fate or Event, Event, One-shot/Gate), Voice, Binary..Matter (level first, gold), 'The hole' strip opens BH4P.sec
  (minus QS.skip) each folding on its own (UI.qsFold: id -> open; hole sections start folded as BH4P.fold0), global last (Level,
  Morph, Mix, Set B, A/B, Render, Solar masses, Real scale + read-out below the frame's preset bar). Tooltips QSP.tip + BH4P.tip.
  Note pickers only when Sync is not Free (QSP.syn + BH4P.syn). Contract catch-up: bcurve added, rlen 25..1600 log.
  qsRender only toasts until Q4. Test taskQS3_2.py (18 checks incl. AA text and screenshots).
- Q3 (v0.780): qsvHtml canvas in the panel (block 'task QS3 Q3', q3.py re-puts Q1+Q2), report "di" via nbMIn wrap (QSV, qsvFeed),
  still part cached (qsvStill), moving part only on a new report (qsvMove), drawIV wrap -> qsvTick, PX_HOOKS.busy qsvBusy.
  QS1 tooltips in. Test taskQS3_3.py (19). Perf: tools/feature-lab/qs3/q3_perf.py (0.49 ms a paint, idle 0.003 ms a frame).
- Q4a (v0.788): Real scale read-out (qsRealTxt, qsRaise per dsp 11, report [7] wins via qsRepK), Event knobs QSP.evk (amber .qsevk),
  QS1's 4 tooltips. Test taskQS3_4a.py (14). Asked QS2 for report [14] (real spiral seconds).
- Q4b (v0.789): qsRender via npBxRender (QSR), qsTrim, Preview key (qsHearOn/Off, voiceOn). Test taskQS3_4b.py (13).
- Q4c (v0.800): QS1's 16 presets (q1.py fills @@QSPRE@@/@@QSJD@@ from docs/quasar-presets.json), qsGrp groups the menu. Test 4c (11).
- Q3b (v0.801): qsvStill paints BH_HOOKS.hole (qsvBH).
- Q5 (v0.808): BH_HOOKS.hole {bare:true} + its returned geometry (qsvGeo(w,h,I,bg), c.geo to qsvMove); report 15 numbers,
  [14] -> qsSpTxt 'real spiral: Y' (display and panel). Test taskQS3_5 (13).

## Layout facts
- The frame's preset bar (.dspr, absolute) covers the top right ~208 px of the device: the last column starts 34 px down.
- The device frame (lane I) moves .devb's children into .dfv and forces flex column: '#fxin .qsd .dfv>div.qsbody' sets row.
- Device strip is ~246 css px high at 2194x1139: sections are columns of knobs, 3 rows each (grid-auto-flow column).
- In Light themes the device panel stays dark: use color inherit / var(--mut), not --tm-ink, inside the panel.
- task QS3 complete logged (6 Dec 21:45). From now on end at once unless the log holds new notes for QS3.
## Notes
- Screenshots: AudioLab.build + runCommand('inst.quasar.add'); light theme via TM_HOOKS.list().find(light) and tmApply.
- Smoke: NODE_PATH=.deps/node_modules xvfb-run -a -s "-screen 0 4000x2200x24" node tools/release-gate/smoke_electron.js
  --secs 20 --scen none,keyboard (needs .deps playwright@1.63.0 + desktop npm ci; often times out in the cloud).
