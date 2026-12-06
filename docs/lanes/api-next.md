# Lane API next
- Queue done on 6 Dec (nightly failures, native and index.html reviews, three manuals). Queue empty again.
- QA lines left without an API note: taskLT_3a/3b_electron, RG2_electron (need Electron), LT_4, LT_5b, OV1, OV2b, PF_P5, SC_B, UF_3, UV_1, UV_3 (all machine-bound per QA's notes; rerun only if a line has a new idea).
- Open finding for lane PW: pwcWhy keeps 'ctx' once the web context is replaced (qa-queue, taskPW_3b).
- 6 Dec 2nd run: PW_4b added to the machine-bound list (lane PW to bisect if the gate shows it).
- Still failing nightly here, machine speed only: taskUP_17 (screenshot timeout), taskPX_2e (frame rate on 2 cores).
- Tip: never `git add -A` after running UI tests; they leave .png files (clean with `git clean -fdq -- '*.png'`). On rebase conflicts in docs/backlog-log.md both sides are appends: delete the marker lines.
- 6 Dec 3rd run: UP round 3 areas 4, 5, 6 clean (no change). FT2 has no card. QA has nothing new. Next standing: UP area 7.
- 6 Dec 4th run: UP round 3 area 7 clean (test wait raised). Next standing: FT2 (no card), QA (nothing new), then UP area 8.
- 6 Dec 4th run: UP round 3 area 8 clean too; round 3 complete. FT2 no card; QA nothing new. Nothing left to do until new lines are added.
