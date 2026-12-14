# Task ASR cheat sheet (review of the assistant's skills, 14 Dec 2026)
- Notes: docs/assistant/skills-review.md (what was wrong, what it does now, what needs Ilja's ears). Numbers: docs/assistant/production-skills.md.
- No block of its own: the fixes live in the skills' blocks (tools/edits/acm, apx, asg, axc; re-run each `<task>_edit.py`).
- Test: tools/ui-tests/taskASR.py (AL_CHROME=/usr/bin/google-chrome). Also keep taskACM, APX, ASG, AXR, AXC, AXS green.
- Rules every new skill follows: a question never edits (`AIS.ask(text)`); no analysis unless asked (`AMX.runs` counts renders);
  anything compared by ear is level matched by measurement (`asgMatch`, `apxLevelMatch`); thresholds come from measured level.
- Device level facts: Compressor adds +2.6 LU at makeup 0 (thr -20, 2:1); Saturate +8.5 LU at 5 % drive, mix 40 %; comp makeup has no negative range (use the next device's `out` or the track Gain).
- New devices by feature: `FXDEF.glue` (Glue Compressor), `FXDEF.dbus` (Drum Bus), PR 621.
- Open: monthly stop per AI (shell), level matched Amount slider A/B.
