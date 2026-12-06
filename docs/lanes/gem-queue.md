# Task GEM: to-do list of the Gemini lane (Antigravity CLI on the user's Mac mini, Google AI Pro plan)

The Gemini lane runs three times a day (05:40, 13:40 and 21:40 Brussels), two tasks each, by itself; the user does nothing. Add a task as one line: `- [ ] what to do`.
Give it self-contained work that does not overlap the Claude lanes: failing tests, docs, checks of other lanes' work. When this list has no open line, it works on docs/lanes/qa-queue.md (lines without an "(API" or "(GEM" note).
The scheduling chat or the user may add lines; the lane marks a line `- [x]` with a short result when done.

(no open tasks yet: the lane starts on docs/lanes/qa-queue.md)

## Standing work (the user, 6 Dec 21:12: use the whole Gemini week). Never mark these done; one item per task, rotate.
- [ ] (standing) The user manual: one plain-language page per device and instrument of the app in docs/manual/<name>.md (what it is for, every control in sound terms, three quick recipes), taken from the code's descriptions (FXDESC, the device docs in docs/) and the contracts; skip pages that exist; keep docs/manual/index.md as the list.
- [ ] (standing) Tests that are missing: pick a released task from docs/backlog-log.md whose 'Test:' list has no matching tools/ui-tests/task*.py, write the test (with '# for: task <X>'), run it headless, and note the result.
- [ ] (standing) The QA list: the next line of docs/lanes/qa-queue.md without an (API, (GEM or (AGC note.
