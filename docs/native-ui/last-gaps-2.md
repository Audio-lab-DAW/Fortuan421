# The last parity commands (task NGP7, 21 Dec 2026)

The 80 command ids still missing after task NGP3 (docs/native-ui/last-gaps.md), ported in a few PRs. Code in
`native/app/rest/` (one `rest::install` call in AppCore, after the NGP3 commands and before the Workshop).

## Part A: devices, clips, notes, automation, toggles
- **Device A/B** (`inst.acen.setB/ab`, `inst.quasar.setB/ab`, `fx.blackHole.setB/ab`): Set B stores every sound knob as
  `b` (not morph, preset, names, buffers); A/B jumps morph 0 <-> 100 (421Thalamus morphs toward `b`). One undo step each.
- **Proxima Centauri**: `inst.acen.abduct` (inst.abd 0/1), `inst.acen.loadSample` (a file becomes new song audio, inst.buf,
  sname, iso = sample).
- **Render middle C** (`inst.<fila|rmat|latt|mlth|topo|acen|cortex>.render`): the track alone (`sceneJsonOnly`) with one
  bar of C4 rendered by the engine's bounce (2 s tail), saved as new song audio on a new audio track at the playhead.
- **Quality for the whole song** (`sq.cleanAll`, `sq.classicAll`): S.sq, inst.quality and every fx.q, one undo step.
- **Timing nudge** (`lt.nudgeEarly/Late/Reset`, t.ltNg ms -50..50): the scene (native/model/scene.h `nudgeUs`) gives
  each track the engine's `nudgeUs` and the song `nudgeLeadUs` (an early track makes the others wait). Own nudge only:
  a group's nudge does not add to its members (the page's path sum).
- **Linked clips** (`clip.linkedDup`, `clip.unique`): c.link; `Song::setClipNotes` writes the same notes into every
  linked copy (the same transaction). Alt+Shift-drag makes linked copies, Shift-drag (and Alt-drag) copies
  (`clip.dragCopy`, `clip.marquee` say how). Notes only: envelopes and audio edits stay per clip.
- **MIDI clip onto an audio track** (`clip.dropToAudio`): dragging a MIDI clip onto an audio track puts it back and
  bounces it (its own instrument, only that clip) onto that track where it was dropped; the command bounces the selected
  MIDI clips onto the selected audio track (or a new one).
- **Note chance, ratchet, condition** (`note.chance`): ch / rt / cd on the piano roll's selected notes; decided when the
  scene is made (`fm::scene::chanceNotes`, the page's ftnApply: seeded by S.chSeed, the clip, the note and the pass).
  Pass 0 only: arrangement clips play once, so "2nd of every 2" notes are left out. Re-roll sets a new S.chSeed.
- **Note slide and pressure** (`note.expr`): nex.ps / nex.pp paths (the page's ftxSlide / ftxPress), played by
  421Thalamus.
- **Automation over a range** (`auto.range`: fade in/out, swell, dip, hold, straight; `auto.piece`: repeat, stretch,
  cut, copy, paste). The range is the loop when it is on, else the selected clips (the native arrangement has no time
  selection yet); the lane is the selected track's first parameter lane (its volume lane is opened when none shows).
- **Fair compare** (`fx.fair`, `fx.fairOff`): the selected track's last effect off (marked xf) and back on. No level
  matching yet.
- **Record the launcher to the arrangement** (`ses.record`): `Launcher::onChange` logs which slot each track plays from
  which beat; at the stop the slots become arrangement clips (notes tiled over the time played), one undo step.
- **CPU per track and device** (`view.cpuPer`): the engine's status `costs` (average render µs per device buffer), on a
  worker thread, at open and on Measure again.
- **Stems by group** (`export.groupStems`): the Export window with stems on and Stems by group set.
- **Toggles** (settings rows; the parts that read them follow): `xlt.toggle` performance.lightest, `bma.half`
  performance.halfRes, `midi.pressure`, `midi.mpe`, `view.midiio`, `rec.midiTakes` (midi.takesOverdub), `mx.dualPath`
  (audio.dualPath: the selected track goes to the engine's `played` list), `view.autozoom` (arrange.autozoom: the
  selected track's row 2.6 times as tall).

Not wired yet (stored only): Extra light and half resolution change nothing on screen; MPE, pressure, MIDI In/Out and the
take mode wait for MIDI input in the native app (controllers, PR 1053).

Test: `build/fortuan_native_ngp7_test --out DIR` (52 checks, about 1.5 s).
