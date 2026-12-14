# VE3 (value engine: engine parameter table and pv) cheat sheet
Design: docs/perf/value-engine-design.md (section 4, row VE3). Protocol: docs/native-state-protocol.md section 13.

## Done (14 Dec 2026, alengine 1.42)
- native/engine/core/param_table.h: ParamTable (mailbox per handle, per-node counters, one writer, the owner audio thread reads).
- engine_main.cpp block 'task VE3': pmapCmd, pvCmd, phCmd, pvApplyOwn (beside applyParams on both audio threads), pvSet, pvStatus.
  Tables are freed only in loadProject (audio threads off). quiesce() bumps pvEpoch: found places are looked up again.
- core/device.h Processor::setNum/numIdx/numAt, WorkletShell::callOff; core/graph.h ChainSlot::ramp + Chain::ramped (4 pieces of 32);
  instruments/instrument.h numRef/setRef.
- Shell: 'al:native-pv' (desktop/native-engine.js), nativeEngine.pv (preload.js), 'pmap' in COMMANDS.
- Page: block 'task VE3' (tools/edits/ve3/ve3_edit.py), VE_HOOKS.pv, switch UI.vePv (on by default since Ilja's 14 Dec rule 'fully integrated'; false = emergency fallback to params), counters VE_HOOKS.pv.stat().
- Checks: tools/native-lab/nb_pv_check.py (in ci_local.sh), native/tests/pv_stress.cpp (target alpvstress; TSan command in nb_pv_check.py).

## For the next tasks
- VE4 (page sends values): build the handle list once per structure send, call VE_HOOKS.pv.map(gen, list) after nbSend, then
  VE_HOOKS.pv.send(gen, [h, base, raw, ...]) per frame. Handles in "missing" stay on 'params'. Keep nbKnobs as the counted cross-check.
- VE7 (ModGraph): the value law reads Ent::base, hold and map; 'control' handles; exports get pmap + pgraph; pv must stop setting
  autoDirty for held handles (today pv behaves as params: a lane takes the value back at the next quantum).
- VE8 (report): Ent::out already holds the base that sounded, written by the owner thread.
- VE12: 'vst3' handles (VstFx has no settings object: numIdx is -1, values take the counted slow path and do nothing today).
- Never two engine changes in one native build. Run bash tools/native-lab/ci_local.sh before merging.
