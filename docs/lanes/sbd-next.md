# Task SBD (Samples tab of the browser drawer): cheat sheet

Ilja, 13 Dec 2026: "let's build a sample browser"; one system for all browsers. Split: SBX listening engine (Opus), SBD this tab (Fable), clip / pad "Find similar samples" (Sonnet, later).

## Where
- Block `task SBD` at the end of index.html's main block (after IBX, MXT, SBX). Source tools/edits/sbd/sbd_block.js, put in place by `python3 tools/edits/sbd/apply.py` (re-run on a fresh main, then bump VERSION). Off switch `UI.sbdX=false` (the old window opens again); also off when the drawer is off (`UI.ibxOn=false`).
- Nothing of `ftsb*` / `sbx*` is edited. Wrapped (reassigned): `ftsbOpen`, `ftsbClose`, `ftsbPaint` (any call repaints the tab; `true` = rows and status only), `ftsbPvPaint`, and `openBrowser` / `openFxBrowser` / `chgOpen` (they close the tab first). Called directly: ftsbPick, ftsbScan, ftsbRemove, ftsbSetMeta, ftsbUse, ftsbPvPlay/Toggle/Stop/Rate/Dec, ftsbAnRun, ftaSave; state FTSB, FTP, FTA.

## How it works
- `#sbd` is its own element (not `#ib`), so none of the instrument browser's key and click handlers see it. It takes the drawer's box from `ibxPlace` (CSS vars copied from `#ib`) and slides with the same 200 ms transform. Switching between the three modes is instant (`body.sbdSwap` turns the transitions off for that change).
- While it is open the old window is built, counted as shown (`hidden=false`) and never displayed (`.sbdHost`): the old code's "is the browser open" checks keep working.
- The chosen sample is `FTSB.sel`; a dragged row is `FTSB.drag` (the old drop handlers on the arrangement and the Sampler take it).
- List: `sbdBase` (name order, sorted once per library) -> `sbdFind` (search words, favourites, tag, colour) -> `sbdRun` (seed order from H.similar / H.similarTo, folder, kind, character words, Fits) -> `sbdRows` (only rows in view, rebuilt when the first or last index changes). Row = 30 px (`SBD.RH`), waveform = one SVG path from `a.pk` (path text cached in `SBD.wp`).
- Rows hold no `<button>`: the light engine treats every button in a room as a raised control, and the list changes too often for that. The room is `#sbd>.sbdS`; lamps are the lit bar buttons and chips (`sbdLit` after a change).
- Playhead over the big wave: one CSS animation as long as the preview (`sbdPv`), none in Lightest / Live.
- Hooks: `window.SBD_HOOKS={open,close,similar(entryOrAnalysis,name),clear,state}`; `FT_HOOKS.sampleBrowser.shown()`.

## Numbers (headless, 20 047 files)
List run 4 ms, with search 7 ms, with Fits 5 ms; rows 3 ms; whole repaint 5 ms; 366 elements in the drawer. Nothing runs while closed. cpu_rules_check: no count grew.

## Tests
tools/ui-tests/taskSBD.py (24 checks; makes its own sample files; works with and without task SBX in the page).

## Open
- Adding a sample still asks "Add as audio / Split into stems / Convert to MIDI" every time (the importer's question, `impAsk`).
- The Mixer-over-drawer rule (task MXT) only knows `#ib`.
- No button outside the drawer opens Samples directly yet (the Samples switch in the drawer and the command do).
- Sonnet piece: clip / Sampler pad -> `SBD_HOOKS.similar(H.analyseBuffer(...), name)`.
