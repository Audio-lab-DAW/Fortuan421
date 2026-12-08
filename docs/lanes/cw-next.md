# Task CW (continuation worker, prefix cw): cheat sheet
Continues task API's work on the user's Claude plan while the API credit and Gemini quota are empty (the user, 8 Dec 09:37).
Rules: docs/lanes/api-lane-prompt.md + api-takeover.md (one worker, log 'task CW'). End at once if a 'task API' commit is newer than
'task API: credits empty' (88f8834, 8 Dec 00:04 UTC) within 2 h, or the newest 'task CW' commit is under 20 min old.
## State (8 Dec, run 2, v0.922)
- Speed (docs/perf/later.md): nothing cloud-side open. Row 15 waits on a Mac report; task PR3 is working the mixer's cost from
  Ilja's Mac report right now (v0.911-0.914): do not touch the mixer's speed while PR3 pushes. Rows 7 (cloud-only), 9 (Chromium
  flags, needs the native app on the Mac) and 32 (Mac A/B) are not cloud work.
- UP round 18: areas 1 to 4 clean; newest parts to v0.922 (PR3 mixer, LSP 22 header well, UPDQ question = new taskCW_1) clean. Area 5 clean too. Next: area 6 (taskUP_6, 14), then 7 and 8, then R19 from the newest parts.
- QA: the v0.908 nightly's 5 'regressions' (taskFT_C3c, taskFT_F23, taskNP_21, taskXT_DL6, loopbar) all pass alone on v0.914;
  they failed only when run 8 at a time on 2 cores here too (timeouts, timing): runner load, no app change. Recheck after the next nightly.
## Tips
- This machine: 2 cores. Run UI tests ONE at a time (8 in parallel = page.goto timeouts and timing fails).
- Test call: python3 tools/ui-tests/<t>.py index.html <scratch out dir>; screenshots land in the out dir.
- Never `git add -A` after UI tests; backlog-log conflicts are appends (drop the markers).
