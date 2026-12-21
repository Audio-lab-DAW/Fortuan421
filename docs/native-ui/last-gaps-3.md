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
