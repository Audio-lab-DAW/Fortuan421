# Task UPD (the in-app update bug, the user 4 Dec 02:43, his yes 03:18): cheat sheet
Prefix `updz` / `UPDZ` / `UPD_HOOKS` (the old update window's `upd*`, `uyw*` and task NB's `nbu*` stay as they are).
Edit: `python3 tools/feature-lab/upd/upd_edit.py` (re-runnable) puts `upd_block.js` (`const UPDZ=...`) before the main block's closing `}`, before
`{const u=document.querySelector('#bUndo')`. The page's consts (UPD, UYW, NBU, PJ, BUSYN) live in that block: code after it, and
the shell's executeJavaScript, cannot see them (main.js reads `window.AudioLab.version`).

## The cause (v0.599)
- FULL UPDATE (Native Test): after the download the shell quit through askQuit -> the page's quitCheck -> "Save before quitting?"
  (#cdlg, z-index 9700) UNDER the update window (#updDlg 2147480500, #uywM 2147480400): nothing visible happened. The second
  Update click hit askQuit's "Quit again = quit now" and started a SECOND swap script.
- Windows app (al:install-app) had the same hidden question.

## The flow now
- Page: download first, then `updzRestart(kind, v, run)`: busy (uywBusy, NBX.busy, NBR.on) -> waits and says so (card + window);
  dirty songs -> one "Save and restart now?" above the windows (class `updzTop`); then `run()`; 25 s without a restart -> Try again.
- PAGE: main.js applyContent (updRecover from meta.json, reloadIgnoringCache once, updVerify -> `updApplied`, al:update-applied).
- FULL: native-update.js install({prepare:true}) -> prepared.json; al:nu-restart -> swapOnce + quitNow (main.js updQuitNow, no
  question). Swap script: lock (work/swap.lock), refuses with no NEXT; state.json has the pid; readLast says ok only when
  app.getVersion() >= to.shell.
- Old shells: install() without prepare still works; the page answers their quitCheck (UPDZ.go) and raises #cdlg otherwise.

## Tests
- `node tools/engine-tests/updater/upd_full_test.js` (9), `native_install_test.js` (12), `native_feed_test.js` (13).
- `xvfb-run -a node tools/ui-tests/taskUPD_electron.js` after `node desktop/scripts/sync-app.js` (21 checks, two starts).

## Next (not built)
- The page full-update flow is tested through the shell module only (the dev Electron is not a Native Test app).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
