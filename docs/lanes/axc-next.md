# Task AXC cheat sheet (the assistant chat as a console; AXC 2: grid, search drawer, context cards)
- Block: tools/edits/axc/axc_block.js, applied by tools/edits/axc/axc_edit.py (re-runnable; anchor after `end task ASG`). Wrappers only.
- Test: tools/ui-tests/taskAXC.py (AL_CHROME=/usr/bin/google-chrome; optional 2nd arg = screenshot path). Header cards: press with dispatch_event (start-up toasts sit over the panel top).
- State: `AXC` {on, tab, pal, f, hi, cmds, vis, grid, dr, picks, sup, pin, loopOn, song, vars}. Off: UI.axcX=false (old pill row and .aictx back).
- Source of truth stays `#aip .aiq` (hidden): aisChips (APX), asgChipRow (ASG) write buttons there; `axcSync()` rebuilds `.axcB` (A/B row `.axcAB`,
  list `.axcL`, tabs `.axcTabs` + Teach `.axcTe` + grid button `.axcGx`) and the grid sheet `.axcG` only when its signature changes.
- Groups: `axcKnown()` (chip text -> group + sub-line), else `axcGroup()`, else Sound. Own commands: Fix gain staging, Balance my mix, Master for streaming.
- Grid: `.axcG` replaces `.aim` while open (`#aip.axcGo`); Esc, the button or running a command closes it.
- Drawer: `axcDrawer()` on input (2+ chars, no slash): `axcPicks()` = commands + `axcVars()` + tracks ("@" or a word starting a track name), max 6.
  hi=-1 so Enter sends the text unchanged; Down/Up, Enter on highlighted, Tab fills in (`AXC.sup` keeps it closed until edited), Esc keeps text.
- `axcVars()`: phrases built from APX_MT/APX_DR/APX_AR/APX_SD and ASG_RX, each kept only if the rule's classifier maps it back (apxMasterGenre,
  apxDrGenre, apxArStyle, apxSdFind). Avoid "a/make/add/new" next to "drums" in ASG phrases: apxRule runs first and would write drums.
- Cards `#aip>.axcX` (`axcCtxRow`): Song (popover `.axcSp` = `axcCard()`, never analyses), selected (selT/TSEL), pins, loop (`axcBars`, inclusive),
  piano-roll clip, up to 3 tracks from the last edit's acts or the cached mix check. Pin = `axcPin()` (selects; 2+ pins fill TSEL).
  AXC 3: live. Master selected -> `Master` card (`data-axcx="mst"`, cached AMX_HOOKS.last() in the tooltip). Hooks: selectTrack, selMaster, hdrMark, renderHeaders (cover the bare `selT=` sites);
  `axcCtxRow` returns at once when `#aip` is hidden. Panel marker is `data-axc-on` (a `data-axc` on the panel swallowed every click: checkboxes could not toggle).
  `axcScope()` adds "Scope: tracks …; bars …." to AISYS. Refresh: aiRender, aiOpen, textarea focus, selectTrack, hdrMark.
- Simple mode (`UI.axsMode==='simple'`, class `axcSim`): no sub-lines in lists and tiles; drawer offers commands only.
- Ideas for later: slash commands with values (/gain -18), mix to-do list, report cards with A/B, drag a card into the text.
- AXC 4 (14 Dec 17:16/17:18): track tabs (AXC.hist, max 6, master '__m'; selection opens + marks current; press = selectTrack/selMaster, Shift = scope pin, × closes; renderFx hook catches direct selT changes). Clicks on .aim while a list/grid is open only close it (window capture; .aim dims via #aip.axcOpen). Undo per answer: m.uref = first undo snapshot of the answer (pushUndo counter), Undo steps back past it and marks later answers undone. Test tools/ui-tests/taskAXC4.py.
