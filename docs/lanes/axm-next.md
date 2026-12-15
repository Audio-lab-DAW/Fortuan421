# AXM: assistant console tabs list everything (cheat sheet)
- Ilja 15 Dec 2026: "are these all the features ... show a little bit more that you can pick from". v1.509.
- Block tools/edits/axm/axm_block.js + axm_edit.py (anchor after `end task ARF`). Wrappers on AXC only: axcKnown (AXM_KNOWN: groups and lines for the ATB/ARF chips), axcCollect (appends AXM_MORE rows + axcVars rows with a `sec`), axcSync (section titles `.axmH` and the count line `.axmN` between rows; also in the grid).
- Rows run through AXC's own path (aiSend of the phrase). Every AXM_MORE phrase was run against a 4-track song; taskAXM.py runs 11 of them.
- Simple mode (UI.axsMode='simple') leaves the axcVars value phrases out. Piano roll context: unchanged (chips only).
- Off: UI.axmX=false. Hooks AXM_HOOKS.more/known/extra. Test tools/ui-tests/taskAXM.py (AL_CHROME). AXC, AXC4, ATB tests pass with it.
- Adding a skill: give it chips as before; extra phrases go into AXM_MORE as [tab, section, phrase, line, needs] and must be answered by a rule (no AI).
- Known quirk (not AXM): ACM reads "I IV V I" as pad numbers of the current chord set, not scale degrees.
