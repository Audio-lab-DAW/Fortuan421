# Samples and Where it clipped (native, task NGP worker "samples")

Code: `native/app/samples/` (library.*, cliplog.*, views.*, install.*). Test: `fortuan_native_samples_test --out DIR`
(ctest `samples`, CI step in native-ui.yml). Wired from one line in `core/app_core.cpp` (`smp::installSamples`).

## What works
- **Sample library** (`Library`): folders the user adds are scanned recursively for WAV (PCM 8/16/24/32, float),
  AIFF/AIFC (NONE, sowt, fl32) and FLAC (dr_flac, already in the repo). No MP3 decoder in the repo, so MP3 is not listed.
  Index (folders, tags, colours, favourites, listening results) = `samples.json` in the app's settings folder.
  Search (all words must match: name, folder, tags, kind, key, sound words, "fav", "120bpm"), favourites, 8 colours,
  tags, kind filter (one-shot / loop / long). Rescan keeps unchanged files' results.
- **Listening** on one background thread, only while the transport is stopped (the arrangement's meter hook
  `ArrangeScreen::onMeters` says playing; a hook that is quiet for 1.5 s counts as stopped). Per sample: sound words and
  the 34-number fingerprint (`aj::feat`), key (`aj::key`), hits (`aj::onsets`), drum score (`aj::drum`) straight from
  `native/engine/jobs/aj_listen.h`; tempo from the file name, else (only for punchy / drum-like sounds) from the
  autocorrelation of the onset strength over 1..4 beats, snapped to whole bars; mini waveform (48 peaks).
- **Typed search by sound** (off until the user asks for its model): `SoundSearch::search` gives the name matches, then the
  samples that sound like the words. In the Samples tab and
  the Sample browser window they stand under a line `Sounds like "car"`. Its own page: sound-search.md.
- **Find similar**: z-scored, weighted fingerprint distance over the library (page weights), score 0..100 %, "same kind only".
- **Fits this song**: song key from its MIDI notes (Krumhansl), sample key same scale (relative major/minor, or one clear
  note in the scale), tempo within 3 % (also half / double); the playback rate for the song's tempo is computed.
- **Sample browser window** (command `smp.panel`): search, folders, ★, Fits this song, kinds, At song tempo, + Folder,
  rows (colour, ★, fit dot, name, kind, tempo, key coloured by fit, mini wave), detail side (info, wave, Preview, Similar,
  To a track, favourite, colours, tags), right-click menu (Find similar, same kind, Preview, To a track, favourite, Colour,
  No colour, Show only its folder), Up/Down auditions, Enter adds. Commands also `smp.addFolder`, `smp.rescan`.
- **Drawer Samples tab**: `BrowserDrawer::setSamplesView()` + `showSamples()` (a hidden "Samples" button appears; the
  page is the same `SampleBrowser`, compact). Tested in the test; the app does not host the BrowserDrawer yet (stage 9
  left it unwired), so whoever mounts the drawer calls `setSamplesView(std::make_unique<smp::SampleBrowser>(lib, host, true))`.
- **Where it clipped** (command `mix.whereClipped`, `mix.clearClips`): `ClipLog` groups overs (> 0 dBFS per meter step)
  per track and bar with hit count and peak, at most 200 places (oldest go); master level 1 byte per beat. Window: track
  rows with their clips (red outline on a clip that clipped), master waveform (red where over), red dots sized by hits,
  list newest first; a click on a dot / row / the map locates there and selects the track; Clear.
  Fed by `ArrangeScreen::onMeters` with the engine's track meters; the master's overs and waveform come as id `@master`
  in the same `meters()` call (stage 8 Mixer).

## Not done (honest list)
- **Preview playback**: 421Thalamus has no preview voice (no command plays a file outside the song). The browser computes
  the rate (song tempo / sample tempo) and calls `SampleHost::preview`; the app's adapter says "needs a preview voice".
- **To a track / drag**: `song::Song` reads audio only from the .421's own parts; it cannot take in a new audio file, so
  the adapter answers that. Needs an audio-import edit in song/ (add a buffer part + clip) – then `ArrangeSampleHost::insert`.
- Drag from the list onto a track, Sampler / pad targets, right-click "Find similar samples" on clips (SBF).
- Opening the Mixer and flashing the strip on a clip-log click (needs the Mixer, stage 8).
- MP3 (no decoder in the repo).

## Numbers (headless CPU raster, Linux, full redraws)
Sample browser window 940x620 ~2-3 ms/frame; drawer Samples tab 1280x420 ~2 ms; Where it clipped 760x480 ~1.5 ms.
Listening: 12 generated files (0.5-8 s) in ~0.45 s on one thread. Whole test ~2 s.

## Parity ids covered
`command:smp.panel`, `behaviour:sample-browser-md-sample-browser-listening-engine-find-si`,
`behaviour:samples-tab-md-samples-tab-listening-engine-find-simil`, `menu:sbxRowMenu` (without To Sampler), `menu:sbdMenu`
(without To Sampler), `window:sbd` (drawer page, not mounted in the app), `behaviour:clipping-map-md-clipping-map-window-where-it-clipped`,
`window:clgPop`. Not covered: `menu:sbfItem`, `behaviour:clip-flash-md-clipping-shows-as-a-red-mixer-flash-lig`.
