# Lane Q cheat sheet (task WS, start screen, prefix ws). Updated 28 Nov 2026.
Start screen complete (WS-3 logged). Nothing is left to build; the scheduled task has nothing more to do.

## Done and on main
- WS-1/WS-1b (start screen, Settings row), WS-F (song data out of index.html into tools/test-songs/; R0: only projects the current format opens are listed),
  WS-2 (22 drawings, Mandelbrot zoom as PH4), WS-3 (26: round 3's drum3, string3, hydro3 and the blue rose curves).
- Each is one edit script in tools/design-lab/ws/ (wsf_edit.py, ws2_edit.py, ws3_edit.py) and a release script (release_wsf.py, release_ws2.py, release_ws3.py);
  both are idempotent and re-run on a fresh index.html. Drawings live in WSR4 (round4/, round5/r5_frac.js, round6/r6_rose.js).

## Notes
- Tests: taskWS_1, taskWS_1b, taskWS_2, taskWS_F read the set from WS.SET (26 now). taskWS_2's Mandelbrot timing check can flake on a loaded machine (max call under 6 ms).
- Pushing: the new repository name is refused for a scheduled run's git proxy; the old name (https://github.com/Audio-lab-DAW/audio-lab-beta) pushes fine.
- main moves fast: re-run the release script on a fresh main with VERSION = highest + 0.001, then push at once.
- If the user wants a drawing removed or added: one entry in WSR4 (FN, PAL, BAND, NAME, SET); Settings follows WS.SET.

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
