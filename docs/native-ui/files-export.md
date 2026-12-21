# Fortuan Native stage 16: files, export, recording (task NUI16)

Code: `native/app/files/` (audio.*, files.*), small hooks in song/ (new audio, stem scenes, engine bounce/record) and
platform (save dialog). Owned by `files::FileServices` (AppCore), commands in the app frame's registry.

## What is there
- **Export** (File > Export…, Cmd/Ctrl+Shift+E; Export stems…): a window with the Settings › Export rows (preset, format,
  bit depth, MP3 quality, sample rate, range song/loop/playhead, tail, loudness target, normalise, true-peak limiter and
  ceiling, dither, stems, stems by group, report, file name) and a save dialog. 421Thalamus renders offline (`bounce`,
  float WAV at the export rate), then on a worker thread: loudness (BS.1770-4 gated) to the target or peak normalise,
  true-peak limiter (4x interpolated peaks, 1.5 ms look-ahead, 80 ms release), TPDF dither (+ first-order shaping),
  written as WAV 16/24/32f, FLAC 16/24 (own encoder: fixed predictors, Rice) or MP3 (shine, 44.1/48 kHz). A text
  loudness report goes beside the file. Stems: every other track muted (group/return buses stay), one file per playing
  track or per top-level group, into `<name> stems/`. Loudness/limiter act on the song file only, stems keep their level.
- **Save As…** (Cmd/Ctrl+Shift+S). Every save writes `preview/icon.png` (512x512) and `preview/wide.png` (1280x720) at the front of the .421 (name, tempo, length, tracks, a map of the clips): what the Finder / Explorer thumbnail extensions (pf-thumb) show.
- **Place an audio file at the playhead…** (Cmd/Ctrl+Shift+I) and dropping WAV/FLAC on the arrangement: the audio goes
  into the song (FLAC part `audio/<id>.flac`, listed in the manifest's `audio`, written at the next save; WAV in the
  work folder so the engine plays it now), on the selected audio track or a new one. One undo step.
- **Record** (R): the engine's `record` on the selected audio track (or a new one), plays from the cursor; R again stops,
  the takes become clips where the recording started.
- **From the old app**: `file.importElectron` copies the projects of the Electron app's MG1 hand-over folder
  (`<appData>/AudioLab/migrate`, docs/native-migration.md section 4, only with `READY`) into Music/Fortuan/From the old
  app and puts them in the recent list.

## Check
`build/fortuan_native_files_test --out DIR [--engine]` (ctest `files`): codecs round trips (dr_flac reads our FLAC),
MP3 frames, EBU loudness case, limiter, normalise, Save As + preview, the Export window clicked (test clock bounce),
stems, new audio through save/reopen, recording, hand-over; `--engine` renders Fractals through the linked 421Thalamus.
CI: Linux (with --engine), Windows and Mac (test clock).

## Not done
MP3 reading, sample-rate conversion of imported audio (it plays at its own rate only when it is 48 kHz), DAWproject and
MIDI import/export, album export, input monitoring / punch / count-in, a record button in the top bar (command + R only).
