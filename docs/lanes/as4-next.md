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

## Next
- C4: docs/alpha-centauri-presets.json (AS1, 20 presets) into AS4.PRE; isotope list Core, Hollow, Prime, Shard first (default
  'basic' today); sample drop on the plain panel too (cockpit's reactor already drops); a preview key; Render (Kick designer's).
- Then the user's notes; polish at 2194x1139 at 1.75x. Automation moving a value while the cockpit shows: call AS4CK.ck.changed(id)
  (not done: the cockpit shows it at the next panel build).

## Anchors
- Edit: c1.py, c2.py, c3.py (python3 tools/feature-lab/as4/c3.py index.html [VERSION]); each goes after the previous block's end.
- Tests: tools/ui-tests/taskAS4_1..3.py index.html <out>. Smoke: NODE_PATH=$(npm root -g) xvfb-run -a -s "-screen 0 4000x2200x24"
  node tools/release-gate/smoke_electron.js --secs 20 --scen none (needs npm ci in desktop/). Lint: .deps/node_modules acorn.
- Perf: frame_budget.py --size gate --ab plain.html cockpit.html with an injected stand-in feed (see C3 log).
