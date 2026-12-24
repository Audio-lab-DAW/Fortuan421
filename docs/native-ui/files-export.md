# Fortuan Native stage 16: files, export, recording (task NUI16)

Code: `native/app/files/` (audio.*, files.*), small hooks in song/ (new audio, stem scenes, engine bounce/record) and
platform (save dialog). Owned by `files::FileServices` (AppCore), commands in the app frame's registry.

## What is there
- **Export** (File > Export…, Cmd/Ctrl+E; Export stems…): a window with the Settings › Export rows (preset, format,
  bit depth, MP3 quality, sample rate, range song/loop/playhead, tail, loudness target, normalise, true-peak limiter and
  ceiling, dither, stems, stems by group, report, file name) and a save dialog. 421Thalamus renders offline (`bounce`,
  float WAV at the export rate), then on a worker thread: loudness (BS.1770-4 gated) to the target or peak normalise,
  true-peak limiter (4x interpolated peaks, 1.5 ms look-ahead, 80 ms release), TPDF dither (+ first-order shaping),
  written as WAV 16/24/32f, FLAC 16/24 (own encoder: fixed predictors, Rice) or MP3 (shine, 44.1/48 kHz). A text
  loudness report goes beside the file. Stems: every other track muted (group/return buses stay), one file per playing
  track or per top-level group, into `<name> stems/`. Loudness/limiter act on the song file only, stems keep their level.
- **Save As…** (Cmd/Ctrl+Shift+S). Every save writes `preview/icon.png` (512x512) and `preview/wide.png` (1280x720) at the front of the .421 (`files/song_picture.cpp`, the design Ilja picked on 24 Dec: the song's name with the logo and its dots at the top right; the tempo as one giant number; the facts as labelled numbers on its line: the key with a small keyboard whose used notes are lit and whose key note is gold, length, bars, tracks, in the wide one also the day it was saved; then the arrangement under a time ruler that ends in the song's length, with a strip of the song's parts and a row per track with the track's name beside it, its clips, notes and envelopes. The key is Song info's; a song that names none gets the key that fits its notes best, drums left out. The parts are the song's sections; a song without sections gets parts wherever the set of playing tracks changes, lettered A, B, C with the bar they start at, and a part that comes back gets its letter and colour again): what the Finder / Explorer thumbnail extensions (pf-thumb) and the start screen's recent songs show. `files::songPicture(path, width)` reads the wide one back from the front of the file. A song saved before keeps its old picture until the next save.
- **Place an audio file at the playhead…** and dropping WAV, FLAC, MP3 (dr_mp3) or AIFF on the arrangement: the audio goes
  into the song (FLAC part `audio/<id>.flac`, listed in the manifest's `audio`, written at the next save; WAV in the
  work folder so the engine plays it now), on the selected audio track or a new one. One undo step.
- **Record** (R, files/record.cpp): onto the armed tracks, else the selected one, else a new audio track; plays from the
  cursor, R or Stop ends it. Audio comes from the engine's `record`, notes from `ArrangeScreen::played` into `NoteRec`
  (files/note_rec.h). Each track has its input (`t.recIn`) and monitoring (`t.mon`); right-click its record button.
- **Take lanes** (arrange/takes.h, take_lanes.cpp): with the loop on every pass is a take, and a recording over older audio
  or notes keeps those as a take. The takes are in `t.tk` (clip copies; one set or a list), the lanes are the "tk:<k>" keys
  of `t.lanes`, the track plays ordinary clips tagged `ltTk`. Drag across a lane to use that part, click it or its header
  for all of it, right-click for the menu. Edits of comp clips go back into their take. `midi.takesOverdub` on = notes are
  added to the clip instead (loop overdub).
- **Sound from before Record** (files/early.cpp, 24 Dec 2026): while audio tracks are armed 421Thalamus keeps the last seconds
  of their inputs in memory (`rec.early`: 0 / 10 / 30 / 60 s, 30 at first; line `early`, `syncEarly`). A take begins with them:
  its answer's `pre` = frames from before Record, the clip starts where Record was pressed, `off` skips them and `c.early` says
  how many seconds there are. Pull the left edge to bring them in; a selected clip shows them pale (arrange/early_sound.cpp).
  Only the first pass of a loop has them. A Bluetooth microphone is not held open for it, and arming never asks for the
  microphone's permission. **Keep what was just played or sung** (`rec.keepPlayed`; the Record, arm and Capture menus) makes
  clips of the memory without a recording. Checks: tests/early_test.cpp, tools/native-lab/nb_early_check.py.
- **Punch** (`rec.punch`, right-click the transport's Record button): only what lies between the locators is kept. With the
  cursor past them, playback starts one bar before; recording ends just after the right locator and the song plays on. The
  audio file keeps everything that was recorded, so the clip's edges can be dragged open.
- **From the old app**: `file.importElectron` copies the projects of the Electron app's MG1 hand-over folder
  (`<appData>/AudioLab/migrate`, docs/native-migration.md section 4, only with `READY`) into Music/Fortuan/From the old
  app and puts them in the recent list.

- **Stems alone** (`file.exportStemsOnly`), own export presets, and the wave of the render: `BounceWave` reads the bounce file while the
  engine writes it.

## Check
`build/fortuan_native_files_test --out DIR [--engine]` (ctest `files`): codecs round trips (dr_flac reads our FLAC),
MP3 frames, EBU loudness case, limiter, normalise, Save As + preview, the Export window clicked (test clock bounce),
stems, new audio through save/reopen, recording, hand-over; `--engine` renders Fractals through the linked 421Thalamus.
CI: Linux (with --engine), Windows and Mac (test clock).

## Not done
DAWproject and
MIDI import/export, album export, count-in for recordings.

## Switch-over (task NUI16, 21 Dec 2026)
Fortuan Native is the app. Removed with the switch-over: `index.html` and the other web files at the root, the Electron
shell `desktop/`, `native/bridge/` (the page's side of the engine), every page test and edit script under `tools/`, and the
workflows that built or tested them (desktop, release gate, lanes, benches, native-app/native-engine/native-core/native-migrate).
Kept and moved: the .421 Quick Look and Explorer pictures (`native/pf-thumb/`), the stretch helper `native/engine/jobs/wse_high.h`,
the JS document model for `doc_sync_test.js` (`tools/native-lab/doc_sync_ref.js`). Installed Electron apps get no more
updates; at start Fortuan Native imports the old app's MG1 hand-over folder once per READY stamp
(`FileServices::autoImportFromElectron`, docs/native-migration.md section 4).

## Track presets, the Export window, Start me a loop (22 December 2026)
- Track presets (`core/track_presets.cpp`): small .421 songs in the user's library (`Tracks`, see devices.md), opened from the track menu. New ids on the way in; sends and sidechains to a track outside the preset go to the track of the same name, or nowhere.
- The Export window has three large choices on top (Streaming, Club, Archive: the presets of the same names); every row stays under them. `exportCheck` (files/files.cpp) lists what may not be meant: solo, muted tracks with clips, missing samples, an empty range, a closed master, peaks that would clip, a full disk. It is worked out when the window opens and when a row changes, never on a timer.
- `file.exportAgain` (Cmd/Ctrl+Alt+E, and the button): the last export of this song with the choices of now, as the next free version ("Song v2.wav"). Where a song went is in the pref `export.last`. `export.midi` writes the notes beside it.
- `project.startLoop`: drums, bass and chords from the Generate code (`tpl::startLoop`).
