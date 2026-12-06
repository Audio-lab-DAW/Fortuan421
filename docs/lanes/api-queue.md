# Task API: to-do list of the API lane (Sonnet, paid from the API credit)

The API lane runs twice a day as a long run (03:40 and 15:40 Brussels, up to $10 each) by itself; the user does nothing and takes the first open line below. Add a task as one line: `- [ ] what to do`.
When this list has no open line, the lane works on docs/lanes/qa-queue.md (failing tests to look at).
The scheduling chat or the user may add lines; the lane marks a line `- [x]` with a short result when done.

- [x] Nightly gate 6 Dec: fixed taskPM_2b (waits for enough frames), taskIN_E (old draw path), taskPW_3b timing, lxml added to ci_setup.sh (F32j); LM_4a, SND_12, F22b, H15b2 pass here (flaky on slow machine); UP_17 and PX_2e are machine speed (screenshot timeout, frame rate); PW_3b stale PWZ.c noted in qa-queue for lane PW
- [ ] Review the last 24 hours of commits to native/ (Black Hole, Quasar, PW, NB, NP): read each diff and look for real bugs only (allocation or locks in the audio thread, missing smoothing, NaN risks, wrong buffer sizes, races). Write findings as 'NB needs' / 'BH2 needs' / 'QS2 needs' lines in one backlog-log entry; change no code.
- [ ] Review the last 24 hours of commits to index.html the same way (top-level names declared twice, layout reads inside frame callbacks, timers that never stop, listeners added on every redraw). Findings as '<lane> needs' lines in one log entry; change no code.
- [ ] A plain-language user guide docs/manual/black-hole.md, docs/manual/quasar.md and docs/manual/proxima-centauri.md from the contracts (docs/black-hole-device.md, docs/quasar-instrument.md, docs/alpha-centauri-instrument.md): what each knob does in sound terms, five quick recipes each, no code. One push per device.
- [ ] Then work through docs/lanes/qa-queue.md line by line (see the prompt).
