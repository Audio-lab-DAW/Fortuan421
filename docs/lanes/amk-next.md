# Task AMK cheat sheet (measured mixing checks)
- Block tools/edits/amk/amk_block.js via amk_edit.py (re-runnable; anchor after `end task AXR`). Registered in AIS and moved to the front of AIS.list.
- Test: AL_CHROME=/usr/bin/google-chrome python3 tools/ui-tests/taskAMK.py (about 2 min). Doc: docs/assistant/measured-checks.md.
- Hooks: AMK_HOOKS.{phase, phaseCore, mono, monoFix, width, vocal, vocalAB, vocalPlan, rides, exportCheck, exportFix, rule, stereo}. Off: UI.amkX=false.
- Questions never edit: amkAsk uses AIS.ask when present, else a question mark or a question word at the start.
- Marks: devices f.amk = 'ph' (phase Sample Delay), 'hm' (harmonics Saturate), 'v' (vocal chain), 'dc' (master DC high pass); returns r.amkv = '<vocal id>|dly|rev'.
- Gotchas: a Volume dot tops out at +2.5 dB (v 1.0 vs 0.75); AI.acts is not reset by aiLocal, so replies slice from the count at the start.
- Ideas: per-phrase rides on the lead's notes (MIDI velocity), click detection inside the song, reference loudness from a dropped file.
