# Task ASR cheat sheet (review of the assistant's skills, 14 Dec 2026)
- Notes: docs/assistant/skills-review.md (wave 1 items 1 to 20, wave 2 items 21 to 39, what needs Ilja's ears). Numbers: docs/assistant/production-skills.md.
- No block of its own: the fixes live in the skills' blocks (tools/edits/acm, apx, asg, axc, atb, amk, arf; re-run each `<task>_edit.py`).
- Tests: tools/ui-tests/taskASR.py and taskASR2.py (AL_CHROME=/usr/bin/google-chrome). Keep taskACM, APX, ASG, ASG2, AXR, AXC, AXS, ATB, AMK, ARF green (4 at a time).
- Rules every new skill follows: a question never edits (`AIS.ask(text)`); no analysis unless asked (`AMX.runs` counts renders);
  anything compared by ear is level matched by measurement (`asgMatch`, `apxLevelMatch`, `atbBassMatch`, `atbSpaceMatch`); thresholds come from measured level;
  never write notes over another clip (swap the old clip out with `ATBO.unclip`, or use a free place).
- Rules must only take sentences that ask for the skill: test a list of look-alike sentences ("put the chords into bar 9", "add a ride cymbal",
  "for reference, ...") against `<SKILL>_HOOKS.rule` before release. Skills ahead in AIS.list see every sentence first.
- Device level facts: Compressor adds +2.6 LU at makeup 0 (thr -20, 2:1); Saturate +8.5 LU at 5 % drive, mix 40 %; comp makeup has no negative range (use the next device's `out` or the track Gain).
  Width scales the side signal (mono loss after widening = 10·log10(1 + g²·side/mid)). A clip Volume dot acts before the track's devices and lifts at most +2.5 dB.
- New devices by feature: `FXDEF.glue` (Glue Compressor), `FXDEF.dbus` (Drum Bus), PR 621.
- Variant sets (ATB) hold the song's own objects: they carry `C.S` and are dropped when `S` is replaced (`atbLive`).
- Open: monthly stop per AI (shell), level matched Amount slider A/B, bass lock on an audio kick, spaces returns stay after remove.
