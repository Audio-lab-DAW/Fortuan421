# Task BTS: Samples and Chords out of the device browser (Ilja, 17 Dec 2026)
- Block `task BTS` after `end task CLN` (tools/edits/bts/bts_block.js + apply.py). Off: UI.btsX=false + reload.
- Device browser (#ib, #ibxBar) = Instruments | Effects only. The Samples (#sbd) and Chord sets (#cmbd) drawers stay, each a drawer of its own:
  the old switch buttons are hidden by CSS under body.bts (the code that adds them is untouched: lanes SBD / CMB own it).
- Doors: Samples = top bar button #bSmp (toggle, BTS_HOOKS.samples), palette browser.samples. Chord sets = chord lane right-click "Chord sets…",
  piano roll bar #prChSets (PTB grid group), Push window Chords tab, Settings > Record and MIDI, palette browser.chords (BTS_HOOKS.chords).
- Test tools/ui-tests/taskBTS.py; taskSBD.py's mode-switch checks were changed to the new doors.
