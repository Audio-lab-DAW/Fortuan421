# Value engine, task VE1: registry, gestures, value versus edit (page)

14 Dec 2026. Row VE1 of docs/perf/value-engine-design.md, section 4. Code: `tools/edits/ve1/ve1_block.js` (block `task VE1`, last block
inside the main script), edit script `ve1_edit.py`, test `ve1_test.py` (Heavy song, headless). Wrappers only; no loop, canvas or box read.

## Switches
- `UI.veGest`: value versus edit. **On by default since task VE4 (v1.437)**, Ilja's 14 Dec rule (fully integrated); `UI.veGest=false` is the emergency fallback (every `changed(false)` runs the whole chain, as before). The 'nb' value path is task VE4's `pv` send, tested against a pretend 421Thalamus in tools/edits/ve4/ve4_test.py.
- `UI.veReg=false`: registry and events off, every wrapper passes straight through (default on: it only counts and notes).
- `UI.veX=false`: no cross-check scan.

## What is there
- **Registry** `VE.reg` (`VE_HOOKS.rec(pid)`): one record per PAREG id, kept across `paEnum` rebuilds: `{pid, e, ver, g}`. `e` is the current
  PAREG entry (get, set, spec), `ver` counts sets, `g` is the open gesture.
- **ct -> pid**: `VE_HOOKS.pid(cid)` (`vePid`). `hd:`/`hp:`/`mx:`/`ms` map to `t:..:vol|pan|sd-<return>` and `m:master`, the device panel's
  `fx:` ids through `ct2pa`. Every CT entry's setter is wrapped when it is registered (`CT.set`), so a control is a view of its parameter.
- **Events**: `VE_HOOKS.sub('set', (rec, src)=>..)`, `sub('touch', (rec, on, src)=>..)`, `sub('edit', ()=>..)`; each returns its off function.
  Sources: `user` (pointer drag, double-click), `wheel`, `midi` (anything inside `ctlMsg`), `link` (a setter called by another setter),
  `prog` (automation, modulators, macros, presets: whoever calls a PAREG `set`). `VE_HOOKS.drain(fn)` empties the set of parameters set since the last drain (VE2, VE4).
- **Gestures**: pointer down to pointer up on a control; a wheel step or a controller message opens a timed one (ends 300 ms after the last);
  `VE_HOOKS.touch(pid, on, src)` for real touch sensors (VE6: Push encoders, Mackie faders). A pointer gesture whose pointer-up never arrives is ended within 0.1 s.
- **`VE_HOOKS.set(pid, n, src)`** (`veSet`): the one way to set a parameter (0..1). Hand source in a gesture = value, edit at the end; hand source
  outside one = one edit; program source = value. It does not repaint (VE2).
- **Value versus edit**: with `UI.veGest` on, a `changed(false)` called from inside a registered control's setter while its gesture is open is
  counted, runs `VE_HOOKS.onValue` and returns. The real chain runs once at the end of the gesture, or after the hand rested 1 s. Every other
  `changed()` call passes. `VE_HOOKS.noHold.push(cid=>true)` keeps a control on the old path (the clip device panels `fx:cdv|cpe|cdg|cdf|csl` already are).
- **Counters** `veStat().ve1`: `by` (sets per source), `tb`/`te`/`late` (gestures begun, ended, ended by the watchdog), `held`/`pass`/`struct`/`flush`/`rest`,
  `unk`/`unkBy` (hand sets on controls with no pid), `noreg`, `outer` (still the outermost `changed` wrapper), and the cross-check `miss`/`missBy`/`missIds`
  (a value moved with no set event and no `changed()`: a writer that goes round the registry) and `missEdit` (moved with a `changed()`: presets, undo).
  Also reported as `VE_HOOKS.cross('ve1.miss', ..)`.

## The `changed` wrappers: value or edit
`VE_HOOKS.onValue` is a list of named entries; a later task replaces one by its `k`.

| Runs for a value (`onValue`) | From wrapper | Replaced by |
|---|---|---|
| `nb`: `PWKN.gen++`, `nbKnobs` | task PW 4a (52607), NB (52503) | VE4 (`pv`) |
| `web`: `sgSoon`, `liveKeysRevoice` / `liveRevoice`, `sndLvAll`, `grwSendP` | base, 14243, 14253, 16113, 18474 | VE13 (`veWeb`) |
| `ctl`: Push repaint in 60 ms, `mcSoon`, `lpSoon`, OSC feedback | 41042, 41470, 41618, 61322 | VE6 (one tick) |
| `ui`: `dirty=true` (arrangement, live value line), `mdHgPaint` | base, 46626 | VE2 (painter) |

Edit only (skipped during a gesture, run once at its end): the base's `xfadeSync`, `mapSchedule`, `warpSync`, tab dirty mark and save timer;
`lfMsFix`, `NC.rev`, `cabChanged`, clean switch (`chsSig`, structural), pin leave/enter, `bgfWatch`, `ASC.gen`, `DSP1.rev`, `LTRA.chk`, `ltMonW`,
`LTPH.gen`, `sqScan`/`sqSync`, `UVX.ver` (glass scene), `uvEwSync`, linked clips (`lkCheck`), `ftF8Soon`, `ftSqWatch`, `xtuHeal`, `xtSyChg`,
`nbAutoSync`, `nbVbFix`, the FT 22/28/X11 panels, `tlNormAll`, `MLF.ver`, the clip device panels (`cdvPaint`, `cpeWin`, `cslPaint`), `wgSync`, VE0's counter.
Seen by design: the Map and the glass refresh when the knob is let go, not during the drag.

## Not covered yet (old path, counted)
- Controls that are not CT entries: macro knobs (`[data-mi]`), instrument pictures (touch engine), device graphs (EQ dots). They call
  `changed(false)` per move as before. `veStat().ve1.missBy` shows which write without an event.
- Push encoders that write a value without a CT or PAREG setter keep the full chain (VE6 gives them `veTouch` / `veSet`).
- **The PACT gap** (instrument knobs exist only after their panel was shown once) stays for instruments without a parameter table: their
  controls are born inside `renderFx` (one function with about 80 wrappers, ids not track-qualified), so they cannot be listed without drawing
  the panel. Venom, the physical instruments, Proxima Centauri and QS already register without the panel through their own `paEnum`
  wrappers; the rest should get the same from the scene skeleton in VE4, which needs each instrument's keys for the handle map anyway.
- Master-chain effect knobs have no PAREG id (`paEnum` lists tracks only): counted in `unkBy.fx`.

## Numbers (Heavy song, 64 tracks, 1078 parameters, headless cloud CPU)
- 40-step knob drag: edit chain runs 40 -> 0 during the drag + 1 at the end; frames during the drag 4.6 -> 19.3 a second (track volume 4.4 -> 19.6).
- Cost with the switch off: one set +0.13 to 0.27 µs, `paEnum` +0.2 ms per rebuild (1 a second), cross-check about 0.2 ms four times a second.
