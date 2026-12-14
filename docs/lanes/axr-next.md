# Task AXR cheat sheet (report cards, Amount slider with A/B, direction chips; design "4 Report cards")
- Block: tools/edits/axr/axr_block.js, applied by tools/edits/axr/axr_edit.py (re-runnable; anchor after `end task AXS` if present, else `end task AXC`).
- Test: tools/ui-tests/taskAXR.py (AL_CHROME=/usr/bin/google-chrome; optional 2nd arg = screenshot prefix, 2x PNGs -mix/-carve/-applied).
- Off: UI.axrX=false. Reads UI.axsMode ('advanced'|'simple') and UI.axsDense (true = compact) written by task AXS.
- aiSend wrapper: axrState() before and after the turn (local rule or model tools) -> axrMake() -> m.card. aiRender wrapper axrDress() re-adds
  `.axrC` after each bubble and `.axrD` (Next chips) under the newest answer. Cards keep all data on the message (no DOM state).
- Snapshot: axrSnap() walks S generically: paths ['T',trackId,...], ['T',id,'fx',fxId,'p',...], ['M',masterFxId,...], ['S','master'];
  skips clips/notes/env/automation and arrays > 32. axrDiff(): numeric/bool/string changes + structure (tracks, devices, clips, sections, bpm, cmp).
  A new assistant Pro EQ counts from mkFx('eq') defaults; any other new device, track, clip or section = structural = no slider.
- Kind: ASG.last -> compare, APX.lastDr -> drums, ACM.last -> chords/melody, new sections + clips -> arrange, new apx master devices -> master,
  new/rebuilt track matching APX_SD -> sound, new AMX.res with no edit -> mix; else by changed keys: gain (trim), balance (vol), carve (EQ bands), mlim.
- Amount: axrAt(c,A) linear, log for FXDEF log params and EQ frequency, clamped to FXDEF/IPAR/track ranges; EQ bell/shelf f and Q held.
  Slider gesture = one pushUndo (card.g counts them; the bubble's Undo pops them first). Hand edit = axrMatch() null -> slider disabled.
- Own rules (axrRule): deeper/gentler cuts (amount 150/50 % on the live carve card), master louder / more dynamic (apx limiter +/-2 dB).
- Directions: axrDirs(card) - only phrases the local rules parse; Deeper duck / Faster release only when a model is connected (axrModel()).
- Ideas for later: "Show on tracks" for findings, level-matched A/B, slider on ASG variant depth.
