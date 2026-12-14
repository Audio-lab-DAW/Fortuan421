# Value engine, task VE2: one paint pass (page)

14 Dec 2026. Row VE2 of docs/perf/value-engine-design.md, section 4. Code: `tools/edits/ve2/ve2_block.js` (block `task VE2`, appended inside
the main script after VE1, wrappers only), edit script `ve2_edit.py`, test `ve2_test.py` / `ve2_test.js` (Heavy song, headless, 400 automated parameters).

## What changed
Five painters searched the whole page for controls (`document.querySelectorAll('[data-c]')`) every time they ran and compared each control's value
with what it showed: `mglPaintAuto` (automation playing), `pcaPaint` (modulators, clip envelopes, PW 4b slow branch), `culKnobRow` (a header row
scrolled into view), `pwauPaint` (421Thalamus playing the lanes) and `ctlPaintId` (every Push knob tick and learned MIDI move). A sixth one was found
while measuring: `tgVolPaint` (a group's level repaints its member tracks' faders with `paintSel`, two page searches per member, every frame while a
group's volume is automated). At Heavy with automation playing that was **48 page searches a frame**.

Now one element index holds every control element, by control id (`data-c`), by parameter id (VE1's `vePid`) and the pinned-window copies (`pn:`).
One `MutationObserver` keeps it current (added subtrees and `data-c` changes; removed elements are dropped at the next pass; records still pending
when a painter runs right after a render are taken first with `takeRecords`). All six painters paint from the index with the same compare as
before (`el._mglV`, task MGL), the same skips (rows out of view, CUL 4) and the same counters (MGL, PCA, PWAU, VE0).

## Switches
- **On by default** (Ilja, 14 Dec: fully integrated, nothing half-baked). `UI.vePaint=false` is the emergency fallback: the observer disconnects
  and every painter runs its old search.
- `UI.veX=false`: no cross-check.

## Cross-check
Once a second while painters run, the index is compared with one real page search (`VE_HOOKS.cross('ve2.index')`, `veStat().ve2.x` / `xbad`);
a difference is counted and the index is rebuilt from that search on the spot. The test also compares every visible control's value with what it
shows after 120 frames of playback: 0 stale.

## Not done, on purpose
- **No dirty walk yet.** A pass that looked only at the parameters set since the last one (VE1 set events) was built and measured; its cross-check
  caught a fader it would have missed (`tgVolSet` writes member tracks' `vol` directly, with no set event). Until every writer goes through the
  registry (VE5, VE9) the pass compares every indexed control: 0.06 ms at Heavy (0.2 to 0.3 ms with the search). Engine-reported values (VE8) use
  `VE_HOOKS.paintPid`, which touches only that parameter's controls.
- `paintSel` and `paintAll` are `const` arrows in the main block and cannot be wrapped. They run per event (a click, a panel render), not per frame.
  The two Push/Mackie existence checks (`document.querySelector('[data-c=..]')` in `p1` and `mcSet`) are VE6's area.
- No new `requestAnimationFrame` loop: the painters are already called from the one frame batch (paApply, mlTick, modTick). The one rAF in the block
  replaces `tgVolPaint`'s own frame (same one frame, no search).

## API for later tasks
`VE_HOOKS.els(cid)`, `VE_HOOKS.elsP(pid)`, `VE_HOOKS.paint(root?)` (one pass), `VE_HOOKS.paintPid(pid)`. Counters `veStat().ve2`: `pass`, `seen`,
`painted`, `build`, `sub` (added subtrees scanned), `add`, `rm`, `attr`, `mut`, `qsa` (searches made by VE2 itself: the build, added subtrees, the
cross-check), `scope`, `byp`, `x`, `xbad`, `id` (ctlPaintId calls), `tgv`, `err`.

## Numbers (headless cloud CPU, swiftshader)
- Heavy, 400 automated parameters, 120 frames playing: whole-page searches for controls 48.0 -> 0 a frame (plus the cross-check, once a second);
  painter time 4.7 -> 4.2 ms a frame (most of it is `paintCtl` itself); stale controls 0; index cross-check clean.
- One whole-page pass with nothing changed: 0.20 to 0.30 ms -> 0.06 ms.
- `frame_budget.py --ab` small: run in both orders, new vs old within 1 % (the small song has no automation, so no gain is expected there).
