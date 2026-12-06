# Work the API lane took over (the user, 6 Dec 2026 15:49: "use that much more", Claude usage at 47 %)

The Claude lanes U (task UP), I2 (task FT2) and A (task QA, the test repairs) are switched off; the API lane does their work now, with the same rules as theirs. Read the lane's own cheat sheet, do its next item, release, log under the lane's usual heading with "(API)" added (for example `task UP area 4 (API)`), and keep the cheat sheet current (at most 40 lines).

## task UP, the polish pass (cheat sheet docs/lanes/uf-next.md, prefix up, tests tools/ui-tests/taskUP_<n>.py)
A visual and interaction quality sweep at the user's size (2194x1139 points at 1.75x), dark and Light. Per item: headless screenshots of every state of the next area, LOOK at them, fix what is wrong with the smallest change inside that area (overlapping or cut-off text, controls that jump or vanish, contrast under WCAG AA, misaligned rows, leftover "AudioLab" text, missing hover or focus states, things drawn every frame while idle, console errors). Never rewrite a building lane's code (BH4, QS3, AS4, NB, PX, PA, PM, PW, NP): add a small marked override in your own block or write '<lane> needs' in the log. A test per release pins the fix.

## task FT2, features (cheat sheet docs/lanes/ft2-next.md, card table docs/features-build.md)
Take the next card the cheat sheet names. Prefix new names per card (ftF<card>), edit with re-runnable scripts and asserted anchors in tools/feature-lab/ft2/, save through the .421 file (PF_HOOKS), register control ids, settings ids and commands, a test per step (`# for: task FT-<card>`), unchanged playback bit for bit, 'NB needs' for engine parts. Screenshots at the user's size, looked at.

## task QA, test repairs (docs/lanes/qa-queue.md and docs/lanes/ds-next.md)
As the prompt says: find each failing test's cause; fix the test when it follows an older version; otherwise note the cause and the lane that should act.

## Rules for all three (CLAUDE.md wins)
Other lanes push all day: git pull --rebase before editing and before each push; LIVE FIXES (lf-prefixed functions) keep their behaviour; no top-level name declared twice (grep -o "^function [A-Za-z0-9_$]*" index.html | sort | uniq -d; bpmAt and hsh are known); lint and the quick start-up smoke before pushing index.html; VERSION = highest on main + 0.001 and release in the same run; never touch desktop/app-version.json or the release branch; names of task RN are final; plain language, no em dashes.
