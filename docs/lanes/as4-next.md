# AS4 (Proxima Centauri panel, type 'acen', page side) cheat sheet, at most 40 lines
Owns the index.html blocks 'task AS4 C<n>' (names as4*, ACEN_NAME, AS4, AS4P, AS4CK, AS4_HOOKS), tools/feature-lab/as4/, tools/ui-tests/taskAS4_<n>.py.
Never native/ (AS3), never tools/as-lab (AS1, AS2). Shown name Proxima Centauri (ACEN_NAME); id 'acen' stays.
Contract: docs/alpha-centauri-instrument.md section 2; cockpit drop-in: tools/as-lab/as_cockpit.js + docs/alpha-centauri-cockpit.md.

## Done
- C1 (v0.784): entry, every id (AS4.p [min,max,def,unit,curve], AS4.sw, AS4.init), presets AS4.PRE, State B, fx:acen:<id>,
  automation, NI_SMPI sample (t.inst.buf + sname), commands inst.acen.*, silent web engine.
- C2 (v0.785): plain panel (as4Panel), emitter field, drag-to-aim, Config/Selected.
- C3 (v0.796): block = as_cockpit.js verbatim + c3_block.js. as4Panel wrapped: UI.as4View 'cockpit' (default) | 'plain';
  strip [data-as4v] cockpit/plain/pop (pop = devPop, 'Larger'). as4cIn (song -> cockpit: lsync Sync, w*sync 0/1, iso index,
  aims arrays), as4cSet (back). Report: nbMIn wrap, "di" layout [n, voices, ferr, abd, f1, f2, amp1..3, nf, flag bits, env, syl,
  benv (-1 = not sent), up to 48 wave points] (proposed to AS3, not in the engine yet). Frames: drawIV wrap + PX_HOOKS.busy
  as4cBusy; IntersectionObserver for on screen; opt.auto steps the level of detail. Dock: compact (aspect 560/300), window 900/420.
  Tests set UI.as4View='plain' in taskAS4_1/2.

- C4 (v0.804): c4.py builds docs/alpha-centauri-presets.json in (AS4J; AS4.PRE keys = as4Key(name), 'init' Default); as4Params, as4Tabs,
  as4cBar, as4Panel, as4Render reassigned in the C4 block; Preview data-as4h (AS4R.hear), plain drop zone [data-as4drop]; w1note/w2note.

- C5 (v0.811): c4.py LIFT=6 (preset Levels, AS3 R4b); c5 block: paEnum set wrap -> AS4CK.dirty -> as4cTick takes in (ck.changed). task AS4 complete.

## Next
- task AS4 complete (C5). End at once unless the log has new notes for AS4 (e.g. AS2's new as_cockpit.js: rerun c3.py, c4.py, c5.py).
- Open: AS3 isotope names and report; AS2 Wave notes in the cockpit.

## Anchors
- Edit: c1.py to c4.py (python3 tools/feature-lab/as4/c4.py index.html [VERSION]; c1.py cannot rerun once C3 is in); each goes after the previous block's end.
- Tests: tools/ui-tests/taskAS4_1..4.py index.html <out>. Smoke: NODE_PATH=$(npm root -g) xvfb-run -a -s "-screen 0 4000x2200x24"
  node tools/release-gate/smoke_electron.js --secs 20 --scen none (needs npm ci in desktop/). Lint: .deps/node_modules acorn.
- Perf: frame_budget.py --size gate --ab plain.html cockpit.html with an injected stand-in feed (see C3 log).
