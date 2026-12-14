# VE7 (value engine: the engine's modulation graph) cheat sheet
Design: docs/perf/value-engine-design.md (section 4, row VE7; "VE7 status" at the end). Protocol: docs/native-state-protocol.md section 14.

## Done (14 Dec 2026, alengine 1.45)
- native/engine/core/mod_graph.h: ModGraph (Lane = target, Src, Route, controls, LaneSt/SrcSt atomics, laneAt, mapV, srcVal, carryFrom).
- engine_main.cpp block 'task VE7': resolveAuto ('auto' -> graph), resolveGraph ('pgraph'), applyAutoSet (THE VALUE LAW), applyAutoStand
  (the song stands), mgTakeNext, mgInstall (carry-over + ParamTable::Ent::tgt flags + hand-over), pgraphCmd, pxCmd, pgStatus, mgOut (VE8's hook).
  pmapBuild (shared by pmapCmd, loadProject, bounce), pvPost, pvTake. Eng: mgLast, pgOn, pgText, pmapText, pmapGen.
- param_table.h: kind CTL, Ent::tgt, owner fields cur/curN (set in take()).
- Shell: 'pgraph' in COMMANDS, {gen, x:[...]} on al:native-pv = 'px', bounce passes pmap/pgen/pv/pgraph.
- Page: block 'task VE7' (tools/edits/ve7/ve7_edit.py), VE_HOOKS.pg {can,on,set,px,bounce,stat}, switch UI.vePg (on by default).
- Checks: tools/native-lab/nb_graph_check.py (in ci_local.sh), ve_same_check.py rows pv and pgraph.

## Rules that must stay
- nb_auto_check.py and nb_slf_check.py pass unchanged; an 'auto' export is byte for byte what 1.42 wrote.
- No lock, allocation or text on an audio thread. State another thread reads is an atomic (SrcSt, LaneSt, rs).
- Only the command thread frees a graph or a table; tables only at a project load.
- A control stands before the targets it drives in ModGraph::lanes (resolveGraph makes the controls first).

## For the next tasks
- VE8 (report, alengine 1.45, its own build): read Ent::out for handles with Ent::tgt; mgOut(entry, value, own, frame) is where to
  store slot-aligned values for the playback path (own 2); plain handles' out is written in pvTake.
- VE9 (page): after every pmap call VE_HOOKS.pg.set(gen, graph) with "b" for every target; px for Envelope/Sidechain/Pressure/Vector Map;
  exports: Object.assign(o, VE_HOOKS.pg.bounce(gen, list, values, graph)); "idle":1 once the page stops computing stopped modulation.
- VE11: native Envelope/Sidechain/Pressure = new Src types evaluated in the source pass of applyAutoSet (thread of the source's track).
- VE12: 'vst3' handles.
- Never two engine changes in one native build. Run bash tools/native-lab/ci_local.sh before merging.
