# AS4 (Proxima Centauri panel, type 'acen', page side) cheat sheet, at most 40 lines
Owns the index.html blocks 'task AS4 C<n>' (names as4*, ACEN_NAME, AS4), tools/feature-lab/as4/, tools/ui-tests/taskAS4_<n>.py.
Never native/ (AS3), never tools/as-lab (AS1, AS2). Shown name Proxima Centauri (ACEN_NAME); id 'acen' stays.
Contract: docs/alpha-centauri-instrument.md section 2; cockpit drop-in: tools/as-lab/as_cockpit.js + docs/alpha-centauri-cockpit.md.

## Done
- C1 (v0.784): entry after Acid, every id (AS4.p numbers [min,max,def,unit,curve], AS4.sw 0/1, AS4.init words and text),
  presets AS4.PRE + as4Params, State B/A-B, fx:acen:<id> knobs, automation (paEnum wrap, NBA_INST 'acen'), NI_SMPI 'acen'
  (t.inst.buf + sname = the sample), commands inst.acen.add/setB/ab/abduct/loadSample, silent web engine, plain panel
  (as4Panel, folds UI.as4Fold), text box input[data-as4t], Abduct hold button, aim selects data-as4a.

## Next
- C2: complete plain panel: emitter drag field (e1x..e3y), drag-to-target for Waves/env 2, plain tooltips on every control,
  asel as three buttons, suboct as a choice, notes pickers only when sync is not Free, layout at 2194x1139.
- C3: asCockpit(host,S,R,opt) from tools/as-lab/as_cockpit.js: opt.isotopes = the 12 tables; aims comma list <-> array;
  PX_HOOKS.busy like BH4 P3 / QS3 Q3 (bhp3Busy, qsvBusy); report from the meter line ("di" under the track id, see QS3 Q3);
  switch Cockpit / Plain; measure tools/perf/frame_budget.py.
- C4: docs/alpha-centauri-presets.json (AS1), sample drop on the reactor, preview key, Render (Kick designer's).

## Anchors
- Edit: python3 tools/feature-lab/as4/c1.py index.html [VERSION]; inserted before "/* task NB FX run 47: the analysis devices".
- Test: python3 tools/ui-tests/taskAS4_1.py index.html <out>. Smoke: xvfb-run ... smoke_electron.js --secs 20 --scen none.
