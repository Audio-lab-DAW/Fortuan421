# CPE (Pitch Editor for audio clips) cheat sheet
- Block tools/edits/cpe/cpe_block.js, inserted after `end of task CDV` by cpe_edit.py (idempotent). Test tools/ui-tests/taskCPE.py.
- Hooks used: CDV_HOOKS.stage('pitchEdit', order 40), CDV_HOOKS.device('cpe'). Never edit the CDV block.
- Data c.cd.pe (see docs/clip-devices.md, Pitch Editor). Off UI.cpeX=false.
- Next ideas: note timing (move/stretch a note in time), pitch drawing tool, polyphonic notes, macro "correct all" with a speed knob.
