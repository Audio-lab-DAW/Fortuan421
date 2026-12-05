# Lane N (SQ, sound quality, prefix `sq`): cheat sheet

**Sound quality complete** (v0.360). Done: SQ1 Hi-Fi switch (v0.296), SQ3 resample once (v0.310), SQ3b pitched read part a (v0.320) and part b (v0.329), R1 (v0.324), SQ4 true-peak Limiter style `tp4`, export safety limiter at -1 dBTP, export report (v0.360).

Next: nothing this week. Later, only when asked: Q16 shaped dither (check the 9 Wannamaker coefficients first); Q9 is task NB's. Native (NB) still needs SQTP (tp4 style + export limiter) and SQRD ported.

Code: `tools/engine-lab/sq/` (sq1, sq3, sq3b, sq3b2, sq4: each .js block + .py edit script; sq_r1.py edits SQ1 in place). Blocks in order SQ1, SQ3, SQ3b, SQ3b part b, SQ4 (each anchored on the previous end marker). Edit blocks in place, never re-run sq1.py.

SQ4 hooks: one guarded line at the top of al-limit's process (style 'tp4' runs `SQTP`), the style list entry, postProc's 5th argument `lim` (doExport passes `#exLim`, renderMix gets false), the report appended to export-info.txt, fxLat wrapped (look + 18 samples).

Hooks: `SQ_HOOKS.of/proj/reg/dc/chip/useAll/resample/resampleNow/warm/pitched/pitchedNow/warmPitched/tp/tpScan/exLimit/exReport`; `sqOf(device)` reads the quality; worklets get `P.sq`; `window.SQ_WL` (SQRD, SQR4, SQTP, SQTPH, SQHP).

Tests: tools/ui-tests/taskSQ1.py, taskSQ3.py, taskSQ3b.py, taskSQ3b2.py, taskSQ4.py. Before a push: lint + smoke (the Electron smoke does not start in the cloud container; use a Chromium start-and-play there).

Notes: lane L owns the worklets (our lines are guarded); lane K owns renderMix and fxLat (we only wrap); lane F the notifications (OV_HOOKS.notify).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
