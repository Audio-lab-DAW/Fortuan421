# Task CW (speed lane, prefix cw): cheat sheet
Since 8 Dec CW = the SPEED lane only (docs/perf/later.md rows); polish rounds are task CU's, tests task CT's. One worker, log 'task CW ...'.
Rules: CLAUDE.md, docs/lanes/api-lane-prompt.md, api-takeover.md. End at once if the newest 'task CW' commit is under 20 min old.
When every row of later.md is done: log 'task CW complete'; later runs end at once.
## State (9 Dec 01:45 Brussels, main after v0.933)
- Done/closed: 1, 2, 3, 4, 5, 6, 8, 10, 11, 12, 13, 19, 20 (cw20a), 21 (cw21a), 24-34 (audited or done).
- Open:
  - 15 (glass): the mixer layer's per-frame work. Task PR3 is rebuilding the mixer's glass now (v0.923-0.929: solid strips, cheap
    frosted glass, no glass behind the Mixer window). Do NOT touch the mixer while PR3 pushes; next run: check PR3's newest log entry,
    then measure the mixer with frame_budget (mixer open, playing) and see what is left; one shared glass context = research.md step 4.
  - 16, 17, 18: only after 15 step 4 (one shared context); low rank.
  - 22: needs the user (more wave detail zoomed in = a look and saved-format change, lane A's drawing).
  - 23: real virtual lists for mixer strips and track headers (lanes A and K own the rows); 23b content-visibility tried, no gain.
  - 7, 9 (native/Chromium flags on the Mac), 14 (task EQS's): not cloud work; 'NB needs' only.
- Note for lane A (from cw21a): #arr draws ~410 fillText a second while playing (clip names, bar numbers), 3-6 ms a second.
## Tips
- 2 cores: run UI tests and probes ONE at a time; kill stray chromium after a timed-out probe (pkill -f chrom).
- The app's names live in a closure: reach them with AudioLab.run(code) (eval in the app's scope), not page.evaluate.
- Proxima's cockpit internals are in asCockpit's closure: use AS4CK.ck.stats(), as4cSet + AS4CK.ck.changed(id).
- Probes: tools/perf/cw/*.py (cw20a knobs, cw21a text). Never `git add -A` after tests.
