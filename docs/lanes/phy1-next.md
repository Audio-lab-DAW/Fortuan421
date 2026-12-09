# PHY1 cheat sheet (limited lane: 4 working runs; Lattice skipped; Cortex paused)
Prompt of 9 Dec 2026 04:15 (the user). I own tools/phy-lab/, docs/physical-dsp.md, docs/physical-presets.json, docs/physical-listen.html. Never edit index.html, desktop/, native/.
Order: 1 Prism, 2 Resonant Matter (modal.py, 14 presets), 3 Filament (waveguide.py, 12 presets), 4 docs/physical-listen.html (short renders of our own sounds) then log 'task PHY1 complete' and disable the scheduled task named 'Task PHY1' (no tool: ONE line for the scheduling chat).
Read: docs/physical-devices.md sections 0-3 and 5 (skip 4), docs/physical-dsp.md (what is decided).
Rules: git pull --rebase before editing and before every push; append only to docs/backlog-log.md (headed 'task PHY1 <what>', one summary line); identity Audio-lab-DAW, no attribution lines; push each device section on its own. Push refused: git format-patch into project doc claude/fortuan-phy1-unpushed.md and end. Newest 'task PHY1' commit under 20 min old: end at once.
Done: 1 Prism (run 1): prism.py, section 1 of physical-dsp.md, 10 presets (2nd-order all-pass chain placed by density; 32-sample feedback delay).
Done: 2 Resonant Matter (run 1): modal.py, section 2 (ratios verified, bar 5th = 13.344, glass bowl factor n, Strike default 36, Bloom = conserved power budget), 14 presets.
Next: 3 Filament: waveguide.py (string, stiff string f_n = n f0 sqrt(1+B n^2), tube reed/jet, sympathetic strings, bowing/breath junction), section 3, 12 presets key 'fila'. Then 4 listening page.
Presets JSON: {"prism":[{name,note,values}],"rmat":[...],"fila":[...]}; add keys, keep the rest.
