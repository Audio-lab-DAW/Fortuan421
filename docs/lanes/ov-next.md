# Lane F (OV, overlays): cheat sheet (prefix `ov`)
Plan: docs/design-round-5-overlays.md section 5, picks `R2 D3 T3 N1 X1 K1`; later S16, S18, E20 (end of that doc). Edit scripts in tools/design-lab/ov/ (assert anchors; re-run on a fresh file).
## Done
OV1 v0.256, OV2a/b v0.278/286, OV8 v0.300, OV6a/b v0.316/319, S16 v0.347 (motion tokens), OV3 (done by lane H's wrapper, nothing to build), E20 for overlays (CSS media query + `ovStill`).
## Done later
N1 window reach and N2 bell in the top bar: v0.355 (ov_n12.py).
## Done later
OV4 part a v0.365: Tab trap, focus return, key hints on askChoice/askText (ov4.py).
## Done later (30 Nov)
H12 mixer view picker v0.380 and H13 bell list on real glass v0.381 (heavy list, both released; ov_h12.py). OV4 part b v0.382: Tab trap and focus return for every other .modal sheet (ov4b.py; no key hints, Esc is per dialog).
## Done later (30 Nov, run 2)
OV5 part b v0.399: liteNotice and updCard onto notify (ov5b.py); st11Note and updNote stay with their lanes.
## Done later (1 Dec)
OV5 rest v0.424: stem split Keep working card inside notify (ov5c.py); keep cards are not evicted.
## Done later (1 Dec, run 2)
OV7 part a v0.446: arrangement drop targets, start line, read-out (ov7.py; `#ov7`, `ov7*`). Left of OV7: keyboard pick-up (Space/arrows), mixer reference slot, device racks.
## Done later (1 Dec, run 3)
S18 v0.456: progress line `ovProg` (ov_s18.py), wired to export and project open. H12/H13 released earlier.
## Done later (2 Dec)
OV7b v0.477: Mixer window drop target for the reference song (ov7b.py, `#ov7m`). Left of OV7: keyboard pick-up, device racks.
H27 v0.467: Mixer window snap + ghost (ov_h27.py, `ovH27*`, `#mixWin .ovGh`, h27_test.py). H12/H13 already released (v0.380/381): skip. v0.468: live-session checks of the Mixer button, strip black layer and tooltip bar (h27_checks.py; tip bar tint without blur, ov_h27b.py). Next run: OV7 left first (keyboard pick-up, mixer reference slot, device racks); after that 'overlays complete'.
## Done later (2 Dec, run 4)
H31 a part 1 v0.482: visible strings renamed to Fortuan 4:2:1 (script /tmp only, list in backlog-log). Part 2 (main logo in About and start band) waits for docs/fortuan-brief.md (task SC). Tests asserting names updated.
## Done later (2 Dec, run 5)
H31 a part 2 v0.487: logo lockup in About and on the start band (ov_h31a2.py, `ovLg*`). H31 a complete.
## Done later (2 Dec, run 5b)
OV7 keyboard v0.488: command `arr.placeAudio` (palette). Left of OV7: device racks.
## Done later (2 Dec, run 6)
OV7c v0.493: device racks show an amber insertion line and one label (Move/Copy x to track, slot n) during a Mixer rack drag (ov7c.py, `#ov7d`, `ov7d*`). OV7 complete (arrangement, Mixer reference, racks, palette command `arr.placeAudio`). OV4: Keep working already in notify (v0.424); dialog read-outs belong to lane G. OVERLAYS COMPLETE.
## Next (one per daily run; two if small)
- Nothing left: log 'overlays complete' and stop. LM1 to LM3 wait with lane M.
- OV7 left: keyboard pick-up, mixer reference slot, device racks. E20 switch needs lane B hook.
- OV4 rest: "Keep working" sends a job to notify; read-outs.
- OV5 left: only lane G's `mdJob` pill (not mine).
- (old text) OV5: `notify({kind,text,action,keep})` replaces `toast`, `updCard`, `liteNotice`, job progress; stack of 3 (`LOOK.ov.cards`), drain 6 s paused on hover, log behind a bell, "Do not show again". Put `SG_HOOKS.card(job)` strips in the card; `#st11Note` (lane B) moves there.
- OV7: drop targets and caliper (X1) on arrangement, mixer reference slot, device racks, keyboard alternative.
- S18 progress line (a visible start within 100 ms). E20 switch "ignore system motion" needs a lane B settings hook.
- LM1 to LM3 wait for next week (lane M). Then log 'overlays complete' and stop (H12 and H13 are released).
## Notes
- Gate tools: `npm install --prefix tools/release-gate/.deps acorn@8.14.0`, `npm ci` in desktop/; lint `node tools/release-gate/lint.js` from repo root; smoke `xvfb-run -a python3 tools/release-gate/gate.py --quick --here --only c --scen none`.
- Clone lands on detached HEAD: `git checkout main`.
- Anchors: tokens `ovLook`/`ovMs` (~24294), menus `ovM*` (~25330), palette `ovPal*` (~27390), tags `ovT3*` (~28975); `askChoice` is the block anchor for new code.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
