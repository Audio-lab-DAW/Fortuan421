# Last native gaps (task NGP2, 21 Dec 2026)

## Sound outside the song: the preview voice
- Engine: `native/engine/mix/pv_preview.h` (up to 8 one-shot sounds, own rate, linear resampling, lock-free hand-over,
  6 ms fade on stop), mixed in `parts/render.inc` after the meters, the listening stage and the click, whether the song
  plays or not. Line command `{"cmd":"preview","path":"<float WAV>","gain":0.8}` / `{"cmd":"preview","stop":true}`;
  `caps` says `"preview":true`. Typed calls `thal::previewPlay(L, R, rate, gain)`, `previewStop()`, `previewPlaying()`
  (own small mutex, never the command lock). Checked by `alengine selftest` ("one-shot previews").
- App: `song::Engine::preview(L, R, rate, gain)` / `previewStop()` (counted on the test clock: previewsPlayed, previewRate).
  Used by the Sample browser (Preview, double-click; at the song's tempo rate) and the spectral editor's Hear.
- Chord Match pads (window and Push) now play live notes through `Engine::note` (midiwin install sets `hub().noteOut`).

## New audio saved in the song
- `Song::addAudioAs(id, L, R, sr)`: the caller's buffer id; Bounce in place, Consolidate and Commit (clipfx) now write a
  FLAC part of the .421 at the next save (before: a loose WAV in a temp folder).
- Sample browser "To a track": the sample becomes a clip on the selected track at the playhead (new audio track if the
  selected one has an instrument).
- Spectral Extract: the selection goes on a new audio track where it played.
- Audio files dropped on the arrangement land on the track row and the snapped beat under the pointer (several files one
  after the other); elsewhere at the playhead as before.
- `Song::writeAudio(dir)` keeps the song's first audio folder; a later folder (an analysis) gets whole paths, so the engine
  and new audio never lose their WAVs. The stem/mix analysis reads `Song::wavPath`.

Test: `build/fortuan_native_ngp2_test --out DIR [--engine]` (19 checks, < 1 s).

## Missing commands (task NGP3)
`native/app/cmds/more_commands.cpp` adds 89 of the 172 ids still missing from `/mnt/project-files/cpp-ui/parity-command-gaps.md`
(each only when no other part registered it first): transport (Home, Stop, Loop, Metronome with the engine click line,
Tap tempo), view toggles (follow, overview, map hide, devices, browsers, piano roll, keyboard, chord lane, automation),
snap (toggle, next, menu), tools menu, loop from selection, clip edits (copy, cut, paste, delete, duplicate, split, glue,
mute, rename, crossfade, nudges, move to track, quantize 1/16, steps), time edits (`Song::editTime`: insert, delete,
duplicate a range, sections and chords move with it), sections, tracks (mute, solo, group, ungroup, new audio/instrument),
add-device commands for the instruments and effects (`b.addDevice` in AppCore makes the Cortex/Synapse ones work too),
session panel commands, project file commands, MIDI import/export, customise/theme files, and aliases (settings, palette,
key sheet, light mode, clip explain).

Not done (no native feature behind them yet): reference tracks, count-in, translation, arrangement builder, automation
range/piece/simplify, linked duplicates, sound-quality bulk switches, albums, MPE, sample zones, warp/capture tools,
device renders, racks, A/B compare, device import/new, CPU per device, MIDI takes, note chance/expression, file bundle,
controllers (open PR 1053), OSC, tour, MIDI I/O view, script/workshop tabs, group stems, the NI drawing views,
DAWproject import/export, MIDI sync, signing, Lessons, Workshop.

Test: `build/fortuan_native_ngp3_test --out DIR` (38 checks, about 2 s).

## Lessons (task NGP4)
`native/app/lessons/`: the page's four lessons (A rolling bass, Sidechain kick and bass, A build with a filter sweep,
Mixing a drop) on the open song. `help.lessons` opens the list (progress per lesson); `lm.<id>` starts one. A card at the
bottom right shows the step, its text and a live line with the numbers the check looks at (tempo, notes on the 16ths,
Decay against a 16th, pump depth and release, the master peak of the last 3 s, the written automation line). Checks run
every 0.15 s through the card's `wakeAt` (no timer of its own); a passed step goes on after 1.3 s. "Do it for me" is
on every step and works in any open song, also an empty one: it adds the Kick or Bass, notes, loop or Sidechain a step needs
(26 Dec 2026), and sets levels by the measured peak while the song plays. It is one undo step; Back, Skip step and Close run on the card's next wake (never inside the button's own click). Progress is
kept in the settings (`lessons.progress`). Tracks are found by name (Kick, Bass) or preset; sections by name (Build or
Rise, Drop or Peak); without one the loop that is on takes its place. A lesson that turns Decay and Cutoff takes the first
Bass that has both, by the catalogue's units, else it adds one. The master peak comes from the arrangement's meters (`@master`, chained onto `onMeters`).

Test: `build/fortuan_native_lessons_test --out DIR` (178 checks, 25 s); `--engine` runs "Do it for me" in real time with 421Thalamus.

## Workshop: Commands (task NGP5)
`native/app/workshop/`: the Workshop's Commands tab (`view.commandsTab`). Every command with its key; Run, Key… (own
key like Shift+T or Mod+Alt+K; the command that had it gives it up and gets it back when the own key goes), Bar (My
toolbar: buttons in the arrangement's top bar, `ArrangeScreen::userBar`, hidden while empty). Macros chain commands,
are registered as `macro.<name>` (with own keys and toolbar buttons like any command) and run as one undo step
(`Song::squashSince`). All of it is kept in the settings (`workshop.commands`) in the page's commands.json form; Save
file… / Open file… (a broken file changes nothing). `Registry::install` now replaces the registry's shortcuts in place
(`Window::replaceShortcuts`), so a key change leaves no stale shortcut; `Registry::remove` for deleted macros.
The page's other Workshop tabs (CSS snippets, scripts, make from text, controls picker) change the web page itself and
have no native counterpart.

Test: `build/fortuan_native_workshop_test --out DIR` (37 checks, under 1 s).

## Count-in and Simplify automation (task NGP6)
- `transport.countIn` switches Settings › Record and MIDI › Count-in (`midi.countIn`, length `midi.countBars`). A play
  from stopped then sends 421Thalamus a `cin` line (accent on each bar) and plays with that head start
  (`Engine::playIn`, `thal::play(beat, inMs)`; `ArrangeScreen::countIn`).
- `auto.simplify`: fewer dots on every automation line of the selected track (`song::simplifyPts`, 0.4 %), one undo step.
- Checked in `fortuan_native_ngp3_test` (41 checks).
