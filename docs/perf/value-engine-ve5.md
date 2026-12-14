# Value engine, task VE5: recording, override and learn from events

14 Dec 2026. Row VE5 of docs/perf/value-engine-design.md, section 4. Code: `tools/edits/ve5/ve5_block.js` (block `task VE5`, after task VE1
inside the main script), edit script `ve5_edit.py`, test `ve5_test.py` (Heavy song, headless, about 2 minutes). Wrappers only; no loop,
timer, canvas or box read. Uses task VE1's registry and events (`VE_HOOKS.sub('set'|'touch')`).

## Switch
- `UI.veEvt`: recording, override and learn follow events. **On by default since task VE4 (v1.439)**, Ilja's 14 Dec rule; `UI.veEvt=false` is the emergency fallback (needs `UI.veReg` on, which is VE1's default).
- Cross-check change in VE4: with value versus edit on, a hand set counts as the edit for its follow-ups (other tracks' volumes a hand move drags along, the 'Heavy song finding' below), as `changed()` did before; otherwise `ve5_test.py`'s Write check counted them as miss.
  Off = nothing is subscribed and every wrapper passes straight through (one flag read). The switch is read at each `pmScan` (30 a second),
  so flipping it in a console takes effect within one tick.

## What changes with the switch on
| Before (guess) | Now (event) |
|---|---|
| `pmScan` compares ~1065 values 30 times a second; a changed value is taken as "the user moved it" if any pointer, wheel, key or MIDI happened in the last 1.5 s (`aqoUser`) | a set from a hand source (user, wheel, midi, push, mackie, osc, plugin, or a `link` set inside one) acts at once: write recording (`paRec`), "automation off" (`aqoOverride`), macro learn (`macLearn`), macro follow (`macFollow`), the "last moved" stamp (`AAPT`). It writes `PALAST`, so the loop finds nothing |
| Touch mode: held while any mouse button is down anywhere (`TL.ptr`), any Push encoder is touched (`tlPush`) or the value moved in the last 0.4 s; released by the next tick | held while the parameter's own gesture is open (VE1: pointer down to up, timed wheel / controller gesture, `veTouch` from a touch sensor); released and glides back **at the gesture's end** (measured: 0 ms after pointer up, before: about 700 ms) |
| MIDI learn target: the control under the last pointer down | also the control turned with the wheel |

## What the old loop still does (cross-check)
`pmScan`'s value loop still runs. What it finds moved went round the registry: macro knobs (`[data-mi]`), instrument pictures, EQ dots,
presets, undo, and a few writers that move other tracks' volumes after an edit. For those it keeps the old work (record, follow, learn,
stamps) with two limits:
- "Automation off" needs a hand on something **now** (pointer down, a wheel or key in the last 150 ms, a controller message in the last
  300 ms), not anything in the last 1.5 s. This removes the false "automation off" after a click elsewhere (`ovrSkip`).
- While a hand gesture on a registered control is open, the loop does not record, learn or switch off what it finds (`sSkip`); macro learn
  also ignores the loop for 1 s after a hand event. Before, macro learn could link to a value something else moved during or just after the drag.

## Counters `veStat().ve5`
- Events: `set` (all), `hand`, and what they did: `rec`, `ovr`, `learn`, `follow`, `stamp`, `rel` (Touch released at gesture end), `hold`
  (ticks a parameter stayed held by its gesture), `ml` (MIDI learn target from the wheel).
- The loop: `sRec`, `sFollow`, `sLearn`, `sStamp`, `sOvr`, `ovrSkip`, `sSkip`.
- Cross-check, per parameter per scan: `miss` (moved while a hand was active and no edit ran: should be 0 for registered controls;
  `missIds`), `edit` (same, with an edit: presets, undo, follow-ups of an edit), `prog` (moved with no hand: `progIds`). Also
  `VE_HOOKS.cross('ve5.miss', ok)` for every scan in a hand window.

## Test numbers (Heavy song, headless cloud CPU)
- Click elsewhere, then a value written round the registry within 1.5 s on an automated parameter: switch off = automation off (the old
  false positive), switch on = stays on.
- Drag of an automated fader (not armed): automation off from the first event.
- Write, armed, playing, 20-step drag: 17 points from events, the loop recorded 0, `miss` 0.
- Touch, playing: release 0 ms after pointer up (switch off: 683 to 762 ms). `veTouch` + `veSet('push')`: held through 600 ms of
  no movement while touched, released at `veTouch(pid,0)`.
- Macro learn from a drag links the dragged fader (the old loop could pick another track's volume that moved after the drag).

## Not covered yet
- Push encoders and Mackie faders send real touch only once VE6 calls `veTouch`; until then a controller-moved parameter stays held while
  any Push encoder is touched (as before) and its timed gesture otherwise ends 300 ms after the last message.
- Controls that are not registry entries (see VE1's list) still go through the loop's old work, so their recording and learn are the same
  as before; their "automation off" now needs a hand on something at that moment.
- `PASESS` (350 ms recording sessions, also used by `paApply` to keep playback off a parameter being written) and `AQO.g` stay: other code
  reads them (`paApply`, the PW 4b copy, FT follow, the Map's knob rest). VE9 (engine plays lanes, `hold` flag) replaces them; VE13 deletes
  the loop once `miss` stayed 0.
- Switched on together with `UI.veGest` in task VE4 (v1.439).
