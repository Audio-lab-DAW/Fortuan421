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

Test: `build/fortuan_native_ngp7_test --out DIR` (113 checks, about 30 s: the album renders the song twice).

## Part B: listening, the album, views over the song (rest/listen.cpp, rest/song_views.cpp, rest/analysis.*)
Every measurement renders through 421Thalamus's offline bounce (`renderAll`: one after the other, 24 kHz for analysis,
`trackScene` = one track alone, optionally with only its first N effects); the maths run on the AI job threads
(`background`) and the window fills in on the UI thread. What is measured: the loop when it is on, else the whole song.
- **Reference tracks** (`ref.panel`, `ref.flip`, `ref.mode`, `ref.loopLoud`): S.refs = [{path, name, lufs, gain, cue}]
  (saved in the song). Flip plays the reference through the preview voice from its cue, at the matched gain, with the
  master muted live (params @master gain 0) and back. Match loudness renders the mix and sets each gain to mix LUFS minus
  the reference's. Listening modes send the engine's `listen` command (stereo, mono, side, sub, small speaker; exports
  untouched). Loudest 8 bars: loops the mix's loudest 32 beats (bar-snapped) and cues each reference at its own loudest part.
- **Mastering page** (`album.page`, `album.export`): prefs album.list [{path, gap}], album.lufs (-14), album.oneFile. Each
  song is opened, rendered by its own scene, brought to the loudness with the true-peak limiter (-1 dBTP), then joined:
  a gap of silence, or a negative gap = an equal-power crossfade. One 24-bit WAV + .cue sheet, or one WAV per song.
- **Fit to headroom** (`mix.mfit`): the five loudest moments (2 s apart) of the mix, the three loudest tracks in each, and
  one button that turns down the tracks that top them by the amount over -1 dBFS (one undo step).
- **Phrases and DJ check** (`arr.phrases`): phrase lines of 8/16/32 bars from a chosen bar drawn over the arrangement
  (`ArrangeScreen::timelineOver`), checks: whole phrases, sections on phrase lines, intro and outro mixable (a beat track,
  at most one other).
- **Build designer** (`arr.build`): over the loop (or the 8 bars before the playhead) on the selected instrument track: a
  snare roll clip (quarters, eighths, 16ths, 32nds, louder toward the drop; note 38 by default) and a volume swell; one
  undo step.
- **Energy arc** (`ni.energyArc`, `ni.drawArc`): loudness, tracks playing and brightness per bar, one 0..1 line over the
  arrangement; the drawn target is S.eArc (64 values), the bars that fall short of it get a red mark.
- **Frequency map** (`ni.freqMap`), **Kick and bass lab** (`ni.kickBass`: the tracks named kick / bass, sub, 808; the
  strongest low pitch of each; in tune = the same note, a fourth or a fifth within 30 cents), **Level journey**
  (`ni.levelJourney`: the selected track rendered after each device, RMS and peak).
- **Harmonic ruler** (`ni.harmonicRuler`, view.harmonicRuler): note names (each C and A) along the Spectrum view.
- **Guided tour** (`help.tour`): eight steps, each with Show me (the command that opens that part).

Not done: Shift+X for ref.flip (X alone opens the Mixer in the arrangement, and the arrangement takes X with Shift too);
Fit to headroom does not find the loudest moments of each track's own effects (the whole track renders).

## Part C: files, remote control, Sampler zones, warp tool (rest/files_c.cpp, rest/dawproject.*)
- **DAWproject** (`file.exportDawproject`, `file.importDawproject`): DAWproject 1.0 ZIP (project.xml, metadata.xml,
  audio/*.wav). Written: tempo, 4/4, tracks (instrument = notes, audio = audio; volume, pan, mute, solo, colour), MIDI
  clips with notes (playStart = the clip's offset), audio clips as Warps (two warp points, so other apps keep them in
  time). Read: the same into a new song (instrument tracks get Keys; audio from the ZIP; warps give the clip's speed).
  Not carried: devices, plug-ins, automation, sends, groups, time signatures other than 4/4. Own small XML reader
  (`parseXml`: attributes, entities, CDATA, comments).
- **Bundle and notes per bar** (`file.bundle`): S.barNotes [{bar, text}] pinned at the playhead's bar; the bundle is a ZIP
  of the saved .421 (it already holds all its audio), notes.txt and notes.json. The song must be saved first.
- **Sign the files I save** (`share.sign`, files.sign): every save adds sign/signature.json to the .421: the SHA-256 of
  the song value and an HMAC-SHA256 of it with this computer's own key (settings sign-key.txt, made once). It proves the
  file was saved unchanged by this computer; it is not a public-key signature others can check without the key.
- **OSC remote control** (`osc.panel`, osc.on, osc.port 9000): UDP on all interfaces while on; /play, /stop, /record,
  /loop 0|1, /tempo bpm, /track/N/volume 0..1, /track/N/mute, /track/N/solo (bundles too). The receive thread queues
  messages; the window drains them on the frame clock 20 times a second only while OSC is on.
- **Add a device from a file** (`device.import`): a JSON device ({"device":{...}} or the device itself): an effect type
  joins the selected track's chain with its "p"; an instrument type replaces the selected instrument track's instrument.
- **Sampler zones and round robin** (`smp.zones`): t.inst.npz [{f, lo, hi, root, vlo, vhi, name}] and t.inst.zrr
  (turn | rand), as 421Thalamus's Sampler reads them. A zone's sample is an audio buffer of the song (saved in the .421);
  `ensureZoneFiles` copies it to <buffer>.wav next to the scene, where the engine reads zones, at add and at song open.
- **Warp tool** (`wz.tool`, W, also in the tools menu): a press on an audio clip turns its warp on and drags the nearest
  warp marker (the existing warp drag).
- Teardown fix: AppCore frees closed layers before the plug-in host (a plug-in panel closed at quit called the freed
  host; it showed as a rare heap error in the plug-ins test).

Not done, on purpose: `fx.rack` / `fx.rackPreset` (parallel chains need a rack in 421Thalamus; the engine has none),
`cpt.tool` (the Pitch Editor clip device is not in the native app yet), `midi.sync` and `ctl.*` (MIDI input and output
belong to the controllers PR 1053), `rec.computer` (recording the computer's own output needs a system capture in the
engine), the Workshop's CSS / scripts / make / controls picker / script panel tabs and `device.new*` (web-only).
