# Task API: to-do list of the API lane (Sonnet, paid from the API credit)

The API lane runs twice a day as a long run (03:40 and 15:40 Brussels, up to $10 each) by itself; the user does nothing and takes the first open line below. Add a task as one line: `- [ ] what to do`.
When this list has no open line, the lane works on docs/lanes/qa-queue.md (failing tests to look at).
The scheduling chat or the user may add lines; the lane marks a line `- [x]` with a short result when done.

- [x] Nightly gate 6 Dec: fixed taskPM_2b (waits for enough frames), taskIN_E (old draw path), taskPW_3b timing, lxml added to ci_setup.sh (F32j); LM_4a, SND_12, F22b, H15b2 pass here (flaky on slow machine); UP_17 and PX_2e are machine speed (screenshot timeout, frame rate); PW_3b stale PWZ.c noted in qa-queue for lane PW
- [x] Review of native/ (24 h): no serious bug found; 3 small 'needs' lines in the log (partial read: EQS ring, BH2 falling buffers, PW5 click hand-over, block sizes)
- [x] Review of index.html (24 h): no real bug found in the parts read; lint clean; the two repeated names (bpmAt, hsh) sit inside worker/worklet strings
- [x] User guides written: docs/manual/black-hole.md, quasar.md, proxima-centauri.md (from the contracts; one push each)
- [x] (6 Dec, all lines noted) Then work through docs/lanes/qa-queue.md line by line (see the prompt).

## Standing lines (the user, 6 Dec 15:49: use the API credit much more). Never mark these done; take them in turn, one item per task, read docs/lanes/api-takeover.md first.
- [x] (done 6 Dec, taskAPI_1 passes) FIRST (the user, 6 Dec 16:54): the notification history (the bell's 'Recent notifications' list, tasks NT and OV5) must keep EVERY notification, also the 'what's new' update notice after its toast disappears, with its 'see what's new' button still working there. Every entry in the history gets the same action as its toast: audio notices keep the arrow that opens Settings, Audio; update notices keep the button that shows the new changes. And make the list more visual: a small icon per source on each entry and toast (for example audio output, 421Thalamus engine, update, project and saving, devices, MIDI, performance), drawn in the app's line style with theme tokens, dark and Light, plain words. Hover (the user, 16:54): the edges and corners of a notification (toast and history entry) light up softly while the pointer is over it, so it is clear which one you are on; a short fade in and out, theme tokens, the same for keyboard focus, nothing drawn while idle. Find the code by grep ('Recent notifications', the toast and history functions), change it in a marked block 'task API notifications', a test (toast gone, still in the history with its action; icons present), screenshots at 2194x1139 at 1.75x looked at, lint and smoke, release.
- [ ] (standing) task UP: the next area of the polish pass (docs/lanes/uf-next.md)
- [ ] (standing) task FT2: the next step of the next feature card (docs/lanes/ft2-next.md)
- [ ] (standing) task QA: the next failing test on docs/lanes/qa-queue.md or the newest gate failure in the log

(API 6 Dec run log: UP area 4 round 3 clean, area 5 quick check clean; FT2 has no card (list used up, needs the scheduling chat); QA list has no line without a note and no new gate failure. Next standing item: UP round 3 area 6.)
