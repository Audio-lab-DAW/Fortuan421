# AK (audio fixes, the user's "yes audio fixes", 4 Dec) cheat sheet
## Done (v0.584)
- Settings, Audio: no Keep? countdown; changes stay; quiet line with Undo for ST10.SEC (8) s; Undo goes back one step only on click.
- 421Brain gets the chosen output: akNbDev (hook in nbSet's open), akNbOut after every change, 1 s watch; akSay = one sentence + "Play through <before>".
## Anchors
- ST10 in index.html (ask, what, bar, clear, keep, back, outChanged); block 'task AK' right after "end of task NB's block".
- Edit script tools/feature-lab/ak/ak_edit.py (re-runnable). Test tools/ui-tests/taskAK_audio.py (fake 421Brain, 16 checks).
## Open
- NB needs (a)-(c) in docs/backlog-log.md 'task AK' (mirror in page-nb.js, engine fallback, two buffers after a device change).
- taskST_S10/S11 have older failures unrelated to AK (#hqChk hidden, card list, Back to Listening click).

- task RN (5 Dec): the product is "Fortuan 4:2:1 Alpha" (one app, 421Brain always on; bundle id com.fortuan.421, productName/files "Fortuan 4-2-1 Alpha", settings '<appData>/Fortuan 4-2-1 Alpha'); the repo will be Audio-lab-DAW/Fortuan421 (fetch with the new name first, see CLAUDE.md). Old Native Test / AudioLab Pro names are superseded.
- The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay.
