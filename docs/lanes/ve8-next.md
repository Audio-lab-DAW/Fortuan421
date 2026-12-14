# VE8 (value engine: the engine reports the values) cheat sheet
Design: docs/perf/value-engine-design.md (section 4 row VE8; "VE8 status"). Protocol: docs/native-state-protocol.md section 15.

## Done (14 Dec 2026, alengine 1.46)
- Engine: block 'task VE8' after 'end task VE3' in engine_main.cpp: pvsubCmd, PvRep + pvReport (meter thread, every second period),
  pvMtWait (project load). mgOut: own 2/3 -> Ent::outAt(v, mgTag, mgStep), else outNow. mgTag/mgStep thread_local, set in tbWorker
  (slot w) and cuRender (slot a). Status "pvr", ready "pvr":1.
- param_table.h: Ent::rq[8] (tag<<32 | float bits), rqHead, viaRq, rqFirst (owner only), outNow/outAt/sounding.
- Shell: 'pvsub' in COMMANDS (desktop/native-engine.js). The meter line already goes whole to the page's port.
- Page: tools/edits/ve8/ve8_block.js (+ ve8_edit.py, after 'end of task VE4'), VE_HOOKS.rep, UI.vePvr (on by default), veStat().ve8.
- Checks: tools/native-lab/nb_pvreport_check.py (ci_local, timing retry), native/tests/pv_stress.cpp part 3, tools/edits/ve8/ve8_test.py.

## Rules that must stay
- No lock, allocation or text on an audio thread: outAt/outNow are atomics only.
- A value is never reported before its slot played (sounding), at most one bucket late.
- Only the command thread frees a table, and only after pvMtWait.

## For the next tasks
- VE10 (ring): VE_HOOKS.rep.sub(fn) gives [pid, v, ...] 30/s; base = the registry's value, ring from base to v.
- VE6 (controller tick): read VE_HOOKS.rep.get(pid) for feedback that follows modulation (only if the user asks; default base).
- VE9: graph targets become reported automatically once the page sends 'pgraph' with handles.
- A native UI later: speak 'pvsub' and read "pv"/"pvf" from the meter line.
