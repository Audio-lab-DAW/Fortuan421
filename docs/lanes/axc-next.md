# Task AXC cheat sheet (the assistant chat as a console, design "1 Console")
- Block: tools/edits/axc/axc_block.js, applied by tools/edits/axc/axc_edit.py (re-runnable; anchor after `end task ASG`). Wrappers only.
- Test: tools/ui-tests/taskAXC.py (AL_CHROME=/usr/bin/google-chrome; optional 2nd arg = screenshot path).
- State: `AXC` {on, tab, pal, f, hi, cmds, vis}. Off: UI.axcX=false (old pill row back, persona and help text unchanged).
- Source of truth stays `#aip .aiq` (hidden with `#aip.axc>.aiq{display:none}`): aisChips (APX), asgChipRow (ASG) and other threads
  keep writing buttons there. `aisChips` is wrapped after ASG; `axcSync()` rebuilds `#aip>.axcB` (compare row `.axcAB`, list `.axcL`,
  tabs `.axcTabs` + `.axcTe` Teach) only when `.aiq`'s HTML or the open tab/palette changes. A click calls the source button's `.click()`.
- Groups: `axcKnown()` (chip text -> group + technical sub-line; numbers checked against APX/ASG/base rules), else `axcGroup(text, skill id)`
  (asg -> Dynamics, acm -> Write, keyword rules), else the last tab (Sound). Own commands: Fix gain staging, Balance my mix, Master for streaming.
- New skill chips appear by themselves; give them a group and sub-line by adding the chip text to `axcKnown()`.
- Palette: "/" first in the textarea; capture-phase keydown on #aip handles Up/Down/Enter/Esc only while open; title matches rank first.
- Welcome: `axcWelcome()` after every aiRender with an empty chat; card from S, selT, ACM.key / PR.lock scale, AMX_HOOKS.last()
  (age recorded when a new result object is first seen; "song changed since" via amxSig). Never starts an analysis.
- Persona: AISYS wrapper (engineer, numbers, open question -> top issues first). aiLocal help answer rewritten as a command list.
- Ideas for later (mock column "Feature ideas"): slash commands with values (/gain -18), mix to-do list, report cards with A/B.
