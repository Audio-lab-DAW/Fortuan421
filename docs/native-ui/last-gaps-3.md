# Racks, Pitch tool, MIDI clock and computer sound (task NGP8, 21 Dec 2026)

The four features task NGP7 left out because 421Thalamus had nothing for them (docs/native-ui/last-gaps-2.md, "Not done,
on purpose"). Each one got its engine part first, then its app part in `native/app/rest/`. Test:
`fortuan_native_ngp8_test` (engine checks, app checks with the quiet engine, then the real 421Thalamus).

## Racks (`fx.rack`, `fx.rackPreset`, `fx.rackPanel`)
- **Engine** (`native/engine/core/dev_rack.h`, device type `ftrack`, the page's rack format): `p.ch` = chains
  `[{id, n, g dB, pan, m, s, fx:[devices]}]`, `p.out` dB, macros `p.m1..m4` (0..100) and `p.mm` = mappings
  `[{dev, k, q, lo, hi, s:[min,max,log]}]`. Every chain runs its own device chain on a copy of the input, then gain and
  pan, and the chains are summed (solo wins over mute). A macro moves each mapped knob between lo and hi of its range
  (log ranges in log). A knob or macro change only re-sends knobs; a new chain or device needs a reload (the app does
  that). Not allowed inside a rack: plug-ins, Ducker, MIDI effects, the singing and note devices, another rack.
- **App** (`rest/racks.cpp`): "Put the selected track's effects in a rack" wraps the chain (one chain, the old
  effects); the Rack window: add chain, per chain gain / pan / Mute / Solo / + Device / Remove, per device on/off,
  Map to macro…, Move out, Remove; four macros, the mapping rows (from / to %, Unmap), Output dB. "Save as preset…"
  keeps the rack in prefs `rack.presets` (60 at most, new ids when added again); "Add a saved rack" adds one.

## Pitch tool (`cpt.tool`)
- **Engine** (`native/engine/jobs/aj_pitch.h`): `cpeCurve` (YIN pitch per 10 ms with level and clarity) and `cpeSeg`
  (stable runs become notes `{s, e, p}`, median pitch, short gaps joined); job kind `cpeFind`. Retuning is the existing
  PSOLA `cpeRender`.
- **App** (`rest/pitch_tool.cpp`): a fourth arrangement tool (`Tool::Pitch`, `toolGesture` hook in
  arrange_edit.cpp). A press on an audio clip without notes finds them in the background (`c.cd.pe.n`, the Pitch
  Editor's format, so the web's edits load); notes show as blobs on the clip; dragging one moves it by semitones (Alt:
  free), a double-click resets it, letting go is one undo step "Retune a note". The clip render stage `pitchEdit`
  (order 25) retunes only the edited notes; untouched audio stays the same sample for sample.

## MIDI clock and time code (`midi.sync`)
- **Engine** (`native/engine/mix/np_sync.h`, `thal::syncOut` / `thal::syncDrain`): while the transport plays, the
  render callback makes MIDI clock (24 per beat of the song, through its tempo changes, at the exact sample), Start / Continue with Song Position, Stop, and
  MIDI time code (full frame on start and jumps, quarter frames; 24, 25, 29.97 drop frame, 30 fps). Each message carries
  the time its sample leaves the speakers; the app sends it then (a 1 ms sender thread, plus the user's offset in ms).
  `SyncFollow` reads clock, Start / Stop / Continue, Song Position and time code back (tempo from 24 clocks).
- **App** (`rest/midi_sync.cpp`): window with Send clock, Send time code, fps, offset, output port, Follow incoming
  clock (tempo, start, stop, position). Prefs `midi.sync.*`. Outputs and inputs are the controllers' MIDI ports (ctl/midi.h);
  "All" sends to every output but the Push. Messages wait in the send thread until their time, then go out. Incoming
  clock and time code arrive through `MidiSystem::onSync` (never seen by controllers or MIDI learn); "Follow from"
  picks one input or any. `rest::syncPorts()` adds outputs of its own (the test's virtual port).

## Record computer audio (`rec.computer`)
- **Engine**: input device `kComputerAudioDevice` (native/common/coreaudio.h), asked for with the record input uid
  `computer`. Windows: WASAPI loopback of the default output. Mac (14.2 and later): a Core Audio process tap of the
  whole system except Fortuan itself, in a private aggregate device (needs the "Screen & System Audio Recording"
  permission; Info.plist says why). Linux has no system capture (the null device answers, for tests).
- **App** (`rest/rec_computer.cpp`): toggles a recording onto the computer-audio track (made when missing, named
  "Computer audio"), with the song's own output muted while recording unless prefs `rec.computer.song` is on (so the
  song does not record itself). A copy of each take goes to `<settings>/Computer recordings`. `FileServices` gained
  `recInput`, `recTakeName`, `recTrim`, `recNewTrack` and `onRecorded` for this.
- Not checked on real machines yet: the Mac tap and the Windows loopback only build and start in CI.

Still not done: the Workshop's web-only tabs and `device.new*`.
